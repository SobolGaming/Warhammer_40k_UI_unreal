#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreHttpTimeouts.h"
#include "LiveCore/DelayedSpectatorSession.h"
#include "LiveCore/LiveCoreRuntimeData.h"

#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "Hash/Blake3.h"
#include "IPlatformCrypto.h"
#include "PlatformCryptoTypes.h"
#include "Misc/SecureHash.h"
#include "HAL/PlatformMisc.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <initializer_list>

// Issued, validated subtrees of the current player's offer. Only this translation
// unit can access the retained JSON. Never put a complete projection in a command.
struct FLiveCoreStratagemBinding
{
    TSharedPtr<FJsonObject> Context;
    TSharedPtr<FJsonObject> Catalog;
    FLiveCoreStratagemTarget Target;
};

struct FLiveCoreFrayBinding
{
    struct FMember
    {
        FString ModelId;
        FString UnitId;
        FString Owner;
        int32 Wounds;
    };
    FLiveCoreStratagemBinding Proposal;
    TArray<FMember> Members;
};

struct FLiveCoreBattleTurn
{
    FString SessionId, ViewerId, RequestId, RequestType, Phase;
    int64 Revision;
    uint64 ProjectionVersion;
    ELiveCoreDecisionPresentation Presentation;
    int32 Round;
    FString TurnPlayerId, ActorId;
};

struct FLiveCoreCleanse
{
    struct FMember
    {
        FString Id, Owner, UnitId;
        FVector Position;
        double Facing;
    };
    FString GameId;
    TSharedPtr<const FLiveCoreBattleTurn> Turn;
    TArray<FMember> Placed;
    int32 Unplaced = 0;
};

namespace
{
namespace E01 = Warhammer::Migration::E01;
constexpr int32 MaximumResponseBytes = 4 * 1024 * 1024;
constexpr int32 MaximumEntities = 4096;

bool Exact(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }
TSharedPtr<FJsonValue> Field(const TSharedPtr<FJsonObject>& O, const TCHAR* Name)
{
    if (O.IsValid()) { for (const auto& Pair : O->Values) { if (FStringView(*Pair.Key, Pair.Key.Len()).Equals(Name, ESearchCase::CaseSensitive)) { return Pair.Value; } } }
    return nullptr;
}
TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& O, const TCHAR* Name)
{
    const auto V = Field(O, Name);
    return V.IsValid() && V->Type == EJson::Object ? V->AsObject() : nullptr;
}
bool String(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, FString& Out)
{
    const auto V = Field(O, Name);
    return V.IsValid() && V->Type == EJson::String && V->TryGetString(Out) && !Out.IsEmpty() && Out.Len() <= 4096;
}
bool IsString(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, const TCHAR* Expected)
{
    FString S; return String(O, Name, S) && Exact(S, Expected);
}
bool Number(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, double& Out)
{
    const auto V = Field(O, Name);
    return V.IsValid() && V->Type == EJson::Number && V->TryGetNumber(Out) && FMath::IsFinite(Out) && FMath::Abs(Out) <= 1000000.0;
}
bool Boolean(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, bool& Out)
{
    const auto V = Field(O, Name); return V.IsValid() && V->Type == EJson::Boolean && V->TryGetBool(Out);
}
bool Null(const TSharedPtr<FJsonObject>& O, const TCHAR* Name)
{
    const auto V = Field(O, Name); return V.IsValid() && V->Type == EJson::Null;
}
bool Array(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, const TArray<TSharedPtr<FJsonValue>>*& Out)
{
    const auto V = Field(O, Name); return V.IsValid() && V->Type == EJson::Array && V->TryGetArray(Out) && Out->Num() <= MaximumEntities;
}
bool Revision(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, int64& Out)
{
    E01::FReadError E; return E01::ReadExactRevision(Field(O, Name), Out, E);
}
bool SafeId(const FString& S)
{
    if (S.IsEmpty() || S.Len() > 256) { return false; }
    for (TCHAR C : S)
    {
        if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
            (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('-') || C == TEXT('_') || C == TEXT('.') || C == TEXT(':'))) { return false; }
    }
    return true;
}
bool Parse(const FString& Text, TSharedPtr<FJsonObject>& Out, FString& Error)
{
    if (Text.Len() > MaximumResponseBytes) { Error = TEXT("JSON exceeds this live client's response limit."); return false; }
    E01::FReadError E;
    if (!E01::ParseObject(Text, Out, E)) { Error = TEXT("Invalid bounded JSON: ") + E.Code; return false; }
    return true;
}
bool Identity(const TSharedPtr<FJsonObject>& O, LiveCoreProtocol::ECoreProfile Profile)
{
    if (!IsString(O, TEXT("schema_version"), TEXT("session-metadata-v47-contract"))) { return false; }
    switch (Profile)
    {
    case LiveCoreProtocol::ECoreProfile::Core493:
        return IsString(O, TEXT("server_contract_version"), TEXT("49.3.0")) &&
            IsString(O, TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"));
    case LiveCoreProtocol::ECoreProfile::Core494:
        return IsString(O, TEXT("server_contract_version"), TEXT("49.4.0")) &&
            IsString(O, TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    default:
        return false;
    }
}
bool KnownPlayer(const FString& Player)
{
    return Exact(Player, TEXT("player-a")) || Exact(Player, TEXT("player-b"));
}
bool Scope(const TSharedPtr<FJsonObject>& Visibility, bool bAdministrator, const FString& ExpectedPlayer = TEXT("player-a"))
{
    return bAdministrator ? IsString(Visibility, TEXT("role"), TEXT("administrator")) && Null(Visibility, TEXT("player_id")) :
        KnownPlayer(ExpectedPlayer) && IsString(Visibility, TEXT("role"), TEXT("player")) &&
        IsString(Visibility, TEXT("player_id"), *ExpectedPlayer);
}
bool Position(const TSharedPtr<FJsonObject>& O, FVector& Out)
{
    double X, Y, Z;
    if (!Number(O, TEXT("x_inches"), X) || !Number(O, TEXT("y_inches"), Y) || !Number(O, TEXT("z_inches"), Z)) { return false; }
    Out = FVector(X, Y, Z); return true;
}
// Match the display reader's numeric limits. Core alone validates movement and placement.
bool IsEncodableGroundPose(const FVector2D& PositionInches, double FacingDegrees)
{
    return FMath::IsFinite(PositionInches.X) && FMath::IsFinite(PositionInches.Y) &&
        FMath::Abs(PositionInches.X) <= 1.e6 && FMath::Abs(PositionInches.Y) <= 1.e6 &&
        FMath::IsFinite(FacingDegrees) && FacingDegrees >= 0.0 && FacingDegrees < 360.0;
}
bool DecodeUtf8(const TArray<uint8>& Bytes, FString& Out)
{
    if (Bytes.IsEmpty() || Bytes.Num() > MaximumResponseBytes) { return false; }
    const FUTF8ToTCHAR Decoded(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
    Out = FString(Decoded.Length(), Decoded.Get());
    const FTCHARToUTF8 Reencoded(*Out, Out.Len());
    return Reencoded.Length() == Bytes.Num() && FMemory::Memcmp(Reencoded.Get(), Bytes.GetData(), Bytes.Num()) == 0;
}
FString Json(const TSharedRef<FJsonObject>& O)
{
    FString Text;
    const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(O, Writer); return Text;
}
FString Command(const FString& Session, const FString& Id, int64 RevisionValue,
    const FString* Request, const TSharedRef<FJsonObject>& Submission)
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("schema_version"), TEXT("session-command-envelope-v3-viewer-identities"));
    O->SetStringField(TEXT("command_id"), Id); O->SetStringField(TEXT("session_id"), Session);
    O->SetNumberField(TEXT("expected_session_revision"), static_cast<double>(RevisionValue));
    if (Request)
    {
        O->SetStringField(TEXT("request_id"), *Request); O->SetStringField(TEXT("result_id"), Id + TEXT("-result"));
    }
    else
    {
        O->SetField(TEXT("request_id"), MakeShared<FJsonValueNull>()); O->SetField(TEXT("result_id"), MakeShared<FJsonValueNull>());
    }
    O->SetObjectField(TEXT("submission"), Submission); return Json(O);
}
FString ErrorText(int32 Status, const FString& Code, const FString& Message)
{
    return FString::Printf(TEXT("HTTP %d — %s: %s"), Status, *Code, *Message);
}
bool CredentialValid(const FString& Token)
{
    if (Token.IsEmpty() || Token.Len() > 256) { return false; }
    for (TCHAR C : Token) { if (C <= 32 || C >= 127) { return false; } }
    return true;
}

bool StringIds(const TSharedPtr<FJsonObject>& O, const TCHAR* Name, TArray<FString>& Out)
{
    const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
    if (!Array(O, Name, Values)) { return false; }
    TSet<FString> Ids;
    for (const auto& Value : *Values)
    {
        FString Id;
        if (!Value.IsValid() || Value->Type != EJson::String || !Value->TryGetString(Id) || Id.IsEmpty() || Id.Len() > 4096 || Ids.Contains(Id)) { return false; }
        Ids.Add(Id); Out.Add(MoveTemp(Id));
    }
    return true;
}

bool RosterBearer(const TSharedPtr<FJsonObject>& O, const TCHAR* UnitField, FLiveCoreRosterBearer& Out)
{
    return String(O, UnitField, Out.UnitSelectionId) && String(O, TEXT("model_profile_id"), Out.ModelProfileId) &&
        Revision(O, TEXT("model_index"), Out.ModelIndex) && Out.ModelIndex > 0 && String(O, TEXT("source_id"), Out.SourceId);
}

// Core supplies absolute, counter-clockwise polygons. Only take the bounds
// after proving the four issued edges describe exactly that rectangle.
bool ReadZoneRectangle(const TSharedPtr<FJsonObject>& Shape, FBox2D& Bounds)
{
    const TArray<TSharedPtr<FJsonValue>>* Cutouts = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Polygons = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
    if (!Shape || Shape->Values.Num() != 3 ||
        !Array(Shape, TEXT("circle_cutouts"), Cutouts) || !Cutouts->IsEmpty() ||
        !Array(Shape, TEXT("polygon_cutouts"), Cutouts) || !Cutouts->IsEmpty() ||
        !Array(Shape, TEXT("polygons"), Polygons) || Polygons->Num() != 1 ||
        !(*Polygons)[0].IsValid() || (*Polygons)[0]->Type != EJson::Array ||
        !(*Polygons)[0]->TryGetArray(Points) || Points->Num() != 4) { return false; }

    FVector2D Corners[4];
    for (int32 I = 0; I < 4; ++I)
    {
        const auto& Value = (*Points)[I];
        const auto Point = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        if (!Point || Point->Values.Num() != 2 ||
            !Number(Point, TEXT("x_inches"), Corners[I].X) || !Number(Point, TEXT("y_inches"), Corners[I].Y))
        { return false; }
    }
    for (int32 I = 0; I < 4; ++I)
    {
        const FVector2D Edge = Corners[(I + 1) % 4] - Corners[I];
        const FVector2D Next = Corners[(I + 2) % 4] - Corners[(I + 1) % 4];
        if ((Edge.X != 0 && Edge.Y != 0) || Edge.X * Next.Y - Edge.Y * Next.X <= 0) { return false; }
    }
    for (const auto& Corner : Corners) { Bounds += Corner; }
    return true;
}

TOptional<FLiveCoreDeploymentZones> ReadDeploymentZones(const TSharedPtr<FJsonObject>& Board,
    const FString& SessionId, const FLiveCoreState& Candidate)
{
    const auto Rows = Object(Object(Board, TEXT("authoritative")), TEXT("deployment_zones_by_id"));
    double MinZ = 0;
    if (!Rows || Rows->Values.Num() != 2 || !KnownPlayer(Candidate.ViewerPlayerId) ||
        !IsString(Board, TEXT("schema_version"), TEXT("battlefield-view-v5-rules-unit-membership")) ||
        !IsString(Board, TEXT("coordinate_spec_version"), TEXT("battlefield-coordinate-v1")) ||
        !Number(Object(Board, TEXT("bounds")), TEXT("min_z_inches"), MinZ) || MinZ != 0) { return {}; }

    FLiveCoreDeploymentZones Zones;
    for (const auto& Pair : Rows->Values)
    {
        const auto Row = Pair.Value.IsValid() && Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        FString Owner;
        if (!Row || Row->Values.Num() != 4 || !IsString(Row, TEXT("entity_kind"), TEXT("deployment_zone")) ||
            !String(Row, TEXT("owner_player_id"), Owner) || !KnownPlayer(Owner)) { return {}; }
        auto& Zone = Exact(Owner, TEXT("player-a")) ? Zones.A : Zones.B;
        if (!Zone.Id.IsEmpty() || !String(Row, TEXT("deployment_zone_id"), Zone.Id) ||
            !SafeId(Zone.Id) || !FStringView(*Pair.Key, Pair.Key.Len()).Equals(Zone.Id, ESearchCase::CaseSensitive) ||
            !ReadZoneRectangle(Object(Row, TEXT("shape")), Zone.BoundsInches)) { return {}; }
        Zone.OwnerPlayerId = MoveTemp(Owner);
    }
    if (!Zones.CanOutlineOn(Candidate.BoardBoundsInches)) { return {}; }
    Zones.SessionId = SessionId;
    Zones.ViewerPlayerId = Candidate.ViewerPlayerId;
    Zones.Revision = Candidate.ProjectionRevision;
    Zones.ProjectionVersion = Candidate.ProjectionVersion;
    return Zones;
}

// Read only the explicit public balances. Core may redact individual transactions.
// A missing or ambiguous pair makes the optional display unavailable for this view.
TOptional<FLiveCorePublicPoints> ReadPublicPoints(const TSharedPtr<FJsonObject>& Projection,
    const FString& SessionId, const FLiveCoreState& Candidate)
{
    auto ReadPair = [&Projection](const TCHAR* Ledger, const TCHAR* Balance, int32& A, int32& B)
    {
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!Array(Projection, Ledger, Rows) || Rows->Num() != 2) { return false; }
        for (const auto& Item : *Rows)
        {
            const auto Row = Item.IsValid() && Item->Type == EJson::Object ? Item->AsObject() : nullptr;
            const auto Transactions = Field(Row, TEXT("transactions"));
            FString Player;
            int64 Total = 0;
            if (!String(Row, TEXT("player_id"), Player) || !KnownPlayer(Player) ||
                !Transactions.IsValid() || Transactions->Type != EJson::Array || Row->Values.Num() != 3 ||
                !Revision(Row, Balance, Total) || Total > MAX_int32) { return false; }
            int32& Value = Exact(Player, TEXT("player-a")) ? A : B;
            if (Value != INDEX_NONE) { return false; }
            Value = static_cast<int32>(Total);
        }
        return A != INDEX_NONE && B != INDEX_NONE;
    };

    FLiveCorePublicPoints Points;
    if (!ReadPair(TEXT("public_command_point_ledgers"), TEXT("command_points"), Points.CommandA, Points.CommandB) ||
        !ReadPair(TEXT("public_victory_point_ledgers"), TEXT("victory_points"), Points.VictoryA, Points.VictoryB))
    { return {}; }
    Points.SessionId = SessionId;
    Points.ViewerPlayerId = Candidate.ViewerPlayerId;
    Points.Revision = Candidate.ProjectionRevision;
    Points.ProjectionVersion = Candidate.ProjectionVersion;
    return Points;
}

// A transaction may remain hidden even when its amount is public. Only title
// known awards whose mission is also disclosed for that player in this view.
bool HasOutmanoeuvre(const TSharedPtr<FJsonObject>& View, const FString& Player)
{
    const TArray<TSharedPtr<FJsonValue>>* Assignments = nullptr;
    if (!Array(Object(View, TEXT("mission_setup")), TEXT("primary_mission_assignments"), Assignments) ||
        Assignments->Num() != 2) { return false; }
    bool bFound = false;
    for (const auto& Value : *Assignments)
    {
        const auto Row = Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        FString Owner, Disposition;
        if (!String(Row, TEXT("player_id"), Owner) || !KnownPlayer(Owner)) { return false; }
        if (!Exact(Owner, Player)) { continue; }
        if (bFound || Row->Values.Num() != 3 || !String(Row, TEXT("force_disposition_id"), Disposition) ||
            !IsString(Row, TEXT("primary_mission_id"), TEXT("primary-outmaneuver"))) { return false; }
        bFound = true;
    }
    return bFound;
}

bool HasFixedBringItDown(const TSharedPtr<FJsonObject>& View, const FString& Player)
{
    const TArray<TSharedPtr<FJsonValue>> *Choices = nullptr, *Cards = nullptr;
    if (!Array(View, TEXT("public_secondary_mission_choices"), Choices) ||
        !Array(View, TEXT("public_secondary_mission_card_states"), Cards)) { return false; }
    bool bChosen = false, bActive = false;
    for (const auto& Value : *Choices)
    {
        const auto Row = Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        if (!IsString(Row, TEXT("player_id"), *Player)) { continue; }
        bool bSelected = false, bHidden = true;
        TArray<FString> Ids;
        if (bChosen || !Boolean(Row, TEXT("hidden"), bHidden) || bHidden ||
            !Boolean(Row, TEXT("selected"), bSelected) || !bSelected || !IsString(Row, TEXT("mode"), TEXT("fixed")) ||
            !StringIds(Row, TEXT("fixed_mission_ids"), Ids) || Ids.Num() != 2) { return false; }
        for (FString& Id : Ids) { Id.ReplaceInline(TEXT("_"), TEXT("-")); }
        if (Exact(Ids[0], Ids[1]) || (!Exact(Ids[0], TEXT("bring-it-down")) && !Exact(Ids[1], TEXT("bring-it-down"))))
        { return false; }
        bChosen = true;
    }
    if (!bChosen) { return false; }
    for (const auto& Value : *Cards)
    {
        const auto Row = Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        if (!IsString(Row, TEXT("player_id"), *Player)) { continue; }
        bool bHidden = true;
        if (!Boolean(Row, TEXT("hidden"), bHidden) || bHidden) { return false; }
        if (!IsString(Row, TEXT("secondary_mission_id"), TEXT("bring-it-down"))) { continue; }
        if (bActive || !IsString(Row, TEXT("mode"), TEXT("fixed")) ||
            !IsString(Row, TEXT("status"), TEXT("active"))) { return false; }
        bActive = true;
    }
    return bActive;
}

// ReadPublicPoints has already checked both ledger identities and totals.
// An inconsistent transaction list suppresses this optional detail only.
TArray<FLiveCoreTurnEndAward> ReadTurnEndAwards(const TSharedPtr<FJsonObject>& View,
    const FLiveCorePublicPoints& Points, int32 CurrentRound)
{
    using EMission = FLiveCoreTurnEndAward::EMission;
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    const auto Setup = Object(View, TEXT("mission_setup"));
    if ((!IsString(Setup, TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) &&
         !IsString(Setup, TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07"))) ||
        !Array(View, TEXT("public_victory_point_ledgers"), Rows)) { return {}; }
    TArray<FLiveCoreTurnEndAward> Awards;
    TSet<FString> Seen;
    for (const auto& Value : *Rows)
    {
        const auto Row = Value->AsObject();
        const TArray<TSharedPtr<FJsonValue>>* Transactions = nullptr;
        FString Player;
        if (!String(Row, TEXT("player_id"), Player) || !Array(Row, TEXT("transactions"), Transactions)) { return {}; }
        const bool bA = Exact(Player, TEXT("player-a"));
        int32 Remaining = bA ? Points.VictoryA : Points.VictoryB;
        if (Remaining == 0 && Transactions->IsEmpty()) { continue; }
        const bool bPrimary = HasOutmanoeuvre(View, Player);
        const bool bFixed = HasFixedBringItDown(View, Player);
        // Core appends awards to each ledger. Keep the latest three matches per player.
        const int32 Limit = Awards.Num() + 3;
        for (int32 Index = Transactions->Num() - 1; Index >= 0; --Index)
        {
            const auto& Item = (*Transactions)[Index];
            const auto Entry = Item && Item->Type == EJson::Object ? Item->AsObject() : nullptr;
            FString Id;
            int64 Amount = 0, Round = 0;
            bool bHidden = true;
            if (!String(Entry, TEXT("transaction_id"), Id) || !SafeId(Id) || Seen.Contains(Id) ||
                !IsString(Entry, TEXT("player_id"), *Player) || !Boolean(Entry, TEXT("hidden"), bHidden) ||
                !Revision(Entry, TEXT("battle_round"), Round) || Round < 1 || Round > CurrentRound ||
                !Revision(Entry, TEXT("amount"), Amount) || Amount > Remaining) { return {}; }
            Seen.Add(MoveTemp(Id));
            Remaining -= static_cast<int32>(Amount);
            if (bHidden || Amount == 0 || Awards.Num() >= Limit || Entry->Values.Num() != 10 ||
                !Field(Entry, TEXT("metadata")) || !IsString(Entry, TEXT("phase"), TEXT("fight")) ||
                !IsString(Entry, TEXT("scoring_timing"), TEXT("turn_end"))) { continue; }
            EMission Mission;
            if (bPrimary && IsString(Entry, TEXT("source_kind"), TEXT("primary")) &&
                IsString(Entry, TEXT("source_id"), TEXT("primary-outmaneuver"))) { Mission = EMission::Outmanoeuvre; }
            else if (bFixed && IsString(Entry, TEXT("source_kind"), TEXT("fixed_secondary")) &&
                IsString(Entry, TEXT("source_id"), TEXT("bring-it-down"))) { Mission = EMission::BringItDown; }
            else { continue; }
            Awards.Add(FLiveCoreTurnEndAward{Mission, static_cast<int32>(Round), static_cast<int32>(Amount), bA});
        }
        if (Remaining != 0) { return {}; }
    }
    return Awards;
}

bool PublicRosters(const TSharedPtr<FJsonObject>& Projection, FLiveCoreState& Candidate, FString& Error)
{
    Candidate.bHasPublicArmyRosters = false;
    Candidate.PublicArmyRosters.Reset();
    if (!Field(Projection, TEXT("public_army_rosters")).IsValid()) { return true; }
    const TArray<TSharedPtr<FJsonValue>>* Rosters = nullptr;
    if (!Array(Projection, TEXT("public_army_rosters"), Rosters))
    { Error = TEXT("Invalid public army roster inventory."); return false; }
    TSet<FString> ArmyIds;
    for (const auto& Value : *Rosters)
    {
        const auto Roster = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        FLiveCorePublicArmyRoster Item;
        const auto Detachment = Object(Roster, TEXT("detachment_selection"));
        const TArray<TSharedPtr<FJsonValue>>* Units = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Enhancements = nullptr;
        if (!String(Roster, TEXT("army_id"), Item.ArmyId) || !String(Roster, TEXT("player_id"), Item.PlayerId) || ArmyIds.Contains(Item.ArmyId) ||
            !String(Detachment, TEXT("faction_id"), Item.FactionId) || !StringIds(Detachment, TEXT("detachment_ids"), Item.DetachmentIds) ||
            !Array(Roster, TEXT("unit_selections"), Units) || !Array(Roster, TEXT("enhancement_assignments"), Enhancements))
        { Error = TEXT("Invalid public army roster selection identities."); return false; }
        ArmyIds.Add(Item.ArmyId);
        TSet<FString> UnitIds;
        for (const auto& UnitValue : *Units)
        {
            const auto Unit = UnitValue.IsValid() && UnitValue->Type == EJson::Object ? UnitValue->AsObject() : nullptr;
            FString Id;
            if (!String(Unit, TEXT("unit_selection_id"), Id) || UnitIds.Contains(Id))
            { Error = TEXT("Invalid or duplicate public roster unit-selection ID."); return false; }
            UnitIds.Add(Id); Item.UnitSelectionIds.Add(MoveTemp(Id));
        }
        const auto Warlord = Field(Roster, TEXT("warlord_selection"));
        if (!Warlord.IsValid()) { Error = TEXT("Missing public roster Warlord disclosure."); return false; }
        if (Warlord->Type != EJson::Null)
        {
            FLiveCoreRosterBearer Bearer;
            if (Warlord->Type != EJson::Object || !RosterBearer(Warlord->AsObject(), TEXT("unit_selection_id"), Bearer))
            { Error = TEXT("Invalid public roster Warlord bearer."); return false; }
            Item.Warlord = MoveTemp(Bearer);
        }
        for (const auto& EnhancementValue : *Enhancements)
        {
            const auto Enhancement = EnhancementValue.IsValid() && EnhancementValue->Type == EJson::Object ? EnhancementValue->AsObject() : nullptr;
            FLiveCoreRosterEnhancement Assignment;
            if (!RosterBearer(Enhancement, TEXT("target_unit_selection_id"), Assignment.Bearer) ||
                !String(Enhancement, TEXT("enhancement_id"), Assignment.EnhancementId))
            { Error = TEXT("Invalid public roster Enhancement bearer."); return false; }
            Item.Enhancements.Add(MoveTemp(Assignment));
        }
        const TArray<TSharedPtr<FJsonValue>>* Attachments = nullptr;
        if (!Null(Roster, TEXT("attachment_declarations")))
        {
            if (!Array(Roster, TEXT("attachment_declarations"), Attachments))
            { Error = TEXT("Invalid public roster attachment disclosure."); return false; }
            Item.bAttachmentsDisclosed = true;
            for (const auto& AttachmentValue : *Attachments)
            {
                const auto Attachment = AttachmentValue.IsValid() && AttachmentValue->Type == EJson::Object ? AttachmentValue->AsObject() : nullptr;
                FLiveCoreRosterAttachment Declaration;
                if (!String(Attachment, TEXT("source_unit_selection_id"), Declaration.SourceUnitSelectionId) ||
                    !String(Attachment, TEXT("bodyguard_unit_selection_id"), Declaration.BodyguardUnitSelectionId))
                { Error = TEXT("Invalid public roster attachment identities."); return false; }
                Item.Attachments.Add(MoveTemp(Declaration));
            }
        }
        const TArray<TSharedPtr<FJsonValue>>* Cargo = nullptr;
        if (!Null(Roster, TEXT("dedicated_transport_manifests")))
        {
            if (!Array(Roster, TEXT("dedicated_transport_manifests"), Cargo))
            { Error = TEXT("Invalid public roster starting-cargo disclosure."); return false; }
            Item.bStartingCargoDisclosed = true;
            for (const auto& CargoValue : *Cargo)
            {
                const auto Manifest = CargoValue.IsValid() && CargoValue->Type == EJson::Object ? CargoValue->AsObject() : nullptr;
                FLiveCoreRosterStartingCargo StartingCargo;
                if (!String(Manifest, TEXT("transport_unit_selection_id"), StartingCargo.TransportUnitSelectionId) ||
                    !StringIds(Manifest, TEXT("embarked_unit_selection_ids"), StartingCargo.EmbarkedUnitSelectionIds))
                { Error = TEXT("Invalid public roster starting-cargo identities."); return false; }
                Item.StartingCargo.Add(MoveTemp(StartingCargo));
            }
        }
        Candidate.PublicArmyRosters.Add(MoveTemp(Item));
    }
    Candidate.bHasPublicArmyRosters = true;
    return true;
}

// All supported shapes use the complete Core 49.3 seven-field envelope.
// This display requires a zero local center and no vertices.
bool CenteredSupport(const TSharedPtr<FJsonObject>& Shape, double& RotationDegrees)
{
    const auto Center = Object(Shape, TEXT("center"));
    const TArray<TSharedPtr<FJsonValue>>* Vertices = nullptr;
    double X, Y;
    return Shape.IsValid() && Shape->Values.Num() == 7 &&
        Number(Center, TEXT("x_inches"), X) && Number(Center, TEXT("y_inches"), Y) &&
        Center->Values.Num() == 2 && X == 0.0 && Y == 0.0 &&
        Array(Shape, TEXT("vertices"), Vertices) && Vertices->IsEmpty() &&
        Number(Shape, TEXT("rotation_degrees"), RotationDegrees) &&
        RotationDegrees >= 0.0 && RotationDegrees < 360.0;
}

bool CenteredCircle(const TSharedPtr<FJsonObject>& Model, double& Radius)
{
    const auto Shape = Object(Object(Model, TEXT("geometry")), TEXT("support_shape"));
    double Rotation;
    return IsString(Shape, TEXT("kind"), TEXT("circle")) && CenteredSupport(Shape, Rotation) &&
        Null(Shape, TEXT("length_inches")) && Null(Shape, TEXT("width_inches")) &&
        Number(Shape, TEXT("radius_inches"), Radius) && Radius > 0;
}

// The inspector reads placed models in battle and on a completed board. Save receipts can also
// confirm destroyed models. During setup a visible opponent datacard
// can report starting wounds in place of the private formation's current value.
bool VisibleCardForUnit(const TSharedPtr<FJsonObject>& Card, const FString& UnitId)
{
    const auto Redaction = Object(Card, TEXT("redaction"));
    bool bHidden = true;
    return IsString(Card, TEXT("visible_status"), TEXT("visible")) &&
        IsString(Card, TEXT("unit_instance_id"), *UnitId) &&
        Boolean(Redaction, TEXT("hidden"), bHidden) && !bHidden && Null(Redaction, TEXT("reason"));
}

TSharedPtr<FJsonObject> InspectorDetail(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Model, const FLiveCoreModel& Token, FString& UnitId, bool bCompletedBoard = false)
{
    if (!IsString(Projection, TEXT("stage"), bCompletedBoard ? TEXT("complete") : TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) ||
        !KnownPlayer(Token.OwnerPlayerId) || !SafeId(Token.Id) ||
        !String(Model, TEXT("unit_instance_id"), UnitId) || !SafeId(UnitId)) { return {}; }

    const auto Unit = Object(Object(Projection, TEXT("unit_display_by_id")), *UnitId);
    const auto Detail = Object(Object(Projection, TEXT("model_display_by_id")), *Token.Id);
    if (!VisibleCardForUnit(Unit, UnitId) || !VisibleCardForUnit(Detail, UnitId)) { return {}; }
    TArray<FString> Members;
    if (!IsString(Unit, TEXT("owner_player_id"), *Token.OwnerPlayerId) ||
        !StringIds(Unit, TEXT("model_instance_ids"), Members) ||
        !Members.ContainsByPredicate([&](const FString& Id) { return Exact(Id, Token.Id); }) ||
        !IsString(Detail, TEXT("model_instance_id"), *Token.Id)) { return {}; }
    return Detail;
}

enum class EMembershipScope { Ordinary, PhysicalComponents };

// Check both directions of the viewer's unit and model card links.
bool ConsistentUnitMembership(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const TSet<FString>& CheckedUnits, TFunctionRef<bool(const TSharedPtr<FJsonObject>&)> CheckMember,
    bool (*ValidId)(const FString&) = SafeId, EMembershipScope Scope = EMembershipScope::Ordinary)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    if (!Units) { return false; }
    // Check the entire key before any lookup. A zero in a JSON string must
    // never turn it into an alias for an existing model or unit.
    TMap<FString, TSharedPtr<FJsonObject>> Battlefield;
    for (const auto& Pair : Models->Values)
    {
        const FString Id(Pair.Key.Len(), *Pair.Key);
        if (!ValidId(Id) || Battlefield.Contains(Id)) { return false; }
        Battlefield.Add(Id, Pair.Value->AsObject());
    }
    const auto Cards = Object(Projection, TEXT("model_display_by_id"));
    if (!Cards) { return false; }
    TSet<FString> VisibleMembers;
    for (const auto& Pair : Cards->Values)
    {
        const auto Card = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        if (!IsString(Card, TEXT("visible_status"), TEXT("visible"))) { continue; }
        const auto Redaction = Object(Card, TEXT("redaction"));
        bool bHidden = true;
        FString CardId, UnitId;
        if (!Boolean(Redaction, TEXT("hidden"), bHidden) || bHidden || !Null(Redaction, TEXT("reason")) ||
            !String(Card, TEXT("model_instance_id"), CardId) || !ValidId(CardId) ||
            !FStringView(*Pair.Key, Pair.Key.Len()).Equals(CardId, ESearchCase::CaseSensitive) ||
            !String(Card, TEXT("unit_instance_id"), UnitId) || !ValidId(UnitId)) { return false; }
        if (const auto* Key = CheckedUnits.Find(UnitId))
        {
            // FString container lookup folds case. Verify the complete
            // identity of the returned record, including non-token members.
            const auto Member = Battlefield.FindRef(CardId);
            if (!Exact(*Key, UnitId) || !IsString(Member, TEXT("model_instance_id"), *CardId) ||
                !IsString(Member, TEXT("unit_instance_id"), *UnitId)) { return false; }
            VisibleMembers.Add(CardId);
        }
    }
    TSet<FString> ListedMembers;
    // Core discloses reserve datacards too. A second visible claim on a
    // checked model is ambiguous even if that other unit has no board token.
    for (const auto& Pair : Units->Values)
    {
        const auto Unit = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        if (!IsString(Unit, TEXT("visible_status"), TEXT("visible"))) { continue; }
        const FString Key(Pair.Key.Len(), *Pair.Key);
        if (!ValidId(Key)) { return false; }
        const auto Redaction = Object(Unit, TEXT("redaction"));
        bool bHidden = true;
        TArray<FString> Members;
        FString Owner;
        if (!IsString(Unit, TEXT("unit_instance_id"), *Pair.Key) ||
            !Boolean(Redaction, TEXT("hidden"), bHidden) || bHidden || !Null(Redaction, TEXT("reason")) ||
            !String(Unit, TEXT("owner_player_id"), Owner) || !KnownPlayer(Owner) ||
            !StringIds(Unit, TEXT("model_instance_ids"), Members)) { return false; }
        const auto* CheckedKey = CheckedUnits.Find(Key);
        if (CheckedKey && !Exact(*CheckedKey, Key)) { return false; }
        for (const auto& Id : Members)
        {
            if (!ValidId(Id)) { return false; }
            const auto Member = Battlefield.FindRef(Id);
            FString MemberUnit;
            if (!CheckedKey && (!String(Member, TEXT("unit_instance_id"), MemberUnit) ||
                !CheckedUnits.Contains(MemberUnit))) { continue; }
            if (!IsString(Member, TEXT("model_instance_id"), *Id) ||
                !IsString(Member, TEXT("unit_instance_id"), *Pair.Key) ||
                !IsString(Member, TEXT("owner_player_id"), *Owner)) { return false; }
            ListedMembers.Add(Id);
        }
    }
    // Check the reverse join too. A model without a token can still claim
    // a checked unit. Both public displays must agree before grouping it.
    for (const auto& Pair : Battlefield)
    {
        const auto& Member = Pair.Value;
        FString Physical, Rules;
        if (!String(Member, TEXT("unit_instance_id"), Physical) || !ValidId(Physical) ||
            !String(Member, TEXT("rules_unit_instance_id"), Rules) || !ValidId(Rules)) { return false; }
        const bool bPhysical = CheckedUnits.Contains(Physical);
        const bool bRules = CheckedUnits.Contains(Rules);
        if (!bPhysical && !bRules) { continue; }
        // Physical targets can be issued by component. Other callers
        // require a one-to-one join between the physical and rules unit.
        if (!bPhysical || !ListedMembers.Contains(Pair.Key) || !VisibleMembers.Contains(Pair.Key)) { return false; }
        if (Scope == EMembershipScope::Ordinary &&
            (!bRules || !Exact(Physical, Rules) || Field(Member, TEXT("split_origin")))) { return false; }
        if (!CheckMember(Member)) { return false; }
    }
    return true;
}

bool ConsistentPlacedMembership(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const TArray<FLiveCoreModel>& Placed)
{
    if (Placed.IsEmpty()) { return true; }
    TSet<FString> OnBoard;
    for (const auto& Item : Placed)
    {
        if (Item.PlacedUnitId.IsEmpty()) { return false; }
        if (const auto* Key = OnBoard.Find(Item.PlacedUnitId))
        {
            if (!Exact(*Key, Item.PlacedUnitId)) { return false; }
        }
        else { OnBoard.Add(Item.PlacedUnitId); }
    }
    return ConsistentUnitMembership(Projection, Models, OnBoard, [](const auto& Member)
    {
        return IsString(Member, TEXT("state"), TEXT("placed")) || IsString(Member, TEXT("state"), TEXT("destroyed")) ||
            IsString(Member, TEXT("state"), TEXT("removed"));
    });
}

FString PlacedUnitName(const TSharedPtr<FJsonObject>& Unit, const FString& Id)
{
    // Keep the issued ID usable when a card has no safe single-line name.
    FString Name;
    if (!String(Unit, TEXT("unit_display_name"), Name) || Name.Len() > 128 ||
        Name.TrimStartAndEnd().IsEmpty() || Exact(Name, Id)) { return {}; }
    for (const TCHAR C : Name)
    {
        if (C < 32 || (C >= 127 && C <= 159) || (C >= 0x2028 && C <= 0x202e) ||
            (C >= 0x2066 && C <= 0x2069)) { return {}; }
    }
    return Name;
}

TOptional<FLiveCoreWounds> InspectorWounds(const TSharedPtr<FJsonObject>& Detail, bool bDestroyed = false)
{
    int64 Remaining = 0, Starting = 0;
    if (!Detail || !Revision(Detail, TEXT("starting_wounds"), Starting) || Starting < 1 || Starting > MAX_int32 ||
        !Revision(Detail, TEXT("wounds_remaining"), Remaining) || (Remaining == 0) != bDestroyed || Remaining > Starting) { return {}; }
    return FLiveCoreWounds{static_cast<int32>(Remaining), static_cast<int32>(Starting)};
}

bool DisplaySupport(const TSharedPtr<FJsonObject>& Model, FLiveCoreModel& Item)
{
    if (CenteredCircle(Model, Item.RadiusInches)) { return true; }

    const auto Shape = Object(Object(Model, TEXT("geometry")), TEXT("support_shape"));
    const bool bEllipse = IsString(Shape, TEXT("kind"), TEXT("ellipse"));
    double Length, Width, Rotation;
    if ((!bEllipse && !IsString(Shape, TEXT("kind"), TEXT("rectangle"))) ||
        !CenteredSupport(Shape, Rotation) || !Null(Shape, TEXT("radius_inches")) ||
        !Number(Shape, TEXT("length_inches"), Length) || Length <= 0.0 ||
        !Number(Shape, TEXT("width_inches"), Width) || Width <= 0.0 || (bEllipse && Length < Width))
    { return false; }
    if (bEllipse) { Item.Ellipse = FLiveCoreEllipse{Length, Width, Rotation}; }
    else { Item.Rectangle = FLiveCoreRectangle{Length, Width, Rotation}; }
    return true;
}

// E01 has already bounded the document and retained the original number tokens.
// Sort only these transient parsed objects. Keep array order and numeric precision
// when binding the duplicate proposal and a later reconciliation read.
void SortOfferKeys(const TSharedPtr<FJsonValue>& Value)
{
    if (Value->Type == EJson::Object)
    {
        auto& Fields = Value->AsObject()->Values;
        Fields.KeySort([](const auto& A, const auto& B)
        {
            return FStringView(*A, A.Len()).Compare(FStringView(*B, B.Len()), ESearchCase::CaseSensitive) < 0;
        });
        for (const auto& Pair : Fields) { SortOfferKeys(Pair.Value); }
    }
    else if (Value->Type == EJson::Array)
    {
        for (const auto& Item : Value->AsArray()) { SortOfferKeys(Item); }
    }
}

FString OfferDigest(const TSharedPtr<FJsonObject>& Value)
{
    if (!Value.IsValid()) { return FString(); }
    SortOfferKeys(MakeShared<FJsonValueObject>(Value));
    const FString Canonical = Json(Value.ToSharedRef());
    return LexToString(FBlake3::HashBuffer(*Canonical, Canonical.Len() * sizeof(TCHAR)));
}

bool DeploymentMission(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Proposal,
    const FLiveCoreDeploymentRequest& Offer)
{
    const auto Mission = Object(Proposal, TEXT("mission_setup"));
    if (!Mission.IsValid() || !Exact(OfferDigest(Mission), OfferDigest(Object(Projection, TEXT("mission_setup"))))) { return false; }
    for (const TCHAR* Key : {TEXT("mission_pack_id"), TEXT("source_id"), TEXT("deployment_map_id"), TEXT("terrain_layout_id")})
    {
        FString Id;
        // PreBattleProposalRequest carries these IDs only inside mission_setup.
        if (!String(Mission, Key, Id) || (!Offer.IsPrebattle() && !IsString(Proposal, Key, *Id))) { return false; }
    }
    TArray<FString> ZoneIds;
    const TArray<TSharedPtr<FJsonValue>>* Zones = nullptr;
    if (!StringIds(Proposal, TEXT("deployment_zone_ids"), ZoneIds) || ZoneIds.IsEmpty() ||
        !Array(Proposal, TEXT("legal_deployment_zones"), Zones) || Zones->Num() != ZoneIds.Num()) { return false; }
    for (int32 Index = 0; Index < Zones->Num(); ++Index)
    {
        const auto& Zone = (*Zones)[Index];
        if (Zone->Type != EJson::Object || !IsString(Zone->AsObject(), TEXT("deployment_zone_id"), *ZoneIds[Index]) ||
            !IsString(Zone->AsObject(), TEXT("player_id"), *Offer.PlayerId) || !Object(Zone->AsObject(), TEXT("shape")).IsValid())
        { return false; }
    }
    return true;
}

bool ExactStrings(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, std::initializer_list<const TCHAR*> Expected)
{
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Array(O, Key, Items) || Items->Num() != static_cast<int32>(Expected.size())) { return false; }
    int32 Index = 0;
    for (const TCHAR* Id : Expected)
    {
        const auto& Item = (*Items)[Index++];
        if (Item->Type != EJson::String || !Exact(Item->AsString(), Id)) { return false; }
    }
    return true;
}

// Use the exact integer token for counts, roll traces and reaction rounds.
bool MatchesInteger(const TSharedPtr<FJsonObject>& ObjectValue, const TCHAR* Key, int64 Expected)
{
    int64 Actual;
    return Revision(ObjectValue, Key, Actual) && Actual == Expected;
}

bool BothArrivalMethods(const TSharedPtr<FJsonObject>& Source)
{
    return ExactStrings(Source, TEXT("placement_kinds"), {TEXT("deep_strike"), TEXT("strategic_reserves")});
}

bool GroundInteraction(const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Option,
    const FLiveCoreDeploymentRequest& Offer, int32 SetupCount = 0)
{
    const auto OptionPayload = Object(Option, TEXT("payload"));
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(Interaction, TEXT("constraints"));
    const auto Hints = Object(Interaction, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(Interaction, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    const bool bDeployment = Offer.Action == ELiveCoreGroundAction::Deployment;
    const bool bSetup = bDeployment || Offer.IsScoutReserveSetup();
    const bool bArrival = bSetup || Offer.IsMovementPlacement();
    const TCHAR* Schema = bDeployment ? TEXT("proposal-payload.schema.json#/$defs/deployment_placement")
        : bSetup ? TEXT("proposal-payload.schema.json#/$defs/prebattle_placement")
        : bArrival ? TEXT("proposal-payload.schema.json#/$defs/generic_placement") :
        Offer.IsChargeMove() ? TEXT("proposal-payload.schema.json#/$defs/charge_move") :
        Offer.IsFightMovement() ? TEXT("proposal-payload.schema.json#/$defs/fight_movement") :
        TEXT("proposal-payload.schema.json#/$defs/movement");
    const auto MatchesEditor = [bArrival](const TSharedPtr<FJsonObject>& Descriptor)
    {
        if (bArrival)
        {
            return IsString(Descriptor, TEXT("interaction_kind"), TEXT("multi_model_placement")) &&
                ExactStrings(Descriptor, TEXT("required_inputs"), {TEXT("model_poses")});
        }
        return IsString(Descriptor, TEXT("interaction_kind"), TEXT("path_editor")) &&
            ExactStrings(Descriptor, TEXT("required_inputs"), {TEXT("model_paths"), TEXT("final_poses")});
    };
    // Setup publishes the exact squad size. Movement cardinalities are null.
    for (const TCHAR* Key : {TEXT("exact_model_count"), TEXT("minimum_selections"), TEXT("maximum_selections")})
    {
        if (bSetup ? !MatchesInteger(Constraints, Key, SetupCount) : !Null(Constraints, Key)) { return false; }
    }
    bool bEngagement = false, bCoherency = false;
    FString Label;
    if (bArrival && (!IsString(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Submit Placement")) ||
        !IsString(Variant, TEXT("display_label"), TEXT("Submit Placement")) ||
        !(Offer.RequiresArrivalChoice() ? BothArrivalMethods(Constraints) :
            ExactStrings(Constraints, TEXT("placement_kinds"), {bSetup ? Offer.SetupPlacementKind() : Offer.MovementPlacementKind()})) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")))) { return false; }
    if ((Offer.IsFallBack() || Offer.bTwoReachable) && Pending->Values.Num() != 8) { return false; }
    if ((Offer.IsFightMovement() || Offer.IsFallBack() || Offer.IsTriggeredPath() || Offer.IsBattleFocusMove() ||
        Offer.bTwoReachable) && (!IsString(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Submit Paths")) ||
        !IsString(Variant, TEXT("display_label"), TEXT("Submit Paths")))) { return false; }
    if (!bArrival && (!ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !Boolean(Constraints, TEXT("may_enter_engagement_range"), bEngagement) || bEngagement != (Offer.IsChargeMove() || Offer.IsFightMovement()))) { return false; }
    return Option->Values.Num() == 3 && String(Option, TEXT("label"), Label) &&
        IsString(OptionPayload, TEXT("submission_kind"), TEXT("parameterized")) && OptionPayload->Values.Num() == 1 &&
        IsString(Interaction, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        Interaction->Values.Num() == 9 && MatchesEditor(Interaction) &&
        IsString(Interaction, TEXT("submission_kind"), TEXT("parameterized")) &&
        IsString(Interaction, TEXT("proposal_kind"), Offer.ProposalKind()) &&
        ExactStrings(Interaction, TEXT("selected_entity_ids"), {*Offer.UnitId}) &&
        IsString(Variant, TEXT("variant_id"), Offer.ProposalKind()) && Variant->Values.Num() == 5 && MatchesEditor(Variant) &&
        IsString(Variant, TEXT("proposal_schema_ref"), Schema) && String(Variant, TEXT("display_label"), Label) &&
        String(Hints, TEXT("confirm_label"), Label) && Null(Hints, TEXT("decline_label")) && Hints->Values.Num() == 2 &&
        IsString(Constraints, TEXT("proposal_schema_ref"), Schema) && Constraints->Values.Num() == 12 &&
        IsString(Constraints, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json")) &&
        ExactStrings(Constraints, TEXT("candidate_option_ids"), {TEXT("submit_parameterized_payload")}) &&
        ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("unit"), TEXT("model")}) &&
        Null(Constraints, TEXT("maximum_distance_in")) && Null(Constraints, TEXT("minimum_enemy_distance_in")) &&
        Boolean(Constraints, TEXT("must_preserve_coherency"), bCoherency) && bCoherency;
}

// Core exposes mission vertices as x/y and board vertices as x_inches/y_inches.
// Core reverses clockwise mission polygons for the board. Preserve the first
// vertex of the resulting order and every corner, including stepped zones.
bool SameDeploymentShape(const TSharedPtr<FJsonObject>& Mission, const TSharedPtr<FJsonObject>& Board,
    double Width, double Depth)
{
    using FValues = TArray<TSharedPtr<FJsonValue>>;
    const FValues* Polygons = nullptr;
    const FValues* Outlines = nullptr;
    if (!Mission || Mission->Values.Num() != 2 || !Board || Board->Values.Num() != 3 ||
        !ExactStrings(Mission, TEXT("cutouts"), {}) || !ExactStrings(Board, TEXT("circle_cutouts"), {}) ||
        !ExactStrings(Board, TEXT("polygon_cutouts"), {}) ||
        !Array(Mission, TEXT("polygons"), Polygons) || Polygons->IsEmpty() ||
        !Array(Board, TEXT("polygons"), Outlines) || Polygons->Num() != Outlines->Num()) { return false; }
    for (int32 I = 0; I < Polygons->Num(); ++I)
    {
        const FValues* Vertices = nullptr;
        const FValues* Points = nullptr;
        if ((*Polygons)[I]->Type != EJson::Object ||
            !Array((*Polygons)[I]->AsObject(), TEXT("vertices"), Vertices) || Vertices->Num() < 3 ||
            !(*Outlines)[I]->TryGetArray(Points) || Points->Num() != Vertices->Num()) { return false; }
        TArray<FVector2D> Corners;
        Corners.Reserve(Vertices->Num());
        for (const auto& Value : *Vertices)
        {
            if (Value->Type != EJson::Object) { return false; }
            auto& Corner = Corners.AddDefaulted_GetRef();
            const auto Vertex = Value->AsObject();
            if (!Number(Vertex, TEXT("x"), Corner.X) || Corner.X < 0 || Corner.X > Width ||
                !Number(Vertex, TEXT("y"), Corner.Y) || Corner.Y < 0 || Corner.Y > Depth) { return false; }
        }
        double TwiceArea = 0;
        for (int32 J = 0; J < Corners.Num(); ++J)
        {
            const auto& Current = Corners[J];
            const auto& Next = Corners[(J + 1) % Corners.Num()];
            TwiceArea += Current.X * Next.Y - Next.X * Current.Y;
        }
        if (TwiceArea == 0) { return false; }
        for (int32 J = 0; J < Corners.Num(); ++J)
        {
            if ((*Points)[J]->Type != EJson::Object) { return false; }
            const auto Point = (*Points)[J]->AsObject();
            const auto& Corner = Corners[TwiceArea > 0 ? J : Corners.Num() - 1 - J];
            double X, Y;
            if (!Number(Point, TEXT("x_inches"), X) || !Number(Point, TEXT("y_inches"), Y) ||
                X != Corner.X || Y != Corner.Y) { return false; }
        }
    }
    return true;
}

// SetupProposal already checked the component, membership, mission and player.
bool OrdinaryDeployment(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Proposal,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Option, const FLiveCoreDeploymentRequest& Offer)
{
    const auto Board = Object(Projection, TEXT("battlefield_view"));
    const auto State = Object(Projection, TEXT("battlefield_state"));
    const auto Mission = Object(Proposal, TEXT("mission_setup"));
    const auto Bounds = Object(Board, TEXT("bounds"));
    FString BoardId;
    double MinX, MinY, MinZ, Width, Depth, StateWidth, StateDepth, MissionWidth, MissionDepth;
    if (Proposal->Values.Num() != 22 || Pending->Values.Num() != 8 ||
        !GroundInteraction(Pending, Option, Offer, 1) ||
        !String(Board, TEXT("battlefield_id"), BoardId) || !SafeId(BoardId) ||
        !IsString(State, TEXT("battlefield_id"), *BoardId) ||
        !IsString(Board, TEXT("schema_version"), TEXT("battlefield-view-v5-rules-unit-membership")) ||
        !IsString(Board, TEXT("coordinate_spec_version"), TEXT("battlefield-coordinate-v1")) ||
        !Number(Bounds, TEXT("min_x_inches"), MinX) || MinX != 0 ||
        !Number(Bounds, TEXT("min_y_inches"), MinY) || MinY != 0 ||
        !Number(Bounds, TEXT("min_z_inches"), MinZ) || MinZ != 0 ||
        !Number(Bounds, TEXT("max_x_inches"), Width) || !Number(Bounds, TEXT("max_y_inches"), Depth) ||
        !Number(State, TEXT("battlefield_width_inches"), StateWidth) || Width != StateWidth ||
        !Number(State, TEXT("battlefield_depth_inches"), StateDepth) || Depth != StateDepth ||
        !Number(Mission, TEXT("battlefield_width_inches"), MissionWidth) || Width != MissionWidth ||
        !Number(Mission, TEXT("battlefield_depth_inches"), MissionDepth) || Depth != MissionDepth) { return false; }

    const auto Rows = Object(Object(Board, TEXT("authoritative")), TEXT("deployment_zones_by_id"));
    const TArray<TSharedPtr<FJsonValue>>* Legal = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Zones = nullptr;
    if (!Rows || !Array(Proposal, TEXT("legal_deployment_zones"), Legal) || Legal->IsEmpty() ||
        !Array(Mission, TEXT("deployment_zones"), Zones) || Zones->Num() != Rows->Values.Num()) { return false; }
    TMap<FString, FString> Shapes;
    int32 ActorZones = 0;
    for (const auto& Value : *Zones)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Zone = Value->AsObject();
        FString Id, Player;
        if (!String(Zone, TEXT("deployment_zone_id"), Id) || !SafeId(Id) || Shapes.Contains(Id) ||
            !String(Zone, TEXT("player_id"), Player) || !KnownPlayer(Player)) { return false; }
        const auto Row = Object(Rows, *Id);
        if (!IsString(Row, TEXT("entity_kind"), TEXT("deployment_zone")) ||
            !IsString(Row, TEXT("owner_player_id"), *Player) || !IsString(Row, TEXT("deployment_zone_id"), *Id) ||
            !SameDeploymentShape(Object(Zone, TEXT("shape")), Object(Row, TEXT("shape")), Width, Depth)) { return false; }
        Shapes.Add(Id, OfferDigest(Zone));
        if (Exact(Player, Offer.PlayerId)) { ++ActorZones; }
    }
    // DeploymentMission already verified unique IDs and the actor of every
    // supplied zone. Also require that the proposal omitted none of them.
    if (ActorZones != Legal->Num()) { return false; }
    for (const auto& Entry : *Legal)
    {
        FString Id;
        if (!String(Entry->AsObject(), TEXT("deployment_zone_id"), Id)) { return false; }
        const auto* Shape = Shapes.Find(Id);
        if (!Shape || !Exact(*Shape, OfferDigest(Entry->AsObject()))) { return false; }
    }
    return true;
}

bool KnownReserveKind(const TSharedPtr<FJsonObject>& Context)
{
    return IsString(Context, TEXT("reserve_kind"), TEXT("reserves")) ||
        IsString(Context, TEXT("reserve_kind"), TEXT("strategic_reserves")) ||
        IsString(Context, TEXT("reserve_kind"), TEXT("deep_strike"));
}

bool MatchesUnitLocation(const TSharedPtr<FJsonObject>& Model, ELiveCoreUnitLocation Location, const FString& Transport)
{
    const auto Context = Object(Model, TEXT("state_context"));
    if (!Context || Context->Values.Num() != 2) { return false; }
    if (Location == ELiveCoreUnitLocation::Embarked)
    {
        return IsString(Model, TEXT("state"), TEXT("embarked")) && Null(Model, TEXT("pose")) &&
            Null(Context, TEXT("reserve_kind")) && IsString(Context, TEXT("transport_unit_instance_id"), *Transport);
    }
    if (!Null(Context, TEXT("transport_unit_instance_id"))) { return false; }
    const bool bReserveKind = KnownReserveKind(Context);
    if (Location == ELiveCoreUnitLocation::Reserve)
    {
        return IsString(Model, TEXT("state"), TEXT("reserves")) && Null(Model, TEXT("pose")) && bReserveKind;
    }
    // Core retains the reserve kind after arrival. Placed rows already passed pose and geometry checks.
    return IsString(Model, TEXT("state"), TEXT("placed")) && (Null(Context, TEXT("reserve_kind")) || bReserveKind);
}

// Called only for an own finite Movement or Shooting unit selection. Detail is advisory and
// never changes the offered IDs, ordering or availability of finite commands.
// Only annotate an ordinary ground Charge choice. The option is issued by
// Core. No target or movement budget is inferred from the local geometry.
bool OrdinaryCharge(const TSharedPtr<FJsonObject>& Payload, const FString& UnitId,
    const FString& Player, int64 Round)
{
    const auto Eligibility = Object(Payload, TEXT("eligibility_context"));
    const TArray<TSharedPtr<FJsonValue>>* Targets = nullptr;
    bool bFlight = false;
    double Penalty = 0;
    if (Payload->Values.Num() != 10 || !IsString(Payload, TEXT("submission_kind"), TEXT("select_charging_unit")) ||
        !Boolean(Payload, TEXT("take_to_the_skies"), bFlight) || bFlight ||
        !Number(Payload, TEXT("flight_penalty_inches"), Penalty) || Penalty != 0 ||
        !ExactStrings(Payload, TEXT("flying_model_instance_ids"), {}) || !Eligibility || Eligibility->Values.Num() != 5 ||
        !IsString(Eligibility, TEXT("unit_instance_id"), *UnitId) || !IsString(Eligibility, TEXT("player_id"), *Player) ||
        !MatchesInteger(Eligibility, TEXT("battle_round"), Round) || !Null(Eligibility, TEXT("ineligible_reason")) ||
        !Array(Eligibility, TEXT("target_candidates"), Targets)) { return false; }
    bool bHasLegal = false;
    TSet<FString> Seen;
    for (const auto& Value : *Targets)
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) { return false; }
        const auto Target = Value->AsObject();
        bool bLegal = false;
        FString Id;
        double Distance = 0;
        if (!String(Target, TEXT("target_unit_instance_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            Exact(Id, UnitId) || Seen.Contains(Id) || !Boolean(Target, TEXT("is_legal"), bLegal)) { return false; }
        Seen.Add(Id);
        if (bLegal)
        {
            if (!Null(Target, TEXT("violation_code")) ||
                !Number(Target, TEXT("closest_distance_inches"), Distance) || Distance < 0) { return false; }
            bHasLegal = true;
        }
    }
    return bHasLegal;
}

// Core copies the ordered modifier records into the settled request.
bool SameChargeModifiers(const TSharedPtr<FJsonObject>& Request, const TSharedPtr<FJsonObject>& Modified)
{
    const TArray<TSharedPtr<FJsonValue>> *Issued = nullptr, *Applied = nullptr;
    if (!Array(Request, TEXT("roll_modifiers"), Issued) || !Array(Modified, TEXT("modifiers"), Applied) ||
        Issued->Num() != Applied->Num()) { return false; }
    for (int32 Index = 0; Index < Issued->Num(); ++Index)
    {
        const auto& A = (*Issued)[Index];
        const auto& B = (*Applied)[Index];
        if (A->Type != EJson::Object || B->Type != EJson::Object ||
            !Exact(OfferDigest(A->AsObject()), OfferDigest(B->AsObject()))) { return false; }
    }
    return true;
}

// The original roll ID survives a whole-roll replacement. The settled
// components, however, must describe the current dice, not the old faces.
bool ChargeDiceMatch(const TSharedPtr<FJsonObject>& Charge, const FString& Actor)
{
    const auto State = Object(Charge, TEXT("roll_state"));
    const auto Original = Object(State, TEXT("original_result"));
    const auto Spec = Object(Object(Charge, TEXT("request")), TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    const auto Raw = Object(Object(Charge, TEXT("modified_roll")), TEXT("unmodified"));
    FString Id;
    const TArray<TSharedPtr<FJsonValue>>* Rerolls = nullptr;
    if (!IsString(Spec, TEXT("actor_id"), *Actor) || !IsString(Spec, TEXT("roll_type"), TEXT("charge_roll")) ||
        !MatchesInteger(Expression, TEXT("quantity"), 2) || !MatchesInteger(Expression, TEXT("sides"), 6) ||
        !MatchesInteger(Expression, TEXT("modifier"), 0) ||
        !Exact(OfferDigest(Spec), OfferDigest(Object(Original, TEXT("spec")))) ||
        !String(Original, TEXT("roll_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
        !IsString(Raw, TEXT("roll_id"), *Id) || !IsString(Raw, TEXT("roll_type"), TEXT("charge_roll")) ||
        !Null(State, TEXT("result_override")) || !Null(Raw, TEXT("result_override")) ||
        !Array(State, TEXT("rerolls"), Rerolls) || Rerolls->Num() > 1) { return false; }

    auto ReadPair = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, int64& First, int64& Second)
    {
        const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
        E01::FReadError Error;
        return Array(Parent, Key, Pair) && Pair->Num() == 2 &&
            E01::ReadExactRevision((*Pair)[0], First, Error) && E01::ReadExactRevision((*Pair)[1], Second, Error);
    };
    int64 First = 0, Second = 0, Left = 0, Right = 0;
    auto ReadResult = [&](const TSharedPtr<FJsonObject>& Result)
    {
        return ReadPair(Result, TEXT("values"), First, Second) && First >= 1 && First <= 6 && Second >= 1 && Second <= 6 &&
            MatchesInteger(Result, TEXT("total"), First + Second);
    };
    if (!ReadResult(Original)) { return false; }
    if (!Rerolls->IsEmpty())
    {
        if ((*Rerolls)[0]->Type != EJson::Object) { return false; }
        const auto Entry = (*Rerolls)[0]->AsObject();
        const auto Replacement = Object(Entry, TEXT("replacement_result"));
        const auto NewSpec = Object(Replacement, TEXT("spec"));
        FString NewId;
        if (!ReadPair(Entry, TEXT("selected_indices"), Left, Right) || Left != 0 || Right != 1 ||
            !String(Replacement, TEXT("roll_id"), NewId) || NewId.TrimStartAndEnd().IsEmpty() || Exact(NewId, Id) ||
            !IsString(NewSpec, TEXT("actor_id"), *Actor) || !IsString(NewSpec, TEXT("roll_type"), TEXT("charge_roll.reroll")) ||
            !Exact(OfferDigest(Expression), OfferDigest(Object(NewSpec, TEXT("expression")))) ||
            !ReadResult(Replacement)) { return false; }
    }
    return ReadPair(State, TEXT("current_values"), Left, Right) && Left == First && Right == Second &&
        MatchesInteger(State, TEXT("current_total"), First + Second) &&
        ReadPair(Raw, TEXT("component_values"), Left, Right) && Left == First && Right == Second &&
        MatchesInteger(Raw, TEXT("value"), First + Second);
}

bool MatchingChargeUnits(const TSharedPtr<FJsonObject>& Models, const FString& UnitId, const FString& TargetId,
    const FString& Actor)
{
    bool bCharger = false, bEnemy = false;
    FString Enemy;
    for (const auto& Pair : Models->Values)
    {
        const auto Model = Pair.Value->AsObject();
        const bool bOwn = IsString(Model, TEXT("unit_instance_id"), *UnitId);
        const bool bTarget = IsString(Model, TEXT("unit_instance_id"), *TargetId);
        if (!bOwn && !bTarget)
        {
            if (IsString(Model, TEXT("rules_unit_instance_id"), *UnitId) ||
                IsString(Model, TEXT("rules_unit_instance_id"), *TargetId)) { return false; }
            continue;
        }
        FString Owner;
        if (!IsString(Model, TEXT("state"), TEXT("placed")) ||
            !IsString(Model, TEXT("rules_unit_instance_id"), bOwn ? *UnitId : *TargetId) ||
            !String(Model, TEXT("owner_player_id"), Owner) || Owner.TrimStartAndEnd().IsEmpty() ||
            bOwn != Exact(Owner, Actor)) { return false; }
        if (bOwn) { bCharger = true; }
        else
        {
            if (bEnemy && !Exact(Enemy, Owner)) { return false; }
            bEnemy = true;
            Enemy = Owner;
        }
    }
    return bCharger && bEnemy;
}

// Both the descriptor and the buttons describe the issued choices. Either
// can still identify an ordinary pair when the other copy is truncated.
bool NeedsChargePairCheck(const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const TSet<FString>& Ids)
{
    const auto Context = Object(Pending, TEXT("payload"));
    const auto Constraints = Object(Object(Pending, TEXT("interaction")), TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Candidates = nullptr;
    const bool bList = Array(Constraints, TEXT("candidate_option_ids"), Candidates);
    const bool bDecline = Ids.Contains(TEXT("decline_charge_targets"));
    const bool bListsDecline = bList && Candidates->ContainsByPredicate([](const TSharedPtr<FJsonValue>& Id)
    { return Id->Type == EJson::String && Exact(Id->AsString(), TEXT("decline_charge_targets")); });
    if ((Options.Num() == 4 && bDecline) || (bListsDecline && Candidates->Num() == 4)) { return true; }

    const auto Distances = Object(Context, TEXT("reachable_target_distances_inches"));
    // Reissued choices use current reachability. The original roll can name
    // different targets even on a valid single-target or larger request.
    if (!Distances || Distances->Values.Num() != 2) { return false; }
    if (!bList || bDecline || bListsDecline || Candidates->Num() != Options.Num() ||
        Options.IsEmpty() || Options.Num() > 2) { return true; }

    // A mandatory target can leave the pair alone, or a singleton and the
    // pair. Their IDs restart at zero. Keep these on the existing generic route.
    bool bPair = false;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto Option = Options[Index]->AsObject();
        const auto& Candidate = (*Candidates)[Index];
        TArray<FString> Targets;
        if (Candidate->Type != EJson::String || !IsString(Option, TEXT("option_id"), *Candidate->AsString()) ||
            !StringIds(Object(Option, TEXT("payload")), TEXT("target_ids"), Targets)) { return true; }
        if (Targets.Num() == 2 && IsString(Option, TEXT("option_id"),
            Options.Num() == 1 ? TEXT("charge-targets:0000") : TEXT("charge-targets:0001")))
        { bPair = true; }
        else if (Targets.Num() != 1 || !IsString(Option, TEXT("option_id"), TEXT("charge-targets:0000"))) { return true; }
    }
    return !bPair;
}

// A two-target charge has two singletons, their union and a separate decline.
// Match the issued IDs to the payloads, independent of button order. Core
// orders the sets by size and then by unit ID before assigning the option IDs.
bool ReadChargePair(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    FLiveCoreChargeTarget& Result)
{
    const auto Context = Object(Pending, TEXT("payload"));
    const auto Distances = Object(Context, TEXT("reachable_target_distances_inches"));
    const auto Request = Object(Object(Context, TEXT("charge_roll")), TEXT("request"));
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    TArray<FString> Candidates;
    FString SourceRequest, SourceResult;
    if (!SafeId(Result.UnitId) || !SafeId(Result.RequestId) ||
        !String(Request, TEXT("source_decision_request_id"), SourceRequest) || !SafeId(SourceRequest) ||
        !String(Request, TEXT("source_decision_result_id"), SourceResult) || !SafeId(SourceResult) ||
        Exact(SourceRequest, Result.RequestId) || IsString(Request, TEXT("request_id"), *Result.RequestId) ||
        IsString(Request, TEXT("request_id"), *SourceRequest) ||
        !IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("finite_option_list")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {*Result.UnitId}) ||
        !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_option")}) ||
        !StringIds(Constraints, TEXT("candidate_option_ids"), Candidates) || Candidates.Num() != 4 ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    if (!IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) ||
        !IsString(Variant, TEXT("interaction_kind"), TEXT("finite_option_list")) ||
        !Null(Variant, TEXT("proposal_schema_ref")) ||
        !ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_option")})) { return false; }

    const FString Digest = OfferDigest(Context);
    if (Digest.IsEmpty()) { return false; }
    TArray<FString> Both;
    bool bDecline = false;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto Option = Options[Index]->AsObject();
        const auto Payload = Object(Option, TEXT("payload"));
        const FString& Id = Candidates[Index];
        if (!IsString(Option, TEXT("option_id"), *Id) || !Payload || Payload->Values.Num() != 2 ||
            !Exact(Digest, OfferDigest(Object(Payload, TEXT("context"))))) { return false; }
        if (Exact(Id, TEXT("decline_charge_targets")))
        {
            if (!Null(Payload, TEXT("target_ids")) || !IsString(Option, TEXT("label"), TEXT("Do not make a Charge move")))
            { return false; }
            bDecline = true;
            continue;
        }
        TArray<FString> Targets;
        if (!StringIds(Payload, TEXT("target_ids"), Targets) ||
            !IsString(Option, TEXT("label"), *FString::Join(Targets, TEXT(", ")))) { return false; }
        if (Exact(Id, TEXT("charge-targets:0002")) && Targets.Num() == 2)
        {
            Result.BothOptionId = Id;
            Both = MoveTemp(Targets);
            continue;
        }
        const bool bFirst = Exact(Id, TEXT("charge-targets:0000"));
        if ((!bFirst && !Exact(Id, TEXT("charge-targets:0001"))) || Targets.Num() != 1 ||
            !SafeId(Targets[0]) || Exact(Targets[0], Result.UnitId)) { return false; }
        double& Distance = bFirst ? Result.Distance : Result.SecondDistance;
        if (!Number(Distances, *Targets[0], Distance) || Distance < 0 || Distance > 12.0 || Distance > Result.Limit)
        { return false; }
        (bFirst ? Result.OptionId : Result.SecondOptionId) = Id;
        (bFirst ? Result.TargetId : Result.SecondTargetId) = Targets[0];
    }
    return bDecline && Both.Num() == 2 && Exact(Both[0], Result.TargetId) && Exact(Both[1], Result.SecondTargetId) &&
        Result.TargetId.Compare(Result.SecondTargetId, ESearchCase::CaseSensitive) < 0;
}

// Core may apply roll modifiers in a different order from the issued list.
// Match each record once by its exact ID. Only distance modifiers require a source.
bool ChargeModifierRecords(const TArray<TSharedPtr<FJsonValue>>& Modifiers, TArray<FString>& Applied,
    const TArray<TSharedPtr<FJsonValue>>& Distances)
{
    const auto HasSource = [](const TSharedPtr<FJsonObject>& Row)
    {
        FString Source;
        return String(Row, TEXT("source_id"), Source) && !Source.TrimStartAndEnd().IsEmpty();
    };
    for (const auto& Entry : Modifiers)
    {
        if (Entry->Type != EJson::Object) { return false; }
        const auto Row = Entry->AsObject();
        FString Id, Op;
        double Operand, Priority;
        if (Row->Values.Num() != 5 || !String(Row, TEXT("modifier_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            (!Null(Row, TEXT("source_id")) && !HasSource(Row)) || !String(Row, TEXT("operation"), Op) ||
            !Number(Row, TEXT("operand"), Operand) || FMath::TruncToDouble(Operand) != Operand ||
            !Number(Row, TEXT("priority"), Priority) || FMath::TruncToDouble(Priority) != Priority ||
            !(Exact(Op, TEXT("set")) || Exact(Op, TEXT("add")) || Exact(Op, TEXT("subtract")) ||
                Exact(Op, TEXT("multiply")) || (Exact(Op, TEXT("divide")) && Operand > 0) ||
                Exact(Op, TEXT("floor")) || Exact(Op, TEXT("ceiling")))) { return false; }
        const int32 Index = Applied.IndexOfByPredicate([&](const FString& Key) { return Exact(Key, Id); });
        if (Index == INDEX_NONE) { return false; }
        Applied.RemoveAtSwap(Index);
    }
    TArray<FString> Seen;
    for (const auto& Entry : Distances)
    {
        if (Entry->Type != EJson::Object) { return false; }
        const auto Row = Entry->AsObject();
        FString Id;
        double Delta;
        if (Row->Values.Num() != 3 || !String(Row, TEXT("modifier_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            !HasSource(Row) || !Number(Row, TEXT("delta_inches"), Delta) ||
            Seen.ContainsByPredicate([&](const FString& Key) { return Exact(Key, Id); })) { return false; }
        Seen.Add(MoveTemp(Id));
    }
    return Applied.IsEmpty();
}

// Validate the published roll trace, independently of subsequent distance
// adjustments. Never resolve a modifier or decide which enemies are legal.
bool ConsistentPairRoll(const TSharedPtr<FJsonObject>& Charge, int64 Settled)
{
    const auto Budget = Object(Charge, TEXT("movement_budget"));
    const auto Modified = Object(Charge, TEXT("modified_roll"));
    const auto Limit = Object(Budget, TEXT("roll_limit"));
    int64 Final, Value, Maximum = 12;
    const TArray<TSharedPtr<FJsonValue>> *Modifiers = nullptr, *Distances = nullptr;
    TArray<FString> Applied;
    if (Settled < 1 || Settled > 12 || !Revision(Modified, TEXT("final_value"), Final) || Final < 1 || Final > 12 ||
        !Revision(Modified, TEXT("modified_value"), Value) || FMath::Min<int64>(12, Value) != Final ||
        !MatchesInteger(Modified, TEXT("intrinsic_offset"), 0) ||
        !Array(Modified, TEXT("modifiers"), Modifiers) || !StringIds(Modified, TEXT("applied_modifier_ids"), Applied) ||
        Applied.Num() != Modifiers->Num() || !Array(Budget, TEXT("distance_modifiers"), Distances)) { return false; }
    double Unbounded;
    if (!ChargeModifierRecords(*Modifiers, Applied, *Distances) ||
        !Number(Modified, TEXT("unbounded_value"), Unbounded) || FMath::TruncToDouble(Unbounded) != Unbounded ||
        FMath::Max(1.0, Unbounded) != Value ||
        (Modifiers->IsEmpty() && !MatchesInteger(Object(Modified, TEXT("unmodified")), TEXT("value"), Value)))
    { return false; }
    if (!Null(Budget, TEXT("roll_limit")))
    {
        FString Source;
        if (!String(Limit, TEXT("source_id"), Source) || Limit->Values.Num() != 2 || Source.TrimStartAndEnd().IsEmpty() ||
            !Revision(Limit, TEXT("maximum"), Maximum) || Maximum < 1 || Maximum > 12) { return false; }
    }
    double Distance;
    return Settled == FMath::Min(Final, Maximum) &&
        Number(Budget, TEXT("maximum_distance_inches"), Distance) && (!Distances->IsEmpty() || Distance == Settled);
}

// Preview issued one- or two-target choices with an explicit decline. Core
// owns reachability, the settled roll and the current movement budget.
TOptional<FLiveCoreChargeTarget> ChargeTargetOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor, const FLiveCoreState* PairView)
{
    const bool bPair = PairView != nullptr;
    const auto Context = Object(Pending, TEXT("payload"));
    const auto Charge = Object(Context, TEXT("charge_roll"));
    const auto Request = Object(Charge, TEXT("request"));
    const auto Budget = Object(Context, TEXT("movement_budget"));
    const auto Distances = Object(Context, TEXT("reachable_target_distances_inches"));
    FString ActionId, RequestId, Id;
    int64 Round = 0, Final = 0;
    bool bMove = false;
    FLiveCoreChargeTarget Result;
    if (Options.Num() != (bPair ? 4 : 2) || GameId.IsEmpty() || !String(Pending, TEXT("request_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("charge")) ||
        !IsString(Projection, TEXT("active_player_id"), *Actor) || !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !IsString(Context, TEXT("source_rule_id"), TEXT("gw-11e-core-charge:modified-charge-targets-faq")) ||
        !IsString(Context, TEXT("game_id"), *GameId) || !IsString(Context, TEXT("phase"), TEXT("charge")) ||
        !MatchesInteger(Context, TEXT("battle_round"), Round) || !String(Context, TEXT("action_id"), ActionId) ||
        ActionId.TrimStartAndEnd().IsEmpty() || !String(Context, TEXT("unit_instance_id"), Result.UnitId) ||
        Result.UnitId.TrimStartAndEnd().IsEmpty() || !Distances || Distances->Values.Num() != (bPair ? 2 : 1)) { return {}; }

    // The viewer maps request and action identities separately. Compare each
    // within its own scope, including both full option-context copies.
    if (!IsString(Request, TEXT("game_id"), *GameId) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("player_id"), *Actor) || !IsString(Request, TEXT("unit_instance_id"), *Result.UnitId) ||
        !String(Request, TEXT("request_id"), RequestId) || RequestId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Charge, TEXT("status"), TEXT("move_pending")) || !Boolean(Charge, TEXT("move_available"), bMove) || !bMove ||
        !ChargeDiceMatch(Charge, Actor) || !SameChargeModifiers(Request, Object(Charge, TEXT("modified_roll"))) ||
        !Revision(Charge, TEXT("value"), Final) || Final > MAX_int32 ||
        !(bPair ? ConsistentPairRoll(Charge, Final) :
            MatchesInteger(Object(Charge, TEXT("modified_roll")), TEXT("final_value"), Final)) ||
        !Exact(OfferDigest(Object(Charge, TEXT("modified_roll"))), OfferDigest(Object(Budget, TEXT("modified_roll")))) ||
        !Exact(OfferDigest(Object(Charge, TEXT("movement_budget"))), OfferDigest(Budget)) ||
        !Exact(OfferDigest(Object(Charge, TEXT("reachable_target_distances_inches"))), OfferDigest(Distances)) ||
        !Number(Budget, TEXT("maximum_distance_inches"), Result.Limit) || Result.Limit <= 0) { return {}; }
    Result.Roll = static_cast<int32>(Final);
    if (bPair)
    {
        Result.GameId = GameId;
        Result.RequestId = Id;
        Result.Viewer = Actor;
        Result.Revision = PairView->ProjectionRevision;
        const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
        if (!IsString(BoardUI, TEXT("request_id"), *Id) ||
            !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {*Result.UnitId}) ||
            !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) ||
            !ReadChargePair(Pending, Options, Result)) { return {}; }
        // Require a surviving token per unit. ConsistentPlacedMembership checks
        // ownership and public membership of the entire unit, including casualties.
        const auto Present = [&](const FString& Unit, const FString& Owner)
        {
            return PairView->Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            { return Exact(Model.PlacedUnitId, Unit) && Exact(Model.OwnerPlayerId, Owner); });
        };
        const FString Enemy = Exact(Actor, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
        if (!Present(Result.UnitId, Actor) || !Present(Result.TargetId, Enemy) || !Present(Result.SecondTargetId, Enemy))
        { return {}; }
        return Result;
    }

    bool bDecline = false;
    const FString Digest = OfferDigest(Context);
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Payload = Object(Option, TEXT("payload"));
        if (!Payload || Digest.IsEmpty() || !Exact(OfferDigest(Object(Payload, TEXT("context"))), Digest) ||
            Payload->Values.Num() != 2) { return {}; }
        if (IsString(Option, TEXT("option_id"), TEXT("decline_charge_targets")))
        {
            if (!Null(Payload, TEXT("target_ids")) || bDecline) { return {}; }
            bDecline = true;
            continue;
        }
        TArray<FString> Targets;
        if (!String(Option, TEXT("option_id"), Result.OptionId) || !StringIds(Payload, TEXT("target_ids"), Targets) ||
            Targets.Num() != 1 || Targets[0].TrimStartAndEnd().IsEmpty() || Exact(Targets[0], Result.UnitId) ||
            !IsString(Option, TEXT("label"), *Targets[0]) || Result.OptionId.TrimStartAndEnd().IsEmpty() ||
            !Number(Distances, *Targets[0], Result.Distance) || Result.Distance < 0) { return {}; }
        Result.TargetId = Targets[0];
    }
    if (!bDecline || Result.TargetId.IsEmpty()) { return {}; }
    if (!MatchingChargeUnits(Models, Result.UnitId, Result.TargetId, Actor)) { return {}; }
    return Result;
}

// An issued Movement option can remain usable even when the display cards cannot
// support inspection. Check only this viewer's reserve details and keep the issued order.
struct FReserveCards
{
    TMap<FString, TSharedPtr<FJsonObject>> Units, Models;
    TMap<FString, int32> UnitClaims, ModelClaims, MemberCounts;

    explicit FReserveCards(const TSharedPtr<FJsonObject>& Projection)
    {
        const auto UnitMap = Object(Projection, TEXT("unit_display_by_id"));
        const auto ModelMap = Object(Projection, TEXT("model_display_by_id"));
        if (!UnitMap || !ModelMap) { return; }
        for (const auto& Entry : UnitMap->Values)
        {
            const auto Card = Entry.Value->Type == EJson::Object ? Entry.Value->AsObject() : nullptr;
            const FString Id(Entry.Key.Len(), *Entry.Key);
            // An invalid list still conflicts with other cards for any IDs it names.
            const auto List = Field(Card, TEXT("model_instance_ids"));
            if (!List || List->Type != EJson::Array) { continue; }
            for (const auto& Value : List->AsArray())
            {
                FString Member;
                if (Value.IsValid() && Value->Type == EJson::String && Value->TryGetString(Member) && SafeId(Member))
                { ++UnitClaims.FindOrAdd(Member); }
            }
            if (SafeId(Id) && VisibleCardForUnit(Card, Id)) { Units.Add(Id, Card); }
        }
        for (const auto& Entry : ModelMap->Values)
        {
            const auto Card = Entry.Value->Type == EJson::Object ? Entry.Value->AsObject() : nullptr;
            const FString Key(Entry.Key.Len(), *Entry.Key);
            FString ModelId, UnitId;
            if (String(Card, TEXT("unit_instance_id"), UnitId)) { ++MemberCounts.FindOrAdd(UnitId); }
            if (!String(Card, TEXT("model_instance_id"), ModelId)) { continue; }
            ++ModelClaims.FindOrAdd(ModelId);
            if (SafeId(ModelId) && Exact(Key, ModelId) && VisibleCardForUnit(Card, UnitId)) { Models.Add(ModelId, Card); }
        }
    }

    bool Matches(const FString& UnitId, const FString& Owner, const TArray<FString>& Offered) const
    {
        const auto Unit = Units.FindRef(UnitId);
        TArray<FString> Members;
        if (!SafeId(UnitId) || !IsString(Unit, TEXT("unit_instance_id"), *UnitId) ||
            !IsString(Unit, TEXT("owner_player_id"), *Owner) || !StringIds(Unit, TEXT("model_instance_ids"), Members) ||
            Members.Num() != Offered.Num() || MemberCounts.FindRef(UnitId) != Offered.Num()) { return false; }
        TSet<FString> Listed;
        for (const auto& Id : Members) { Listed.Add(Id); }
        for (const auto& Id : Offered)
        {
            const auto Detail = Models.FindRef(Id);
            const auto* Match = Listed.Find(Id);
            if (!SafeId(Id) || !Match || !Exact(*Match, Id) || UnitClaims.FindRef(Id) != 1 || ModelClaims.FindRef(Id) != 1 ||
                !IsString(Detail, TEXT("model_instance_id"), *Id) || !IsString(Detail, TEXT("unit_instance_id"), *UnitId))
            { return false; }
        }
        return true;
    }
};

void BindUnitOptions(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const TSharedPtr<FJsonObject>& Models,
    const FString& GameId, FLiveCoreState& State, int32 ShootingCompletion)
{
    const auto Request = Object(Pending, TEXT("payload"));
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(Interaction, TEXT("constraints"));
    const bool bShooting = Exact(State.RequestType, TEXT("select_shooting_unit"));
    const bool bCharge = Exact(State.RequestType, TEXT("select_charging_unit"));
    const bool bUseBoardMembers = bShooting || bCharge;
    const TCHAR* Phase = bCharge ? TEXT("charge") : (bShooting ? TEXT("shooting") : TEXT("movement"));
    int64 Round = 0;
    TArray<FString> Candidates;
    if (GameId.TrimStartAndEnd().IsEmpty() || State.RequestId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("active_player_id"), *State.ViewerPlayerId) || !Null(Projection, TEXT("pending_proposal")) ||
        !IsString(Projection, TEXT("current_battle_phase"), Phase) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round <= 0 ||
        !IsString(Request, TEXT("game_id"), *GameId) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("active_player_id"), *State.ViewerPlayerId) || !IsString(Request, TEXT("phase"), Phase) ||
        Request->Values.Num() != (bUseBoardMembers ? 4 : 5) ||
        (!bUseBoardMembers && !IsString(Request, TEXT("source_rule_id"), TEXT("gw-11e-core-rules:movement-phase:move-units-step"))) ||
        !IsString(Interaction, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(Interaction, TEXT("interaction_kind"), TEXT("entity_selection")) ||
        !IsString(Interaction, TEXT("submission_kind"), TEXT("finite")) || !Null(Interaction, TEXT("proposal_kind")) ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("unit")}) ||
        !StringIds(Constraints, TEXT("candidate_option_ids"), Candidates) || Candidates.Num() != Options.Num()) { return; }

    // Index the live inventory once. Count both sides of an attached or inconsistent
    // mapping so neither identity can silently drop a member and look ordinary.
    TMap<FString, int32> Counts;
    TMap<FString, TSharedPtr<FJsonObject>> Members;
    TMap<FString, TArray<FString>> BoardMembers;
    for (const auto& Pair : Models->Values)
    {
        const auto Model = Pair.Value->AsObject();
        if (IsString(Model, TEXT("state"), TEXT("destroyed")) || IsString(Model, TEXT("state"), TEXT("removed"))) { continue; }
        FString Physical, Rules;
        if (!String(Model, TEXT("unit_instance_id"), Physical) || Physical.TrimStartAndEnd().IsEmpty() ||
            (!String(Model, TEXT("rules_unit_instance_id"), Rules) && !Null(Model, TEXT("rules_unit_instance_id")))) { return; }
        ++Counts.FindOrAdd(Physical);
        if (!Exact(Physical, Rules)) { ++Counts.FindOrAdd(Rules); continue; }
        if (IsString(Model, TEXT("owner_player_id"), *State.ViewerPlayerId) && !Field(Model, TEXT("split_origin")).IsValid())
        {
            const FString Id(Pair.Key.Len(), *Pair.Key);
            Members.Add(Id, Model);
            // Shooting and Charge offers name only a unit. Its members must come from this same projection.
            if (bUseBoardMembers) { BoardMembers.FindOrAdd(Physical).Add(Id); }
        }
    }

    TSet<FString> ClaimedModels;
    TMap<int32, FLiveCoreOfferedUnit> Verified;
    TOptional<FReserveCards> ReserveCards;
    bool bSawCompletion = false;
    TArray<FString> Skipped;
    // One entry per actual unit, including those with more than one option.
    TMap<FString, TPair<FString, int32>> ChargeRows;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto& Item = State.Options[Index];
        const auto Option = Options[Index]->AsObject();
        const auto Payload = Object(Option, TEXT("payload"));
        if (!Exact(Candidates[Index], Item.Id)) { return; }
        if (bCharge)
        {
            if (!IsString(Payload, TEXT("game_id"), *GameId) || !MatchesInteger(Payload, TEXT("battle_round"), Round) ||
                !IsString(Payload, TEXT("phase"), Phase) || !IsString(Payload, TEXT("active_player_id"), *State.ViewerPlayerId)) { return; }
            if (Exact(Item.Id, TEXT("complete_charge_phase")))
            {
                if (bSawCompletion || Payload->Values.Num() != 7 || !IsString(Payload, TEXT("submission_kind"), *Item.Id) ||
                    !IsString(Payload, TEXT("phase_body_status"), TEXT("charge_phase_complete")) ||
                    !StringIds(Payload, TEXT("skipped_unit_ids"), Skipped)) { return; }
                bSawCompletion = true;
                continue;
            }
            FString UnitId;
            if (!IsString(Payload, TEXT("submission_kind"), TEXT("select_charging_unit")) ||
                !String(Payload, TEXT("unit_instance_id"), UnitId) || UnitId.TrimStartAndEnd().IsEmpty()) { return; }
            auto& Row = ChargeRows.FindOrAdd(UnitId, TPair<FString, int32>(UnitId, 0));
            if (!Exact(Row.Key, UnitId)) { return; }
            ++Row.Value;
            if (!Exact(UnitId, Item.Id) || !OrdinaryCharge(Payload, Item.Id, State.ViewerPlayerId, Round)) { continue; }
        }
        // Keep the issued order. Completion can precede a unit.
        if (bShooting && Exact(Item.Id, TEXT("complete_shooting_phase")))
        {
            if (bSawCompletion) { return; }
            bSawCompletion = true;
            continue;
        }
        if (!IsString(Payload, TEXT("unit_instance_id"), *Item.Id)) { return; }
        FLiveCoreOfferedUnit Unit;
        FString Transport;
        if (bUseBoardMembers)
        {
            if (bShooting && Payload->Values.Num() != 1) { continue; }
            Unit.ModelIds = BoardMembers.FindRef(Item.Id);
            Unit.ModelIds.Sort([](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
        }
        else
        {
            if (!StringIds(Payload, TEXT("model_instance_ids"), Unit.ModelIds)) { return; }
        }
        for (const FString& Id : Unit.ModelIds)
        {
            if (ClaimedModels.Contains(Id)) { return; } // No first-wins join across overlapping options.
            ClaimedModels.Add(Id);
        }
        if (Option->Values.Num() != 3 || Item.Label.TrimStartAndEnd().IsEmpty() || Item.Id.TrimStartAndEnd().IsEmpty() ||
            Unit.ModelIds.IsEmpty() || Counts.FindRef(Item.Id) != Unit.ModelIds.Num()) { continue; }
        if (!bUseBoardMembers)
        {
            if (!ExactStrings(Payload, TEXT("component_unit_instance_ids"), {*Item.Id})) { continue; }
            if (IsString(Payload, TEXT("unit_location"), TEXT("embarked")))
            {
                if (!String(Payload, TEXT("transport_unit_instance_id"), Transport) || Transport.TrimStartAndEnd().IsEmpty() ||
                    Exact(Transport, Item.Id)) { continue; }
                Unit.Location = ELiveCoreUnitLocation::Embarked;
            }
            else if (IsString(Payload, TEXT("unit_location"), TEXT("strategic_reserves"))) { Unit.Location = ELiveCoreUnitLocation::Reserve; }
            else if (!IsString(Payload, TEXT("unit_location"), TEXT("battlefield"))) { continue; }
            if (Payload->Values.Num() != (Transport.IsEmpty() ? 4 : 5)) { continue; }
        }
        const bool bMismatch = Unit.ModelIds.ContainsByPredicate([&](const FString& Id)
        {
            const auto Model = Members.FindRef(Id);
            return Id.TrimStartAndEnd().IsEmpty() || !IsString(Model, TEXT("model_instance_id"), *Id) ||
                !IsString(Model, TEXT("unit_instance_id"), *Item.Id) || !MatchesUnitLocation(Model, Unit.Location, Transport);
        });
        if (bMismatch) { continue; }
        if (Unit.Location == ELiveCoreUnitLocation::Reserve)
        {
            if (!ReserveCards) { ReserveCards.Emplace(Projection); }
            if (!ReserveCards->Matches(Item.Id, State.ViewerPlayerId, Unit.ModelIds)) { continue; }
        }
        Verified.Add(Index, MoveTemp(Unit));
    }
    if (bUseBoardMembers && !bSawCompletion) { return; }
    if (bCharge)
    {
        if (Skipped.Num() != ChargeRows.Num()) { return; }
        for (const FString& Id : Skipped)
        {
            // Map lookups can ignore case. Compare the original key too.
            const auto* Row = ChargeRows.Find(Id);
            if (!Row || !Exact(Row->Key, Id)) { return; }
        }
        for (auto It = Verified.CreateIterator(); It; ++It)
        {
            if (ChargeRows.FindChecked(State.Options[It.Key()].Id).Value != 1) { It.RemoveCurrent(); }
        }
    }
    for (auto& Pair : Verified) { State.Options[Pair.Key].OfferedUnit = MoveTemp(Pair.Value); }

    // The list refers to issued rules units, including units without a local board preview.
    // Both arrays come from the same ordered Core inventory. Ignore the position of completion.
    if (ShootingCompletion == INDEX_NONE) { return; }
    auto& End = State.Options[ShootingCompletion];
    const auto Choice = Options[ShootingCompletion]->AsObject();
    const auto Payload = Object(Choice, TEXT("payload"));
    if (Choice->Values.Num() != 3 || !IsString(Payload, TEXT("submission_kind"), *End.Id) || Payload->Values.Num() != 7 ||
        !IsString(Payload, TEXT("game_id"), *GameId) || !MatchesInteger(Payload, TEXT("battle_round"), Round) ||
        !IsString(Payload, TEXT("phase"), Phase) || !IsString(Payload, TEXT("active_player_id"), *State.ViewerPlayerId) ||
        !IsString(Payload, TEXT("phase_body_status"), TEXT("shooting_phase_complete")) ||
        !StringIds(Payload, TEXT("skipped_unit_ids"), Skipped) || Skipped.IsEmpty() || Skipped.Num() != Options.Num() - 1) { return; }
    int32 Next = 0;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        if (Index == ShootingCompletion) { continue; }
        const auto& Item = State.Options[Index];
        const auto Option = Options[Index]->AsObject();
        const auto Unit = Object(Option, TEXT("payload"));
        if (!Item.bAvailable || !SafeId(Item.Id) || !Exact(Skipped[Next++], Item.Id) ||
            Option->Values.Num() != 3 || !Unit || Unit->Values.Num() != 1) { return; }
    }
    for (auto& Item : State.Options) { Item.bShowShootingUnitId = &Item != &End; }
    End.SkippedShootingUnitIds = MoveTemp(Skipped);
    End.bAvailable = true;
}

bool SingleDie(const TSharedPtr<FJsonObject>& ObjectValue, const TCHAR* Key, int64 Expected)
{
    const TArray<TSharedPtr<FJsonValue>>* Components = nullptr;
    int64 Actual;
    E01::FReadError Error;
    return Array(ObjectValue, Key, Components) && Components->Num() == 1 &&
        E01::ReadExactRevision((*Components)[0], Actual, Error) && Actual == Expected;
}

bool ReadSettledAdvance(const TSharedPtr<FJsonObject>& Roll, int64 Round, FLiveCoreDeploymentRequest& Offer)
{
    const auto Request = Object(Roll, TEXT("request"));
    const auto Spec = Object(Request, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    const auto State = Object(Roll, TEXT("roll_state"));
    const auto Original = Object(State, TEXT("original_result"));
    const auto Modified = Object(Roll, TEXT("modified_roll"));
    const auto Unmodified = Object(Modified, TEXT("unmodified"));
    int64 Bonus;
    FString RequestId, Reason, RollId;
    if (!Revision(Roll, TEXT("value"), Bonus) || Bonus < 1 || Bonus > 6 || Roll->Values.Num() != 4 ||
        !String(Request, TEXT("request_id"), RequestId) || RequestId.TrimStartAndEnd().IsEmpty() || Request->Values.Num() != 8 ||
        !IsString(Request, TEXT("game_id"), *Offer.GameId) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("player_id"), *Offer.PlayerId) || !IsString(Request, TEXT("unit_instance_id"), *Offer.UnitId) ||
        !Null(Request, TEXT("reroll_permission")) || !ExactStrings(Request, TEXT("roll_modifiers"), {}) ||
        !String(Spec, TEXT("reason"), Reason) || Reason.TrimStartAndEnd().IsEmpty() || Spec->Values.Num() != 5 ||
        !IsString(Spec, TEXT("actor_id"), *Offer.UnitId) || !IsString(Spec, TEXT("roll_type"), TEXT("advance_roll")) ||
        !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) ||
        !MatchesInteger(Expression, TEXT("quantity"), 1) || Expression->Values.Num() != 3 ||
        !MatchesInteger(Expression, TEXT("sides"), 6) || !MatchesInteger(Expression, TEXT("modifier"), 0))
    { return false; }

    if (!ExactStrings(State, TEXT("rerolls"), {}) || State->Values.Num() != 5 || !Null(State, TEXT("result_override")) ||
        !SingleDie(State, TEXT("current_values"), Bonus) || !MatchesInteger(State, TEXT("current_total"), Bonus) ||
        !String(Original, TEXT("roll_id"), RollId) || RollId.TrimStartAndEnd().IsEmpty() || Original->Values.Num() != 5 ||
        !IsString(Original, TEXT("source"), TEXT("rng")) ||
        !Exact(OfferDigest(Spec), OfferDigest(Object(Original, TEXT("spec")))) ||
        !SingleDie(Original, TEXT("values"), Bonus) || !MatchesInteger(Original, TEXT("total"), Bonus))
    { return false; }

    if (!IsString(Unmodified, TEXT("roll_id"), *RollId) || Unmodified->Values.Num() != 5 ||
        !IsString(Unmodified, TEXT("roll_type"), TEXT("advance_roll")) || !Null(Unmodified, TEXT("result_override")) ||
        !SingleDie(Unmodified, TEXT("component_values"), Bonus) || !MatchesInteger(Unmodified, TEXT("value"), Bonus) ||
        !ExactStrings(Modified, TEXT("modifiers"), {}) || Modified->Values.Num() != 7 ||
        !ExactStrings(Modified, TEXT("applied_modifier_ids"), {}) || !MatchesInteger(Modified, TEXT("intrinsic_offset"), 0) ||
        !MatchesInteger(Modified, TEXT("unbounded_value"), Bonus) || !MatchesInteger(Modified, TEXT("modified_value"), Bonus) ||
        !MatchesInteger(Modified, TEXT("final_value"), Bonus))
    { return false; }

    Offer.AdvanceBonusInches = static_cast<int32>(Bonus);
    Offer.AdvanceRollDigest = OfferDigest(Roll);
    return true;
}

// Validate the issued shape without interpreting when a reserve is destroyed.
bool ReserveDeadline(const TSharedPtr<FJsonObject>& Policy)
{
    FString Source;
    bool bExclude = false, bOnlyDeclared = false;
    int64 Round = 0;
    if (!String(Policy, TEXT("source_id"), Source) || Source.TrimStartAndEnd().IsEmpty() || Policy->Values.Num() != 5 ||
        !Boolean(Policy, TEXT("exclude_during_battle_strategic_reserves"), bExclude) ||
        !Boolean(Policy, TEXT("only_declare_battle_formations"), bOnlyDeclared)) { return false; }
    return (IsString(Policy, TEXT("timing_kind"), TEXT("end_of_battle")) && Null(Policy, TEXT("battle_round"))) ||
        (IsString(Policy, TEXT("timing_kind"), TEXT("end_of_battle_round_n")) &&
            Revision(Policy, TEXT("battle_round"), Round) && Round > 0);
}

// Ordinary reserve arrivals use the issued member order. No placed start,
// stratagem-specific method, attached component or transport is inferred.
bool ReserveArrivalContext(const TSharedPtr<FJsonObject>& Context, const FLiveCoreDeploymentRequest& Offer,
    TArray<FString>& ModelIds)
{
    if (!IsString(Context, TEXT("step"), TEXT("move_units")) || Context->Values.Num() != 4 ||
        !ExactStrings(Context, TEXT("component_unit_instance_ids"), {*Offer.UnitId}) ||
        !StringIds(Context, TEXT("model_instance_ids"), ModelIds) || ModelIds.IsEmpty() ||
        ModelIds.Num() > FLiveCoreDeploymentRequest::MaxMembers) { return false; }
    for (const auto& Id : ModelIds) { if (Id.TrimStartAndEnd().IsEmpty()) { return false; } }

    const auto Reserve = Object(Context, TEXT("reserve_state"));
    bool bDestroyed = true, bLarge = true;
    int64 Points = 0;
    if (!IsString(Reserve, TEXT("unit_instance_id"), *Offer.UnitId) || Reserve->Values.Num() != 23 ||
        !IsString(Reserve, TEXT("player_id"), *Offer.PlayerId) ||
        !IsString(Reserve, TEXT("reserve_kind"), Offer.ReserveKind()) ||
        !IsString(Reserve, TEXT("status"), TEXT("in_reserves")) ||
        !IsString(Reserve, TEXT("reserve_origin"), TEXT("declare_battle_formations")) ||
        !IsString(Reserve, TEXT("declared_during_step"), TEXT("declare_battle_formations")) ||
        !ExactStrings(Reserve, TEXT("source_rule_ids"), {Offer.ReserveKind()}) ||
        !ExactStrings(Reserve, TEXT("embarked_unit_instance_ids"), {}) ||
        !ExactStrings(Reserve, TEXT("post_arrival_restrictions"), {}) ||
        !Boolean(Reserve, TEXT("destroyed_at_end_of_battle"), bDestroyed) || bDestroyed ||
        !Boolean(Reserve, TEXT("large_model_exception_used"), bLarge) || bLarge ||
        !Revision(Reserve, TEXT("points_contribution"), Points) ||
        !ReserveDeadline(Object(Reserve, TEXT("destruction_deadline_policy")))) { return false; }
    for (const TCHAR* Key : {TEXT("entered_reserves_battle_round"), TEXT("entered_reserves_phase"),
        TEXT("required_arrival_battle_round"), TEXT("required_arrival_phase"), TEXT("required_arrival_placement_kind"),
        TEXT("required_arrival_source_rule_id"), TEXT("arrived_battle_round"), TEXT("arrived_phase"),
        TEXT("destroyed_battle_round"), TEXT("restriction_battle_round")})
    {
        if (!Null(Reserve, Key)) { return false; }
    }
    return true;
}

constexpr const TCHAR* CombatDisembarkMode = TEXT("combat_disembark");

bool DisembarkContext(const TSharedPtr<FJsonObject>& Context, FLiveCoreDeploymentRequest& Offer,
    TArray<FString>& ModelIds)
{
    // Preserve the issued mode. Only the ordinary Tactical offer includes
    // Combat as an alternative. Rapid after a Normal Move must stand alone.
    if (!Context.IsValid() || Context->Values.Num() != 7) { return false; }
    Offer.bCombatDisembarkOffered = Offer.IsTacticalDisembark() &&
        ExactStrings(Context, TEXT("allowed_disembark_modes"), {Offer.DisembarkMode(), CombatDisembarkMode});
    return ExactStrings(Context, TEXT("component_unit_instance_ids"), {*Offer.UnitId}) &&
        StringIds(Context, TEXT("model_instance_ids"), ModelIds) && ModelIds.Num() == 1 &&
        !ModelIds[0].TrimStartAndEnd().IsEmpty() &&
        String(Context, TEXT("transport_unit_instance_id"), Offer.TransportUnitId) &&
        !Offer.TransportUnitId.TrimStartAndEnd().IsEmpty() && !Exact(Offer.TransportUnitId, Offer.UnitId) &&
        IsString(Context, TEXT("disembark_mode"), Offer.DisembarkMode()) &&
        (Offer.IsRapidDisembark()
            ? ExactStrings(Context, TEXT("allowed_disembark_modes"), {Offer.DisembarkMode()})
            : Offer.AllowsCombatDisembark()) &&
        IsString(Context, TEXT("transport_movement_status"), Offer.TransportMovementStatus()) &&
        ExactStrings(Context, TEXT("restriction_overrides"), {});
}

// A single ordinary member must be present in both the physical and rules unit.
// Do not infer eligibility from the rendered shape or distances.
bool SinglePlacedModel(const TSharedPtr<FJsonObject>& Models, const FString& Unit, const FString& Owner, FString& Id)
{
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        const bool bPhysical = IsString(Row, TEXT("unit_instance_id"), *Unit);
        const bool bRules = IsString(Row, TEXT("rules_unit_instance_id"), *Unit);
        if (!bPhysical && !bRules) { continue; }
        if (!bPhysical || !bRules || !Id.IsEmpty() || Field(Row, TEXT("split_origin")).IsValid() ||
            !IsString(Row, TEXT("owner_player_id"), *Owner) ||
            !MatchesUnitLocation(Row, ELiveCoreUnitLocation::Battlefield, FString()) ||
            !String(Row, TEXT("model_instance_id"), Id) || Id.TrimStartAndEnd().IsEmpty()) { return false; }
    }
    return !Id.IsEmpty();
}

// A ground charge against the one or two targets Core already committed.
// Treat the earlier charger choice and later target decision as distinct sources.
bool ChargeMoveContext(const TSharedPtr<FJsonObject>& Proposal, FLiveCoreDeploymentRequest& Offer,
    int64 Round, const TSharedPtr<FJsonObject>& Models, const FLiveCoreState* PairView)
{
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Selection = Object(Context, TEXT("target_selection"));
    const auto Charge = Object(Context, TEXT("charge_roll"));
    const auto Request = Object(Charge, TEXT("request"));
    const auto Budget = Object(Context, TEXT("movement_budget"));
    const auto Distances = Object(Context, TEXT("reachable_target_distances_inches"));
    FString SelectionRequest, SelectionResult, SourceRequest, SourceResult, RollRequest;
    TArray<FString> Targets, Reachable;
    double Distance = 0.0, Limit = 0.0;
    int64 Value = 0;
    bool bFlight = false, bAvailable = false;
    if (!Context || Context->Values.Num() != 9 || !Selection || Selection->Values.Num() != 4 ||
        !IsString(Proposal, TEXT("movement_phase_action"), TEXT("charge_move")) ||
        !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !IsString(Context, TEXT("movement_mode"), TEXT("charge")) ||
        !IsString(Context, TEXT("source_selected_option_id"), *Offer.UnitId) ||
        !ExactStrings(Context, TEXT("charge_move_required_target_unit_instance_ids"), {}) ||
        !IsString(Selection, TEXT("unit_instance_id"), *Offer.UnitId) ||
        !String(Selection, TEXT("request_id"), SelectionRequest) || SelectionRequest.TrimStartAndEnd().IsEmpty() ||
        !String(Selection, TEXT("result_id"), SelectionResult) || SelectionResult.TrimStartAndEnd().IsEmpty() ||
        Exact(SelectionRequest, Offer.RequestId) ||
        !StringIds(Selection, TEXT("target_ids"), Targets) || Targets.IsEmpty() || Targets.Num() > 2 ||
        !StringIds(Context, TEXT("reachable_target_unit_instance_ids"), Reachable) || !Distances ||
        Reachable.IsEmpty() || Reachable.Num() > 2 || Distances->Values.Num() != Reachable.Num()) { return false; }
    Offer.bTwoReachable = Reachable.Num() == 2;
    if (Offer.bTwoReachable)
    {
        if (!PairView || !SafeId(SelectionRequest) || !SafeId(SelectionResult) ||
            !SafeId(Offer.UnitId) || !SafeId(Offer.RequestId) ||
            Reachable[0].Compare(Reachable[1], ESearchCase::CaseSensitive) >= 0 ||
            (Targets.Num() == 1 ? !Exact(Targets[0], Reachable[0]) && !Exact(Targets[0], Reachable[1]) :
                !Exact(Targets[0], Reachable[0]) || !Exact(Targets[1], Reachable[1]))) { return false; }
        Offer.ChargeDelivery = MakeShared<FLiveCoreChargeDelivery>(FLiveCoreChargeDelivery{PairView->ProjectionVersion});
    }
    else if (Targets.Num() != 1 || Targets[0].TrimStartAndEnd().IsEmpty() || Exact(Targets[0], Offer.UnitId) ||
        !Exact(Reachable[0], Targets[0]) || !Number(Distances, *Targets[0], Distance) || Distance < 0.0) { return false; }
    if (!String(Proposal, TEXT("source_decision_request_id"), SourceRequest) || Exact(SelectionRequest, SourceRequest) ||
        !String(Proposal, TEXT("source_decision_result_id"), SourceResult) || Exact(SelectionResult, SourceResult) ||
        !IsString(Request, TEXT("source_decision_request_id"), *SourceRequest) ||
        !IsString(Request, TEXT("source_decision_result_id"), *SourceResult) ||
        !String(Request, TEXT("request_id"), RollRequest) || RollRequest.TrimStartAndEnd().IsEmpty() ||
        Exact(RollRequest, SelectionRequest) || Exact(RollRequest, SourceRequest) || Exact(RollRequest, Offer.RequestId) ||
        !IsString(Request, TEXT("unit_instance_id"), *Offer.UnitId) || !IsString(Request, TEXT("player_id"), *Offer.PlayerId) ||
        !IsString(Request, TEXT("game_id"), *Offer.GameId) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !Boolean(Request, TEXT("take_to_the_skies"), bFlight) || bFlight ||
        !IsString(Charge, TEXT("status"), TEXT("move_pending")) ||
        !Boolean(Charge, TEXT("move_available"), bAvailable) || !bAvailable ||
        !ChargeDiceMatch(Charge, Offer.PlayerId) || !SameChargeModifiers(Request, Object(Charge, TEXT("modified_roll"))) ||
        !Revision(Charge, TEXT("value"), Value) ||
        !(Offer.bTwoReachable ? ConsistentPairRoll(Charge, Value) :
            MatchesInteger(Object(Charge, TEXT("modified_roll")), TEXT("final_value"), Value)) ||
        !Exact(OfferDigest(Object(Budget, TEXT("modified_roll"))), OfferDigest(Object(Charge, TEXT("modified_roll")))) ||
        !Exact(OfferDigest(Budget), OfferDigest(Object(Charge, TEXT("movement_budget")))) ||
        !Exact(OfferDigest(Distances), OfferDigest(Object(Charge, TEXT("reachable_target_distances_inches")))) ||
        !Number(Budget, TEXT("maximum_distance_inches"), Limit) || Limit <= 0.0 ||
        !Number(Context, TEXT("maximum_distance_inches"), Offer.ChargeLimitInches) || Limit != Offer.ChargeLimitInches) { return false; }
    Offer.ChargeTargetId = Targets[0];
    if (!Offer.bTwoReachable) { return MatchingChargeUnits(Models, Offer.UnitId, Offer.ChargeTargetId, Offer.PlayerId); }

    // A selection, its roll and the original unit choice are different decisions.
    const TArray<FString> Identities{SourceRequest, SourceResult, RollRequest, SelectionRequest, SelectionResult, Offer.RequestId};
    for (int32 Index = 0; Index < Identities.Num(); ++Index)
    {
        if (!SafeId(Identities[Index])) { return false; }
        for (int32 Prior = 0; Prior < Index; ++Prior)
        {
            if (Exact(Identities[Prior], Identities[Index])) { return false; }
        }
    }
    const auto Present = [&](const FString& Id, const FString& Owner)
    {
        return PairView->Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.PlacedUnitId, Id) && Exact(Model.OwnerPlayerId, Owner); });
    };
    const FString Enemy = Exact(Offer.PlayerId, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    if (!Present(Offer.UnitId, Offer.PlayerId)) { return false; }
    for (const auto& Id : Reachable)
    {
        if (!SafeId(Id) || Exact(Id, Offer.UnitId) || !Present(Id, Enemy) || !Number(Distances, *Id, Distance) ||
            Distance < 0 || Distance > 12.0 || Distance > Limit) { return false; }
    }
    if (Targets.Num() == 2) { Offer.SecondChargeTargetId = Targets[1]; }
    return true;
}

// Either player can act in the current turn's Fight step. Only expose the
// ordinary two-model offer. Core owns eligibility and all measurements.
bool PileInContext(const TSharedPtr<FJsonObject>& Proposal, FLiveCoreDeploymentRequest& Offer,
    const FString& Active, const TSharedPtr<FJsonObject>& Models)
{
    const auto Context = Object(Proposal, TEXT("context"));
    TArray<FString> Targets;
    if (!Context || Context->Values.Num() != 6 || !IsString(Context, TEXT("active_player_id"), *Active) ||
        !IsString(Proposal, TEXT("movement_phase_action"), Offer.ProposalKind()) ||
        !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !IsString(Context, TEXT("fight_movement_step"), TEXT("pile_in")) ||
        !IsString(Context, TEXT("movement_mode"), Offer.MovementMode()) ||
        !ExactStrings(Context, TEXT("eligible_unit_ids"), {*Offer.UnitId}) ||
        !Number(Context, TEXT("maximum_distance_inches"), Offer.PileInLimitInches) ||
        !StringIds(Context, TEXT("legal_target_unit_instance_ids"), Targets) || Targets.Num() != 1 ||
        Targets[0].TrimStartAndEnd().IsEmpty() || Exact(Targets[0], Offer.UnitId)) { return false; }

    const FString Enemy = Exact(Offer.PlayerId, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    FString SourceModel, TargetModel;
    if (Models->Values.Num() != 2 || !SinglePlacedModel(Models, Offer.UnitId, Offer.PlayerId, SourceModel) ||
        !SinglePlacedModel(Models, Targets[0], Enemy, TargetModel)) { return false; }
    const auto TargetPose = Object(Object(Models, *TargetModel), TEXT("pose"));
    FVector TargetPosition;
    if (!Position(Object(TargetPose, TEXT("position")), TargetPosition) || TargetPosition.Z != 0.0) { return false; }
    Offer.PileInTargetId = Targets[0];
    return true;
}

// Bind the five standard objective markers to this viewer's authoritative board.
// The client never selects an objective or estimates whether it can be reached.
bool ConsolidateObjectives(const TSharedPtr<FJsonObject>& Context, const TSharedPtr<FJsonObject>& Board)
{
    const auto Objectives = Object(Object(Board, TEXT("authoritative")), TEXT("objectives_by_id"));
    const TArray<TSharedPtr<FJsonValue>>* Markers = nullptr;
    if (!Objectives || Objectives->Values.Num() != 5 ||
        !Array(Context, TEXT("objective_markers"), Markers) || Markers->Num() != Objectives->Values.Num()) { return false; }
    TArray<FString> Seen;
    for (const auto& Entry : *Markers)
    {
        const auto Marker = Entry->Type == EJson::Object ? Entry->AsObject() : nullptr;
        FString Id, Name, Source;
        FVector Point, Projected;
        double Millimeters = 0.0, Inches = 0.0, Horizontal = 0.0, Vertical = 0.0;
        bool bFlat, bMovement, bPlacement;
        if (!Marker || Marker->Values.Num() != 13 ||
            !String(Marker, TEXT("objective_marker_id"), Id) || !SafeId(Id) ||
            Seen.ContainsByPredicate([&Id](const FString& Other) { return Exact(Other, Id); }) ||
            !String(Marker, TEXT("name"), Name) || Name.TrimStartAndEnd().IsEmpty() ||
            !String(Marker, TEXT("source_id"), Source) || Source.TrimStartAndEnd().IsEmpty() ||
            !Position(Marker, Point) || Point.Z != 0.0 || !IsString(Marker, TEXT("measurement_anchor"), TEXT("center")) ||
            !Number(Marker, TEXT("marker_diameter_mm"), Millimeters) || Millimeters != 40.0 ||
            !Number(Marker, TEXT("control_horizontal_inches"), Horizontal) || Horizontal != 3.0 ||
            !Number(Marker, TEXT("control_vertical_inches"), Vertical) || Vertical != 5.0 ||
            !Boolean(Marker, TEXT("is_flat"), bFlat) || !bFlat ||
            !Boolean(Marker, TEXT("blocks_movement"), bMovement) || bMovement ||
            !Boolean(Marker, TEXT("blocks_placement"), bPlacement) || bPlacement) { return false; }

        const auto Objective = Object(Objectives, *Id);
        if (!IsString(Objective, TEXT("entity_kind"), TEXT("objective")) ||
            !IsString(Objective, TEXT("objective_id"), *Id) || !IsString(Objective, TEXT("source_id"), *Source) ||
            !IsString(Objective, TEXT("measurement_anchor"), TEXT("center")) ||
            !Position(Object(Objective, TEXT("position")), Projected) || Point != Projected ||
            !Number(Objective, TEXT("marker_diameter_inches"), Inches) ||
            !FMath::IsNearlyEqual(Inches, Millimeters / 25.4, 1.e-9)) { return false; }
        Seen.Add(MoveTemp(Id));
    }
    return true;
}

// Return Fight and Fall Back require two surviving vehicles. Use only
// the current placed rows. Either unit can already have taken damage.
bool BothFightVehicles(const TSharedPtr<FJsonObject>& Models)
{
    if (!Models || Models->Values.Num() != 2) { return false; }
    bool bHasA = false, bHasB = false;
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        FString Unit, Owner, Model;
        FVector Point;
        FLiveCoreModel Support;
        if (!String(Row, TEXT("unit_instance_id"), Unit) || !SafeId(Unit) ||
            !String(Row, TEXT("owner_player_id"), Owner) || !KnownPlayer(Owner) ||
            !SinglePlacedModel(Models, Unit, Owner, Model) || !SafeId(Model) ||
            !IsString(Row, TEXT("model_instance_id"), *Model) ||
            !Null(Object(Row, TEXT("state_context")), TEXT("reserve_kind")) ||
            !Position(Object(Object(Row, TEXT("pose")), TEXT("position")), Point) || Point.Z != 0.0 ||
            !DisplaySupport(Row, Support) || !Support.Rectangle.IsSet()) { return false; }
        if (Exact(Owner, TEXT("player-a"))) { bHasA = true; }
        else { bHasB = true; }
    }
    return bHasA && bHasB;
}

// ChargeMoveContext and GroundInteraction have already checked the roll, target,
// explicitly empty required-target list, both proposal copies and path descriptor.
// Add no new controls outside the reviewed round-one pair of visible Lords.
bool OptionalVehicleCharge(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer)
{
    if (!Exact(Offer.PlayerId, TEXT("player-b")) || !BothFightVehicles(Models) || State.Models.Num() != 2 ||
        !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !SafeId(Offer.RequestId) || !SafeId(Offer.GameId) || Pending->Values.Num() != 8 ||
        !State.PublicPoints || State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2) { return false; }
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Proposal = Object(Projection, TEXT("pending_proposal"));
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Selection = Object(Context, TEXT("target_selection"));
    const auto Request = Object(Object(Context, TEXT("charge_roll")), TEXT("request"));
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(Pending, TEXT("options"), Options) || Options->Num() != 1 ||
        !IsString((*Options)[0]->AsObject(), TEXT("label"), TEXT("Submit Parameterized Payload")) ||
        !Array(Interaction, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        !IsString((*Variants)[0]->AsObject(), TEXT("display_label"), TEXT("Submit Paths")) ||
        !IsString(Object(Interaction, TEXT("display_hints")), TEXT("confirm_label"), TEXT("Submit Paths")))
    { return false; }

    // A malformed result must not alias any of the earlier decisions or the current request.
    TSet<FString> Seen;
    Seen.Add(Offer.RequestId);
    auto Add = [&Seen](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key)
    {
        FString Id;
        if (!String(Row, Key, Id) || !SafeId(Id) || Seen.Contains(Id)) { return false; }
        Seen.Add(Id);
        return true;
    };
    if (!Add(Proposal, TEXT("source_decision_request_id")) || !Add(Proposal, TEXT("source_decision_result_id")) ||
        !Add(Request, TEXT("request_id")) || !Add(Selection, TEXT("request_id")) ||
        !Add(Selection, TEXT("result_id"))) { return false; }

    for (const auto& Model : State.Models)
    {
        const FString& Unit = Exact(Model.OwnerPlayerId, Offer.PlayerId) ? Offer.UnitId : Offer.ChargeTargetId;
        if (!Exact(Model.PlacedUnitId, Unit) || !Model.Wounds || Model.Wounds->Starting != 24 ||
            Model.Wounds->Remaining != 24 ||
            !IsString(Object(Object(Projection, TEXT("unit_display_by_id")), *Unit), TEXT("datasheet_id"), TEXT("000002642")) ||
            !IsString(Object(Object(Projection, TEXT("model_display_by_id")), *Model.Id), TEXT("datasheet_id"), TEXT("000002642")))
        { return false; }
    }
    return true;
}

// Ongoing requires both vehicles placed. The separate Objective offer still
// requires B to act after A's destruction without a retained base.
bool ConsolidateContext(const TSharedPtr<FJsonObject>& Proposal, FLiveCoreDeploymentRequest& Offer,
    const TSharedPtr<FJsonObject>& Board, const TSharedPtr<FJsonObject>& Models)
{
    const auto Context = Object(Proposal, TEXT("context"));
    FString Survivor;
    Offer.bOngoingConsolidation = ExactStrings(Context, TEXT("legal_consolidation_modes"), {TEXT("ongoing")});
    if (!Context || Context->Values.Num() != 7 || !KnownPlayer(Offer.PlayerId) ||
        !IsString(Context, TEXT("active_player_id"), TEXT("player-b")) ||
        !IsString(Proposal, TEXT("movement_phase_action"), Offer.ProposalKind()) ||
        !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !IsString(Context, TEXT("fight_movement_step"), Offer.ProposalKind()) ||
        !IsString(Context, TEXT("movement_mode"), Offer.MovementMode()) ||
        !ExactStrings(Context, TEXT("eligible_unit_ids"), {*Offer.UnitId}) ||
        !Number(Context, TEXT("maximum_distance_inches"), Offer.ConsolidateLimitInches) ||
        !ConsolidateObjectives(Context, Board) || Models->Values.Num() != 2 ||
        !SinglePlacedModel(Models, Offer.UnitId, Offer.PlayerId, Survivor)) { return false; }

    if (Offer.bOngoingConsolidation)
    {
        if (!BothFightVehicles(Models)) { return false; }
        Offer.ConsolidateBoardDigest = OfferDigest(Board);
        return !Offer.ConsolidateBoardDigest.IsEmpty();
    }
    if (!Exact(Offer.PlayerId, TEXT("player-b")) ||
        !ExactStrings(Context, TEXT("legal_consolidation_modes"), {TEXT("objective")})) { return false; }

    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        const auto Location = Object(Row, TEXT("state_context"));
        FString Model, Unit;
        if (!String(Row, TEXT("model_instance_id"), Model) || !SafeId(Model) ||
            !Location || Location->Values.Num() != 2 || !Null(Location, TEXT("reserve_kind")) ||
            !Null(Location, TEXT("transport_unit_instance_id"))) { return false; }
        if (Exact(Model, Survivor)) { continue; }
        FLiveCoreModel Support;
        if (!IsString(Row, TEXT("owner_player_id"), TEXT("player-a")) ||
            !String(Row, TEXT("unit_instance_id"), Unit) || !SafeId(Unit) || Exact(Unit, Offer.UnitId) ||
            !IsString(Row, TEXT("rules_unit_instance_id"), *Unit) || Field(Row, TEXT("split_origin")).IsValid() ||
            !IsString(Row, TEXT("state"), TEXT("destroyed")) || !Null(Row, TEXT("pose")) ||
            !DisplaySupport(Row, Support) || !Support.Rectangle.IsSet()) { return false; }
    }
    Offer.ConsolidateBoardDigest = OfferDigest(Board);
    return !Offer.ConsolidateBoardDigest.IsEmpty();
}

// Public roster selection IDs and physical model IDs use different namespaces.
// The action and the editor must be able to resolve the very same single army.
FString DisclosedArmyId(const FLiveCoreState& State, const FString& PlayerId)
{
    const FString* Found = nullptr;
    for (const auto& Roster : State.PublicArmyRosters)
    {
        if (!Exact(Roster.PlayerId, PlayerId)) { continue; }
        if (Found || Roster.ArmyId.TrimStartAndEnd().IsEmpty()) { return {}; }
        Found = &Roster.ArmyId;
    }
    return Found ? *Found : FString();
}

// Only these plain ground variants have editors. Bind the issued ID, label
// and mode as a single choice, without synthesizing any of them for submission.
struct FFallBackVariant
{
    ELiveCoreGroundAction Action;
    const TCHAR* OptionId;
    const TCHAR* Label;
    const TCHAR* Mode;
};

constexpr FFallBackVariant OrderedVariant{ELiveCoreGroundAction::OrderedRetreat,
    TEXT("fall_back:ordered_retreat"), TEXT("Fall Back - Ordered Retreat"), TEXT("ordered_retreat")};
constexpr FFallBackVariant EscapeVariant{ELiveCoreGroundAction::DesperateEscape,
    TEXT("fall_back:desperate_escape"), TEXT("Fall Back - Desperate Escape"), TEXT("desperate_escape")};

const FFallBackVariant* FallBackByOption(const TSharedPtr<FJsonObject>& Row, const TCHAR* Key)
{
    if (IsString(Row, Key, OrderedVariant.OptionId)) { return &OrderedVariant; }
    if (IsString(Row, Key, EscapeVariant.OptionId)) { return &EscapeVariant; }
    return nullptr;
}

// The Movement request and finite list must select the same unit and preserve the issued order.
bool MovementActionContext(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const FString& GameId, const FLiveCoreState& State, int64 Round, FString& Unit)
{
    const auto Request = Object(Pending, TEXT("payload"));
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (GameId.TrimStartAndEnd().IsEmpty() || !SafeId(State.RequestId) || Pending->Values.Num() != 8 ||
        !Exact(State.ViewerPlayerId, TEXT("player-a")) || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) || !Null(Projection, TEXT("pending_proposal")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) ||
        !IsString(Projection, TEXT("active_player_id"), *State.ViewerPlayerId) || !MatchesInteger(Projection, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("game_id"), *GameId) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("phase"), TEXT("movement")) || !IsString(Request, TEXT("active_player_id"), *State.ViewerPlayerId) ||
        !IsString(Request, TEXT("source_rule_id"), TEXT("gw-11e-core-rules:movement-phase:move-units-step")) ||
        !String(Request, TEXT("unit_instance_id"), Unit) || !SafeId(Unit) || Request->Values.Num() != 6) { return false; }

    TArray<FString> Candidates;
    if (!IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) || UI->Values.Num() != 9 ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("finite_option_list")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {*Unit}) || !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_option")}) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Option")) || !Null(Hints, TEXT("decline_label")) || Hints->Values.Num() != 2 ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object ||
        !StringIds(Constraints, TEXT("candidate_option_ids"), Candidates) || Candidates.Num() != State.Options.Num() ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {}) || !ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1) ||
        !Null(Constraints, TEXT("exact_model_count")) || !Null(Constraints, TEXT("maximum_distance_in")) ||
        !Null(Constraints, TEXT("minimum_enemy_distance_in")) || !Null(Constraints, TEXT("must_preserve_coherency")) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")) || !Null(Constraints, TEXT("proposal_schema_ref")) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        Constraints->Values.Num() != 12) { return false; }
    for (int32 Index = 0; Index < Candidates.Num(); ++Index)
    {
        if (!Exact(Candidates[Index], State.Options[Index].Id)) { return false; }
    }
    const auto Variant = (*Variants)[0]->AsObject();
    return Variant->Values.Num() == 5 && IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("finite_option_list")) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_option")}) &&
        Null(Variant, TEXT("proposal_schema_ref")) && IsString(Variant, TEXT("display_label"), TEXT("Confirm Option"));
}

// Bind the immediate choice to the authenticated unit. A later proposal has
// independent authority because Core can deny the move or change its mode.
bool FallBackSelection(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TSharedPtr<FJsonObject>& Option, const TSharedPtr<FJsonObject>& Models, const FString& GameId,
    const FLiveCoreState& State)
{
    const auto* Form = FallBackByOption(Option, TEXT("option_id"));
    const auto Payload = Object(Option, TEXT("payload"));
    FString Unit, Model;
    if (!Form || !MovementActionContext(Projection, Pending, GameId, State, 2, Unit) ||
        !BothFightVehicles(Models) || !SinglePlacedModel(Models, Unit, State.ViewerPlayerId, Model) ||
        DisclosedArmyId(State, State.ViewerPlayerId).IsEmpty() ||
        Option->Values.Num() != 3 || !IsString(Option, TEXT("label"), Form->Label) ||
        !IsString(Payload, TEXT("unit_instance_id"), *Unit) || !IsString(Payload, TEXT("movement_phase_action"), TEXT("fall_back")) ||
        !IsString(Payload, TEXT("movement_mode"), TEXT("fall_back")) ||
        !IsString(Payload, TEXT("fall_back_mode"), Form->Mode) || Payload->Values.Num() != 4) { return false; }

    return true;
}

// The spatial token is opaque. OfferDigest binds the entire request including source
// aliases for recovery. The client never generates or submits a spatial token.
bool BattleProposal(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Proposal,
    const TSharedPtr<FJsonObject>& Models, FLiveCoreDeploymentRequest& Offer, TArray<FString>& ModelIds,
    const FLiveCoreState* PairView)
{
    const TCHAR* Phase = Offer.IsFurySurge() ? TEXT("shooting") :
        Offer.IsFightMovement() ? TEXT("fight") : Offer.IsChargeMove() ? TEXT("charge") : TEXT("movement");
    const auto Context = Object(Proposal, TEXT("context"));
    int64 BattleRound, RequestedRound;
    FString Spatial, Active;
    if (Proposal->Values.Num() != 14 || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) || !IsString(Projection, TEXT("current_battle_phase"), Phase) ||
        !String(Projection, TEXT("active_player_id"), Active) || !KnownPlayer(Active) ||
        (!Offer.IsFightMovement() && !Offer.IsTriggeredPath() && !Exact(Active, Offer.PlayerId)) || !IsString(Proposal, TEXT("phase"), Phase) ||
        !Revision(Projection, TEXT("battle_round"), BattleRound) || BattleRound <= 0 ||
        !Revision(Proposal, TEXT("battle_round"), RequestedRound) || BattleRound != RequestedRound ||
        !String(Proposal, TEXT("spatial_context_hash"), Spatial) || Spatial.Len() != 64) { return false; }
    for (TCHAR C : Spatial)
    {
        if (!(C >= TEXT('0') && C <= TEXT('9')) && !(C >= TEXT('a') && C <= TEXT('f'))) { return false; }
    }
    if (Offer.IsTriggeredPath())
    {
        // Each source has its own descriptor and selected-unit checks.
        FString& Board = Offer.IsFurySurge() ? Offer.FuryBoardDigest : Offer.RangerBoardDigest;
        Board = OfferDigest(Object(Projection, TEXT("battlefield_view")));
        return !Exact(Active, Offer.PlayerId) && !Board.IsEmpty();
    }
    if (Offer.IsConsolidate())
    {
        return BattleRound == 1 && Exact(Active, TEXT("player-b")) &&
            ConsolidateContext(Proposal, Offer, Object(Projection, TEXT("battlefield_view")), Models);
    }
    if (Offer.IsPileIn())
    {
        if (!PileInContext(Proposal, Offer, Active, Models)) { return false; }
        Offer.PileInBoardDigest = OfferDigest(Object(Projection, TEXT("battlefield_view")));
        return !Offer.PileInBoardDigest.IsEmpty();
    }
    if (Offer.IsChargeMove())
    {
        if (!ChargeMoveContext(Proposal, Offer, BattleRound, Models, PairView)) { return false; }
        // Same-revision recovery must also bind the displayed bounds, terrain and objectives.
        Offer.ChargeBoardDigest = OfferDigest(Object(Projection, TEXT("battlefield_view")));
        return !Offer.ChargeBoardDigest.IsEmpty();
    }
    if (Offer.IsMovementPlacement())
    {
        if (!Null(Proposal, TEXT("movement_phase_action")) ||
            (!Offer.RequiresArrivalChoice() && !ExactStrings(Proposal, TEXT("placement_kinds"), {Offer.MovementPlacementKind()})))
        { return false; }
        if (Offer.IsDisembark())
        {
            return BattleRound == 1 && DisembarkContext(Context, Offer, ModelIds);
        }
        return BattleRound == 2 && ReserveArrivalContext(Context, Offer, ModelIds);
    }
    if (!IsString(Proposal, TEXT("movement_phase_action"), Offer.ProposalKind()) ||
        !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !IsString(Context, TEXT("movement_mode"), Offer.MovementMode())) { return false; }
    if (Offer.IsFallBack())
    {
        // The plain request has exactly these three fields. Forced escapes,
        // movement grants and keyword choices carry additional commitments.
        if (BattleRound != 2 || !Exact(Offer.PlayerId, TEXT("player-a")) || !BothFightVehicles(Models) ||
            Context->Values.Num() != 3) { return false; }
        Offer.RetreatBoardDigest = OfferDigest(Object(Projection, TEXT("battlefield_view")));
        return !Offer.RetreatBoardDigest.IsEmpty();
    }
    if (!IsString(Context, TEXT("source_selected_option_id"), Offer.ProposalKind())) { return false; }
    if (Offer.IsBattleFocusMove())
    {
        // BattleFocusPath already checked both copies, the request and result
        // aliases, five visible Rangers, and the exact replay, spend and effect.
        // Bind the rest of the board as well for same-revision recovery.
        Offer.BattleFocusBoardDigest = OfferDigest(Object(Projection, TEXT("battlefield_view")));
        return !Offer.BattleFocusBoardDigest.IsEmpty();
    }
    int32 Fields = 2;
    if (Offer.IsAdvance())
    {
        if (!ReadSettledAdvance(Object(Context, TEXT("advance_roll")), BattleRound, Offer)) { return false; }
        ++Fields;
    }
    for (const TCHAR* Key : {TEXT("selected_movement_action_grant_hook_ids"), TEXT("selected_movement_action_grants")})
    {
        if (!Field(Context, Key).IsValid()) { continue; }
        if (!ExactStrings(Context, Key, {})) { return false; }
        ++Fields;
    }
    return Context->Values.Num() == Fields;
}

bool SetupProposal(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Proposal,
    FLiveCoreDeploymentRequest& Offer, TArray<FString>& ModelIds)
{
    const auto Context = Object(Proposal, TEXT("context"));
    TArray<FString> Components;
    bool bAttached;
    if (!IsString(Projection, TEXT("stage"), TEXT("setup")) || !IsString(Projection, TEXT("current_setup_step"), Offer.SetupStep()) ||
        !IsString(Proposal, TEXT("player_id"), *Offer.PlayerId) || !IsString(Proposal, TEXT("setup_step"), Offer.SetupStep()) ||
        !String(Proposal, TEXT("ruleset_descriptor_hash"), Offer.RulesetHash) ||
        !Context.IsValid() || Context->Values.Num() != (Offer.IsPrebattle() ? 3 : 2) || !Boolean(Context, TEXT("is_attached_rules_unit"), bAttached) || bAttached ||
        !String(Context, TEXT("source_rule_id"), Offer.SourceRuleId) ||
        !StringIds(Proposal, TEXT("component_unit_instance_ids"), Components) || Components.Num() != 1 || !Exact(Components[0], Offer.UnitId) ||
        !StringIds(Proposal, TEXT("model_instance_ids"), ModelIds) ||
        ModelIds.IsEmpty() || ModelIds.Num() > FLiveCoreDeploymentRequest::MaxMembers)
    { return false; }

    if (Offer.IsPrebattle())
    {
        // Core 49.3 uses the same 21-field request for placement and movement.
        // Check both discriminators before exposing a shared endpoint editor.
        const TCHAR* ActionKind = Offer.PrebattleActionKind();
        if (Proposal->Values.Num() != 21 || !IsString(Proposal, TEXT("source_rule_id"), *Offer.SourceRuleId) ||
            !IsString(Proposal, TEXT("action_kind"), ActionKind) || !IsString(Context, TEXT("action_kind"), ActionKind))
        { return false; }
        if (Offer.IsScoutMove())
        {
            if (!Null(Proposal, TEXT("placement_kind")) ||
                !Number(Proposal, TEXT("scout_distance_inches"), Offer.ScoutDistanceInches) || Offer.ScoutDistanceInches <= 0.0)
            { return false; }
        }
        else if (!IsString(Proposal, TEXT("placement_kind"), Offer.SetupPlacementKind()) ||
            !Null(Proposal, TEXT("scout_distance_inches"))) { return false; }
    }
    else if (!IsString(Proposal, TEXT("placement_kind"), TEXT("deployment")) ||
        Field(Proposal, TEXT("action_kind")).IsValid() || Field(Proposal, TEXT("scout_distance_inches")).IsValid() ||
        Field(Proposal, TEXT("source_rule_id")).IsValid()) { return false; }

    return DeploymentMission(Projection, Proposal, Offer);
}

// The attack-count selector and its event reader still require the 2D6 descriptor.
// Core uses a separate catalog label for an individual hit roll.
struct FInitialRollKind
{
    const TCHAR* Phase;
    const TCHAR* RollType;
    const TCHAR* Scope;
    bool bExactTrigger;
    const TCHAR* CatalogType = nullptr;
    int32 Quantity = 2;
    int32 Sides = 6;
    // Out-of-phase attacks keep the turn's phase on the stratagem context.
    const TCHAR* ParentPhase = nullptr;
};

constexpr FInitialRollKind AttackRollKind{TEXT("shooting"), TEXT("number_of_attacks_roll"), TEXT("ranged_attack_count_scope_id"), false};
constexpr FInitialRollKind D3AttackRollKind{AttackRollKind.Phase, AttackRollKind.RollType, AttackRollKind.Scope, true, nullptr, 1, 3};
constexpr FInitialRollKind ChargeRollKind{TEXT("charge"), TEXT("charge_roll"), TEXT("charge_action_id"), true};

constexpr FInitialRollKind FightSaveKind{TEXT("fight"), TEXT("attack_sequence.save.invulnerable"), nullptr, true, TEXT("save_roll"), 1};
constexpr FInitialRollKind FightWoundKind{TEXT("fight"), TEXT("attack_sequence.wound"), nullptr, true, TEXT("wound_roll"), 1};
constexpr FInitialRollKind FightHitKind{TEXT("fight"), TEXT("attack_sequence.hit"), nullptr, true, TEXT("hit_roll"), 1};
constexpr FInitialRollKind ScoutWoundKind{TEXT("shooting"), TEXT("attack_sequence.wound"), nullptr, true, TEXT("wound_roll"), 1};
constexpr FInitialRollKind ScoutHitKind{TEXT("shooting"), TEXT("attack_sequence.hit"), nullptr, true, TEXT("hit_roll"), 1};
constexpr FInitialRollKind ScoutArmourKind{TEXT("shooting"), TEXT("attack_sequence.save.armour"), nullptr, true, TEXT("save_roll"), 1};
constexpr FInitialRollKind OverwatchArmourKind{TEXT("shooting"), TEXT("attack_sequence.save.armour"),
    nullptr, true, TEXT("save_roll"), 1, 6, TEXT("movement")};

bool ReadInitialDice(const FInitialRollKind& Kind, const TSharedPtr<FJsonObject>& Trigger, const FString& Actor, FLiveCoreRollOffer& Out)
{
    const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
    const auto Original = Object(Roll, TEXT("original_result"));
    const auto Spec = Object(Original, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    FString RollId, Scope;
    const TArray<TSharedPtr<FJsonValue>> *Current = nullptr, *Initial = nullptr;
    int64 Total = 0;
    if (Kind.Quantity < 1 || Kind.Quantity > 2 || (Kind.bExactTrigger && (!Trigger || Trigger->Values.Num() != (Kind.Scope ? 6 : 5))) ||
        !IsString(Trigger, TEXT("source_phase"), Kind.Phase) ||
        !IsString(Trigger, TEXT("roll_type"), Kind.RollType) ||
        (Kind.Scope && (!String(Trigger, Kind.Scope, Scope) || Scope.TrimStartAndEnd().IsEmpty())) ||
        !String(Trigger, TEXT("affected_unit_instance_id"), Out.UnitId) || Out.UnitId.TrimStartAndEnd().IsEmpty() ||
        !String(Trigger, TEXT("roll_id"), RollId) || RollId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Original, TEXT("roll_id"), *RollId) || !IsString(Spec, TEXT("actor_id"), *Actor) ||
        !IsString(Spec, TEXT("roll_type"), Kind.RollType) ||
        !MatchesInteger(Expression, TEXT("quantity"), Kind.Quantity) || !MatchesInteger(Expression, TEXT("sides"), Kind.Sides) ||
        !MatchesInteger(Expression, TEXT("modifier"), 0) || !Null(Roll, TEXT("result_override")) ||
        !ExactStrings(Roll, TEXT("rerolls"), {}) || !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) ||
        !Array(Roll, TEXT("current_values"), Current) || Current->Num() != Kind.Quantity ||
        !Array(Original, TEXT("values"), Initial) || Initial->Num() != Kind.Quantity ||
        !Revision(Roll, TEXT("current_total"), Total) || !MatchesInteger(Original, TEXT("total"), Total)) { return false; }
    if (&Kind == &D3AttackRollKind || &Kind == &OverwatchArmourKind || &Kind == &ScoutArmourKind ||
        &Kind == &ScoutHitKind || &Kind == &ScoutWoundKind)
    {
        FString Reason;
        if (Roll->Values.Num() != 5 || Original->Values.Num() != 5 || Spec->Values.Num() != 5 ||
            Expression->Values.Num() != 3 || !IsString(Original, TEXT("source"), TEXT("rng")) ||
            !String(Spec, TEXT("reason"), Reason) || Reason.TrimStartAndEnd().IsEmpty()) { return false; }
    }
    int32 Faces[2] = {};
    for (int32 Index = 0; Index < Kind.Quantity; ++Index)
    {
        int64 Face = 0, FirstRoll = 0;
        E01::FReadError Error;
        if (!E01::ReadExactRevision((*Current)[Index], Face, Error) || Face < 1 || Face > Kind.Sides ||
            !E01::ReadExactRevision((*Initial)[Index], FirstRoll, Error) || Face != FirstRoll) { return false; }
        Faces[Index] = static_cast<int32>(Face);
    }
    if (Total != Faces[0] + Faces[1]) { return false; }
    Out.Sides = Kind.Sides;
    Out.First = Faces[0];
    Out.Second = Faces[1];
    Out.Total = static_cast<int32>(Total);
    return true;
}

// Match the legal action embedded in each option to the same window, with
// its issued price. Never generate an opportunity action on the client.
bool SameWindowAction(const TSharedPtr<FJsonObject>& Option, const TSharedPtr<FJsonObject>& Window,
    const FString& WindowId, const FString& Fingerprint, TSharedPtr<FJsonObject>& Action)
{
    const auto Submission = Object(Object(Option, TEXT("payload")), TEXT("opportunity_submission"));
    Action = Object(Submission, TEXT("action"));
    const TArray<TSharedPtr<FJsonValue>>* Actions = nullptr;
    int64 Sequence = 0, RevisionId = 0;
    FString StateHash, Id;
    if (!String(Option, TEXT("option_id"), Id) || !IsString(Action, TEXT("action_id"), *Id) ||
        !IsString(Submission, TEXT("submission_kind"), TEXT("opportunity_action")) ||
        !IsString(Submission, TEXT("window_id"), *WindowId) ||
        !IsString(Submission, TEXT("legal_action_fingerprint"), *Fingerprint) ||
        !String(Window, TEXT("state_hash"), StateHash) || !IsString(Submission, TEXT("state_hash"), *StateHash) ||
        !Revision(Window, TEXT("revision"), RevisionId) || !MatchesInteger(Submission, TEXT("revision"), RevisionId) ||
        !Revision(Window, TEXT("sequence_number"), Sequence) || !MatchesInteger(Submission, TEXT("sequence_number"), Sequence) ||
        !Array(Window, TEXT("legal_actions"), Actions) || Actions->Num() != 2) { return false; }
    for (const auto& Entry : *Actions)
    {
        if (Entry->Type == EJson::Object && IsString(Entry->AsObject(), TEXT("action_id"), *Id))
        { return Exact(OfferDigest(Entry->AsObject()), OfferDigest(Action)); }
    }
    return false;
}

// Catalog identity determines what the finite option selects. Price comes
// from the matched legal action, including zero after a Core discount.
bool RerollCatalog(const FInitialRollKind& Kind, const TSharedPtr<FJsonObject>& Payload)
{
    const auto Catalog = Object(Payload, TEXT("catalog_record"));
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto Timing = Object(Definition, TEXT("timing"));
    const TArray<TSharedPtr<FJsonValue>>* Types = nullptr;
    bool bDisabled = true;
    if (!Null(Payload, TEXT("effect_selection")) ||
        !IsString(Catalog, TEXT("availability_kind"), TEXT("core")) ||
        !Boolean(Catalog, TEXT("disabled"), bDisabled) || bDisabled ||
        !IsString(Definition, TEXT("name"), TEXT("Command Re-roll")) ||
        !IsString(Definition, TEXT("stratagem_id"), TEXT("command-reroll")) ||
        !IsString(Definition, TEXT("handler_id"), TEXT("core:command-reroll")) ||
        !IsString(Object(Definition, TEXT("target_spec")), TEXT("target_kind"), TEXT("friendly_unit")) ||
        !IsString(Timing, TEXT("trigger_kind"), TEXT("after_dice_roll")) ||
        !Null(Timing, TEXT("phase")) || !Null(Timing, TEXT("timing_window_id")) ||
        !Array(Definition, TEXT("eligible_roll_types"), Types)) { return false; }
    int32 Matches = 0;
    for (const auto& Type : *Types)
    {
        if (Type->Type != EJson::String) { return false; }
        if (Exact(Type->AsString(), Kind.CatalogType ? Kind.CatalogType : Kind.RollType)) { ++Matches; }
    }
    return Matches == 1;
}

bool RerollChoices(const FInitialRollKind& Kind, const TArray<TSharedPtr<FJsonValue>>& Options, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Window, const FString& WindowId, const FString& Fingerprint, const FString& Actor,
    FLiveCoreRollOffer& Out)
{
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
    const auto Timing = Object(Window, TEXT("timing_window"));
    const auto Descriptor = Object(Timing, TEXT("descriptor"));
    const auto Metadata = Object(Window, TEXT("metadata"));
    FString RollId, Anchor;
    if (!String(Trigger, TEXT("roll_id"), RollId) ||
        !String(Timing, TEXT("trigger_event_id"), Anchor) ||
        !ExactStrings(Window, TEXT("anchor_event_ids"), {*Anchor}) ||
        !ExactStrings(Window, TEXT("priority_order"), {*Actor}) ||
        !IsString(Metadata, TEXT("roll_id"), *RollId) ||
        !IsString(Metadata, TEXT("roll_type"), Kind.RollType) ||
        !IsString(Metadata, TEXT("phase"), Kind.Phase) ||
        !IsString(Descriptor, TEXT("phase"), Kind.Phase) ||
        !IsString(Descriptor, TEXT("source_rule_id"), TEXT("core:command-reroll")) ||
        !IsString(Descriptor, TEXT("source_step"), Kind.RollType) ||
        !IsString(Descriptor, TEXT("trigger_kind"), TEXT("after_dice_roll"))) { return false; }
    const TCHAR* Decline = TEXT("decline_stratagem_window");
    bool bPass = false;
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Payload = Object(Option, TEXT("payload"));
        TSharedPtr<FJsonObject> Action;
        if (!SameWindowAction(Option, Window, WindowId, Fingerprint, Action)) { return false; }
        if (IsString(Option, TEXT("option_id"), Decline))
        {
            bool bDecline = false;
            const auto Pass = Object(Action, TEXT("payload"));
            if (!IsString(Option, TEXT("label"), TEXT("Decline Stratagem Window")) ||
                !IsString(Action, TEXT("label"), TEXT("Decline Command Re-roll")) ||
                !Null(Action, TEXT("controller_id")) || !IsString(Action, TEXT("source_id"), TEXT("core:pass")) ||
                !Null(Action, TEXT("target_spec")) || !ExactStrings(Action, TEXT("target_ids"), {}) ||
                !IsString(Action, TEXT("batching_mode"), TEXT("none")) ||
                !Boolean(Pass, TEXT("pass"), bDecline) || !bDecline || Pass->Values.Num() != 1 ||
                !IsString(Payload, TEXT("submission_kind"), Decline) || !IsString(Action, TEXT("action_kind"), TEXT("pass")) ||
                !ExactStrings(Action, TEXT("cost"), {})) { return false; }
            bPass = true;
            continue;
        }
        const auto Binding = Object(Payload, TEXT("target_binding"));
        const auto Details = Object(Action, TEXT("payload"));
        for (const auto& Source : {Object(Action, TEXT("target_spec")), Object(Descriptor, TEXT("metadata"))})
        {
            if (!IsString(Source, TEXT("roll_id"), *RollId) ||
                !IsString(Source, TEXT("roll_type"), Kind.RollType) ||
                !IsString(Source, TEXT("affected_unit_instance_id"), *Out.UnitId)) { return false; }
        }
        const TArray<TSharedPtr<FJsonValue>>* Cost = nullptr;
        int64 Points = 0;
        if (!String(Option, TEXT("option_id"), Out.RerollOption) ||
            !IsString(Option, TEXT("label"), TEXT("Command Re-roll")) ||
            !IsString(Action, TEXT("label"), TEXT("Command Re-roll")) ||
            !IsString(Payload, TEXT("submission_kind"), TEXT("use_stratagem")) ||
            !Exact(OfferDigest(Object(Payload, TEXT("context"))), OfferDigest(Context)) ||
            !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) ||
            !IsString(Binding, TEXT("target_player_id"), *Actor) ||
            !IsString(Binding, TEXT("target_unit_instance_id"), *Out.UnitId) ||
            !RerollCatalog(Kind, Payload) || !IsString(Action, TEXT("batching_mode"), TEXT("one_of")) ||
            !IsString(Action, TEXT("action_kind"), TEXT("reroll")) ||
            !IsString(Action, TEXT("source_id"), TEXT("core:command-reroll")) ||
            !IsString(Action, TEXT("controller_id"), *Actor) ||
            !ExactStrings(Action, TEXT("target_ids"), {*Out.UnitId}) ||
            !IsString(Details, TEXT("stratagem_id"), TEXT("command-reroll")) ||
            !IsString(Details, TEXT("option_id"), *Out.RerollOption) ||
            !Exact(OfferDigest(Object(Details, TEXT("roll_state"))), OfferDigest(Roll)) ||
            !Array(Action, TEXT("cost"), Cost) || Cost->Num() != 1 || (*Cost)[0]->Type != EJson::Object ||
            !IsString((*Cost)[0]->AsObject(), TEXT("resource"), TEXT("cp")) ||
            !Revision((*Cost)[0]->AsObject(), TEXT("amount"), Points) || Points < 0 || Points > MAX_int32) { return false; }
        Out.Cost = static_cast<int32>(Points);
    }
    return bPass && !Out.RerollOption.IsEmpty();
}

TOptional<FLiveCoreRollOffer> RerollOffer(const FInitialRollKind& Kind, const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& GameId, const FString& Actor)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Window = Object(Payload, TEXT("opportunity_window"));
    const auto Timing = Object(Window, TEXT("timing_window"));
    // The defender controls an in-phase save during the other player's turn.
    // For Overwatch, A remains active and responds during Movement.
    const TCHAR* ActivePlayer = &Kind == &FightSaveKind ? TEXT("player-b") :
        &Kind == &ScoutArmourKind ? TEXT("player-a") : *Actor;
    const TCHAR* ParentPhase = Kind.ParentPhase ? Kind.ParentPhase : Kind.Phase;
    FLiveCoreRollOffer Result;
    FString RequestId, WindowId, Fingerprint;
    int64 Round = 0;
    bool bFinite = false;
    if (Options.Num() != 2 || GameId.IsEmpty() || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        (&Kind == &D3AttackRollKind && !MatchesInteger(Window, TEXT("revision"), 1)) ||
        !String(Pending, TEXT("request_id"), RequestId) || RequestId.TrimStartAndEnd().IsEmpty() ||
        !Null(Projection, TEXT("current_setup_step")) || !Null(Projection, TEXT("pending_proposal")) ||
        !IsString(Projection, TEXT("current_battle_phase"), ParentPhase) ||
        !IsString(Context, TEXT("phase"), ParentPhase) || !IsString(Timing, TEXT("phase"), Kind.Phase) ||
        !IsString(Projection, TEXT("active_player_id"), ActivePlayer) || !Revision(Projection, TEXT("battle_round"), Round) ||
        Round < 1 || !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite ||
        !IsString(Payload, TEXT("submission_family"), TEXT("opportunity_window")) ||
        !String(Payload, TEXT("legal_action_fingerprint"), Fingerprint) ||
        !String(Payload, TEXT("opportunity_window_id"), WindowId) || WindowId.TrimStartAndEnd().IsEmpty() ||
        Fingerprint.TrimStartAndEnd().IsEmpty() ||
        !IsString(Window, TEXT("window_id"), *WindowId) || !IsString(Timing, TEXT("window_id"), *WindowId) ||
        !IsString(Window, TEXT("acting_player_id"), ActivePlayer) ||
        !IsString(Window, TEXT("default_action_id"), TEXT("decline_stratagem_window")) ||
        !IsString(Window, TEXT("closes_on"), TEXT("all_players_pass_current_revision")) ||
        !ExactStrings(Window, TEXT("eligible_player_ids"), {*Actor}) ||
        !IsString(Context, TEXT("player_id"), *Actor) || !IsString(Context, TEXT("timing_window_id"), *WindowId) ||
        !IsString(Context, TEXT("trigger_kind"), TEXT("after_dice_roll"))) { return {}; }
    for (const auto& Part : {Context, Timing})
    {
        if (!IsString(Part, TEXT("game_id"), *GameId) ||
            !MatchesInteger(Part, TEXT("battle_round"), Round) ||
            !IsString(Part, TEXT("active_player_id"), ActivePlayer)) { return {}; }
    }
    if (!ReadInitialDice(Kind, Object(Context, TEXT("trigger_payload")), Actor, Result) ||
        !RerollChoices(Kind, Options, Context, Window, WindowId, Fingerprint, Actor, Result)) { return {}; }
    return Result;
}

// The roll uses zero-based indices in the protocol and one-based positions
// on the screen. Do not match options by face value, label or array order.
bool AttackDieOptions(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Payload, const TSharedPtr<FJsonObject>& Permission, FLiveCoreAttackDice& Dice)
{
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>> *Ids = nullptr, *Variants = nullptr;
    if (Options.Num() != 2 ||
        !IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("dice_selection")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) ||
        !Null(UI, TEXT("proposal_kind")) || !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_dice")}) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {}) ||
        !Null(Constraints, TEXT("minimum_selections")) || !Null(Constraints, TEXT("maximum_selections")) ||
        !Null(Constraints, TEXT("proposal_schema_ref")) ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("die")}) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(Constraints, TEXT("candidate_option_ids"), Ids) || Ids->Num() != 2 ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    if (!IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) ||
        !IsString(Variant, TEXT("interaction_kind"), TEXT("dice_selection")) ||
        !Null(Variant, TEXT("proposal_schema_ref")) ||
        !ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_dice")})) { return false; }

    const auto ReadIndex = [](const TSharedPtr<FJsonValue>& Selection, int32& Index)
    {
        E01::FReadError Error;
        int64 Raw = 0;
        if (!Selection || Selection->Type != EJson::Array || Selection->AsArray().Num() != 1 ||
            !E01::ReadExactRevision(Selection->AsArray()[0], Raw, Error) || Raw < 0 || Raw > 1) { return false; }
        Index = static_cast<int32>(Raw);
        return true;
    };
    for (const auto& List : {Field(Payload, TEXT("allowed_selections")), Field(Permission, TEXT("allowed_component_selections"))})
    {
        int32 Left = INDEX_NONE, Right = INDEX_NONE;
        if (!List || List->Type != EJson::Array || List->AsArray().Num() != 2 ||
            !ReadIndex(List->AsArray()[0], Left) || !ReadIndex(List->AsArray()[1], Right) || Left == Right) { return false; }
    }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Option = Options[Index]->AsObject();
        const auto Detail = Object(Option, TEXT("payload"));
        FString Id;
        int32 Position = INDEX_NONE;
        if (!ReadIndex(Field(Detail, TEXT("selected_indices")), Position) || Detail->Values.Num() != 1 ||
            !String(Option, TEXT("option_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            !Dice.OptionIds[Position].IsEmpty() ||
            !Ids->ContainsByPredicate([&Id](const TSharedPtr<FJsonValue>& Candidate)
            { return Candidate->Type == EJson::String && Exact(Candidate->AsString(), Id); })) { return false; }
        Dice.OptionIds[Position] = Id;
    }
    return true;
}

// This private die choice follows a resolved Command Re-roll use. Only the
// actor's finite request can supply its roll, permission and selectable dice.
TOptional<FLiveCoreAttackDice> AttackDieOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& GameId, const FString& Actor)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Permission = Object(Payload, TEXT("permission"));
    const auto Link = Object(Payload, TEXT("command_reroll_context"));
    const auto Use = Object(Link, TEXT("stratagem_use"));
    const auto Binding = Object(Use, TEXT("target_binding"));
    const auto Context = Object(Link, TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
    FLiveCoreRollOffer Count;
    FString Request, Parent, Source, Window, RollId, UseId, ResultId;
    int64 Round = 0;
    bool bResolved = false;
    if (GameId.IsEmpty() || !String(Pending, TEXT("request_id"), Request) || Request.TrimStartAndEnd().IsEmpty() ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting")) ||
        !IsString(Projection, TEXT("active_player_id"), *Actor) || !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !IsString(Context, TEXT("game_id"), *GameId) || !IsString(Context, TEXT("trigger_kind"), TEXT("after_dice_roll")) ||
        !String(Context, TEXT("timing_window_id"), Window) || Window.TrimStartAndEnd().IsEmpty() ||
        !ReadInitialDice(AttackRollKind, Trigger, Actor, Count) ||
        !Exact(OfferDigest(Object(Link, TEXT("roll_state"))), OfferDigest(Roll))) { return {}; }
    for (const auto& Part : {Use, Context})
    {
        if (!IsString(Part, TEXT("active_player_id"), *Actor) || !IsString(Part, TEXT("phase"), TEXT("shooting")) ||
            !IsString(Part, TEXT("player_id"), *Actor) || !MatchesInteger(Part, TEXT("battle_round"), Round) ||
            !IsString(Part, TEXT("timing_window_id"), *Window)) { return {}; }
    }
    if (!IsString(Use, TEXT("stratagem_id"), TEXT("command-reroll")) ||
        !IsString(Use, TEXT("handler_id"), TEXT("core:command-reroll")) ||
        !Boolean(Use, TEXT("effects_resolved"), bResolved) || !bResolved || !Null(Use, TEXT("unresolved_reason")) ||
        !String(Use, TEXT("use_id"), UseId) || UseId.TrimStartAndEnd().IsEmpty() ||
        !String(Use, TEXT("result_id"), ResultId) || ResultId.TrimStartAndEnd().IsEmpty() ||
        !String(Use, TEXT("request_id"), Parent) || Parent.TrimStartAndEnd().IsEmpty() || Exact(Parent, Request) ||
        !String(Use, TEXT("source_id"), Source) || Source.TrimStartAndEnd().IsEmpty() ||
        !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) ||
        !IsString(Binding, TEXT("target_player_id"), *Actor) ||
        !IsString(Binding, TEXT("target_unit_instance_id"), *Count.UnitId) ||
        !ExactStrings(Use, TEXT("targeted_unit_instance_ids"), {*Count.UnitId}) ||
        !ExactStrings(Use, TEXT("affected_unit_instance_ids"), {*Count.UnitId}) ||
        !IsString(Permission, TEXT("owning_player_id"), *Actor) ||
        !IsString(Permission, TEXT("source_id"), *Source) ||
        !IsString(Permission, TEXT("timing_window"), *Window) ||
        !IsString(Permission, TEXT("component_selection_policy"), TEXT("component_selection")) ||
        !IsString(Permission, TEXT("eligible_roll_type"), TEXT("number_of_attacks_roll")) ||
        !IsString(Payload, TEXT("roll_type"), TEXT("number_of_attacks_roll")) ||
        !String(Trigger, TEXT("roll_id"), RollId) || !IsString(Payload, TEXT("roll_id"), *RollId)) { return {}; }

    const TArray<TSharedPtr<FJsonValue>>* Faces = nullptr;
    FLiveCoreAttackDice Dice;
    Dice.Faces[0] = Count.First;
    Dice.Faces[1] = Count.Second;
    Dice.UnitId = Count.UnitId;
    if (!Array(Payload, TEXT("current_values"), Faces) || Faces->Num() != 2 ||
        !AttackDieOptions(Pending, Options, Payload, Permission, Dice)) { return {}; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        int64 Face = 0;
        E01::FReadError Error;
        if (!E01::ReadExactRevision((*Faces)[Index], Face, Error) || Face != Dice.Faces[Index]) { return {}; }
    }
    return Dice;
}

bool DeclarationInteraction(const TSharedPtr<FJsonObject>& Pending, const FString& UnitId, bool bMelee)
{
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(Interaction, TEXT("constraints"));
    const auto Hints = Object(Interaction, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>> *Options = nullptr, *Variants = nullptr;
    if (!Array(Pending, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object ||
        !Array(Interaction, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Option = (*Options)[0]->AsObject();
    const auto Payload = Object(Option, TEXT("payload"));
    const auto Variant = (*Variants)[0]->AsObject();
    const TCHAR* Kind = bMelee ? TEXT("melee_declaration") : TEXT("shooting_declaration");
    const TCHAR* Schema = bMelee ? TEXT("proposal-payload.schema.json#/$defs/melee_declaration") :
        TEXT("proposal-payload.schema.json#/$defs/shooting_declaration");
    const auto Matrix = [](const TSharedPtr<FJsonObject>& Shape)
    {
        return IsString(Shape, TEXT("interaction_kind"), TEXT("weapon_allocation_matrix")) &&
            ExactStrings(Shape, TEXT("required_inputs"), {TEXT("weapon_allocations"), TEXT("target_allocations")});
    };
    for (const TCHAR* Key : {TEXT("exact_model_count"), TEXT("minimum_selections"), TEXT("maximum_selections"),
        TEXT("maximum_distance_in"), TEXT("minimum_enemy_distance_in"), TEXT("may_enter_engagement_range"),
        TEXT("must_preserve_coherency")})
    { if (!Null(Constraints, Key)) { return false; } }
    return IsString(Option, TEXT("option_id"), TEXT("submit_parameterized_payload")) && Option->Values.Num() == 3 &&
        IsString(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) &&
        IsString(Payload, TEXT("submission_kind"), TEXT("parameterized")) && Payload->Values.Num() == 1 &&
        IsString(Interaction, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        IsString(Interaction, TEXT("submission_kind"), TEXT("parameterized")) &&
        IsString(Interaction, TEXT("proposal_kind"), Kind) &&
        Matrix(Interaction) && ExactStrings(Interaction, TEXT("selected_entity_ids"), {*UnitId}) &&
        Interaction->Values.Num() == 9 && Matrix(Variant) && Variant->Values.Num() == 5 &&
        IsString(Variant, TEXT("variant_id"), Kind) &&
        IsString(Variant, TEXT("display_label"), TEXT("Submit Allocations")) &&
        IsString(Variant, TEXT("proposal_schema_ref"), Schema) &&
        IsString(Hints, TEXT("confirm_label"), TEXT("Submit Allocations")) &&
        Null(Hints, TEXT("decline_label")) && Hints->Values.Num() == 2 &&
        IsString(Constraints, TEXT("proposal_schema_ref"), Schema) && Constraints->Values.Num() == 12 &&
        IsString(Constraints, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json")) &&
        ExactStrings(Constraints, TEXT("candidate_option_ids"), {TEXT("submit_parameterized_payload")}) &&
        (bMelee ? ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("attacking_model"), TEXT("target_unit")}) :
            ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("attacking_model"), TEXT("weapon_instance"), TEXT("target_unit")})) &&
        ExactStrings(Constraints, TEXT("placement_kinds"), {});
}

bool PairOpportunity(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    if (Options.Num() != 2) { return false; }
    // The finite reader already checked each option object and its unique ID.
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    const auto A = Options[0]->AsObject();
    const auto B = Options[1]->AsObject();
    FString First, Second;
    if (!String(A, TEXT("option_id"), First) || First.TrimStartAndEnd().IsEmpty() ||
        !String(B, TEXT("option_id"), Second) || Second.TrimStartAndEnd().IsEmpty() || Exact(First, Second) ||
        !IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("opportunity_window")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {}) || !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_option")}) ||
        !ExactStrings(Constraints, TEXT("candidate_option_ids"), {*First, *Second}) ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    if (!IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) ||
        !IsString(Variant, TEXT("interaction_kind"), TEXT("opportunity_window")) || !Null(Variant, TEXT("proposal_schema_ref")) ||
        !ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_option")})) { return false; }
    return true;
}

TOptional<FLiveCoreRollOffer> FightDieOffer(const FInitialRollKind& Kind, const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor)
{
    if (!Exact(Actor, &Kind == &FightSaveKind ? TEXT("player-a") : TEXT("player-b")) || !IsString(Projection, TEXT("game_id"), *GameId) ||
        !IsString(Projection, TEXT("viewer_player_id"), *Actor) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !IsString(Pending, TEXT("actor_id"), *Actor) || !PairOpportunity(Pending, Options) ||
        !Models || Models->Values.Num() != 2) { return {}; }
    auto Result = RerollOffer(Kind, Projection, Pending, Options, GameId, Actor);
    FString Model;
    if (!Result.IsSet() || !SafeId(Result->UnitId) || !SinglePlacedModel(Models, Result->UnitId, Actor, Model))
    { return {}; }
    return Result;
}

// Core's modifier type is an integer. Keep the number token distinct from -1.0 or -1e0.
bool IsMinusOne(const TSharedPtr<FJsonObject>& Source, const TCHAR* Key)
{
    const auto Value = Field(Source, Key);
    FString Token;
    return Value && Value->Type == EJson::Number && Value->PreferStringRepresentation() &&
        Value->TryGetString(Token) && Exact(Token, TEXT("-1"));
}

bool FightHexId(const FString& Value)
{
    if (Value.Len() != 64) { return false; }
    for (TCHAR C : Value)
    {
        if (!(C >= TEXT('0') && C <= TEXT('9')) && !(C >= TEXT('a') && C <= TEXT('f'))) { return false; }
    }
    return true;
}

bool ScoringAlias(FString Id, const TCHAR* Prefix);

// Fight starts with an optional catalog ability. Actors can alternate while the turn stays with the charger.
TOptional<FLiveCoreFightStart> FightAbilityTarget(const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& GameId, const FString& Actor,
    const FString& Active, int64 Round, int32 TargetIndex)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    FLiveCoreFightStart Result;
    FString Hash;
    if (!String(Payload, TEXT("source_unit_instance_id"), Result.UnitId) || !SafeId(Result.UnitId) ||
        !String(Payload, TEXT("ability_name"), Result.Ability) || !Exact(Result.Ability, TEXT("Terror of Khorne")) ||
        !String(Payload, TEXT("rule_ir_hash"), Hash) || !FightHexId(Hash)) { return {}; }

    const FString Rule = TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors");
    const TCHAR* Selection = TEXT("terror-01-target");
    const TCHAR* EffectId = TEXT("terror-02-battle-shock");
    const TCHAR* Submission = TEXT("catalog_selected_target_fight_start_effect");
    const auto MatchesAbility = [&](const TSharedPtr<FJsonObject>& Source)
    {
        return IsString(Source, TEXT("catalog_record_id"), *(Rule + TEXT(":rule"))) &&
            IsString(Source, TEXT("ability_id"), *(Rule + TEXT(":terror-of-khorne"))) &&
            IsString(Source, TEXT("ability_name"), *Result.Ability) &&
            IsString(Source, TEXT("selection_clause_id"), Selection) &&
            IsString(Source, TEXT("source_unit_instance_id"), *Result.UnitId) && Null(Source, TEXT("source_model_instance_id"));
    };
    const auto Turn = [&](const TSharedPtr<FJsonObject>& Source)
    {
        return IsString(Source, TEXT("game_id"), *GameId) && IsString(Source, TEXT("phase"), TEXT("fight")) &&
            MatchesInteger(Source, TEXT("battle_round"), Round) && IsString(Source, TEXT("player_id"), *Actor) &&
            IsString(Source, TEXT("active_player_id"), *Active);
    };
    const auto Clause = Object(Payload, TEXT("selection_clause"));
    const FString SelectionHash = OfferDigest(Clause);
    const auto Common = [&](const TSharedPtr<FJsonObject>& Source)
    {
        bool bOptional = false;
        return MatchesAbility(Source) && Turn(Source) && IsString(Source, TEXT("source_rule_id"), *Rule) &&
            IsString(Source, TEXT("rule_ir_hash"), *Hash) && IsString(Source, TEXT("hook_id"), TEXT("catalog-ir:selected-target-effect")) &&
            IsString(Source, TEXT("submission_kind"), Submission) && ExactStrings(Source, TEXT("effect_clause_ids"), {EffectId}) &&
            Boolean(Source, TEXT("optional"), bOptional) && bOptional && !SelectionHash.IsEmpty() &&
            Exact(OfferDigest(Object(Source, TEXT("selection_clause"))), SelectionHash);
    };
    const auto OnlyObject = [](const TSharedPtr<FJsonObject>& Source, const TCHAR* Key) -> TSharedPtr<FJsonObject>
    {
        const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
        return Array(Source, Key, List) && List->Num() == 1 && (*List)[0]->Type == EJson::Object ? (*List)[0]->AsObject() : nullptr;
    };
    const TArray<TSharedPtr<FJsonValue>>* Mappings = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Targets = nullptr;
    if (!Common(Payload) || Payload->Values.Num() != 20 || !IsString(Clause, TEXT("clause_id"), Selection) ||
        !IsString(Object(Clause, TEXT("target")), TEXT("kind"), TEXT("enemy_unit")) ||
        !Array(Payload, TEXT("available_catalog_selected_target_options"), Mappings) ||
        !Array(Payload, TEXT("available_target_unit_instance_ids"), Targets) ||
        Mappings->Num() != Options.Num() - 1 || Mappings->Num() != Targets->Num() ||
        !Mappings->IsValidIndex(TargetIndex) || (*Mappings)[TargetIndex]->Type != EJson::Object ||
        (*Targets)[TargetIndex]->Type != EJson::String) { return {}; }
    const auto Mapping = (*Mappings)[TargetIndex]->AsObject();
    FString SelectId;
    if (!String(Mapping, TEXT("option_id"), SelectId) || SelectId.TrimStartAndEnd().IsEmpty() ||
        !String(Mapping, TEXT("target_unit_instance_id"), Result.TargetId) ||
        Mapping->Values.Num() != 2 || !SafeId(Result.TargetId) || Exact(Result.TargetId, Result.UnitId) ||
        !Exact((*Targets)[TargetIndex]->AsString(), Result.TargetId)) { return {}; }
    TSharedPtr<FJsonObject> Use, Pass;
    for (const auto& Row : Options)
    {
        if (Row->Type != EJson::Object) { return {}; }
        const auto Option = Row->AsObject();
        if (IsString(Option, TEXT("option_id"), *SelectId)) { Use = Option; }
        else if (IsString(Option, TEXT("label"), TEXT("Do not use this ability"))) { Pass = Option; }
    }
    if (!String(Pass, TEXT("option_id"), Result.DeclineId) || Result.DeclineId.TrimStartAndEnd().IsEmpty()) { return {}; }
    const auto Choice = Object(Use, TEXT("payload"));
    const auto Decline = Object(Pass, TEXT("payload"));
    const auto Record = OnlyObject(Choice, TEXT("generic_rule_effect_records"));
    bool bUse = false, bPass = false;
    const auto Expiration = Object(Record, TEXT("expiration"));
    if (!IsString(Use, TEXT("option_id"), *SelectId) || !IsString(Use, TEXT("label"), *(TEXT("Select ") + Result.TargetId)) ||
        !IsString(Pass, TEXT("label"), TEXT("Do not use this ability")) || !Common(Choice) || !Common(Decline) ||
        Choice->Values.Num() != 21 || Decline->Values.Num() != 21 ||
        !Boolean(Decline, TEXT("use_ability"), bPass) || bPass || !Null(Decline, TEXT("selected_catalog_target_effect")) ||
        !ExactStrings(Decline, TEXT("generic_rule_effect_records"), {}) ||
        !Boolean(Choice, TEXT("use_ability"), bUse) || !bUse ||
        !Exact(OfferDigest(Mapping), OfferDigest(Object(Choice, TEXT("selected_catalog_target_effect")))) ||
        !MatchesAbility(Record) || Record->Values.Num() != 17 || Field(Record, TEXT("immediate_effect_condition")) ||
        !IsString(Record, TEXT("owner_player_id"), *Actor) ||
        !IsString(Expiration, TEXT("expiration_kind"), TEXT("end_phase")) || !MatchesInteger(Expiration, TEXT("battle_round"), Round) ||
        !IsString(Expiration, TEXT("phase"), TEXT("fight")) || !IsString(Expiration, TEXT("player_id"), *Active) ||
        !IsString(Record, TEXT("source_rule_id"), *Rule) || !IsString(Record, TEXT("started_phase"), TEXT("fight")) ||
        !MatchesInteger(Record, TEXT("started_battle_round"), Round) || !IsString(Record, TEXT("effect_clause_id"), EffectId) ||
        !MatchesInteger(Record, TEXT("effect_index"), 0) || !IsString(Record, TEXT("selected_target_unit_instance_id"), *Result.TargetId) ||
        !ExactStrings(Record, TEXT("target_unit_instance_ids"), {*Result.TargetId}) ||
        !IsString(Record, TEXT("immediate_effect_kind"), TEXT("force_battle_shock_test"))) { return {}; }

    const auto Detail = Object(Record, TEXT("effect_payload"));
    const auto Binding = Object(Detail, TEXT("catalog_selected_target"));
    const auto Context = Object(Detail, TEXT("context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Effect = Object(Detail, TEXT("effect"));
    const auto EffectTarget = Object(Detail, TEXT("target"));
    FString TimingId;
    bool bPersist = false;
    if (!IsString(Detail, TEXT("effect_kind"), TEXT("generic_rule_execution")) ||
        !Null(Detail, TEXT("duration")) || !ExactStrings(Detail, TEXT("conditions"), {}) ||
        !IsString(EffectTarget, TEXT("kind"), TEXT("selected_target")) || !ExactStrings(EffectTarget, TEXT("parameters"), {}) ||
        !IsString(Binding, TEXT("hook_id"), TEXT("catalog-ir:selected-target-effect")) ||
        Field(Binding, TEXT("attack_sequence_completed_event_id")) || Binding->Values.Num() != 10 ||
        !String(Context, TEXT("timing_window_id"), TimingId) || !TimingId.RemoveFromStart(TEXT("view-window-"), ESearchCase::CaseSensitive) ||
        !FightHexId(TimingId) || !Null(Context, TEXT("target_player_id")) ||
        !Boolean(Context, TEXT("record_persisting_effects"), bPersist) || bPersist ||
        !IsString(Detail, TEXT("rule_id"), *(Rule + TEXT(":rule"))) || !IsString(Detail, TEXT("source_id"), *Rule) ||
        !IsString(Detail, TEXT("rule_ir_hash"), *Hash) || !IsString(Detail, TEXT("clause_id"), EffectId) ||
        !MatchesInteger(Detail, TEXT("effect_index"), 0) || !ExactStrings(Detail, TEXT("target_unit_instance_ids"), {*Result.TargetId}) ||
        !MatchesAbility(Binding) || !IsString(Binding, TEXT("selected_target_unit_instance_id"), *Result.TargetId) ||
        !IsString(Binding, TEXT("submission_kind"), Submission) || !Null(Binding, TEXT("attack_sequence_id")) ||
        !Turn(Context) || !IsString(Context, TEXT("source_unit_instance_id"), *Result.UnitId) || !Null(Context, TEXT("source_model_instance_id")) ||
        !ExactStrings(Context, TEXT("target_unit_instance_ids"), {*Result.TargetId}) ||
        !IsString(Trigger, TEXT("selected_target_unit_instance_id"), *Result.TargetId) ||
        !ExactStrings(Trigger, TEXT("selected_target_unit_instance_ids"), {*Result.TargetId}) ||
        !IsString(Trigger, TEXT("catalog_record_id"), *(Rule + TEXT(":rule"))) || !IsString(Trigger, TEXT("selection_clause_id"), Selection) ||
        !IsString(Trigger, TEXT("submission_kind"), Submission) ||
        !IsString(Effect, TEXT("kind"), TEXT("set_contextual_status"))) { return {}; }
    const auto Parameter = [](const TSharedPtr<FJsonObject>& Source, const TCHAR* Name) -> TSharedPtr<FJsonObject>
    {
        const TArray<TSharedPtr<FJsonValue>>* Parameters = nullptr;
        if (!Array(Source, TEXT("parameters"), Parameters)) { return {}; }
        TSharedPtr<FJsonObject> Match;
        for (const auto& Value : *Parameters)
        {
            if (Value->Type != EJson::Object) { return {}; }
            const auto Item = Value->AsObject();
            if (!IsString(Item, TEXT("key"), Name)) { continue; }
            if (Match) { return {}; }
            Match = Item;
        }
        return Match;
    };
    const auto Timing = Object(Clause, TEXT("trigger"));
    bool bRequired = false, bOptionalTiming = false;
    const TArray<TSharedPtr<FJsonValue>>* Parameters = nullptr;
    if (!IsString(Timing, TEXT("kind"), TEXT("timing_window")) ||
        !Array(Timing, TEXT("parameters"), Parameters) || Parameters->Num() != 4 ||
        !Null(Parameter(Timing, TEXT("owner")), TEXT("value")) ||
        !Boolean(Parameter(Timing, TEXT("optional")), TEXT("value"), bOptionalTiming) || !bOptionalTiming ||
        !IsString(Parameter(Object(Clause, TEXT("target")), TEXT("allegiance")), TEXT("value"), TEXT("enemy")) ||
        !IsString(Parameter(Timing, TEXT("edge")), TEXT("value"), TEXT("start")) ||
        !IsString(Parameter(Timing, TEXT("phase")), TEXT("value"), TEXT("fight")) ||
        !Array(Effect, TEXT("parameters"), Parameters) || Parameters->Num() != 7 ||
        !IsString(Parameter(Effect, TEXT("reason")), TEXT("value"), TEXT("forced_by_ability")) ||
        !IsString(Parameter(Effect, TEXT("rules_context")), TEXT("value"), TEXT("battle_shock")) ||
        !IsString(Parameter(Effect, TEXT("target_scope")), TEXT("value"), TEXT("selected_unit")) ||
        !IsString(Parameter(Effect, TEXT("selected_target_unit_instance_id")), TEXT("value"), *Result.TargetId) ||
        !IsString(Parameter(Effect, TEXT("status")), TEXT("value"), TEXT("force_battle_shock_test")) ||
        !Boolean(Parameter(Effect, TEXT("required")), TEXT("value"), bRequired) || !bRequired ||
        !IsMinusOne(Parameter(Effect, TEXT("roll_modifier")), TEXT("value"))) { return {}; }
    Result.Window = TimingId;
    Result.SelectId = SelectId;
    Result.Modifier = -1;
    return Result;
}


// Core 49.4 issues a target-specific catalog option and one shared decline.
// Only compare these forms. The command always carries the issued ID.
bool MatchesTerrorIds(const FLiveCoreFightStart& Offer)
{
    const FString Catalog = TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule");
    const FString Prefix = TEXT("catalog-ir:selected-target:") + Catalog + TEXT(":") + Offer.UnitId +
        TEXT(":model:unit:terror-01-target:target:");
    return Exact(Offer.SelectId, Prefix + Offer.TargetId) && (Offer.SecondTargetId.IsEmpty() ? Offer.SecondSelectId.IsEmpty() :
        Exact(Offer.SecondSelectId, Prefix + Offer.SecondTargetId)) &&
        Exact(Offer.DeclineId, TEXT("catalog-ir:selected-target-effect:") + Catalog + TEXT(":decline"));
}

TOptional<FLiveCoreFightStart> FightAbility(const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& GameId, const FString& Actor,
    const FString& Active, int64 Round)
{
    if (Options.Num() != 2 && Options.Num() != 3) { return {}; }
    auto First = FightAbilityTarget(Pending, Options, GameId, Actor, Active, Round, 0);
    if (!First) { return {}; }
    if (Options.Num() == 2) { return First; }
    auto Second = FightAbilityTarget(Pending, Options, GameId, Actor, Active, Round, 1);
    if (!Second || Exact(First->TargetId, Second->TargetId) || !Exact(First->Window, Second->Window) ||
        !Exact(First->DeclineId, Second->DeclineId)) { return {}; }
    if (First->TargetId.Compare(Second->TargetId, ESearchCase::CaseSensitive) > 0) { Swap(First, Second); }
    First->SecondTargetId = Second->TargetId;
    First->SecondSelectId = Second->SelectId;
    if (!MatchesTerrorIds(*First)) { return {}; }
    return First;
}

TOptional<FLiveCoreFightStart> FightStartOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor,
    const FLiveCoreState* PairView = nullptr)
{
    int64 Round = 0;
    FString Active, Id;
    if (!Models || Options.Num() != (PairView ? 3 : 2) || GameId.IsEmpty() || !KnownPlayer(Actor) ||
        !IsString(Projection, TEXT("game_id"), *GameId) || !IsString(Projection, TEXT("viewer_player_id"), *Actor) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !String(Projection, TEXT("active_player_id"), Active) || !KnownPlayer(Active) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !String(Pending, TEXT("request_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
        !IsString(Pending, TEXT("actor_id"), *Actor) || (!PairView && !PairOpportunity(Pending, Options))) { return {}; }
    auto Result = FightAbility(Pending, Options, GameId, Actor, Active, Round);
    if (!Result.IsSet()) { return {}; }
    const FString Enemy = Exact(Actor, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    if (!PairView)
    {
        FString SourceModel, TargetModel;
        if (!SinglePlacedModel(Models, Result->UnitId, Actor, SourceModel) ||
            !SinglePlacedModel(Models, Result->TargetId, Enemy, TargetModel)) { return {}; }
    }
    else
    {
        const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
        // The option names a rules unit. A squad has several rows and an
        // attached unit has distinct physical components. Do not use the
        // ordinary-unit inspector grouping to decide which may be targeted.
        const auto Present = [&](const FString& Unit, const FString& Owner)
        {
            bool bLiving = false;
            for (const auto& Pair : Models->Values)
            {
                const auto Row = Pair.Value->AsObject();
                const bool bRules = IsString(Row, TEXT("rules_unit_instance_id"), *Unit);
                const bool bPhysical = IsString(Row, TEXT("unit_instance_id"), *Unit);
                if (!bRules && !bPhysical) { continue; }
                if (!bRules || !IsString(Row, TEXT("owner_player_id"), *Owner)) { return false; }
                if (IsString(Row, TEXT("state"), TEXT("destroyed")) || IsString(Row, TEXT("state"), TEXT("removed")))
                { continue; }
                if (!MatchesUnitLocation(Row, ELiveCoreUnitLocation::Battlefield, FString())) { return false; }
                const auto* Token = PairView->Models.FindByPredicate([&](const FLiveCoreModel& Model)
                { return IsString(Row, TEXT("model_instance_id"), *Model.Id) && Exact(Model.OwnerPlayerId, Owner); });
                if (!Token) { return false; }
                // Wounds come from the visible physical unit and model cards.
                bLiving |= Token->Wounds.IsSet();
            }
            return bLiving;
        };
        if (!IsString(Pending, TEXT("decision_type"), TEXT("select_faction_rule_fight_phase_start_option")) ||
            Pending->Values.Num() != 8 || !ScoringAlias(Id, TEXT("view-request-")) ||
            !IsString(Board, TEXT("request_id"), *Id) || !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
            !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) ||
            !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
            !Present(Result->UnitId, Actor) || !Present(Result->TargetId, Enemy) ||
            !Present(Result->SecondTargetId, Enemy)) { return {}; }
        Result->GameId = GameId;
        Result->Viewer = Actor;
        Result->RequestId = Id;
        Result->Revision = PairView->ProjectionRevision;
    }

    if (Round == 1 && Exact(Actor, TEXT("player-b")) && Exact(Active, Actor))
    { Result->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending); }
    return Result;
}

// Annotate only the acting viewer's finite offer. Core supplies the selected
// model and enemy. The catalog reports only the base CP price.
// Compare each issued ID to Core 49.4's target and effect fields. Always
// send the original ID. The user can distinguish two identically named actions.
FString ImpactOptionId(const FString& Unit, const FString& Target, const FString& Model)
{
    return TEXT("use-stratagem:crushing-impact:target:") + Unit + TEXT(":effect:enemy:") +
        Target + TEXT(":model:") + Model;
}

TOptional<FLiveCoreImpact> ImpactOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor,
    const FLiveCoreState* PairView = nullptr)
{
    const auto HasId = [](const TSharedPtr<FJsonObject>& Source, const TCHAR* Key)
    {
        FString Id;
        return String(Source, Key, Id) && !Id.TrimStartAndEnd().IsEmpty();
    };
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const TCHAR* TriggerKind = TEXT("after_unit_ends_charge_move");
    int64 Round = 0;
    bool bFinite = false;
    FLiveCoreImpact Result;
    if (!Models || Options.Num() != (PairView ? 3 : 2) || GameId.IsEmpty() || !KnownPlayer(Actor) ||
        !IsString(Projection, TEXT("game_id"), *GameId) || !IsString(Projection, TEXT("viewer_player_id"), *Actor) ||
        !IsString(Pending, TEXT("actor_id"), *Actor) || !IsString(Pending, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("charge")) ||
        !IsString(Projection, TEXT("active_player_id"), *Actor) || !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !HasId(Pending, TEXT("request_id")) || !HasId(Payload, TEXT("timing_participant_id")) ||
        !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite || Payload->Values.Num() != 3 ||
        !IsString(Context, TEXT("game_id"), *GameId) || !IsString(Context, TEXT("phase"), TEXT("charge")) ||
        !MatchesInteger(Context, TEXT("battle_round"), Round) || !IsString(Context, TEXT("player_id"), *Actor) ||
        !IsString(Context, TEXT("active_player_id"), *Actor) || !IsString(Context, TEXT("trigger_kind"), TriggerKind) ||
        !HasId(Context, TEXT("timing_window_id")) || Context->Values.Num() != 8 ||
        !HasId(Trigger, TEXT("trigger_event_id")) || !String(Trigger, TEXT("triggering_unit_instance_id"), Result.UnitId) ||
        Result.UnitId.TrimStartAndEnd().IsEmpty()) { return {}; }

    const TCHAR* Pass = TEXT("decline_stratagem_window");
    if (!PairView && !PairOpportunity(Pending, Options)) { return {}; }
    TSharedPtr<FJsonObject> Decline;
    TArray<TSharedPtr<FJsonObject>> Uses;
    for (const auto& Option : Options)
    {
        const auto Item = Option->AsObject();
        if (IsString(Item, TEXT("option_id"), Pass)) { Decline = Item; }
        else { Uses.Add(Item); }
    }
    const auto DeclinePayload = Object(Decline, TEXT("payload"));
    if (!IsString(Decline, TEXT("label"), TEXT("Decline Stratagem Window")) ||
        !IsString(DeclinePayload, TEXT("submission_kind"), Pass) || DeclinePayload->Values.Num() != 1 ||
        Uses.Num() != (PairView ? 2 : 1)) { return {}; }
    const auto ReadUse = [&](const TSharedPtr<FJsonObject>& Use, FLiveCoreImpact& Item)
    {
        const auto Choice = Object(Use, TEXT("payload"));
        const auto Binding = Object(Choice, TEXT("target_binding"));
        const auto Selection = Object(Choice, TEXT("effect_selection"));
        if (!IsString(Use, TEXT("label"), TEXT("Crushing Impact")) ||
            !IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) || Choice->Values.Num() != 5 ||
            !Exact(OfferDigest(Object(Choice, TEXT("context"))), OfferDigest(Context)) ||
            !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) || !IsString(Binding, TEXT("target_player_id"), *Actor) ||
            !IsString(Binding, TEXT("target_unit_instance_id"), *Item.UnitId) || Binding->Values.Num() != 3 ||
            !String(Selection, TEXT("enemy_target_unit_instance_id"), Item.TargetId) || Item.TargetId.TrimStartAndEnd().IsEmpty() ||
            !String(Selection, TEXT("model_instance_id"), Item.ModelId) || Item.ModelId.TrimStartAndEnd().IsEmpty() ||
            Selection->Values.Num() != 2 || Exact(Item.UnitId, Item.TargetId)) { return false; }
        const auto Catalog = Object(Choice, TEXT("catalog_record"));
        const auto Definition = Object(Catalog, TEXT("definition"));
        const auto Timing = Object(Definition, TEXT("timing"));
        const auto Spec = Object(Definition, TEXT("target_spec"));
        bool bDisabled = true, bEnumerable = false;
        int64 Cost = 0;
        if (!HasId(Catalog, TEXT("record_id")) || !IsString(Catalog, TEXT("availability_kind"), TEXT("core")) ||
            !Null(Catalog, TEXT("detachment_id")) || !Boolean(Catalog, TEXT("disabled"), bDisabled) || bDisabled ||
            !IsString(Definition, TEXT("stratagem_id"), TEXT("crushing-impact")) ||
            !IsString(Definition, TEXT("handler_id"), TEXT("core:crushing-impact")) ||
            !IsString(Definition, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:crushing-impact")) ||
            !IsString(Definition, TEXT("name"), TEXT("Crushing Impact")) || !Null(Definition, TEXT("effect_payload")) ||
            !IsString(Timing, TEXT("trigger_kind"), TriggerKind) || !IsString(Timing, TEXT("phase"), TEXT("charge")) ||
            !Null(Timing, TEXT("timing_window_id")) || !IsString(Spec, TEXT("target_kind"), TEXT("friendly_unit")) ||
            !IsString(Spec, TEXT("target_policy_id"), TEXT("crushing_impact_unit")) ||
            !Boolean(Spec, TEXT("enumerable"), bEnumerable) || !bEnumerable ||
            !Revision(Definition, TEXT("command_point_cost"), Cost) || Cost > MAX_int32) { return false; }
        Item.Cost = static_cast<int32>(Cost);
        if (!PairView) { return true; }
        FString Record;
        return Item.Cost == 1 && SafeId(Item.TargetId) && SafeId(Item.ModelId) &&
            String(Catalog, TEXT("record_id"), Record) && ScoringAlias(Record, TEXT("view-record-")) &&
            String(Use, TEXT("option_id"), Item.OptionId) &&
            Exact(Item.OptionId, ImpactOptionId(Item.UnitId, Item.TargetId, Item.ModelId));
    };
    if (!ReadUse(Uses[0], Result)) { return {}; }
    const FString Enemy = Exact(Actor, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    if (!PairView)
    {
        if (Trigger->Values.Num() != 2 && (Trigger->Values.Num() != 3 ||
            !ExactStrings(Trigger, TEXT("engaged_enemy_unit_instance_ids"), {*Result.TargetId}))) { return {}; }
        FString SourceModel, EnemyModel;
        if (!SinglePlacedModel(Models, Result.UnitId, Actor, SourceModel) || !Exact(SourceModel, Result.ModelId) ||
            !SinglePlacedModel(Models, Result.TargetId, Enemy, EnemyModel)) { return {}; }
        return Result;
    }

    FLiveCoreImpact Second;
    Second.UnitId = Result.UnitId;
    const auto RecordDigest = [&](int32 Index)
    { return OfferDigest(Object(Object(Uses[Index], TEXT("payload")), TEXT("catalog_record"))); };
    const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    FString Event, Window, Participant;
    if (!ReadUse(Uses[1], Second) || !Exact(Second.ModelId, Result.ModelId) || !SafeId(Result.UnitId) ||
        Exact(Second.TargetId, Result.TargetId) || RecordDigest(0).IsEmpty() || !Exact(RecordDigest(0), RecordDigest(1)) ||
        !ScoringAlias(PairView->RequestId, TEXT("view-request-")) ||
        !String(Trigger, TEXT("trigger_event_id"), Event) || !ScoringAlias(Event, TEXT("view-event-")) ||
        !String(Context, TEXT("timing_window_id"), Window) || !ScoringAlias(Window, TEXT("view-window-")) ||
        !String(Payload, TEXT("timing_participant_id"), Participant) || !ScoringAlias(Participant, TEXT("view-derived-")) ||
        !IsString(Board, TEXT("request_id"), *PairView->RequestId) ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) ||
        !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}))
    { return {}; }
    // PlacedUnitId already binds the public owner, model and unit display inventories.
    const auto HasModel = [&](const FString& Unit, const FString& Owner, const FString& Id)
    {
        return PairView->Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        {
            // InspectorWounds requires positive remaining wounds on placed models.
            return Model.Wounds.IsSet() && Exact(Model.PlacedUnitId, Unit) &&
                Exact(Model.OwnerPlayerId, Owner) && (Id.IsEmpty() || Exact(Model.Id, Id));
        });
    };
    if (!HasModel(Result.UnitId, Actor, Result.ModelId) || !HasModel(Result.TargetId, Enemy, {}) ||
        !HasModel(Second.TargetId, Enemy, {})) { return {}; }
    if (Result.TargetId.Compare(Second.TargetId, ESearchCase::CaseSensitive) > 0) { Swap(Result, Second); }
    if (Trigger->Values.Num() != 2 && (Trigger->Values.Num() != 3 ||
        !ExactStrings(Trigger, TEXT("engaged_enemy_unit_instance_ids"), {*Result.TargetId, *Second.TargetId}))) { return {}; }
    Result.SecondOptionId = Second.OptionId;
    Result.SecondTargetId = Second.TargetId;
    Result.Viewer = Actor;
    Result.GameId = GameId;
    Result.RequestId = PairView->RequestId;
    Result.Revision = PairView->ProjectionRevision;
    return Result;
}

// Preview the single ordinary Fight offer. Core supplies the step, band, type
// and eligibility. Only the option payload identifies the unit on the board.
void BindFightActivation(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const TSharedPtr<FJsonObject>& Models,
    const FString& GameId, FLiveCoreState& State)
{
    const bool bRemaining = Exact(State.ViewerPlayerId, TEXT("player-a"));
    const TCHAR* Actor = bRemaining ? TEXT("player-a") : TEXT("player-b");
    const TCHAR* Opponent = bRemaining ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Band = bRemaining ? TEXT("remaining_combats") : TEXT("fights_first");
    // ReadProjection already verified the authenticated game and viewer, the
    // finite request and all model and option identities against this snapshot.
    if (Options.Num() != 1 || State.Options.Num() != 1 || Models->Values.Num() != 2 ||
        GameId.TrimStartAndEnd().IsEmpty() || State.RequestId.TrimStartAndEnd().IsEmpty() ||
        !Exact(State.ViewerPlayerId, Actor) || !IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) ||
        (bRemaining && !BothFightVehicles(Models)) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !MatchesInteger(Projection, TEXT("battle_round"), 1) || Pending->Values.Num() != 8 ||
        !IsString(Pending, TEXT("actor_id"), Actor) || !IsString(Pending, TEXT("decision_type"), TEXT("select_fight_activation"))) { return; }

    auto& Item = State.Options[0];
    const auto Request = Object(Pending, TEXT("payload"));
    const auto Option = Options[0]->AsObject();
    const auto Choice = Object(Option, TEXT("payload"));
    auto MatchesTurn = [&](const TSharedPtr<FJsonObject>& Context)
    {
        return IsString(Context, TEXT("game_id"), *GameId) && MatchesInteger(Context, TEXT("battle_round"), 1) &&
            IsString(Context, TEXT("phase"), TEXT("fight")) && IsString(Context, TEXT("active_player_id"), TEXT("player-b")) &&
            IsString(Context, TEXT("player_id"), Actor) && IsString(Context, TEXT("ordering_band"), Band);
    };
    const TArray<TSharedPtr<FJsonValue>> *Steps = nullptr, *Eligible = nullptr;
    bool bPass = false;
    FString UnitId;
    if (!MatchesTurn(Request) || Request->Values.Num() != 9 || !MatchesTurn(Choice) || Choice->Values.Num() != 10 ||
        !Boolean(Request, TEXT("eligible_pass_available"), bPass) || bPass ||
        !Array(Request, TEXT("step_states"), Steps) || Steps->Num() != 5 ||
        !Array(Request, TEXT("eligible_contexts"), Eligible) || Eligible->Num() != 1 || (*Eligible)[0]->Type != EJson::Object ||
        Option->Values.Num() != 3 || Item.Id.TrimStartAndEnd().IsEmpty() || Item.Label.TrimStartAndEnd().IsEmpty() ||
        !IsString(Choice, TEXT("submission_kind"), TEXT("select_fight_activation")) ||
        !IsString(Choice, TEXT("fight_type"), TEXT("normal")) || !String(Choice, TEXT("unit_instance_id"), UnitId) ||
        UnitId.TrimStartAndEnd().IsEmpty()) { return; }

    auto Step = [&](int32 Index, const TCHAR* Name, const TCHAR* Status)
    {
        const auto& Value = (*Steps)[Index];
        return Value->Type == EJson::Object && Value->AsObject()->Values.Num() == 2 &&
            IsString(Value->AsObject(), TEXT("step"), Name) && IsString(Value->AsObject(), TEXT("status"), Status);
    };
    if (!Step(0, TEXT("start"), TEXT("complete")) || !Step(1, TEXT("pile_in"), TEXT("complete")) ||
        !Step(2, TEXT("fight"), TEXT("active")) || !Step(3, TEXT("consolidate"), TEXT("pending")) ||
        !Step(4, TEXT("end"), TEXT("pending"))) { return; }

    const auto Context = (*Eligible)[0]->AsObject();
    const bool bReasonsMatch = bRemaining
        ? ExactStrings(Context, TEXT("eligibility_reasons"),
            {TEXT("engaged_at_fight_step_start"), TEXT("currently_engaged")})
        : ExactStrings(Context, TEXT("eligibility_reasons"),
            {TEXT("charged_this_turn"), TEXT("engaged_at_fight_step_start"), TEXT("currently_engaged")});
    double Distance = 0;
    if (Context->Values.Num() != 7 || !IsString(Context, TEXT("player_id"), Actor) ||
        !IsString(Context, TEXT("unit_instance_id"), *UnitId) || !MatchesInteger(Context, TEXT("battle_round"), 1) ||
        !IsString(Context, TEXT("ordering_band"), Band) ||
        !Number(Context, TEXT("closest_enemy_distance_inches"), Distance) || Distance < 0 ||
        !Boolean(Context, TEXT("more_than_pass_distance_from_all_enemies"), bPass) || bPass ||
        !bReasonsMatch ||
        !Exact(OfferDigest(Context), OfferDigest(Object(Choice, TEXT("eligibility_context"))))) { return; }

    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) || UI->Values.Num() != 9 ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("entity_selection")) || !IsString(UI, TEXT("submission_kind"), TEXT("finite")) ||
        !Null(UI, TEXT("proposal_kind")) || !ExactStrings(UI, TEXT("selected_entity_ids"), {}) ||
        !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_entities")}) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Selection")) || !Null(Hints, TEXT("decline_label")) || Hints->Values.Num() != 2 ||
        !ExactStrings(Constraints, TEXT("candidate_option_ids"), {*Item.Id}) || Constraints->Values.Num() != 12 ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("unit")}) || !ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1) ||
        !Null(Constraints, TEXT("exact_model_count")) || !Null(Constraints, TEXT("maximum_distance_in")) ||
        !Null(Constraints, TEXT("minimum_enemy_distance_in")) || !Null(Constraints, TEXT("must_preserve_coherency")) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")) || !Null(Constraints, TEXT("proposal_schema_ref")) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object) { return; }
    const auto Variant = (*Variants)[0]->AsObject();
    if (Variant->Values.Num() != 5 || !IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) ||
        !IsString(Variant, TEXT("interaction_kind"), TEXT("entity_selection")) || !Null(Variant, TEXT("proposal_schema_ref")) ||
        !IsString(Variant, TEXT("display_label"), TEXT("Confirm Selection")) ||
        !ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_entities")})) { return; }

    FString Member, EnemyUnit, EnemyModel;
    if (!SinglePlacedModel(Models, UnitId, Actor, Member)) { return; }
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        if (IsString(Row, TEXT("model_instance_id"), *Member)) { continue; }
        if (!String(Row, TEXT("unit_instance_id"), EnemyUnit) || EnemyUnit.TrimStartAndEnd().IsEmpty() ||
            !SinglePlacedModel(Models, EnemyUnit, Opponent, EnemyModel)) { return; }
    }
    auto& Focus = Item.OfferedUnit.Emplace();
    Focus.ModelIds.Add(Member);
    Focus.bRemainingCombat = bRemaining;
}

// Check the public phase-long modifier before describing either Berzerker Warband offer.
// The client never computes eligibility, applies the effect or adjusts CP.
bool WarbandRule(const TSharedPtr<FJsonObject>& Rule, const FString& Source, bool bResilience)
{
    const auto Only = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key) -> TSharedPtr<FJsonObject>
    {
        const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
        return Array(Parent, Key, Items) && Items->Num() == 1 && (*Items)[0]->Type == EJson::Object ?
            (*Items)[0]->AsObject() : nullptr;
    };
    const auto Clause = Only(Rule, TEXT("clauses"));
    const auto Timing = Object(Clause, TEXT("trigger"));
    const auto Target = Object(Clause, TEXT("target"));
    const auto Duration = Object(Clause, TEXT("duration"));
    const auto Effect = Only(Clause, TEXT("effects"));
    FString Hash, Description;
    if (!IsString(Rule, TEXT("source_id"), *Source) || !IsString(Rule, TEXT("rule_id"), *(Source + TEXT(":rule"))) ||
        !IsString(Rule, TEXT("schema_version"), TEXT("phase17c-rule-ir-v1")) ||
        !IsString(Rule, TEXT("parser_version"), bResilience ? TEXT("reviewed-berzerker-warband") : TEXT("reviewed-berzerker-warband-v995")) ||
        !String(Rule, TEXT("ir_hash"), Hash) || !FightHexId(Hash) || !String(Rule, TEXT("normalized_text"), Description) ||
        !ExactStrings(Rule, TEXT("diagnostics"), {}) || Rule->Values.Num() != 8 ||
        !IsString(Clause, TEXT("clause_id"), bResilience ? TEXT("incoming-attack-damage") : TEXT("melee-armor-penetration")) ||
        !IsString(Clause, TEXT("template_id"), TEXT("phase17c:characteristic-modifier")) ||
        !Null(Clause, TEXT("unsupported_reason")) || !ExactStrings(Clause, TEXT("diagnostics"), {}) ||
        !ExactStrings(Clause, TEXT("conditions"), {}) || Clause->Values.Num() != 10 ||
        !IsString(Timing, TEXT("kind"), bResilience ? TEXT("unit_selected") : TEXT("timing_window")) ||
        !ExactStrings(Timing, TEXT("parameters"), {}) ||
        !IsString(Target, TEXT("kind"), TEXT("this_unit")) || !ExactStrings(Target, TEXT("parameters"), {}) ||
        !IsString(Duration, TEXT("kind"), TEXT("until_timing_endpoint")) ||
        !IsString(Effect, TEXT("kind"), TEXT("modify_characteristic"))) { return false; }
    if (bResilience && !Exact(Description, TEXT("In the Fight phase after enemy targets are selected, the chosen defending ")
        TEXT("World Eaters unit reduces Damage by 1 for attacks allocated to its models until the end of the phase."))) { return false; }
    for (const auto& Part : {Clause, Timing, Target, Duration, Effect})
    {
        const auto Span = Object(Part, TEXT("source_span"));
        if ((Part != Clause && Part->Values.Num() != 3) || !IsString(Span, TEXT("text"), *Description) ||
            !MatchesInteger(Span, TEXT("start"), 0) || !MatchesInteger(Span, TEXT("end"), Description.Len())) { return false; }
    }

    // RuleIR serializes parameters in key order. Bind the key as well as its typed value.
    const auto Parameter = [](const TSharedPtr<FJsonValue>& Value, const TCHAR* Key, const TCHAR* Expected)
    {
        const auto Item = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        return IsString(Item, TEXT("key"), Key) && Item->Values.Num() == 2 &&
            (Expected ? IsString(Item, TEXT("value"), Expected) : IsMinusOne(Item, TEXT("value")));
    };
    const TArray<TSharedPtr<FJsonValue>> *End = nullptr, *Change = nullptr;
    if (!Array(Duration, TEXT("parameters"), End) || End->Num() != 2 ||
        !Parameter((*End)[0], TEXT("boundary"), TEXT("end")) || !Parameter((*End)[1], TEXT("endpoint"), TEXT("phase")) ||
        !Array(Effect, TEXT("parameters"), Change)) { return false; }
    if (bResilience)
    {
        if (Change->Num() != 4 || (*Change)[0]->Type != EJson::Object) { return false; }
        const auto Allocation = (*Change)[0]->AsObject();
        bool bAtAllocation = false;
        return IsString(Allocation, TEXT("key"), TEXT("apply_on_attack_allocation")) && Allocation->Values.Num() == 2 &&
            Boolean(Allocation, TEXT("value"), bAtAllocation) && bAtAllocation &&
            Parameter((*Change)[1], TEXT("attack_role"), TEXT("target")) &&
            Parameter((*Change)[2], TEXT("characteristic"), TEXT("damage")) &&
            Parameter((*Change)[3], TEXT("delta"), nullptr);
    }
    return Change->Num() == 3 &&
        Parameter((*Change)[0], TEXT("characteristic"), TEXT("armor_penetration")) &&
        Parameter((*Change)[1], TEXT("delta"), nullptr) && Parameter((*Change)[2], TEXT("weapon_scope"), TEXT("melee"));
}

bool WarbandCatalog(const TSharedPtr<FJsonObject>& Catalog, bool bResilience)
{
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto Timing = Object(Definition, TEXT("timing"));
    const auto Spec = Object(Definition, TEXT("target_spec"));
    const auto Effect = Object(Definition, TEXT("effect_payload"));
    const auto Policy = Object(Definition, TEXT("restriction_policy"));
    const auto Flag = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, bool Expected)
    {
        bool Value = false;
        return Boolean(Parent, Key, Value) && Value == Expected;
    };
    const FString Source = bResilience ? TEXT("40k.app:world-eaters:berzerker-warband:frenzied-resilience") :
        TEXT("40k.app:world-eaters:berzerker-warband:hack-and-slash");
    FString Record;
    // The viewer's record ID is opaque. The public source and rule IDs are stable.
    if (!String(Catalog, TEXT("record_id"), Record) || Record.TrimStartAndEnd().IsEmpty() ||
        !IsString(Definition, TEXT("source_id"), *Source) || !Effect || Effect->Values.Num() != 3 ||
        !WarbandRule(Object(Effect, TEXT("rule_ir")), Source, bResilience)) { return false; }
    if (bResilience)
    {
        if (!IsString(Definition, TEXT("name"), TEXT("Frenzied Resilience")) ||
            !IsString(Definition, TEXT("stratagem_id"), TEXT("000008431004")) ||
            !MatchesInteger(Definition, TEXT("command_point_cost"), 2) ||
            !IsString(Definition, TEXT("when_descriptor"), TEXT("Fight phase, after an enemy unit selects its targets.")) ||
            !IsString(Definition, TEXT("target_descriptor"), TEXT("One selected friendly World Eaters target unit.")) ||
            !IsString(Definition, TEXT("effect_descriptor"), TEXT("Attacks allocated to a model in that unit lose 1 Damage for this phase.")) ||
            !IsString(Timing, TEXT("trigger_kind"), TEXT("after_unit_selected_as_target")) ||
            !IsString(Effect, TEXT("target_required_trigger_context_list_key"), TEXT("selected_target_unit_instance_ids")) ||
            !ExactStrings(Effect, TEXT("required_trigger_context_keys"), {TEXT("selected_target_unit_instance_ids")})) { return false; }
    }
    else if (!IsString(Definition, TEXT("name"), TEXT("Hack and Slash")) ||
        !IsString(Definition, TEXT("stratagem_id"), TEXT("000008431003")) ||
        !MatchesInteger(Definition, TEXT("command_point_cost"), 1) ||
        !IsString(Definition, TEXT("when_descriptor"), TEXT("Fight phase.")) ||
        !IsString(Definition, TEXT("target_descriptor"), TEXT("One friendly World Eaters unit that made a Charge move this turn and has not been selected to fight this phase.")) ||
        !IsString(Definition, TEXT("effect_descriptor"), TEXT("Improve the unit's melee AP by 1 for this phase.")) ||
        !IsString(Timing, TEXT("trigger_kind"), TEXT("during_phase")) ||
        !Flag(Effect, TEXT("target_requires_charge_move_this_turn"), true) ||
        !Flag(Effect, TEXT("target_forbidden_if_selected_to_fight"), true)) { return false; }
    return Definition->Values.Num() == 15 &&
        IsString(Catalog, TEXT("availability_kind"), TEXT("detachment")) && Flag(Catalog, TEXT("disabled"), false) &&
        IsString(Catalog, TEXT("detachment_id"), TEXT("berzerker-warband")) && Catalog->Values.Num() == 5 &&
        IsString(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) && IsString(Definition, TEXT("category"), TEXT("battle_tactic")) &&
        IsString(Definition, TEXT("restrictions_descriptor"), TEXT("Berzerker Warband Stratagem.")) &&
        ExactStrings(Definition, TEXT("eligible_roll_types"), {}) && IsString(Timing, TEXT("phase"), TEXT("fight")) &&
        Null(Timing, TEXT("timing_window_id")) && Timing->Values.Num() == 3 &&
        IsString(Spec, TEXT("target_kind"), TEXT("friendly_unit")) && Flag(Spec, TEXT("enumerable"), true) &&
        IsString(Spec, TEXT("target_policy_id"), TEXT("canonical_friendly_rules_unit")) && Spec->Values.Num() == 8 &&
        ExactStrings(Spec, TEXT("required_faction_keywords"), {TEXT("WORLD EATERS")}) &&
        ExactStrings(Spec, TEXT("required_keywords"), {}) && ExactStrings(Spec, TEXT("required_keywords_any"), {}) &&
        ExactStrings(Spec, TEXT("excluded_keywords"), {}) && ExactStrings(Spec, TEXT("excluded_faction_keywords"), {}) &&
        Flag(Policy, TEXT("same_stratagem_per_phase"), true) && Flag(Policy, TEXT("same_unit_target_per_phase"), true) &&
        Flag(Policy, TEXT("allow_battle_shocked_targets"), false) && Flag(Policy, TEXT("once_per_battle"), false) &&
        Flag(Policy, TEXT("once_per_turn"), false) && Flag(Policy, TEXT("once_per_target_per_phase"), false) && Policy->Values.Num() == 6;
}

TOptional<FLiveCoreFightStratagem> FightStratagemOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    bool bFinite = false;
    FString Request, Window;
    const bool bResilience = IsString(Context, TEXT("trigger_kind"), TEXT("after_unit_selected_as_target"));
    if (!Models || Models->Values.Num() != 2 || GameId.IsEmpty() || !Exact(Actor, bResilience ? TEXT("player-a") : TEXT("player-b")) ||
        !IsString(Projection, TEXT("viewer_player_id"), *Actor) || !IsString(Projection, TEXT("game_id"), *GameId) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !IsString(Pending, TEXT("actor_id"), *Actor) || !IsString(Pending, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !String(Pending, TEXT("request_id"), Request) || Request.TrimStartAndEnd().IsEmpty() || !PairOpportunity(Pending, Options) ||
        !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite || Payload->Values.Num() != 2 ||
        !IsString(Context, TEXT("game_id"), *GameId) || !IsString(Context, TEXT("phase"), TEXT("fight")) ||
        !MatchesInteger(Context, TEXT("battle_round"), 1) || !IsString(Context, TEXT("player_id"), *Actor) ||
        !IsString(Context, TEXT("active_player_id"), TEXT("player-b")) ||
        !String(Context, TEXT("timing_window_id"), Window) || Window.TrimStartAndEnd().IsEmpty() || Context->Values.Num() != 8 ||
        !Trigger || Trigger->Values.Num() != 4) { return {}; }
    if (!bResilience && (!IsString(Context, TEXT("trigger_kind"), TEXT("during_phase")) ||
        !IsString(Trigger, TEXT("ordering_band"), TEXT("fights_first")) || !IsString(Trigger, TEXT("next_player_id"), *Actor) ||
        !ExactStrings(Trigger, TEXT("selected_to_fight_unit_instance_ids"), {}))) { return {}; }

    auto Decline = Options[0]->AsObject();
    auto Use = Options[1]->AsObject();
    const TCHAR* Pass = TEXT("decline_stratagem_window");
    if (IsString(Use, TEXT("option_id"), Pass)) { Swap(Use, Decline); }
    const auto DeclinePayload = Object(Decline, TEXT("payload"));
    const auto Choice = Object(Use, TEXT("payload"));
    const auto Binding = Object(Choice, TEXT("target_binding"));
    FLiveCoreFightStratagem Result;
    if (!IsString(Decline, TEXT("option_id"), Pass) || !IsString(Decline, TEXT("label"), TEXT("Decline Stratagem Window")) ||
        !IsString(DeclinePayload, TEXT("submission_kind"), Pass) || DeclinePayload->Values.Num() != 1 ||
        !IsString(Use, TEXT("label"), bResilience ? TEXT("Frenzied Resilience") : TEXT("Hack and Slash")) ||
        !IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) ||
        !Null(Choice, TEXT("effect_selection")) || Choice->Values.Num() != 5 ||
        !Exact(OfferDigest(Context), OfferDigest(Object(Choice, TEXT("context")))) ||
        !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) || !IsString(Binding, TEXT("target_player_id"), *Actor) ||
        !String(Binding, TEXT("target_unit_instance_id"), Result.UnitId) || !SafeId(Result.UnitId) || Binding->Values.Num() != 3 ||
        !ExactStrings(Trigger, bResilience ? TEXT("selected_target_unit_instance_ids") : TEXT("eligible_unit_instance_ids"), {*Result.UnitId}) ||
        !WarbandCatalog(Object(Choice, TEXT("catalog_record")), bResilience)) { return {}; }

    FString OwnModel, EnemyUnit, EnemyModel;
    if (!SinglePlacedModel(Models, Result.UnitId, Actor, OwnModel)) { return {}; }
    if (bResilience)
    {
        // Check the public option binding only. The command still copies the original, opaque option ID.
        FString UseId, Sequence;
        if (!String(Use, TEXT("option_id"), UseId) ||
            !UseId.RemoveFromStart(TEXT("use-stratagem:000008431004:target:"), ESearchCase::CaseSensitive) ||
            !Exact(UseId, Result.UnitId) ||
            !String(Trigger, TEXT("attack_sequence_id"), Sequence) || Sequence.TrimStartAndEnd().IsEmpty() ||
            !IsString(Trigger, TEXT("attacking_player_id"), TEXT("player-b")) ||
            !String(Trigger, TEXT("attacking_unit_instance_id"), Result.AttackerUnitId) ||
            !SafeId(Result.AttackerUnitId) || Exact(Result.AttackerUnitId, Result.UnitId) ||
            !SinglePlacedModel(Models, Result.AttackerUnitId, TEXT("player-b"), EnemyModel)) { return {}; }
        Result.bResilience = true;
        Result.Cost = 2;
        return Result;
    }
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        if (!IsString(Row, TEXT("model_instance_id"), *OwnModel) &&
            !String(Row, TEXT("unit_instance_id"), EnemyUnit)) { return {}; }
    }
    if (!SafeId(EnemyUnit) || Exact(EnemyUnit, Result.UnitId) ||
        !SinglePlacedModel(Models, EnemyUnit, TEXT("player-a"), EnemyModel)) { return {}; }
    Result.Cost = 1;
    return Result;
}

// Match the issued permission only. Core owns every modifier choice and its resolution.
bool ClarityPermission(const TSharedPtr<FJsonObject>& Rule, const FString& Source, const FString& Description)
{
    const auto Only = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key) -> TSharedPtr<FJsonObject>
    {
        const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
        return Array(Parent, Key, Items) && Items->Num() == 1 && (*Items)[0]->Type == EJson::Object ?
            (*Items)[0]->AsObject() : nullptr;
    };
    const auto Clause = Only(Rule, TEXT("clauses"));
    const auto Target = Object(Clause, TEXT("target"));
    const auto Duration = Object(Clause, TEXT("duration"));
    const auto Endpoint = Only(Duration, TEXT("parameters"));
    const auto Effect = Only(Clause, TEXT("effects"));
    FString Hash;
    if (!IsString(Rule, TEXT("source_id"), *Source) || !IsString(Rule, TEXT("rule_id"), *(Source + TEXT(":rule"))) ||
        !IsString(Rule, TEXT("schema_version"), TEXT("phase17c-rule-ir-v1")) ||
        !IsString(Rule, TEXT("parser_version"), TEXT("reviewed-september-2026-world-eaters-v1.3")) ||
        !String(Rule, TEXT("ir_hash"), Hash) || !FightHexId(Hash) || !IsString(Rule, TEXT("normalized_text"), *Description) ||
        !ExactStrings(Rule, TEXT("diagnostics"), {}) || Rule->Values.Num() != 8 ||
        !IsString(Clause, TEXT("clause_id"), TEXT("apoplectic-clarity")) || Clause->Values.Num() != 10 ||
        !IsString(Clause, TEXT("template_id"), TEXT("phase17c:grant-ability")) || !Null(Clause, TEXT("trigger")) ||
        !Null(Clause, TEXT("unsupported_reason")) || !ExactStrings(Clause, TEXT("diagnostics"), {}) ||
        !ExactStrings(Clause, TEXT("conditions"), {}) || !IsString(Target, TEXT("kind"), TEXT("friendly_unit")) ||
        !ExactStrings(Target, TEXT("parameters"), {}) || !IsString(Duration, TEXT("kind"), TEXT("until_timing_endpoint")) ||
        !IsString(Endpoint, TEXT("key"), TEXT("endpoint")) || !IsString(Endpoint, TEXT("value"), TEXT("phase")) ||
        Endpoint->Values.Num() != 2 || !IsString(Effect, TEXT("kind"), TEXT("grant_ability"))) { return false; }
    for (const auto& Part : {Clause, Target, Duration, Effect})
    {
        const auto Span = Object(Part, TEXT("source_span"));
        if ((Part != Clause && Part->Values.Num() != 3) || !IsString(Span, TEXT("text"), *Description) ||
            !MatchesInteger(Span, TEXT("start"), 0) || !MatchesInteger(Span, TEXT("end"), Description.Len()) ||
            Span->Values.Num() != 3) { return false; }
    }

    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Array(Effect, TEXT("parameters"), Items) || Items->Num() != 4) { return false; }
    const auto Parameter = [Items](int32 Index, const TCHAR* Key) -> TSharedPtr<FJsonObject>
    {
        const auto& Value = (*Items)[Index];
        const auto Item = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        return IsString(Item, TEXT("key"), Key) && Item->Values.Num() == 2 ? Item : nullptr;
    };
    return IsString(Parameter(0, TEXT("ability")), TEXT("value"), TEXT("modifier_ignore_permission")) &&
        IsString(Parameter(1, TEXT("attack_role")), TEXT("value"), TEXT("attacker")) &&
        ExactStrings(Parameter(2, TEXT("modifier_kinds")), TEXT("value"), {TEXT("ballistic_skill_characteristic"),
            TEXT("weapon_skill_characteristic"), TEXT("hit_roll"), TEXT("wound_roll")}) &&
        IsString(Parameter(3, TEXT("selection")), TEXT("value"), TEXT("any_or_all"));
}

bool ClarityCatalog(const TSharedPtr<FJsonObject>& Catalog, const TCHAR* TriggerKind)
{
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto Timing = Object(Definition, TEXT("timing"));
    const auto Spec = Object(Definition, TEXT("target_spec"));
    const auto Effect = Object(Definition, TEXT("effect_payload"));
    const auto Policy = Object(Definition, TEXT("restriction_policy"));
    const auto Flag = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, bool Expected)
    {
        bool Value = false;
        return Boolean(Parent, Key, Value) && Value == Expected;
    };
    const FString Source = TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:apoplectic-clarity");
    const FString Description = TEXT("The selected Daemon Vehicle may ignore BS, WS, Hit and Wound modifiers.");
    FString Record;
    return String(Catalog, TEXT("record_id"), Record) && !Record.TrimStartAndEnd().IsEmpty() &&
        IsString(Catalog, TEXT("availability_kind"), TEXT("detachment")) && Flag(Catalog, TEXT("disabled"), false) &&
        IsString(Catalog, TEXT("detachment_id"), TEXT("brazen-engines")) && Catalog->Values.Num() == 5 &&
        IsString(Definition, TEXT("name"), TEXT("Apoplectic Clarity")) && Definition->Values.Num() == 15 &&
        IsString(Definition, TEXT("stratagem_id"), TEXT("apoplectic-clarity")) && IsString(Definition, TEXT("source_id"), *Source) &&
        IsString(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) && IsString(Definition, TEXT("category"), TEXT("battle_tactic")) &&
        IsString(Definition, TEXT("when_descriptor"), TEXT("Your Shooting phase or either Fight phase, when selected to attack.")) &&
        IsString(Definition, TEXT("target_descriptor"), TEXT("The selected friendly Daemon Vehicle.")) &&
        IsString(Definition, TEXT("effect_descriptor"), *Description) &&
        IsString(Definition, TEXT("restrictions_descriptor"), TEXT("Brazen Engines Stratagem.")) &&
        MatchesInteger(Definition, TEXT("command_point_cost"), 1) && ExactStrings(Definition, TEXT("eligible_roll_types"), {}) &&
        IsString(Timing, TEXT("trigger_kind"), TriggerKind) && IsString(Timing, TEXT("phase"), TEXT("fight")) &&
        Null(Timing, TEXT("timing_window_id")) && Timing->Values.Num() == 3 &&
        IsString(Spec, TEXT("target_kind"), TEXT("friendly_unit")) && Flag(Spec, TEXT("enumerable"), true) &&
        IsString(Spec, TEXT("target_policy_id"), TEXT("selected_to_fight_unit")) && Spec->Values.Num() == 8 &&
        ExactStrings(Spec, TEXT("required_keywords"), {TEXT("DAEMON"), TEXT("VEHICLE")}) &&
        ExactStrings(Spec, TEXT("required_faction_keywords"), {}) && ExactStrings(Spec, TEXT("required_keywords_any"), {}) &&
        ExactStrings(Spec, TEXT("excluded_keywords"), {}) && ExactStrings(Spec, TEXT("excluded_faction_keywords"), {}) &&
        Flag(Policy, TEXT("same_stratagem_per_phase"), true) && Flag(Policy, TEXT("same_unit_target_per_phase"), true) &&
        Flag(Policy, TEXT("allow_battle_shocked_targets"), false) && Flag(Policy, TEXT("once_per_battle"), false) &&
        Flag(Policy, TEXT("once_per_turn"), false) && Flag(Policy, TEXT("once_per_target_per_phase"), false) && Policy->Values.Num() == 6 &&
        Effect && Effect->Values.Num() == 1 && ClarityPermission(Object(Effect, TEXT("rule_ir")), Source, Description);
}

TOptional<FLiveCoreFightStratagem> ClarityOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FString& GameId, const FString& Actor)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Activation = Object(Trigger, TEXT("activation_selection"));
    const TCHAR* TriggerKind = TEXT("just_after_friendly_unit_selected_to_fight");
    bool bFinite = false;
    FString Request, Window, PriorRequest, PriorResult;
    FLiveCoreFightStratagem Result;
    if (!IsString(Context, TEXT("trigger_kind"), TriggerKind) || !Models || Models->Values.Num() != 2 ||
        GameId.IsEmpty() || !Exact(Actor, TEXT("player-b")) || !IsString(Projection, TEXT("viewer_player_id"), *Actor) ||
        !IsString(Projection, TEXT("game_id"), *GameId) || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) || !Null(Projection, TEXT("pending_proposal")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !IsString(Projection, TEXT("active_player_id"), *Actor) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !IsString(Pending, TEXT("actor_id"), *Actor) || !IsString(Pending, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !String(Pending, TEXT("request_id"), Request) || Request.TrimStartAndEnd().IsEmpty() || !PairOpportunity(Pending, Options) ||
        !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite || Payload->Values.Num() != 2 ||
        !IsString(Context, TEXT("game_id"), *GameId) || !IsString(Context, TEXT("phase"), TEXT("fight")) ||
        !MatchesInteger(Context, TEXT("battle_round"), 1) || !IsString(Context, TEXT("player_id"), *Actor) ||
        !IsString(Context, TEXT("active_player_id"), *Actor) || Context->Values.Num() != 8 ||
        !String(Context, TEXT("timing_window_id"), Window) || Window.TrimStartAndEnd().IsEmpty()) { return {}; }

    if (!String(Activation, TEXT("unit_instance_id"), Result.UnitId) || !SafeId(Result.UnitId) || Activation->Values.Num() != 9 ||
        !IsString(Activation, TEXT("player_id"), *Actor) || !MatchesInteger(Activation, TEXT("battle_round"), 1) ||
        !IsString(Activation, TEXT("fight_type"), TEXT("normal")) || !Null(Activation, TEXT("interrupt_id")) ||
        !IsString(Activation, TEXT("ordering_band"), TEXT("fights_first")) ||
        !ExactStrings(Activation, TEXT("eligibility_reasons"), {TEXT("charged_this_turn"), TEXT("engaged_at_fight_step_start"),
            TEXT("currently_engaged")}) ||
        !String(Activation, TEXT("request_id"), PriorRequest) || !SafeId(PriorRequest) || Exact(PriorRequest, Request) ||
        !String(Activation, TEXT("result_id"), PriorResult) || !SafeId(PriorResult) ||
        Exact(PriorResult, PriorRequest) || Exact(PriorResult, Request) ||
        !IsString(Trigger, TEXT("selected_to_fight_unit_instance_id"), *Result.UnitId) ||
        !IsString(Trigger, TEXT("selected_unit_instance_id"), *Result.UnitId) || Trigger->Values.Num() != 3) { return {}; }

    auto Decline = Options[0]->AsObject();
    auto Use = Options[1]->AsObject();
    const TCHAR* Pass = TEXT("decline_stratagem_window");
    if (IsString(Use, TEXT("option_id"), Pass)) { Swap(Use, Decline); }
    const auto DeclinePayload = Object(Decline, TEXT("payload"));
    const auto Choice = Object(Use, TEXT("payload"));
    const auto Binding = Object(Choice, TEXT("target_binding"));
    if (!IsString(Decline, TEXT("option_id"), Pass) || !IsString(Decline, TEXT("label"), TEXT("Decline Stratagem Window")) ||
        !IsString(DeclinePayload, TEXT("submission_kind"), Pass) || DeclinePayload->Values.Num() != 1 ||
        !IsString(Use, TEXT("label"), TEXT("Apoplectic Clarity")) || !IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) ||
        !Null(Choice, TEXT("effect_selection")) || Choice->Values.Num() != 5 ||
        !Exact(OfferDigest(Context), OfferDigest(Object(Choice, TEXT("context")))) ||
        !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) || !IsString(Binding, TEXT("target_player_id"), *Actor) ||
        !IsString(Binding, TEXT("target_unit_instance_id"), *Result.UnitId) || Binding->Values.Num() != 3 ||
        !ClarityCatalog(Object(Choice, TEXT("catalog_record")), TriggerKind)) { return {}; }

    FString OwnModel, EnemyUnit, EnemyModel;
    if (!SinglePlacedModel(Models, Result.UnitId, Actor, OwnModel)) { return {}; }
    for (const auto& Pair : Models->Values)
    {
        if (!FStringView(*Pair.Key, Pair.Key.Len()).Equals(OwnModel, ESearchCase::CaseSensitive) &&
            !String(Pair.Value->AsObject(), TEXT("unit_instance_id"), EnemyUnit)) { return {}; }
    }
    if (!SafeId(EnemyUnit) || Exact(EnemyUnit, Result.UnitId) ||
        !SinglePlacedModel(Models, EnemyUnit, TEXT("player-a"), EnemyModel)) { return {}; }
    Result.Cost = 1;
    Result.bClarity = true;
    return Result;
}

bool ScoutSightWitness(const TSharedPtr<FJsonObject>& Candidate, const TSharedPtr<FJsonObject>& Witness,
    const FLiveCoreState& State, const FString& Enemy, bool bUnitFull)
{
    const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
    TArray<FString> Targets, Visible, Full, InRange, Seen;
    if (!Array(Witness, TEXT("model_records"), Records) || Records->Num() != 5 ||
        !StringIds(Witness, TEXT("target_model_ids"), Targets) || Targets.Num() != Records->Num() ||
        !StringIds(Witness, TEXT("visible_model_ids"), Visible) || Visible.IsEmpty() ||
        !StringIds(Witness, TEXT("fully_visible_model_ids"), Full) || bUnitFull != (Full.Num() == Targets.Num()) ||
        !StringIds(Candidate, TEXT("target_in_range_model_ids"), InRange) || InRange.IsEmpty() ||
        !StringIds(Candidate, TEXT("target_visible_model_ids"), Seen) || Seen.IsEmpty()) { return false; }
    int32 V = 0, F = 0;
    for (int32 I = 0; I < Targets.Num(); ++I)
    {
        if ((*Records)[I]->Type != EJson::Object) { return false; }
        const auto Record = (*Records)[I]->AsObject();
        const auto Evidence = Object(Record, TEXT("evidence"));
        bool bVisible = false, bFull = false, bEvidenceVisible = false, bEvidenceFull = false;
        const auto& Id = Targets[I];
        if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            { return Exact(Model.Id, Id) && Exact(Model.PlacedUnitId, Enemy); }) ||
            !IsString(Record, TEXT("target_model_id"), *Id) ||
            !Boolean(Record, TEXT("model_visible"), bVisible) || !Boolean(Record, TEXT("model_fully_visible"), bFull) ||
            !Boolean(Evidence, TEXT("model_visible"), bEvidenceVisible) || bVisible != bEvidenceVisible ||
            !Boolean(Evidence, TEXT("model_fully_visible"), bEvidenceFull) || bFull != bEvidenceFull ||
            (bVisible && (!Visible.IsValidIndex(V) || !Exact(Visible[V++], Id))) ||
            (bFull && (!bVisible || !Full.IsValidIndex(F) || !Exact(Full[F++], Id)))) { return false; }
    }
    // Core supplies independent range and visibility lists. Do not infer either from the other.
    const auto Subset = [](const TArray<FString>& Ids, const TArray<FString>& All)
    {
        for (const auto& Id : Ids)
        { if (!All.ContainsByPredicate([&](const FString& Other) { return Exact(Id, Other); })) { return false; } }
        return true;
    };
    return V == Visible.Num() && F == Full.Num() && Subset(Seen, Visible) && Subset(InRange, Targets);
}

// Bind the public line-of-sight record to the owner of this exact weapon copy.
// A partially visible model is still a valid target when Core offers it.
bool MatchesShotWitness(const TSharedPtr<FJsonObject>& Candidate, const FLiveCoreShootingOffer& Offer,
    const FLiveCoreShot& Shot, const FString& Ruleset, const FLiveCoreState& State)
{
    const auto Witness = Object(Candidate, TEXT("line_of_sight_witness"));
    const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
    bool bVisible = false, bFull = false;
    if (!IsString(Witness, TEXT("los_cache_key"), *Offer.VisibilityKey) ||
        !IsString(Witness, TEXT("ruleset_descriptor_hash"), *Ruleset) ||
        !IsString(Witness, TEXT("observer_model_id"), *Shot.AttackerModelId) ||
        !Boolean(Witness, TEXT("unit_visible"), bVisible) || !bVisible ||
        !Boolean(Witness, TEXT("unit_fully_visible"), bFull)) { return false; }
    if (Offer.UsesScoutRifles()) { return ScoutSightWitness(Candidate, Witness, State, Offer.TargetUnitId, bFull); }
    if (!ExactStrings(Witness, TEXT("target_model_ids"), {*Offer.TargetModelId}) ||
        !ExactStrings(Witness, TEXT("visible_model_ids"), {*Offer.TargetModelId}) ||
        !(bFull ? ExactStrings(Witness, TEXT("fully_visible_model_ids"), {*Offer.TargetModelId}) :
                  ExactStrings(Witness, TEXT("fully_visible_model_ids"), {})) ||
        !Array(Witness, TEXT("model_records"), Records) || Records->Num() != 1 ||
        (*Records)[0]->Type != EJson::Object) { return false; }
    const auto Record = (*Records)[0]->AsObject();
    const auto Evidence = Object(Record, TEXT("evidence"));
    bool bModelVisible = false, bModelFull = false, bEvidenceVisible = false, bEvidenceFull = false;
    return IsString(Record, TEXT("target_model_id"), *Offer.TargetModelId) &&
        Boolean(Record, TEXT("model_visible"), bModelVisible) && bModelVisible &&
        Boolean(Record, TEXT("model_fully_visible"), bModelFull) && bModelFull == bFull &&
        Boolean(Evidence, TEXT("model_visible"), bEvidenceVisible) && bEvidenceVisible == bModelVisible &&
        Boolean(Evidence, TEXT("model_fully_visible"), bEvidenceFull) && bEvidenceFull == bModelFull;
}

// Format the slug only for a known standard profile shape. This is a
// presentation hint, never a source of weapon identity or rules.
bool WeaponDisplayName(const TSharedPtr<FJsonObject>& Contribution, FString& Name)
{
    FString Wargear, Profile, CatalogId, Slug;
    if (!String(Contribution, TEXT("wargear_id"), Wargear) ||
        !String(Contribution, TEXT("weapon_profile_id"), Profile) || !Exact(Profile, Wargear + TEXT(":standard")) ||
        !Wargear.Split(TEXT(":"), &CatalogId, &Slug) || CatalogId.Len() != 9 || Slug.IsEmpty() || Slug.Len() > 64 ||
        Slug.StartsWith(TEXT("-")) || Slug.EndsWith(TEXT("-")) || Slug.Contains(TEXT("--"))) { return false; }
    for (const TCHAR C : CatalogId) { if (C < '0' || C > '9') { return false; } }
    for (const TCHAR C : Slug)
    {
        if ((C < 'a' || C > 'z') && (C < '0' || C > '9') && C != '-') { return false; }
    }
    Name = Slug.Replace(TEXT("-"), TEXT(" "));
    Name[0] = FChar::ToUpper(Name[0]);
    return true;
}

bool SingleWeaponGroup(const TSharedPtr<FJsonObject>& Option, const FString& Sequence,
    const FString& Target, const FString& AttackerModel, const FString& TargetModel,
    FString& Name, FString& Weapon, int64& Pool)
{
    const auto Detail = Object(Option, TEXT("payload"));
    const auto Group = Object(Detail, TEXT("gathered_group"));
    const auto Signature = Object(Group, TEXT("signature"));
    const TArray<TSharedPtr<FJsonValue>> *Contributions = nullptr, *Indices = nullptr;
    E01::FReadError Error;
    FString Id;
    if (!String(Option, TEXT("option_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
        !IsString(Detail, TEXT("submission_kind"), TEXT("select_attack_weapon_group")) ||
        !IsString(Detail, TEXT("sequence_id"), *Sequence) || !IsString(Detail, TEXT("target_unit_instance_id"), *Target) ||
        !IsString(Group, TEXT("group_id"), *Id) || !IsString(Group, TEXT("target_unit_instance_id"), *Target) ||
        !MatchesInteger(Group, TEXT("total_attacks"), 0) ||
        !IsString(Signature, TEXT("shooting_type"), TEXT("normal")) ||
        !IsString(Signature, TEXT("attacker_model_instance_id"), *AttackerModel) ||
        !Null(Signature, TEXT("firing_deck_source_unit_instance_id")) ||
        !Null(Signature, TEXT("firing_deck_source_model_instance_id")) ||
        !ExactStrings(Signature, TEXT("target_in_range_model_ids"), {*TargetModel}) ||
        !ExactStrings(Signature, TEXT("target_visible_model_ids"), {*TargetModel}) ||
        !Array(Group, TEXT("pool_indices"), Indices) || Indices->Num() != 1 ||
        !E01::ReadExactRevision((*Indices)[0], Pool, Error) || Pool < 0 || Pool > 1 ||
        !Array(Group, TEXT("contributions"), Contributions) || Contributions->Num() != 1 ||
        (*Contributions)[0]->Type != EJson::Object) { return false; }
    const auto Row = (*Contributions)[0]->AsObject();
    return MatchesInteger(Row, TEXT("pool_index"), Pool) && MatchesInteger(Row, TEXT("attacks"), 0) &&
        IsString(Row, TEXT("attacker_model_instance_id"), *AttackerModel) &&
        IsString(Row, TEXT("target_unit_instance_id"), *Target) &&
        String(Row, TEXT("weapon_instance_id"), Weapon) && !Weapon.TrimStartAndEnd().IsEmpty() &&
        Null(Row, TEXT("firing_deck_source_unit_instance_id")) && Null(Row, TEXT("firing_deck_source_model_instance_id")) &&
        WeaponDisplayName(Row, Name);
}

// The score order is a choice of one next participant. The two issued
// options are not an editable permutation and do not contain points to award.
bool ScoringInteraction(const TSharedPtr<FJsonObject>& UI, const TArray<FLiveCoreOption>& Options)
{
    const auto Constraints = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) || UI->Values.Num() != 9 ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("ordered_sequencing")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {}) || !ExactStrings(UI, TEXT("required_inputs"), {TEXT("ordered_options")}) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Order")) || !Null(Hints, TEXT("decline_label")) || Hints->Values.Num() != 2 ||
        !ExactStrings(Constraints, TEXT("candidate_option_ids"), {*Options[0].Id, *Options[1].Id}) || Constraints->Values.Num() != 12 ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {}) || !ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !Null(Constraints, TEXT("minimum_selections")) || !Null(Constraints, TEXT("maximum_selections")) ||
        !Null(Constraints, TEXT("maximum_distance_in")) || !Null(Constraints, TEXT("minimum_enemy_distance_in")) ||
        !Null(Constraints, TEXT("exact_model_count")) || !Null(Constraints, TEXT("must_preserve_coherency")) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")) || !Null(Constraints, TEXT("proposal_schema_ref")) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    return Variant->Values.Num() == 5 && IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("ordered_sequencing")) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("ordered_options")}) &&
        IsString(Variant, TEXT("display_label"), TEXT("Confirm Order")) && Null(Variant, TEXT("proposal_schema_ref"));
}

bool ScoringMissions(const TSharedPtr<FJsonObject>& Projection, FString& Source)
{
    const auto Setup = Object(Projection, TEXT("mission_setup"));
    const TArray<TSharedPtr<FJsonValue>> *Assignments = nullptr, *Choices = nullptr, *Cards = nullptr;
    if (!String(Setup, TEXT("source_id"), Source) ||
        (!Exact(Source, TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) &&
         !Exact(Source, TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07"))) ||
        !Array(Setup, TEXT("primary_mission_assignments"), Assignments) ||
        !Array(Projection, TEXT("public_secondary_mission_choices"), Choices) ||
        !Array(Projection, TEXT("public_secondary_mission_card_states"), Cards)) { return false; }
    bool bPrimary = false, bFixed = false, bSecondary = false;
    for (const auto& Value : *Assignments)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Row = Value->AsObject();
        if (!IsString(Row, TEXT("player_id"), TEXT("player-b"))) { continue; }
        if (bPrimary || !IsString(Row, TEXT("primary_mission_id"), TEXT("primary-outmaneuver"))) { return false; }
        bPrimary = true;
    }
    // Setup preserves the submitted spelling. Count each catalog ID once,
    // even when the caller mixes underscores and hyphens.
    for (const auto& Value : *Choices)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Row = Value->AsObject();
        if (!IsString(Row, TEXT("player_id"), TEXT("player-b"))) { continue; }
        bool bSelected = false, bHidden = true;
        TArray<FString> Ids;
        if (bFixed || !Boolean(Row, TEXT("selected"), bSelected) || !bSelected || !Boolean(Row, TEXT("hidden"), bHidden) ||
            bHidden || !IsString(Row, TEXT("mode"), TEXT("fixed")) || !StringIds(Row, TEXT("fixed_mission_ids"), Ids) ||
            Ids.Num() != 2) { return false; }
        for (FString& Id : Ids) { Id.ReplaceInline(TEXT("_"), TEXT("-")); }
        if (Exact(Ids[0], Ids[1]) || (!Exact(Ids[0], TEXT("bring-it-down")) && !Exact(Ids[1], TEXT("bring-it-down"))))
        { return false; }
        bFixed = true;
    }
    for (const auto& Value : *Cards)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Row = Value->AsObject();
        if (!IsString(Row, TEXT("player_id"), TEXT("player-b")) ||
            !IsString(Row, TEXT("secondary_mission_id"), TEXT("bring-it-down"))) { continue; }
        bool bHidden = true;
        if (bSecondary || !Boolean(Row, TEXT("hidden"), bHidden) || bHidden ||
            !MatchesInteger(Row, TEXT("battle_round"), 1) || !IsString(Row, TEXT("status"), TEXT("active")) ||
            !IsString(Row, TEXT("mode"), TEXT("fixed"))) { return false; }
        bSecondary = true;
    }
    return bPrimary && bFixed && bSecondary;
}

bool ScoringAlias(FString Id, const TCHAR* Prefix)
{
    return Id.RemoveFromStart(Prefix, ESearchCase::CaseSensitive) && FightHexId(Id);
}

// These two stable references share the mission boundary. The separately
// issued view-window alias is compared only to its copies in the options.
bool ScoringBoundary(FString Conflict, FString Descriptor, const FString& Game)
{
    return Conflict.RemoveFromStart(TEXT("timing-batch:"), ESearchCase::CaseSensitive) &&
        Conflict.RemoveFromEnd(TEXT(":generation-0:tier-5"), ESearchCase::CaseSensitive) &&
        Descriptor.RemoveFromEnd(TEXT(":descriptor"), ESearchCase::CaseSensitive) && Exact(Conflict, Descriptor) &&
        Descriptor.RemoveFromStart(TEXT("timing-window:"), ESearchCase::CaseSensitive) &&
        Descriptor.RemoveFromEnd(TEXT(":round-01:turn:player-b:end:mission-rules"), ESearchCase::CaseSensitive) &&
        Exact(Descriptor, Game);
}

void BindScoringOrder(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& Game, FLiveCoreState& State)
{
    const auto Context = Object(Pending, TEXT("payload"));
    const auto Conflict = Object(Context, TEXT("sequencing_conflict"));
    const auto Window = Object(Conflict, TEXT("timing_window"));
    const auto Descriptor = Object(Window, TEXT("descriptor"));
    const TCHAR* Boundary = TEXT("gw-11e-core-sequencing:end-turn-mission-order");
    const bool bFight = IsString(Projection, TEXT("current_battle_phase"), TEXT("fight"));
    // Player rules share the end_turn trigger and exception, and delayed
    // Actions share the mission descriptor. Scope this presentation by the
    // pair itself. Check independent copies so corrupting the conflict or a
    // participant alone cannot turn a scoring offer into generic buttons.
    const TCHAR* Primary = TEXT("primary-scoring:player-b:objective-control:round-01:player-b:fight:turn_end");
    const TCHAR* Secondary = TEXT("secondary-scoring:player-b:bring-it-down:objective-control:round-01:player-b:fight:turn_end");
    const TArray<TSharedPtr<FJsonValue>>* Participants = nullptr;
    const bool bInventory = Array(Context, TEXT("participants"), Participants);
    const auto Constraints = Object(Object(Pending, TEXT("interaction")), TEXT("constraints"));
    auto References = [&](const TCHAR* Id)
    {
        const FString OptionId = FString(TEXT("next:")) + Id;
        auto Contains = [](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const FString& Expected)
        {
            const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
            return Array(Row, Key, Values) && Values->ContainsByPredicate([&](const TSharedPtr<FJsonValue>& V)
            { return V->Type == EJson::String && Exact(V->AsString(), Expected); });
        };
        if (Contains(Constraints, TEXT("candidate_option_ids"), OptionId)) { return true; }
        for (const auto& Option : Options)
        {
            const auto Choice = Object(Option->AsObject(), TEXT("payload"));
            if (IsString(Choice, TEXT("selected_participant_id"), Id) ||
                Contains(Choice, TEXT("remaining_participant_ids"), Id)) { return true; }
        }
        return State.Options.ContainsByPredicate([&](const FLiveCoreOption& Choice)
        {
            return Exact(Choice.Id, OptionId) || Exact(Choice.Label, Id);
        }) || (bInventory && Participants->ContainsByPredicate([&](const TSharedPtr<FJsonValue>& Value)
        {
            return Value->Type == EJson::Object && IsString(Value->AsObject(), TEXT("participant_id"), Id);
        }));
    };
    bool bPrimaryId = References(Primary), bSecondaryId = References(Secondary);
    if (bInventory && (bPrimaryId || bSecondaryId ||
        (MatchesInteger(Projection, TEXT("battle_round"), 1) && IsString(Projection, TEXT("active_player_id"), TEXT("player-b")))))
    {
        for (const auto& Value : *Participants)
        {
            if (Value->Type != EJson::Object) { continue; }
            const auto Data = Object(Value->AsObject(), TEXT("payload"));
            bPrimaryId |= IsString(Data, TEXT("primary_mission_id"), TEXT("primary-outmaneuver"));
            bSecondaryId |= IsString(Data, TEXT("secondary_mission_id"), TEXT("bring-it-down"));
        }
    }
    if (!bPrimaryId || !bSecondaryId) { return; }
    // Primary participant IDs omit the mission name. A different, consistently
    // assigned primary can therefore share both IDs with this pair.
    const auto Setup = Object(Projection, TEXT("mission_setup"));
    const TArray<TSharedPtr<FJsonValue>>* Assignments = nullptr;
    if (bInventory && Array(Setup, TEXT("primary_mission_assignments"), Assignments))
    {
        for (const auto& Value : *Participants)
        {
            if (Value->Type != EJson::Object) { continue; }
            const auto Participant = Value->AsObject();
            FString Mission, Pack;
            if (IsString(Participant, TEXT("participant_id"), Primary) &&
                String(Object(Participant, TEXT("payload")), TEXT("primary_mission_id"), Mission) &&
                !Exact(Mission, TEXT("primary-outmaneuver")) && String(Setup, TEXT("source_id"), Pack) &&
                IsString(Participant, TEXT("source_rule_id"), *(Pack + TEXT(":scoring:player-b:") + Mission)) &&
                Assignments->ContainsByPredicate([&](const TSharedPtr<FJsonValue>& Assignment)
                {
                    return Assignment->Type == EJson::Object &&
                        IsString(Assignment->AsObject(), TEXT("player_id"), TEXT("player-b")) &&
                        IsString(Assignment->AsObject(), TEXT("primary_mission_id"), *Mission);
                })) { return; }
        }
    }
    // A larger menu is a different selection. Only defer to generic controls
    // if all copies of the larger inventory agree in issued order.
    auto LargerOrder = [&]()
    {
        TArray<FString> Candidates, Ids;
        if (!bInventory || Participants->Num() <= 2 || Participants->Num() != Options.Num() ||
            !StringIds(Constraints, TEXT("candidate_option_ids"), Candidates) || Candidates.Num() != Options.Num()) { return false; }
        for (int32 I = 0; I < Options.Num(); ++I)
        {
            const auto& Value = (*Participants)[I];
            FString Id;
            if (Value->Type != EJson::Object || !String(Value->AsObject(), TEXT("participant_id"), Id) ||
                !Exact(Candidates[I], State.Options[I].Id) || !Exact(Candidates[I], TEXT("next:") + Id)) { return false; }
            Ids.Add(MoveTemp(Id));
        }
        for (int32 I = 0; I < Options.Num(); ++I)
        {
            const auto Choice = Object(Options[I]->AsObject(), TEXT("payload"));
            TArray<FString> Remaining;
            if (!IsString(Choice, TEXT("selected_participant_id"), *Ids[I]) ||
                !StringIds(Choice, TEXT("remaining_participant_ids"), Remaining) || Remaining.Num() != Ids.Num()) { return false; }
            for (int32 J = 0; J < Ids.Num(); ++J)
            { if (!Exact(Ids[J], Remaining[J])) { return false; } }
        }
        return true;
    };
    if (LargerOrder()) { return; }

    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    FString ConflictId, WindowId, DescriptorId, Source;
    bool bSecret = true;
    TArray<FString> Previous;
    const TCHAR* PreviousKey = TEXT("previously_selected_participant_ids");
    auto Supported = [&]()
    {
        if (!bFight || !Exact(State.ViewerPlayerId, TEXT("player-b")) || !SafeId(Game) ||
            !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
            !MatchesInteger(Projection, TEXT("battle_round"), 1) || !IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) ||
            !Null(Projection, TEXT("pending_proposal")) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
            !ScoringAlias(State.RequestId, TEXT("view-request-")) || !IsString(BoardUI, TEXT("request_id"), *State.RequestId) ||
            !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) ||
            Pending->Values.Num() != 8 || Options.Num() != 2 || !ScoringInteraction(Object(Pending, TEXT("interaction")), State.Options) ||
            !ScoringMissions(Projection, Source)) { return false; }

        if (!IsString(Context, TEXT("sequencing_model"), TEXT("select_next_participant")) || Context->Values.Num() != 7 ||
            !IsString(Context, TEXT("sequencing_source_rule_id"), TEXT("gw-11e-core-sequencing:rules-sequencing")) ||
            !Boolean(Context, TEXT("secret"), bSecret) || bSecret || !MatchesInteger(Context, TEXT("eligible_tier"), 5) ||
            !StringIds(Context, PreviousKey, Previous) ||
            Previous.ContainsByPredicate([&](const FString& Id)
            {
                return Id.TrimStartAndEnd().IsEmpty() || Exact(Id, Primary) || Exact(Id, Secondary);
            }) ||
            !bInventory || Participants->Num() != 2 ||
            !String(Conflict, TEXT("conflict_id"), ConflictId) || !SafeId(ConflictId) || Conflict->Values.Num() != 6 ||
            !IsString(Conflict, TEXT("game_id"), *Game) || !IsString(Conflict, TEXT("active_player_id"), TEXT("player-b")) ||
            !ExactStrings(Conflict, TEXT("player_ids"), {TEXT("player-a"), TEXT("player-b")}) ||
            !IsString(Conflict, TEXT("sequence_exception_source_id"), Boundary) ||
            !String(Window, TEXT("window_id"), WindowId) || !ScoringAlias(WindowId, TEXT("view-window-")) || Window->Values.Num() != 7 ||
            !IsString(Window, TEXT("game_id"), *Game) || !IsString(Window, TEXT("active_player_id"), TEXT("player-b")) ||
            !MatchesInteger(Window, TEXT("battle_round"), 1) || !Null(Window, TEXT("phase")) || !Null(Window, TEXT("trigger_event_id")) ||
            !String(Descriptor, TEXT("descriptor_id"), DescriptorId) || !SafeId(DescriptorId) || Descriptor->Values.Num() != 6 ||
            !IsString(Descriptor, TEXT("source_rule_id"), Boundary) || !IsString(Descriptor, TEXT("trigger_kind"), TEXT("end_turn")) ||
            !IsString(Descriptor, TEXT("source_step"), TEXT("mission_rules")) || !Null(Descriptor, TEXT("phase")) ||
            !Null(Descriptor, TEXT("metadata")) || !ScoringBoundary(ConflictId, DescriptorId, Game)) { return false; }

        // The record is a separate viewer alias. Never derive it from the
        // stable participant suffix or use a participant as the option ID.
        const FString WindowDigest = OfferDigest(Window);
        FString Record;
        for (int32 I = 0; I < 2; ++I)
        {
            const auto& Value = (*Participants)[I];
            if (Value->Type != EJson::Object) { return false; }
            const auto Participant = Value->AsObject();
            const auto Mission = Object(Participant, TEXT("payload"));
            const auto Option = Options[I]->AsObject();
            const auto Choice = Object(Option, TEXT("payload"));
            const auto& Offered = State.Options[I];
            TArray<FString> Prior;
            FString Id;
            if (Participant->Values.Num() != 8 || !Null(Participant, TEXT("label")) ||
                !String(Participant, TEXT("participant_id"), Id) || !SafeId(Id) ||
                !Boolean(Participant, TEXT("secret"), bSecret) || bSecret ||
                !IsString(Participant, TEXT("player_id"), TEXT("player-b")) ||
                !IsString(Participant, TEXT("requirement"), TEXT("mandatory")) || !IsString(Participant, TEXT("origin"), TEXT("mission")) ||
                !Exact(Offered.Label, Id) || !Offered.Id.StartsWith(TEXT("next:"), ESearchCase::CaseSensitive) ||
                !Exact(Offered.Id.Mid(5), Id) || Option->Values.Num() != 3 || !Choice || Choice->Values.Num() != 6 ||
                !IsString(Choice, TEXT("selected_participant_id"), *Id) || !IsString(Choice, TEXT("deciding_player_id"), TEXT("player-b")) ||
                !IsString(Choice, TEXT("sequencing_conflict_id"), *ConflictId) ||
                !StringIds(Choice, PreviousKey, Prior) || Prior.Num() != Previous.Num() ||
                !ExactStrings(Choice, TEXT("remaining_participant_ids"), {*State.Options[0].Label, *State.Options[1].Label}) ||
                !Exact(OfferDigest(Object(Choice, TEXT("timing_window"))), WindowDigest)) { return false; }
            for (int32 Index = 0; Index < Prior.Num(); ++Index)
            {
                if (!Exact(Prior[Index], Previous[Index])) { return false; }
            }
            if (I == 0)
            {
                if (!Exact(Id, Primary) ||
                    !IsString(Participant, TEXT("source_rule_id"), *(Source + TEXT(":scoring:player-b:primary-outmaneuver"))) ||
                    !IsString(Mission, TEXT("primary_mission_id"), TEXT("primary-outmaneuver")) || Mission->Values.Num() != 2 ||
                    !String(Mission, TEXT("objective_control_record_id"), Record) || !ScoringAlias(Record, TEXT("view-record-"))) { return false; }
            }
            else if (!Exact(Id, Secondary) ||
                !IsString(Participant, TEXT("source_rule_id"), *(Source + TEXT(":secondary:bring-it-down:scoring-rule:bring-it-down-fixed"))) ||
                !IsString(Mission, TEXT("secondary_mission_id"), TEXT("bring-it-down")) || Mission->Values.Num() != 3 ||
                !IsString(Mission, TEXT("mode"), TEXT("fixed")) || !IsString(Mission, TEXT("objective_control_record_id"), *Record)) { return false; }
        }
        return true;
    };
    // A continuation after another mandatory participant keeps its issued
    // generic labels. The opening pair alone gets the "first" wording.
    if (Supported()) { State.bEndTurnScoring = Previous.IsEmpty(); }
    else
    {
        State.Options.Reset();
        State.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedScoringOrder;
    }
}

bool WeaponGroupInteraction(const TSharedPtr<FJsonObject>& Pending, const FString& Target,
    const TArray<FLiveCoreOption>& Choices, bool bScoutGroups)
{
    const auto Context = Object(Pending, TEXT("payload"));
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const auto MatchesIds = [&Choices, bScoutGroups](const TSharedPtr<FJsonObject>& Source, const TCHAR* Key)
    {
        if (!bScoutGroups)
        {
            const auto& A = Choices[0].Id;
            const auto& B = Choices[1].Id;
            return ExactStrings(Source, Key, {*A, *B}) || ExactStrings(Source, Key, {*B, *A});
        }
        TArray<FString> Ids;
        if (!StringIds(Source, Key, Ids) || Ids.Num() != Choices.Num()) { return false; }
        for (int32 I = 0; I < Ids.Num(); ++I)
        {
            if (!Exact(Ids[I], Choices[I].Id)) { return false; }
        }
        return true;
    };
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!MatchesIds(Context, TEXT("group_ids")) || !MatchesIds(Constraints, TEXT("candidate_option_ids")) ||
        !IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("weapon_allocation_matrix")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {*Target}) ||
        !ExactStrings(UI, TEXT("required_inputs"), {TEXT("weapon_allocations"), TEXT("target_allocations")}) ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("weapon_group")}) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    if (!IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) ||
        !IsString(Variant, TEXT("interaction_kind"), TEXT("weapon_allocation_matrix")) ||
        !ExactStrings(Variant, TEXT("required_inputs"), {TEXT("weapon_allocations"), TEXT("target_allocations")})) { return false; }

    if (!bScoutGroups) { return true; }
    const auto Hints = Object(UI, TEXT("display_hints"));
    return Pending->Values.Num() == 8 && UI->Values.Num() == 9 && Variant->Values.Num() == 5 &&
        Hints && Hints->Values.Num() == 2 && IsString(Hints, TEXT("confirm_label"), TEXT("Submit Allocations")) && Null(Hints, TEXT("decline_label")) &&
        Null(Variant, TEXT("proposal_schema_ref")) && IsString(Variant, TEXT("display_label"), TEXT("Submit Allocations")) &&
        ExactStrings(Constraints, TEXT("placement_kinds"), {}) && Null(Constraints, TEXT("minimum_selections")) &&
        Null(Constraints, TEXT("maximum_selections")) && Null(Constraints, TEXT("exact_model_count")) &&
        Null(Constraints, TEXT("maximum_distance_in")) && Null(Constraints, TEXT("minimum_enemy_distance_in")) &&
        Null(Constraints, TEXT("may_enter_engagement_range")) && Null(Constraints, TEXT("must_preserve_coherency")) &&
        Null(Constraints, TEXT("proposal_schema_ref")) && Constraints->Values.Num() == 12;
}

void BindWeaponGroups(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TSharedPtr<FJsonObject>& Models, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, const FString& Actor, FLiveCoreState& State)
{
    const auto Context = Object(Pending, TEXT("payload"));
    FLiveCoreWeaponGroups Groups;
    FString Sequence, AttackerModel, EnemyModel;
    const FString Enemy = Exact(Actor, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    int64 Round = 0;
    if (!Models || Game.IsEmpty() || Options.Num() != 2 || State.RequestId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("active_player_id"), *Actor) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting")) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !IsString(Context, TEXT("game_id"), *Game) || !MatchesInteger(Context, TEXT("battle_round"), Round) ||
        !IsString(Context, TEXT("phase"), TEXT("shooting")) || !IsString(Context, TEXT("attacker_player_id"), *Actor) ||
        !IsString(Context, TEXT("submission_kind"), TEXT("select_attack_weapon_group")) ||
        !String(Context, TEXT("sequence_id"), Sequence) || Sequence.TrimStartAndEnd().IsEmpty() ||
        !String(Context, TEXT("attacking_unit_instance_id"), Groups.ShooterId) || Groups.ShooterId.TrimStartAndEnd().IsEmpty() ||
        !String(Context, TEXT("target_unit_instance_id"), Groups.TargetId) || Groups.TargetId.TrimStartAndEnd().IsEmpty() ||
        !SinglePlacedModel(Models, Groups.ShooterId, Actor, AttackerModel) ||
        !SinglePlacedModel(Models, Groups.TargetId, Enemy, EnemyModel)) { return; }

    if (!WeaponGroupInteraction(Pending, Groups.TargetId, State.Options, false)) { return; }
    FString Names[2], Weapons[2];
    int64 Pools[2] = {};
    for (int32 I = 0; I < 2; ++I)
    {
        if (!SingleWeaponGroup(Options[I]->AsObject(), Sequence, Groups.TargetId, AttackerModel,
            EnemyModel, Names[I], Weapons[I], Pools[I])) { return; }
    }
    if (Pools[0] == Pools[1] || Exact(Weapons[0], Weapons[1]) || Exact(Names[0], Names[1])) { return; }
    State.WeaponGroups = MoveTemp(Groups);
    for (int32 I = 0; I < 2; ++I) { State.Options[I].Label = TEXT("Resolve ") + Names[I]; }
}

// PlacedUnitId is populated only after the public model and unit cards,
// ownership, placement and physical/rules membership agree. Keep this first
// squad editor limited to five Rangers and exactly one enemy Forgefiend.
bool RangerRifleBoard(const TSharedPtr<FJsonObject>& Projection, const FLiveCoreState& State,
    const FLiveCoreShootingOffer& Offer)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    if (!Exact(Offer.ViewerId, TEXT("player-a")) || State.Models.Num() != 6 || State.UnplacedModelCount ||
        !IsString(Object(Units, *Offer.UnitId), TEXT("datasheet_id"), TEXT("000000592"))) { return false; }
    int32 Members = 0;
    for (const auto& Model : State.Models)
    {
        if (Exact(Model.PlacedUnitId, Offer.UnitId))
        {
            if (!Exact(Model.OwnerPlayerId, Offer.ViewerId) || Model.RadiusInches <= 0) { return false; }
            ++Members;
        }
        else if (Model.PlacedUnitId.IsEmpty() || !Exact(Model.OwnerPlayerId, TEXT("player-b")) || !Model.Ellipse ||
            !IsString(Object(Units, *Model.PlacedUnitId), TEXT("datasheet_id"), TEXT("000002638"))) { return false; }
    }
    return Members == 5;
}

constexpr const TCHAR* RangerRifleGear = TEXT("000000592:long-rifle");
constexpr const TCHAR* RangerPistolGear = TEXT("000000592:shuriken-pistol");

// Ten rows, two different physical weapons per placed Ranger. Inventory order
// is for display only. Core's per-copy candidate decides which rifle can fire.
bool RangerWeapon(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FLiveCoreShot& Shot)
{
    const bool bRifle = Exact(Shot.WargearId, RangerRifleGear);
    return (bRifle || Exact(Shot.WargearId, RangerPistolGear)) &&
        Exact(Shot.ProfileId, Shot.WargearId + TEXT(":standard")) &&
        Exact(Shot.WeaponName, bRifle ? TEXT("Long rifle") : TEXT("Shuriken pistol")) &&
        State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.Id, Shot.AttackerModelId) && Exact(Model.PlacedUnitId, Offer.UnitId); }) &&
        !Offer.Weapons.ContainsByPredicate([&](const FLiveCoreShot& Prior)
        { return Exact(Prior.AttackerModelId, Shot.AttackerModelId) && Exact(Prior.WargearId, Shot.WargearId); });
}

bool OutOfRangeSquadWeapon(const TSharedPtr<FJsonObject>& Candidate, const FString& Reason)
{
    return Exact(Reason, TEXT("out_of_range")) && Null(Candidate, TEXT("observer_model_id")) &&
        Null(Candidate, TEXT("line_of_sight_witness")) && ExactStrings(Candidate, TEXT("target_visible_model_ids"), {}) &&
        ExactStrings(Candidate, TEXT("target_in_range_model_ids"), {});
}

bool ScoutRifle(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FLiveCoreShot& Shot,
    const TSharedPtr<FJsonObject>& Profile)
{
    const auto Attacks = Object(Profile, TEXT("attack_profile"));
    const auto Range = Object(Profile, TEXT("range_profile"));
    if (Offer.IsAssault())
    {
        TArray<FString> Keywords;
        if (!StringIds(Profile, TEXT("keywords"), Keywords) ||
            !Keywords.ContainsByPredicate([](const FString& Token) { return Exact(Token, TEXT("Assault")); }))
        { return false; }
    }
    return Exact(Shot.WargearId, TEXT("core-bolt-rifle")) && Exact(Shot.ProfileId, TEXT("core-bolt-rifle:standard")) &&
        Exact(Shot.WeaponName, TEXT("Core bolt rifle")) && ScoringAlias(Shot.WeaponId, TEXT("weapon-instance:")) &&
        MatchesInteger(Attacks, TEXT("fixed_attacks"), 2) && Null(Attacks, TEXT("dice_expression")) && Attacks->Values.Num() == 2 &&
        IsString(Range, TEXT("kind"), TEXT("distance")) && MatchesInteger(Range, TEXT("distance_inches"), 24) &&
        Range->Values.Num() == 2 && State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.Id, Shot.AttackerModelId) && Exact(Model.PlacedUnitId, Offer.UnitId); }) &&
        !Offer.Weapons.ContainsByPredicate([&](const FLiveCoreShot& Prior)
        { return Exact(Prior.AttackerModelId, Shot.AttackerModelId); });
}

// The existing editor confirms one enemy for every selected copy. Select it
// only when all legal candidates agree, even when the first row is unavailable.
bool ReadSingleShootingTarget(const TArray<TSharedPtr<FJsonValue>>& Candidates, FString& Target)
{
    for (const auto& Value : Candidates)
    {
        if (!Value || Value->Type != EJson::Object) { return false; }
        const auto Candidate = Value->AsObject();
        bool bLegal = false;
        if (!Boolean(Candidate, TEXT("is_legal"), bLegal)) { return false; }
        if (!bLegal) { continue; }
        FString Id;
        if (!String(Candidate, TEXT("target_unit_instance_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            (!Target.IsEmpty() && !Exact(Id, Target))) { return false; }
        Target = MoveTemp(Id);
    }
    return !Target.IsEmpty();
}

bool TakeShotTarget(TArray<FString>& Remaining, const FString& Target)
{
    const int32 Index = Remaining.IndexOfByPredicate([&](const FString& Id) { return Exact(Id, Target); });
    if (Index == INDEX_NONE) { return false; }
    Remaining.RemoveAtSwap(Index);
    return true;
}

// Core repeats the full target profile inventory on every candidate for a
// copy. A missing target or a target-specific profile cannot use this editor.
bool MatchShotProfiles(const TSharedPtr<FJsonObject>& Context, const TSharedPtr<FJsonObject>& IssuedProfile,
    TArray<FString> Remaining)
{
    const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
    if (!Array(Context, TEXT("target_profiles"), Profiles) || Profiles->Num() != Remaining.Num()) { return false; }
    const FString Expected = OfferDigest(IssuedProfile);
    if (Expected.IsEmpty()) { return false; }
    for (const auto& Value : *Profiles)
    {
        if (!Value || Value->Type != EJson::Object) { return false; }
        const auto Profile = Value->AsObject();
        FString Target;
        if (!Profile || Profile->Values.Num() != 2 || !String(Profile, TEXT("target_unit_instance_id"), Target) ||
            !TakeShotTarget(Remaining, Target) ||
            !Exact(OfferDigest(Object(Profile, TEXT("weapon_profile"))), Expected)) { return false; }
    }
    return Remaining.IsEmpty();
}

// Match candidates to physical copies even when Core orders the two inventories differently.
bool ReadShots(const TSharedPtr<FJsonObject>& Proposal, const TSharedPtr<FJsonObject>& Models,
    FLiveCoreShootingOffer& Offer, const FString& Ruleset, const TSharedPtr<FJsonObject>& Projection,
    const FLiveCoreState& State)
{
    const TArray<TSharedPtr<FJsonValue>> *Weapons = nullptr, *Candidates = nullptr;
    if (!Array(Proposal, TEXT("available_weapons"), Weapons) || Weapons->IsEmpty() || Weapons->Num() > 64 ||
        !Array(Proposal, TEXT("target_candidates"), Candidates) ||
        !ReadSingleShootingTarget(*Candidates, Offer.TargetUnitId) || Exact(Offer.TargetUnitId, Offer.UnitId)) { return false; }
    FString SingleAttacker;
    if (Offer.UsesScoutRifles())
    {
        if (Weapons->Num() != 5) { return false; }
    }
    else if (!SinglePlacedModel(Models, Offer.UnitId, Offer.ViewerId, SingleAttacker))
    {
        if (Weapons->Num() != 10 || !RangerRifleBoard(Projection, State, Offer)) { return false; }
        Offer.bRangerRifle = true;
    }
    else { Offer.AttackerModelId = SingleAttacker; }
    const FString Enemy = Exact(Offer.ViewerId, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    if (!Offer.UsesScoutRifles() && !SinglePlacedModel(Models, Offer.TargetUnitId, Enemy, Offer.TargetModelId)) { return false; }

    TArray<FString> Targets;
    if (Offer.Round == 2 && Offer.InPhaseSquad == ELiveCoreInPhaseSquad::Normal && Exact(Offer.ViewerId, TEXT("player-b")))
    {
        // Both reserve groups arrived. The snapshot also checks all three
        // enemy units against their cards and their placed membership.
        for (const auto& Model : State.Models)
        {
            if (!Exact(Model.OwnerPlayerId, Enemy)) { continue; }
            if (Model.PlacedUnitId.IsEmpty()) { return false; }
            Targets.AddUnique(Model.PlacedUnitId);
        }
        if (Targets.Num() != 3) { return false; }
    }
    else { Targets.Add(Offer.TargetUnitId); }
    if (Candidates->Num() != Weapons->Num() * Targets.Num()) { return false; }
    TArray<TArray<FString>> Remaining;
    Remaining.Init(Targets, Weapons->Num());
    TMap<FString, int32> Indices;
    for (const auto& Value : *Weapons)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Weapon = Value->AsObject();
        const auto Profile = Object(Weapon, TEXT("weapon_profile"));
        FLiveCoreShot Shot;
        if (Weapon->Values.Num() != 5 || !String(Weapon, TEXT("model_instance_id"), Shot.AttackerModelId) ||
            !String(Weapon, TEXT("weapon_instance_id"), Shot.WeaponId) || Shot.WeaponId.TrimStartAndEnd().IsEmpty() ||
            !String(Weapon, TEXT("weapon_profile_id"), Shot.ProfileId) || Shot.ProfileId.TrimStartAndEnd().IsEmpty() ||
            !String(Weapon, TEXT("wargear_id"), Shot.WargearId) || Shot.WargearId.TrimStartAndEnd().IsEmpty() ||
            !IsString(Profile, TEXT("profile_id"), *Shot.ProfileId) || !String(Profile, TEXT("name"), Shot.WeaponName) ||
            Shot.WeaponName.TrimStartAndEnd().IsEmpty() || Indices.Contains(Shot.WeaponId)) { return false; }
        if (Offer.UsesScoutRifles())
        {
            if (!ScoutRifle(State, Offer, Shot, Profile)) { return false; }
        }
        else if (Offer.bRangerRifle ? !RangerWeapon(State, Offer, Shot) : !Exact(Shot.AttackerModelId, SingleAttacker))
        { return false; }
        Indices.Add(Shot.WeaponId, Offer.Weapons.Num());
        Offer.Weapons.Add(MoveTemp(Shot));
    }
    for (const auto& Value : *Candidates)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Candidate = Value->AsObject();
        FString WeaponId, Target;
        bool bLegal = false;
        if (Candidate->Values.Num() != 17 || !String(Candidate, TEXT("weapon_instance_id"), WeaponId) ||
            !Boolean(Candidate, TEXT("is_legal"), bLegal) ||
            ((Offer.bRangerRifle || Offer.UsesScoutRifles()) && !MatchesInteger(Candidate, TEXT("hit_roll_modifier"), 0)) ||
            !IsString(Candidate, TEXT("attacker_unit_instance_id"), *Offer.UnitId) ||
            !String(Candidate, TEXT("target_unit_instance_id"), Target) || Target.TrimStartAndEnd().IsEmpty() ||
            !IsString(Candidate, TEXT("visibility_cache_key"), *Offer.VisibilityKey) ||
            !ExactStrings(Candidate, TEXT("required_weapon_ability_selections"), {})) { return false; }
        if (Offer.IsInPhaseSquad() && !ExactStrings(Candidate, TEXT("targeting_rule_ids"), {}) &&
            (!bLegal || !ExactStrings(Candidate, TEXT("targeting_rule_ids"), {TEXT("core-rules:benefit-of-cover")}))) { return false; }
        const int32* IndexPtr = Indices.Find(WeaponId);
        if (!IndexPtr || !TakeShotTarget(Remaining[*IndexPtr], Target)) { return false; }
        const int32 Index = *IndexPtr;
        auto& Shot = Offer.Weapons[Index];
        const auto Context = Object(Candidate, TEXT("weapon_ability_selection_context"));
        if (!Exact(WeaponId, Shot.WeaponId) ||
            !IsString(Candidate, TEXT("weapon_profile_id"), *Shot.ProfileId) ||
            !IsString(Context, TEXT("source_request_id"), *Offer.RequestId) ||
            !IsString(Context, TEXT("weapon_instance_id"), *Shot.WeaponId) || Context->Values.Num() != 3 ||
            !MatchShotProfiles(Context, Object((*Weapons)[Index]->AsObject(), TEXT("weapon_profile")), Targets)) { return false; }
        if (!bLegal)
        {
            FString Reason;
            if (!ExactStrings(Candidate, TEXT("shooting_types"), {}) ||
                !String(Candidate, TEXT("violation_code"), Reason) || Reason.TrimStartAndEnd().IsEmpty() ||
                ((Offer.bRangerRifle || Offer.UsesScoutRifles()) && !OutOfRangeSquadWeapon(Candidate, Reason))) { return false; }
            if (Exact(Target, Offer.TargetUnitId)) { Shot.UnavailableReason = MoveTemp(Reason); }
            else { Offer.OutOfRangeTargetIds.AddUnique(Target); }
            continue;
        }
        if (Offer.bRangerRifle)
        {
            if (Offer.EligibleCount != 0 || !Exact(Shot.WargearId, RangerRifleGear)) { return false; }
            Offer.AttackerModelId = Shot.AttackerModelId;
        }
        if (++Offer.EligibleCount > Offer.EligibleLimit() ||
            !MatchesShotWitness(Candidate, Offer, Shot, Ruleset, State) ||
            !Null(Candidate, TEXT("violation_code")) ||
            !ExactStrings(Candidate, TEXT("shooting_types"), {Offer.ShootingType()}) ||
            !IsString(Candidate, TEXT("observer_model_id"), *Shot.AttackerModelId)) { return false; }
        if (!Offer.UsesScoutRifles() && (!ExactStrings(Candidate, TEXT("target_in_range_model_ids"), {*Offer.TargetModelId}) ||
            !ExactStrings(Candidate, TEXT("target_visible_model_ids"), {*Offer.TargetModelId}))) { return false; }
        Offer.EligibleIndex = Offer.UsesExplicitSelection() ? INDEX_NONE : Index;
    }
    return Offer.HasSupportedEligibleCount() && !Remaining.ContainsByPredicate(
        [](const TArray<FString>& Missing) { return !Missing.IsEmpty(); });
}

// Mirror each player's A1, B1 and (after both arrivals) A2 and B2 Command grants.
// The balance alone also fits other turn orders or a spend and refund.
bool ScoutCommandGrants(const TSharedPtr<FJsonObject>& Projection, int32 ExpectedCount)
{
    constexpr const TCHAR* Sources[] = {
        TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a"),
        TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b"),
        TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a"),
        TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-b")
    };
    if (ExpectedCount < 2 || ExpectedCount > static_cast<int32>(UE_ARRAY_COUNT(Sources))) { return false; }
    const TArray<TSharedPtr<FJsonValue>>* Ledgers = nullptr;
    if (!Array(Projection, TEXT("public_command_point_ledgers"), Ledgers) || Ledgers->Num() != 2) { return false; }
    TSet<FString> Seen;
    for (const auto& Entry : *Ledgers)
    {
        if (Entry->Type != EJson::Object) { return false; }
        const auto Ledger = Entry->AsObject();
        const TArray<TSharedPtr<FJsonValue>>* Grants = nullptr;
        FString Player;
        if (!String(Ledger, TEXT("player_id"), Player) || !KnownPlayer(Player) ||
            !Array(Ledger, TEXT("transactions"), Grants) || Grants->Num() != ExpectedCount) { return false; }
        for (int32 I = 0; I < Grants->Num(); ++I)
        {
            const auto& Value = (*Grants)[I];
            if (Value->Type != EJson::Object) { return false; }
            const auto Grant = Value->AsObject();
            FString Id;
            bool bExempt = false;
            if (Grant->Values.Num() != 7 || !String(Grant, TEXT("transaction_id"), Id) || !SafeId(Id) || Seen.Contains(Id) ||
                !IsString(Grant, TEXT("player_id"), *Player) || !MatchesInteger(Grant, TEXT("battle_round"), I >= 2 ? 2 : 1) ||
                !MatchesInteger(Grant, TEXT("amount"), 1) || !Boolean(Grant, TEXT("cap_exempt"), bExempt) || !bExempt ||
                !IsString(Grant, TEXT("source_kind"), TEXT("command_phase_start")) ||
                !IsString(Grant, TEXT("source_id"), Sources[I])) { return false; }
            Seen.Add(Id);
        }
    }
    return true;
}

// PlacedUnitId already joins visible cards to ordinary physical and rules units.
// Check the retained reserve kinds and datasheets only on the issued projection.
struct FScoutArrivalUnit
{
    const TCHAR* Id;
    const TCHAR* Owner;
    const TCHAR* Sheet;
    const TCHAR* ReserveKind;
    int32 Count;
};

constexpr FScoutArrivalUnit ScoutArrivalUnits[] = {
    {TEXT("army-alpha:scout-redeploy-unit"), TEXT("player-a"), TEXT("core-intercessor-like-infantry"), nullptr, 5},
    {TEXT("army-beta:scout-redeploy-unit"), TEXT("player-b"), TEXT("core-intercessor-like-infantry"), nullptr, 5},
    {TEXT("army-alpha:deep-strike-unit"), TEXT("player-a"), TEXT("core-deep-strike-unit"), TEXT("deep_strike"), 3},
    {TEXT("army-alpha:strategic-reserve-unit"), TEXT("player-a"), TEXT("core-vehicle-monster"), TEXT("strategic_reserves"), 1}
};

bool ScoutArrivalCards(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    const auto Details = Object(Projection, TEXT("model_display_by_id"));
    for (const auto& Unit : ScoutArrivalUnits)
    {
        if (!IsString(Object(Units, Unit.Id), TEXT("datasheet_id"), Unit.Sheet)) { return false; }
        for (const auto& Model : State.Models)
        {
            if (!Exact(Model.PlacedUnitId, Unit.Id)) { continue; }
            const auto Location = Object(Object(Models, *Model.Id), TEXT("state_context"));
            if (!IsString(Object(Details, *Model.Id), TEXT("datasheet_id"), Unit.Sheet) ||
                !(Unit.ReserveKind ? IsString(Location, TEXT("reserve_kind"), Unit.ReserveKind) :
                    Null(Location, TEXT("reserve_kind")))) { return false; }
        }
    }
    return true;
}

// Repeat the membership check at confirmation, including when no rifle is selected.
bool ScoutArrivalMembers(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer)
{
    if (State.Models.Num() != 14 || State.UnplacedModelCount != 0) { return false; }
    TSet<FString> Seen;
    for (const auto& Unit : ScoutArrivalUnits)
    {
        int32 Count = 0;
        for (const auto& Model : State.Models)
        {
            if (!Exact(Model.PlacedUnitId, Unit.Id)) { continue; }
            if (!Exact(Model.OwnerPlayerId, Unit.Owner) || Model.Id.IsEmpty() || Seen.Contains(Model.Id)) { return false; }
            if (Exact(Model.PlacedUnitId, Offer.UnitId) && !Offer.Weapons.ContainsByPredicate(
                [&](const FLiveCoreShot& Shot) { return Exact(Shot.AttackerModelId, Model.Id); })) { return false; }
            Seen.Add(Model.Id);
            ++Count;
        }
        if (Count != Unit.Count) { return false; }
    }
    return true;
}

bool ScoutShootingSnapshot(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer);
bool ScoutBoard(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, FString& Proposed);
bool ReadOverwatchOrigin(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer);

TSharedPtr<const FLiveCoreShootingOffer> ShootingOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models, const FString& GameId,
    const FString& SessionId, const FLiveCoreState& State, bool bAllowScoutRifles)
{
    const auto Context = Object(Pending, TEXT("payload"));
    const auto Proposal = Object(Context, TEXT("proposal_request"));
    FLiveCoreShootingOffer Offer;
    Offer.SessionId = SessionId;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;

    if (Offer.RequestId.TrimStartAndEnd().IsEmpty() || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) ||
        !Revision(Projection, TEXT("battle_round"), Offer.Round) || Offer.Round <= 0 ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !ExactStrings(Context, TEXT("nested_interaction_requests"), {}) ||
        Context->Values.Num() != 3 || !Proposal || Proposal->Values.Num() != 18 ||
        !Exact(OfferDigest(Proposal), OfferDigest(Object(Projection, TEXT("pending_proposal"))))) { return {}; }
    FString Ruleset, SingleScout;
    if (!IsString(Proposal, TEXT("request_id"), *Offer.RequestId) ||
        !IsString(Proposal, TEXT("decision_type"), TEXT("submit_shooting_declaration")) ||
        !IsString(Proposal, TEXT("proposal_kind"), TEXT("shooting_declaration")) ||
        !MatchesInteger(Proposal, TEXT("battle_round"), Offer.Round) ||
        !IsString(Proposal, TEXT("game_id"), *GameId) || !IsString(Proposal, TEXT("actor_id"), *Offer.ViewerId) ||
        !IsString(Proposal, TEXT("active_player_id"), *Offer.ViewerId) ||
        !Null(Proposal, TEXT("firing_deck_value")) || !ExactStrings(Proposal, TEXT("shooting_weapon_selection_limits"), {}) ||
        !String(Proposal, TEXT("unit_instance_id"), Offer.UnitId) || Offer.UnitId.TrimStartAndEnd().IsEmpty() ||
        !String(Proposal, TEXT("source_decision_request_id"), Offer.SourceRequestId) ||
        Offer.SourceRequestId.TrimStartAndEnd().IsEmpty() || Exact(Offer.SourceRequestId, Offer.RequestId) ||
        !String(Proposal, TEXT("source_decision_result_id"), Offer.SourceResultId) || Offer.SourceResultId.TrimStartAndEnd().IsEmpty() ||
        !String(Proposal, TEXT("visibility_cache_key"), Offer.VisibilityKey) || Offer.VisibilityKey.TrimStartAndEnd().IsEmpty() ||
        !String(Proposal, TEXT("ruleset_descriptor_hash"), Ruleset) || Ruleset.TrimStartAndEnd().IsEmpty() ||
        !DeclarationInteraction(Pending, Offer.UnitId, false)) { return {}; }

    const bool bViewerB = Exact(Offer.ViewerId, TEXT("player-b"));
    if (IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")))
    {
        if (!bAllowScoutRifles || !IsString(Proposal, TEXT("phase"), TEXT("movement")) ||
            !Null(Proposal, TEXT("selected_shooting_type")) ||
            !ReadOverwatchOrigin(Projection, Object(Context, TEXT("request_context")), Models, State, Offer)) { return {}; }
        Offer.bOverwatchSnap = true;
        Offer.SnapGameId = GameId;
    }
    else if (!IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting")) ||
        !IsString(Projection, TEXT("active_player_id"), *Offer.ViewerId) || !Null(Context, TEXT("request_context")) ||
        !IsString(Proposal, TEXT("phase"), TEXT("shooting"))) { return {}; }
    else if (bAllowScoutRifles && Models &&
        Exact(Offer.UnitId, bViewerB ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit")) &&
        !SinglePlacedModel(Models, Offer.UnitId, Offer.ViewerId, SingleScout))
    {
        FString SquadB;
        const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
        if (!IsString(Projection, TEXT("game_id"), *GameId) ||
            !ScoringAlias(Offer.RequestId, TEXT("view-request-")) || !ScoringAlias(Offer.SourceRequestId, TEXT("view-request-")) ||
            !ScoringAlias(Offer.SourceResultId, TEXT("view-result-")) ||
            !ExactStrings(Projection, TEXT("public_stratagem_use_records"), {}) ||
            !IsString(Board, TEXT("request_id"), *Offer.RequestId) ||
            !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {*Offer.UnitId})) { return {}; }
        if (Offer.Round == 2)
        {
            if (!ScoutCommandGrants(Projection, bViewerB ? 4 : 3) || !ScoutArrivalCards(Projection, Models, State)) { return {}; }
        }
        else if (Offer.Round != 1 || !ScoutBoard(Projection, Models, State, SquadB) ||
            !Exact(SquadB, TEXT("army-beta:scout-redeploy-unit")) || (bViewerB && !ScoutCommandGrants(Projection, 2))) { return {}; }
        // Only A's opening squad workflow accepts an Assault declaration.
        // The type comes from Core, never from the prior move or a weapon name.
        using Squad = FLiveCoreShootingOffer::EInPhaseSquad;
        if (IsString(Proposal, TEXT("selected_shooting_type"), TEXT("normal"))) { Offer.InPhaseSquad = Squad::Normal; }
        else if (Offer.Round == 1 && !bViewerB && IsString(Proposal, TEXT("selected_shooting_type"), TEXT("assault")))
        { Offer.InPhaseSquad = Squad::Assault; }
        else { return {}; }
        Offer.SquadGameId = GameId;
    }
    else if (!IsString(Proposal, TEXT("selected_shooting_type"), TEXT("normal"))) { return {}; }
    if (!ReadShots(Proposal, Models, Offer, Ruleset, Projection, State) ||
        (Offer.UsesScoutRifles() && !ScoutShootingSnapshot(State, Offer))) { return {}; }
    return MakeShared<FLiveCoreShootingOffer>(MoveTemp(Offer));
}

// The issued target profile can include attack modifiers. Never derive the
// allocation from the unmodified weapon, or recompute any modifier here.
bool ReadMeleeProfile(const TSharedPtr<FJsonObject>& Weapon, const FLiveCoreMeleeOffer& Offer,
    const FString& SelectionSource, FLiveCoreMeleeProfile& Profile)
{
    const auto Base = Object(Weapon, TEXT("weapon_profile"));
    const auto Context = Object(Weapon, TEXT("weapon_ability_selection_context"));
    const TArray<TSharedPtr<FJsonValue>>* Targets = nullptr;
    bool bExtra = true;
    int64 Effective = 0;
    if (!Weapon || Weapon->Values.Num() != 11 ||
        !IsString(Weapon, TEXT("model_instance_id"), *Offer.AttackerModelId) ||
        !IsString(Weapon, TEXT("wargear_id"), *Offer.WargearId) ||
        !IsString(Weapon, TEXT("weapon_instance_id"), *Offer.WeaponId) ||
        !String(Weapon, TEXT("weapon_profile_id"), Profile.ProfileId) || !SafeId(Profile.ProfileId) ||
        !String(Base, TEXT("name"), Profile.WeaponName) || Profile.WeaponName.TrimStartAndEnd().IsEmpty() ||
        !Boolean(Weapon, TEXT("is_extra_attacks"), bExtra) || bExtra ||
        !ExactStrings(Weapon, TEXT("engaged_target_unit_instance_ids"), {*Offer.TargetUnitId}) ||
        !ExactStrings(Weapon, TEXT("required_weapon_ability_selections"), {}) ||
        !Revision(Weapon, TEXT("fixed_attacks"), Effective) || Effective < 1 || Effective > MAX_int32 ||
        !MatchesInteger(Weapon, TEXT("maximum_declared_targets"), Effective) ||
        !IsString(Context, TEXT("weapon_instance_id"), *Offer.WeaponId) || Context->Values.Num() != 3 ||
        !IsString(Context, TEXT("source_request_id"), *SelectionSource) ||
        !Array(Context, TEXT("target_profiles"), Targets) || Targets->Num() != 1 ||
        (*Targets)[0]->Type != EJson::Object) { return false; }

    const auto Target = (*Targets)[0]->AsObject();
    if (Target->Values.Num() != 2 || !IsString(Target, TEXT("target_unit_instance_id"), *Offer.TargetUnitId))
    { return false; }
    const auto Applied = Object(Target, TEXT("weapon_profile"));
    for (const auto& Detail : {Base, Applied})
    {
        const auto Range = Object(Detail, TEXT("range_profile"));
        if (!IsString(Detail, TEXT("profile_id"), *Profile.ProfileId) ||
            !IsString(Detail, TEXT("name"), *Profile.WeaponName) ||
            !IsString(Range, TEXT("kind"), TEXT("melee")) || !Null(Range, TEXT("distance_inches")) ||
            !ExactStrings(Detail, TEXT("abilities"), {}) || !ExactStrings(Detail, TEXT("keywords"), {}))
        { return false; }
    }

    const auto RawCount = Object(Base, TEXT("attack_profile"));
    const auto Count = Object(Applied, TEXT("attack_profile"));
    int64 Original = 0;
    if (!Null(RawCount, TEXT("dice_expression")) || !Revision(RawCount, TEXT("fixed_attacks"), Original) ||
        Original < 1 || !Null(Count, TEXT("dice_expression")) || !MatchesInteger(Count, TEXT("fixed_attacks"), Effective))
    { return false; }
    if (Field(Count, TEXT("source_fixed_value")).IsValid())
    {
        if (!MatchesInteger(Count, TEXT("source_fixed_value"), Original)) { return false; }
    }
    else if (Effective != Original) { return false; }
    Profile.Attacks = static_cast<int32>(Effective);
    return true;
}

bool ReadMeleeWeapon(const TSharedPtr<FJsonObject>& Proposal, const TSharedPtr<FJsonObject>& Models,
    FLiveCoreMeleeOffer& Offer)
{
    const TArray<TSharedPtr<FJsonValue>>* Weapons = nullptr;
    TArray<FString> Targets;
    const bool bReturn = Exact(Offer.ViewerId, TEXT("player-a"));
    const TCHAR* Opponent = bReturn ? TEXT("player-b") : TEXT("player-a");
    if (!Models || Models->Values.Num() != 2 || (bReturn && !BothFightVehicles(Models)) ||
        !StringIds(Proposal, TEXT("target_unit_instance_ids"), Targets) || Targets.Num() != 1 ||
        !SafeId(Targets[0]) || Exact(Targets[0], Offer.UnitId) ||
        !SinglePlacedModel(Models, Offer.UnitId, Offer.ViewerId, Offer.AttackerModelId) || !SafeId(Offer.AttackerModelId) ||
        !SinglePlacedModel(Models, Targets[0], Opponent, Offer.TargetModelId) || !SafeId(Offer.TargetModelId) ||
        !Array(Proposal, TEXT("available_weapons"), Weapons) || Weapons->Num() != 2 ||
        (*Weapons)[0]->Type != EJson::Object || (*Weapons)[1]->Type != EJson::Object) { return false; }

    Offer.TargetUnitId = Targets[0];
    const auto First = (*Weapons)[0]->AsObject();
    // Core presents the activation result under separate viewer namespaces
    // for source_request_id and source_decision_result_id. Bind both rows
    // to the same context, retaining the original proposal IDs for submission.
    FString SelectionSource;
    if (!String(First, TEXT("weapon_instance_id"), Offer.WeaponId) || !SafeId(Offer.WeaponId) ||
        !String(First, TEXT("wargear_id"), Offer.WargearId) || !SafeId(Offer.WargearId) ||
        !String(Object(First, TEXT("weapon_ability_selection_context")), TEXT("source_request_id"), SelectionSource) ||
        !SafeId(SelectionSource) || Exact(SelectionSource, Offer.RequestId) ||
        Exact(SelectionSource, Offer.SourceRequestId) || Exact(SelectionSource, Offer.SourceResultId)) { return false; }

    for (const auto& Weapon : *Weapons)
    {
        FLiveCoreMeleeProfile Profile;
        if (!ReadMeleeProfile(Weapon->AsObject(), Offer, SelectionSource, Profile)) { return false; }
        Offer.Profiles.Add(MoveTemp(Profile));
    }
    if (bReturn)
    {
        // Keep the two issued variants in Core's order and use only the
        // target-specific fixed counts validated by ReadMeleeProfile.
        const auto HasProfile = [&Offer](const TCHAR* Name)
        {
            return Offer.Profiles.ContainsByPredicate([Name](const FLiveCoreMeleeProfile& Profile)
            { return Exact(Profile.WeaponName, Name); });
        };
        if (!HasProfile(TEXT("Great cleaver of Khorne - strike")) ||
            !HasProfile(TEXT("Great cleaver of Khorne - sweep"))) { return false; }
    }
    return !Exact(Offer.Profiles[0].ProfileId, Offer.Profiles[1].ProfileId) &&
        !Exact(Offer.Profiles[0].WeaponName, Offer.Profiles[1].WeaponName);
}

TSharedPtr<const FLiveCoreMeleeOffer> MeleeOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models, const FString& GameId,
    const FString& SessionId, const FLiveCoreState& State)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    FLiveCoreMeleeOffer Offer;
    Offer.SessionId = SessionId;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    if (GameId.IsEmpty() || !SafeId(Offer.RequestId) || !KnownPlayer(Offer.ViewerId) ||
        !IsString(Projection, TEXT("game_id"), *GameId) || !IsString(Projection, TEXT("viewer_player_id"), *Offer.ViewerId) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) ||
        !Revision(Projection, TEXT("battle_round"), Offer.Round) || Offer.Round != 1 ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !ExactStrings(Payload, TEXT("nested_interaction_requests"), {}) || Payload->Values.Num() != 2 ||
        !Proposal || Proposal->Values.Num() != 14 ||
        !Exact(OfferDigest(Proposal), OfferDigest(Object(Projection, TEXT("pending_proposal"))))) { return {}; }

    FString Ruleset;
    if (!IsString(Proposal, TEXT("request_id"), *Offer.RequestId) ||
        !IsString(Proposal, TEXT("decision_type"), TEXT("submit_melee_declaration")) ||
        !IsString(Proposal, TEXT("proposal_kind"), TEXT("melee_declaration")) ||
        !IsString(Proposal, TEXT("phase"), TEXT("fight")) || !MatchesInteger(Proposal, TEXT("battle_round"), Offer.Round) ||
        !IsString(Proposal, TEXT("game_id"), *GameId) || !IsString(Proposal, TEXT("actor_id"), *Offer.ViewerId) ||
        !IsString(Proposal, TEXT("active_player_id"), TEXT("player-b")) ||
        !String(Proposal, TEXT("unit_instance_id"), Offer.UnitId) || !SafeId(Offer.UnitId) ||
        !String(Proposal, TEXT("source_decision_request_id"), Offer.SourceRequestId) || !SafeId(Offer.SourceRequestId) ||
        !String(Proposal, TEXT("source_decision_result_id"), Offer.SourceResultId) || !SafeId(Offer.SourceResultId) ||
        Exact(Offer.SourceRequestId, Offer.RequestId) || Exact(Offer.SourceResultId, Offer.RequestId) ||
        Exact(Offer.SourceRequestId, Offer.SourceResultId) ||
        !String(Proposal, TEXT("ruleset_descriptor_hash"), Ruleset) || !SafeId(Ruleset) ||
        !DeclarationInteraction(Pending, Offer.UnitId, true) || !ReadMeleeWeapon(Proposal, Models, Offer)) { return {}; }
    return MakeShared<FLiveCoreMeleeOffer>(MoveTemp(Offer));
}

// A single parameterized decline form serves three distinct reaction windows.
struct FDeclinePattern
{
    const TCHAR* Phase;
    const TCHAR* Step;
    const TCHAR* TriggerKind;
    const TCHAR* Stratagem;
    const TCHAR* SourceRule;
    const TCHAR* TargetPolicy;
    const TCHAR* DescriptorId;
};

constexpr FDeclinePattern OverwatchWindow{
    TEXT("movement"), TEXT("end_movement_phase_reactions"), TEXT("end_phase"), TEXT("fire-overwatch"),
    TEXT("core:fire-overwatch"), TEXT("out_of_phase_shooting_unit"), TEXT("core-fire-overwatch-end-opponent-movement")};
constexpr FDeclinePattern CounterWindow{
    TEXT("fight"), TEXT("fight"), TEXT("just_after_enemy_unit_has_fought"), TEXT("counteroffensive"),
    TEXT("core:counteroffensive"), TEXT("counteroffensive_unit"), TEXT("core-counteroffensive-after-enemy-fought")};
constexpr FDeclinePattern HeroicWindow{
    TEXT("charge"), TEXT("charge_phase_end_reactions"), TEXT("end_phase"), TEXT("heroic-intervention"),
    TEXT("core:heroic-intervention"), TEXT("heroic_intervention_unit"), TEXT("core-heroic-intervention-end-opponent-charge")};

bool IsDeclineWindow(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const FLiveCoreState& State, const FDeclinePattern& Pattern, LiveCoreProtocol::ECoreProfile Profile, bool& bComplete)
{
    const auto& [Phase, Step, TriggerKind, Stratagem, SourceRule, TargetPolicy, DescriptorId] = Pattern;
    if (&Pattern == &HeroicWindow)
    {
        const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
        const TArray<TSharedPtr<FJsonValue>>* Refs = nullptr;
        if (!IsString(Board, TEXT("request_id"), *State.RequestId) ||
            !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) ||
            !ExactStrings(Board, TEXT("measurement_overlays"), {}) || !ExactStrings(Board, TEXT("path_overlays"), {}) ||
            !Array(Board, TEXT("legal_candidate_refs"), Refs) || Board->Values.Num() != 5 ||
            Refs->Num() != 1 || (*Refs)[0]->Type != EJson::Object) { return false; }
        const auto Ref = (*Refs)[0]->AsObject();
        if (!IsString(Ref, TEXT("reference_kind"), TEXT("decision_option")) ||
            !IsString(Ref, TEXT("reference_id"), TEXT("submit_parameterized_payload")) || Ref->Values.Num() != 2)
        { return false; }
    }
    const bool bOverwatch = &Pattern == &OverwatchWindow;
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Parent = Object(Payload, TEXT("parent"));
    const auto Handler = Object(Payload, TEXT("handler_payload"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    const auto Catalog = Object(Proposal, TEXT("catalog_record"));
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto CatalogTiming = Object(Definition, TEXT("timing"));
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Reaction = Object(Payload, TEXT("reaction_window"));
    const auto Timing = Object(Reaction, TEXT("timing_window"));
    const auto Descriptor = Object(Timing, TEXT("descriptor"));
    const FString& Viewer = State.ViewerPlayerId;
    const auto IsTrue = [](const TSharedPtr<FJsonObject>& Source, const TCHAR* Name)
    {
        bool Value = false;
        return Boolean(Source, Name, Value) && Value;
    };
    const auto TargetSpec = Object(Definition, TEXT("target_spec"));
    bool bDisabled = true, bEnumerable = true;
    if (!IsTrue(Payload, TEXT("declinable")) || !IsTrue(Handler, TEXT("declinable")) ||
        !IsTrue(Payload, TEXT("interrupts_parent")) || !IsTrue(Reaction, TEXT("blocks_parent")) ||
        !ExactStrings(Reaction, TEXT("eligible_player_ids"), {*Viewer}) ||
        State.RequestId.TrimStartAndEnd().IsEmpty() || !IsString(Proposal, TEXT("request_id"), *State.RequestId) ||
        !IsString(Proposal, TEXT("actor_id"), *Viewer) || !IsString(Proposal, TEXT("decision_type"), *State.RequestType) ||
        !IsString(Proposal, TEXT("proposal_kind"), TEXT("stratagem_target_binding")) ||
        !Null(Proposal, TEXT("target_binding")) || !Null(Proposal, TEXT("effect_selection")) ||
        !Boolean(Catalog, TEXT("disabled"), bDisabled) || bDisabled ||
        !IsString(Definition, TEXT("stratagem_id"), Stratagem) ||
        !Boolean(TargetSpec, TEXT("enumerable"), bEnumerable) || bEnumerable ||
        !IsString(TargetSpec, TEXT("target_kind"), TEXT("friendly_unit")) ||
        !IsString(TargetSpec, TEXT("target_policy_id"), TargetPolicy) ||
        !IsString(Definition, TEXT("handler_id"), SourceRule)) { return false; }
    const FString Digest = OfferDigest(Proposal);
    if (Digest.IsEmpty() || !Exact(Digest, OfferDigest(Object(Projection, TEXT("pending_proposal")))) ||
        !Exact(Digest, OfferDigest(Object(Handler, TEXT("proposal_request"))))) { return false; }

    FString Game, Active, Window;
    int64 Round = 0;
    if (!IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("current_battle_phase"), Phase) ||
        !String(Projection, TEXT("game_id"), Game) || Game.TrimStartAndEnd().IsEmpty() ||
        !String(Projection, TEXT("active_player_id"), Active) || !KnownPlayer(Active) || Exact(Active, Viewer) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !IsString(Context, TEXT("player_id"), *Viewer) || !IsString(Context, TEXT("trigger_kind"), TriggerKind) ||
        !IsString(Parent, TEXT("phase"), Phase) ||
        !String(Context, TEXT("timing_window_id"), Window) || Window.TrimStartAndEnd().IsEmpty() ||
        !IsString(CatalogTiming, TEXT("trigger_kind"), TriggerKind) ||
        !IsString(CatalogTiming, TEXT("phase"), Phase) ||
        (!Null(CatalogTiming, TEXT("timing_window_id")) && !IsString(CatalogTiming, TEXT("timing_window_id"), *Window)) ||
        (bOverwatch && (!IsString(Trigger, TEXT("timing_window_id"), *Window) || Trigger->Values.Num() != 2 ||
            !IsString(Trigger, TEXT("trigger_window"), TEXT("end_opponent_movement_phase")))) ||
        !IsString(Timing, TEXT("window_id"), *Window) ||
        !IsString(Descriptor, TEXT("trigger_kind"), TriggerKind) ||
        !IsString(Descriptor, TEXT("phase"), Phase) ||
        !IsString(Descriptor, TEXT("descriptor_id"), DescriptorId) ||
        !IsString(Descriptor, TEXT("source_rule_id"), SourceRule) ||
        !IsString(Descriptor, TEXT("source_step"), Step) ||
        !IsString(Parent, TEXT("step"), Step) ||
        !Exact(OfferDigest(Trigger), OfferDigest(Object(Descriptor, TEXT("metadata"))))) { return false; }
    for (const auto& Copy : {Context, Timing})
    {
        if (!IsString(Copy, TEXT("game_id"), *Game) || !IsString(Copy, TEXT("active_player_id"), *Active) ||
            !IsString(Copy, TEXT("phase"), Phase) || !MatchesInteger(Copy, TEXT("battle_round"), Round)) { return false; }
    }
    bComplete = SafeId(State.RequestId) && SafeId(Window) && Payload->Values.Num() == 6 &&
        Handler->Values.Num() == 2 && Parent->Values.Num() == 2 && Proposal->Values.Num() == 8 &&
        Reaction->Values.Num() == 3 && Timing->Values.Num() == 7 && Descriptor->Values.Num() == 6 &&
        Catalog->Values.Num() == 5 && CatalogTiming->Values.Num() == 3;
    if (!bOverwatch && !bComplete) { return false; }
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(Interaction, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(Pending, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object ||
        !Array(Interaction, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object)
    { return false; }
    const auto Option = (*Options)[0]->AsObject();
    const auto OptionPayload = Object(Option, TEXT("payload"));
    const auto Variant = (*Variants)[0]->AsObject();
    // The issued proposal and variant keep their binding IDs. Both schema refs describe the submission.
    const bool bCore494 = Profile == LiveCoreProtocol::ECoreProfile::Core494;
    if (bCore494 && (!ExactStrings(Interaction, TEXT("selected_entity_ids"), {}) ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) ||
        !MatchesInteger(Constraints, TEXT("maximum_selections"), 1))) { return false; }
    if (bCore494)
    {
        const auto Hints = Object(Interaction, TEXT("display_hints"));
        bComplete = bComplete && Pending->Values.Num() == 8 && ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) &&
            Interaction->Values.Num() == 9 && Variant->Values.Num() == 5 && Constraints->Values.Num() == 12 &&
            IsString(Variant, TEXT("display_label"), TEXT("Confirm Selection")) &&
            IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Selection")) &&
            Null(Hints, TEXT("decline_label")) && Hints->Values.Num() == 2 &&
            ExactStrings(Constraints, TEXT("placement_kinds"), {}) && Null(Constraints, TEXT("exact_model_count")) &&
            Null(Constraints, TEXT("minimum_enemy_distance_in")) && Null(Constraints, TEXT("maximum_distance_in")) &&
            Null(Constraints, TEXT("must_preserve_coherency")) && Null(Constraints, TEXT("may_enter_engagement_range"));
        if (!bOverwatch && !bComplete) { return false; }
    }
    const TCHAR* Schema = bCore494
        ? TEXT("proposal-payload.schema.json#/$defs/stratagem_target_submission")
        : TEXT("proposal-payload.schema.json#/$defs/stratagem_target_binding");
    return IsString(Option, TEXT("option_id"), TEXT("submit_parameterized_payload")) &&
        Option->Values.Num() == 3 && IsString(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) &&
        IsString(OptionPayload, TEXT("submission_kind"), TEXT("parameterized")) && OptionPayload->Values.Num() == 1 &&
        IsString(Interaction, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        IsString(Interaction, TEXT("interaction_kind"), TEXT("entity_selection")) &&
        IsString(Interaction, TEXT("submission_kind"), TEXT("parameterized")) &&
        IsString(Interaction, TEXT("proposal_kind"), TEXT("stratagem_target_binding")) &&
        IsString(Variant, TEXT("variant_id"), TEXT("stratagem_target_binding")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("entity_selection")) &&
        ExactStrings(Interaction, TEXT("required_inputs"), {TEXT("selected_entities")}) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_entities")}) &&
        ExactStrings(Constraints, TEXT("entity_kinds"), {TEXT("target")}) &&
        IsString(Variant, TEXT("proposal_schema_ref"), Schema) &&
        IsString(Constraints, TEXT("proposal_schema_ref"), Schema) &&
        IsString(Constraints, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json")) &&
        ExactStrings(Constraints, TEXT("candidate_option_ids"), {TEXT("submit_parameterized_payload")});
}

bool PaidStratagemPolicy(const TSharedPtr<FJsonObject>& Policy)
{
    const auto Flag = [&Policy](const TCHAR* Key, bool Expected)
    {
        bool Value = false;
        return Boolean(Policy, Key, Value) && Value == Expected;
    };
    return Policy && Policy->Values.Num() == 6 && Flag(TEXT("same_stratagem_per_phase"), true) &&
        Flag(TEXT("same_unit_target_per_phase"), true) && Flag(TEXT("once_per_turn"), false) &&
        Flag(TEXT("once_per_battle"), false) && Flag(TEXT("once_per_target_per_phase"), false) &&
        Flag(TEXT("allow_battle_shocked_targets"), false);
}

// The same three visible cards must identify Khârn and the two Lords before
// payment and when Core subsequently offers the single interrupted Charge.
bool FrayBoard(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, TArray<FLiveCoreFrayBinding::FMember>& Members, FString& Hero)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    const auto Cards = Object(Projection, TEXT("model_display_by_id"));
    if (State.Models.Num() != 3 || State.UnplacedModelCount || !Models || Models->Values.Num() != 3 ||
        !Units || Units->Values.Num() != 3 || !Cards || Cards->Values.Num() != 3) { return false; }

    TSet<FString> Ids, LordOwners;
    for (const auto& Item : State.Models)
    {
        const auto Model = Object(Models, *Item.Id);
        const auto Card = Object(Cards, *Item.Id);
        FString Rules;
        // PlacedUnitId is a consistency check on the visible membership join.
        // The proposal uses only Core's explicit rules_unit_instance_id.
        if (!String(Model, TEXT("rules_unit_instance_id"), Rules) || !SafeId(Rules) ||
            !IsString(Model, TEXT("unit_instance_id"), *Rules) || !Exact(Item.PlacedUnitId, Rules) ||
            !SafeId(Item.Id) || !KnownPlayer(Item.OwnerPlayerId) || Ids.Contains(Item.Id) ||
            Ids.Contains(Rules) || Item.Id == Rules) { return false; }
        Ids.Add(Item.Id);
        Ids.Add(Rules);
        const auto Unit = Object(Units, *Rules);
        const bool bHero = IsString(Unit, TEXT("datasheet_id"), TEXT("000002622"));
        const TCHAR* Sheet = bHero ? TEXT("000002622") : TEXT("000002642");
        const int32 Wounds = bHero ? 5 : 24;
        if (!ExactStrings(Unit, TEXT("model_instance_ids"), {*Item.Id}) ||
            !IsString(Unit, TEXT("datasheet_id"), Sheet) || !IsString(Card, TEXT("datasheet_id"), Sheet) ||
            !Item.Wounds || Item.Wounds->Starting != Wounds || Item.Wounds->Remaining != Wounds) { return false; }
        if (bHero)
        {
            if (!Hero.IsEmpty() || !Exact(Item.OwnerPlayerId, State.ViewerPlayerId)) { return false; }
            Hero = Rules;
        }
        else { LordOwners.Add(Item.OwnerPlayerId); }
        Members.Add(FLiveCoreFrayBinding::FMember{Item.Id, Rules, Item.OwnerPlayerId, Wounds});
    }
    return !Hero.IsEmpty() && LordOwners.Num() == 2;
}

// The request does not enumerate legal targets. Identify the one supported
// friendly proposal from the viewer’s three visible, ordinary rules units.
// Core alone decides eligibility, cost, charge options and movement.
TSharedPtr<const FLiveCoreFrayBinding> FrayBinding(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Models, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Catalog, const FLiveCoreState& State, int32 Cost)
{
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const TArray<TSharedPtr<FJsonValue>>* Refs = nullptr;
    if (!Array(BoardUI, TEXT("legal_candidate_refs"), Refs) || Refs->Num() != 1 || (*Refs)[0]->Type != EJson::Object) { return {}; }
    const auto Ref = (*Refs)[0]->AsObject();
    if (!IsString(Ref, TEXT("reference_kind"), TEXT("decision_option")) || Ref->Values.Num() != 2 ||
        !IsString(Ref, TEXT("reference_id"), TEXT("submit_parameterized_payload")) ||
        !Exact(State.ViewerPlayerId, TEXT("player-a")) || !IsString(Context, TEXT("active_player_id"), TEXT("player-b")) ||
        !MatchesInteger(Context, TEXT("battle_round"), 1) || !ExactStrings(Projection, TEXT("public_stratagem_use_records"), {}) ||
        !IsString(BoardUI, TEXT("request_id"), *State.RequestId) || !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {}) ||
        !State.PublicPoints || State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2 || Cost != 2) { return {}; }
    auto Result = MakeShared<FLiveCoreFrayBinding>();
    FString Hero;
    if (!FrayBoard(Projection, Models, State, Result->Members, Hero)) { return {}; }
    Result->Proposal = FLiveCoreStratagemBinding{Context, Catalog, {Hero, Cost}};
    return Result;
}

// Heroic Intervention is offered to the opponent while Charge is suspended.
// The catalog describes possible uses. A free decline never binds a unit or mode.
TSharedPtr<const FLiveCoreHeroicOffer> HeroicOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models,
    const FString& SessionId, const FString& GameId, const FLiveCoreState& State)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Timing = Object(Object(Payload, TEXT("reaction_window")), TEXT("timing_window"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Record = Object(Proposal, TEXT("catalog_record"));
    const auto Rule = Object(Record, TEXT("definition"));
    const auto Spec = Object(Rule, TEXT("target_spec"));
    const auto Effects = Object(Rule, TEXT("effect_payload"));
    const TArray<TSharedPtr<FJsonValue>>* Modes = nullptr;
    FString RecordId, Window, Active;
    int64 Cost = 0;
    if (!SafeId(GameId) || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !Null(Timing, TEXT("trigger_event_id")) || Context->Values.Num() != 8 ||
        !String(Context, TEXT("timing_window_id"), Window) || !ScoringAlias(Window, TEXT("view-window-")) ||
        !IsString(Trigger, TEXT("trigger_window"), TEXT("end_opponent_charge_phase")) || Trigger->Values.Num() != 4 ||
        !IsString(Trigger, TEXT("timing_window_id"), *Window) ||
        !IsString(Trigger, TEXT("reacting_player_id"), *State.ViewerPlayerId) ||
        !String(Trigger, TEXT("active_player_id"), Active) || !IsString(Context, TEXT("active_player_id"), *Active) ||
        !String(Record, TEXT("record_id"), RecordId) || !ScoringAlias(RecordId, TEXT("view-record-")) ||
        !IsString(Record, TEXT("availability_kind"), TEXT("core")) || !Null(Record, TEXT("detachment_id")) ||
        !IsString(Rule, TEXT("name"), TEXT("Heroic Intervention")) || Rule->Values.Num() != 15 ||
        !IsString(Rule, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:heroic-intervention")) ||
        !IsString(Rule, TEXT("category"), TEXT("strategic_ploy")) ||
        !Revision(Rule, TEXT("command_point_cost"), Cost) || Cost != 1 ||
        !IsString(Rule, TEXT("when_descriptor"), TEXT("end of the opponent charge phase")) ||
        !IsString(Rule, TEXT("target_descriptor"), TEXT("one friendly unengaged unit within 12 inches of enemy units; ")
            TEXT("vehicles must be character or walker units")) ||
        !IsString(Rule, TEXT("effect_descriptor"), TEXT("resolve a charge using Leap to Defend or the +1CP Into the Fray mode")) ||
        !IsString(Rule, TEXT("restrictions_descriptor"), TEXT("matched play same stratagem per phase")) ||
        !Null(Object(Rule, TEXT("timing")), TEXT("timing_window_id")) ||
        !PaidStratagemPolicy(Object(Rule, TEXT("restriction_policy"))) ||
        !ExactStrings(Rule, TEXT("eligible_roll_types"), {}) || Spec->Values.Num() != 8 ||
        !ExactStrings(Spec, TEXT("required_keywords"), {}) || !ExactStrings(Spec, TEXT("required_keywords_any"), {}) ||
        !ExactStrings(Spec, TEXT("required_faction_keywords"), {}) || !ExactStrings(Spec, TEXT("excluded_keywords"), {}) ||
        !ExactStrings(Spec, TEXT("excluded_faction_keywords"), {}) ||
        !Array(Effects, TEXT("modes"), Modes) || Effects->Values.Num() != 1 || Modes->Num() != 2) { return {}; }
    for (int32 Index = 0; Index < Modes->Num(); ++Index)
    {
        const auto& Entry = (*Modes)[Index];
        const auto Mode = Entry->Type == EJson::Object ? Entry->AsObject() : nullptr;
        if (!IsString(Mode, TEXT("mode"), Index == 0 ? TEXT("leap_to_defend") : TEXT("into_the_fray")) ||
            Mode->Values.Num() != 2 || !MatchesInteger(Mode, TEXT("additional_command_point_cost"), Index)) { return {}; }
    }
    auto Offer = MakeShared<FLiveCoreHeroicOffer>();
    Offer->SessionId = SessionId;
    Offer->ViewerId = State.ViewerPlayerId;
    Offer->RequestId = State.RequestId;
    Offer->Revision = State.ProjectionRevision;
    Offer->ProjectionVersion = State.ProjectionVersion;
    Offer->bDiagnostic = false;
    Offer->GameId = GameId;
    Offer->BaseCost = static_cast<int32>(Cost);
    // The exact two-mode catalog above fixes Into the Fray's additional cost at 1 CP.
    Offer->IntoTheFray = FrayBinding(Projection, Models, Context, Record, State, Offer->BaseCost + 1);
    return Offer;
}

// The only supported board has one ordinary Scout squad on each side.
// Proposed always identifies B's squad, whether shooting or defending.
// PlacedUnitId already requires visible, consistent card and rules-unit joins.
// No check here predicts which shots, if any, Core will allow.
bool ScoutSquads(const FLiveCoreState& State, const FString& Proposed)
{
    if (!SafeId(Proposed) || State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
    FString Other;
    int32 Friendly = 0;
    for (const auto& Model : State.Models)
    {
        if (Exact(Model.OwnerPlayerId, TEXT("player-b")))
        {
            if (!Exact(Model.PlacedUnitId, Proposed)) { return false; }
            ++Friendly;
        }
        else
        {
            if (!Exact(Model.OwnerPlayerId, TEXT("player-a")) || Model.PlacedUnitId.IsEmpty() ||
                Model.PlacedUnitId.Equals(Proposed, ESearchCase::IgnoreCase)) { return false; }
            if (Other.IsEmpty()) { Other = Model.PlacedUnitId; }
            else if (!Exact(Model.PlacedUnitId, Other)) { return false; }
        }
    }
    return Friendly == 5;
}

bool ScoutBoard(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, FString& Proposed)
{
    const auto Cards = Object(Projection, TEXT("unit_display_by_id"));
    const auto Details = Object(Projection, TEXT("model_display_by_id"));
    constexpr const TCHAR* Sheet = TEXT("core-intercessor-like-infantry");
    for (const auto& Model : State.Models)
    {
        if (Model.PlacedUnitId.IsEmpty() || !IsString(Object(Cards, *Model.PlacedUnitId), TEXT("datasheet_id"), Sheet) ||
            !IsString(Object(Details, *Model.Id), TEXT("datasheet_id"), Sheet)) { return false; }
        if (Exact(Model.OwnerPlayerId, TEXT("player-b")) && Proposed.IsEmpty() &&
            !String(Object(Models, *Model.Id), TEXT("rules_unit_instance_id"), Proposed)) { return false; }
    }
    if (!ScoutSquads(State, Proposed)) { return false; }
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        if (!IsString(Row, TEXT("state"), TEXT("placed")) &&
            (!IsString(Row, TEXT("owner_player_id"), TEXT("player-a")) ||
             !MatchesUnitLocation(Row, ELiveCoreUnitLocation::Reserve, FString()))) { return false; }
    }
    return true;
}

// Each paid use must end its own player's ledger, with no duplicate debit.
bool SnapDebit(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Use, const TCHAR* Player)
{
    const TArray<TSharedPtr<FJsonValue>> *Ledgers = nullptr, *Transactions = nullptr;
    FString UseId, TransactionId;
    if (!String(Use, TEXT("use_id"), UseId) || !SafeId(UseId) ||
        !String(Use, TEXT("command_point_transaction_id"), TransactionId) || !SafeId(TransactionId) ||
        !Array(Projection, TEXT("public_command_point_ledgers"), Ledgers)) { return false; }
    bool bFound = false;
    for (const auto& Entry : *Ledgers)
    {
        if (Entry->Type != EJson::Object) { return false; }
        const auto Ledger = Entry->AsObject();
        const bool bOwn = IsString(Ledger, TEXT("player_id"), Player);
        if (!Array(Ledger, TEXT("transactions"), Transactions)) { return false; }
        for (int32 I = 0; I < Transactions->Num(); ++I)
        {
            if (bOwn && I == Transactions->Num() - 1) { break; }
            const auto& Row = (*Transactions)[I];
            if (Row->Type != EJson::Object || IsString(Row->AsObject(), TEXT("transaction_id"), *TransactionId) ||
                (bOwn && IsString(Row->AsObject(), TEXT("source_kind"), TEXT("stratagem_spend"))) ||
                IsString(Row->AsObject(), TEXT("source_id"), *UseId)) { return false; }
        }
        if (!bOwn) { continue; }
        if (bFound || Transactions->IsEmpty() || Transactions->Last()->Type != EJson::Object) { return false; }
        const auto Debit = Transactions->Last()->AsObject();
        bool bExempt = true;
        if (!IsString(Debit, TEXT("transaction_id"), *TransactionId) || Debit->Values.Num() != 7 ||
            !IsString(Debit, TEXT("player_id"), Player) || !MatchesInteger(Debit, TEXT("battle_round"), 1) ||
            !IsString(Debit, TEXT("source_kind"), TEXT("stratagem_spend")) || !IsString(Debit, TEXT("source_id"), *UseId) ||
            !IsMinusOne(Debit, TEXT("amount")) || !Boolean(Debit, TEXT("cap_exempt"), bExempt) || bExempt) { return false; }
        bFound = true;
    }
    return bFound;
}

bool ScoutShootingSnapshot(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer)
{
    const auto& Points = State.PublicPoints;
    const bool bInPhase = Offer.IsInPhaseSquad();
    const bool bShooterB = Exact(Offer.ViewerId, TEXT("player-b"));
    const FString& SquadA = bShooterB ? Offer.TargetUnitId : Offer.UnitId;
    const FString& SquadB = bShooterB ? Offer.UnitId : Offer.TargetUnitId;
    if (bInPhase == Offer.bOverwatchSnap ||
        !KnownPlayer(Offer.ViewerId) || (Offer.bOverwatchSnap && !bShooterB) ||
        !Exact(State.Phase, bInPhase ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
        !Exact(SquadA, TEXT("army-alpha:scout-redeploy-unit")) ||
        !Exact(SquadB, TEXT("army-beta:scout-redeploy-unit")) ||
        !Points || Points->Revision != Offer.Revision || Points->ProjectionVersion != Offer.ProjectionVersion ||
        !Exact(Points->SessionId, Offer.SessionId) || !Exact(Points->ViewerPlayerId, Offer.ViewerId)) { return false; }
    if (Offer.Round == 2)
    {
        const int32 Balance = bShooterB ? 4 : 3;
        if (Offer.OutOfRangeTargetIds.Num() != (bShooterB ? 2 : 0)) { return false; }
        if (bShooterB)
        {
            for (const auto& Unit : ScoutArrivalUnits)
            {
                if (Unit.ReserveKind && !Offer.OutOfRangeTargetIds.ContainsByPredicate(
                    [&](const FString& Id) { return Exact(Id, Unit.Id); })) { return false; }
            }
        }
        return Offer.InPhaseSquad == ELiveCoreInPhaseSquad::Normal &&
            Points->CommandA == Balance && Points->CommandB == Balance && Points->VictoryA == 0 && Points->VictoryB == 0 &&
            ScoutArrivalMembers(State, Offer);
    }
    if (Offer.Round != 1 || !ScoutSquads(State, SquadB)) { return false; }
    if (bInPhase && bShooterB)
    {
        if (Offer.InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Offer.EligibleCount != 4 ||
            Points->CommandA != 2 || Points->CommandB != 2 || Points->VictoryA != 0 || Points->VictoryB != 0) { return false; }
    }
    else if (Points->CommandA != 1 || Points->CommandB != (bInPhase ? 1 : 0)) { return false; }
    for (const auto& Model : State.Models)
    {
        if (Exact(Model.OwnerPlayerId, TEXT("player-a")) && !Exact(Model.PlacedUnitId, SquadA)) { return false; }
    }
    return true;
}

bool PaidSnapUse(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Use,
    const TCHAR* Player, const FString& Unit)
{
    const auto Target = Object(Use, TEXT("target_binding"));
    bool bResolved = false;
    return Use && Use->Values.Num() == 23 &&
        IsString(Use, TEXT("player_id"), Player) && IsString(Use, TEXT("active_player_id"), TEXT("player-a")) &&
        MatchesInteger(Use, TEXT("battle_round"), 1) && IsString(Use, TEXT("phase"), TEXT("movement")) &&
        Boolean(Use, TEXT("effects_resolved"), bResolved) && bResolved && Null(Use, TEXT("unresolved_reason")) &&
        Null(Use, TEXT("effect_selection")) && Null(Use, TEXT("effect_payload")) &&
        MatchesInteger(Use, TEXT("command_point_cost"), 1) && ExactStrings(Use, TEXT("command_point_modifier_ids"), {}) &&
        ExactStrings(Use, TEXT("command_point_modifier_source_ids"), {}) && SnapDebit(Projection, Use, Player) &&
        IsString(Target, TEXT("target_kind"), TEXT("friendly_unit")) && Target->Values.Num() == 3 &&
        IsString(Target, TEXT("target_player_id"), Player) && IsString(Target, TEXT("target_unit_instance_id"), *Unit) &&
        ExactStrings(Use, TEXT("targeted_unit_instance_ids"), {*Unit}) &&
        ExactStrings(Use, TEXT("affected_unit_instance_ids"), {*Unit});
}

bool PaidOverwatch(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Use,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FString& Unit)
{
    FString Shooter;
    return IsString(Use, TEXT("selected_option_id"), TEXT("submit_parameterized_payload")) &&
        IsString(Use, TEXT("stratagem_id"), TEXT("fire-overwatch")) &&
        IsString(Use, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:fire-overwatch")) &&
        IsString(Use, TEXT("handler_id"), TEXT("core:fire-overwatch")) &&
        PaidSnapUse(Projection, Use, TEXT("player-b"), Unit) &&
        ScoutBoard(Projection, Models, State, Shooter) && Exact(Shooter, Unit);
}

bool ReadOverwatchOrigin(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer)
{
    const auto Source = Object(Context, TEXT("source_context"));
    const auto Trigger = Object(Source, TEXT("trigger_payload"));
    const auto Use = Object(Source, TEXT("stratagem_use"));
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    FString Window;
    if (!Exact(Offer.ViewerId, TEXT("player-b")) || Offer.Round != 1 ||
        !Array(Projection, TEXT("public_stratagem_use_records"), Uses) || Uses->Num() != 1 ||
        (*Uses)[0]->Type != EJson::Object || !Exact(OfferDigest((*Uses)[0]->AsObject()), OfferDigest(Use)) ||
        !IsString(Projection, TEXT("active_player_id"), TEXT("player-a")) ||
        !ScoringAlias(Offer.RequestId, TEXT("view-request-")) || !ScoringAlias(Offer.SourceRequestId, TEXT("view-request-")) ||
        !ScoringAlias(Offer.SourceResultId, TEXT("view-result-")) ||
        !IsString(Context, TEXT("request_kind"), TEXT("out_of_phase_shooting")) || Context->Values.Num() != 3 ||
        !IsString(Context, TEXT("source_rule_id"), TEXT("core:fire-overwatch")) ||
        !IsString(Source, TEXT("source_kind"), TEXT("fire_overwatch")) || Source->Values.Num() != 4 ||
        !IsString(Source, TEXT("trigger_kind"), TEXT("end_phase")) ||
        !IsString(Trigger, TEXT("trigger_window"), TEXT("end_opponent_movement_phase")) || Trigger->Values.Num() != 2 ||
        !String(Trigger, TEXT("timing_window_id"), Window) || !ScoringAlias(Window, TEXT("view-window-"))) { return false; }

    return IsString(Use, TEXT("request_id"), *Offer.SourceRequestId) &&
        IsString(Use, TEXT("result_id"), *Offer.SourceResultId) && IsString(Use, TEXT("timing_window_id"), *Window) &&
        PaidOverwatch(Projection, Use, Models, State, Offer.UnitId);
}

// Classify the offer before generic finite dispatch. A mismatched decision
// type must not expose the raw option IDs without the paid Snap checks.
bool IsSnapGroupOffer(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Context,
    const FString& Type)
{
    if (!Exact(Type, TEXT("select_attack_weapon_group")) &&
        !IsString(Context, TEXT("submission_kind"), TEXT("select_attack_weapon_group"))) { return false; }
    FString Sequence;
    return IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) ||
        (String(Context, TEXT("sequence_id"), Sequence) &&
            Sequence.StartsWith(TEXT("out-of-phase-attack-sequence:"), ESearchCase::CaseSensitive));
}

// A's opening order expects A first. B's two-rifle order expects A then B.
// Preserve ordinary finite controls only with corroborating transactions.
bool OtherOpeningLedger(const TSharedPtr<FJsonObject>& Projection, bool bShooterB)
{
    const TArray<TSharedPtr<FJsonValue>>* Ledgers = nullptr;
    if (!Array(Projection, TEXT("public_command_point_ledgers"), Ledgers) || Ledgers->Num() != 2) { return false; }
    TSet<FString> Players, Seen;
    FString SharedOrder;
    bool bOtherTransaction = false;
    for (const auto& Entry : *Ledgers)
    {
        if (Entry->Type != EJson::Object) { return false; }
        const auto Ledger = Entry->AsObject();
        const TArray<TSharedPtr<FJsonValue>>* History = nullptr;
        FString Player, Turns;
        if (!String(Ledger, TEXT("player_id"), Player) || !KnownPlayer(Player) || Players.Contains(Player) ||
            !Array(Ledger, TEXT("transactions"), History)) { return false; }
        Players.Add(Player);
        int64 Balance = 0;
        for (const auto& Item : *History)
        {
            if (Item->Type != EJson::Object) { return false; }
            const auto Tx = Item->AsObject();
            FString Id, Source, Kind;
            double Amount = 0.0;
            bool bExempt = false;
            if (!IsString(Tx, TEXT("player_id"), *Player) || !MatchesInteger(Tx, TEXT("battle_round"), 1) ||
                !String(Tx, TEXT("transaction_id"), Id) || !SafeId(Id) || Seen.Contains(Id) ||
                !String(Tx, TEXT("source_id"), Source) || Source.IsEmpty() || !String(Tx, TEXT("source_kind"), Kind) ||
                !Boolean(Tx, TEXT("cap_exempt"), bExempt) || !Number(Tx, TEXT("amount"), Amount) ||
                Amount == 0 || Amount != static_cast<int64>(Amount)) { return false; }
            Seen.Add(Id);
            Balance += static_cast<int64>(Amount);
            if (Balance < 0) { return false; }
            if (Exact(Kind, TEXT("command_phase_start")))
            {
                if (!bExempt || Amount != 1) { return false; }
                if (Exact(Source, TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b"))) { Turns += TEXT("B"); }
                else if (Exact(Source, TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a"))) { Turns += TEXT("A"); }
                else { return false; }
            }
            else if (Exact(Kind, TEXT("stratagem_spend")) ? Amount < 0 :
                (Exact(Kind, TEXT("other")) || Exact(Kind, TEXT("stratagem_refund"))) && Amount > 0)
            { bOtherTransaction = true; }
            else { return false; }
        }
        const bool bKnownOrder = bShooterB ? ((Exact(Turns, TEXT("B")) && History->Num() == 1) || Exact(Turns, TEXT("AB"))) :
            (Exact(Turns, TEXT("A")) || Exact(Turns, TEXT("BA")));
        if (!bKnownOrder || !MatchesInteger(Ledger, TEXT("command_points"), Balance) ||
            (!SharedOrder.IsEmpty() && !Exact(Turns, SharedOrder))) { return false; }
        SharedOrder = Turns;
    }
    return bOtherTransaction || Exact(SharedOrder, bShooterB ? TEXT("B") : TEXT("BA"));
}

// Match Core's SplitUnitOrigin identity on the wire. The split ID is
// UTF-8, and every member retains its original model namespace.
bool ScoutSplitMatches(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FString& Physical, const TSharedPtr<FJsonObject>& Origin)
{
    FString Source, Split;
    int64 Index = 0;
    TArray<FString> Members;
    const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), *Physical);
    if (!Origin || Origin->Values.Num() != 3 ||
        !String(Origin, TEXT("source_unit_instance_id"), Source) || !SafeId(Source) ||
        !String(Origin, TEXT("split_id"), Split) || !SafeId(Split) ||
        !Revision(Origin, TEXT("successor_index"), Index) || (Index != 0 && Index != 1) ||
        !StringIds(Card, TEXT("model_instance_ids"), Members) || Members.IsEmpty()) { return false; }

    const FTCHARToUTF8 Bytes(*Split);
    const TArrayView<const uint8> Input(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length());
    TArray<uint8> Hash;
    auto Crypto = IPlatformCrypto::Get().CreateContext();
    if (!Crypto.IsValid() || !Crypto->CalcSHA256(Input, Hash) || Hash.Num() != 32) { return false; }
    const FString Expected = Source + TEXT(":split:") + BytesToHex(Hash.GetData(), Hash.Num()).ToLower() +
        (Index == 0 ? TEXT(":0") : TEXT(":1"));
    if (!Exact(Physical, Expected)) { return false; }
    const auto Signature = OfferDigest(Origin);
    for (const FString& Id : Members)
    {
        const auto Member = Object(Models, *Id);
        const auto Other = Object(Member, TEXT("split_origin"));
        if (!Id.StartsWith(Source + TEXT(":"), ESearchCase::CaseSensitive) ||
            !IsString(Member, TEXT("unit_instance_id"), *Physical) || !Other ||
            !Exact(OfferDigest(Other), Signature)) { return false; }
    }
    return true;
}

// The board inspector deliberately clears placed-unit links for split
// and attached formations. Keep the usual finite actions when independent
// physical cards corroborate that board. A missing card is not a formation.
bool ScoutBoardHasComponents(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State)
{
    if (State.Models.IsEmpty() || !State.Models[0].PlacedUnitId.IsEmpty()) { return false; }
    TMap<FString, FString> FirstComponent;
    TSet<FString> CheckedUnits;
    bool bAlternate = false;
    for (const auto& Model : State.Models)
    {
        const auto Row = Object(Models, *Model.Id);
        FString Physical, Rules;
        if (!InspectorDetail(Projection, Row, Model, Physical) ||
            !String(Row, TEXT("rules_unit_instance_id"), Rules) || !SafeId(Rules)) { return false; }
        if (CheckedUnits.Contains(Physical)) { continue; }
        CheckedUnits.Add(Physical);
        const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), *Physical);
        TArray<FString> Members;
        const bool bSplit = Field(Row, TEXT("split_origin")).IsValid();
        if (!StringIds(Card, TEXT("model_instance_ids"), Members)) { return false; }
        for (const auto& MemberId : Members)
        {
            const auto Member = Object(Models, *MemberId);
            if (!IsString(Member, TEXT("unit_instance_id"), *Physical) ||
                !IsString(Member, TEXT("owner_player_id"), *Model.OwnerPlayerId) ||
                !IsString(Member, TEXT("rules_unit_instance_id"), *Rules) ||
                Field(Member, TEXT("split_origin")).IsValid() != bSplit) { return false; }
        }
        if (bSplit)
        {
            if (!ScoutSplitMatches(Projection, Models, Physical, Object(Row, TEXT("split_origin")))) { return false; }
            bAlternate = true;
        }
        if (Exact(Rules, Physical)) { continue; }
        const FString Key = Model.OwnerPlayerId + TEXT(":") + Rules;
        if (const auto* First = FirstComponent.Find(Key)) { bAlternate |= !Exact(*First, Physical); }
        else { FirstComponent.Add(Key, Physical); }
    }
    return bAlternate;
}

// Later groups still have a valid generic finite path. A changed balance
// alone is not evidence of a later choice.
bool BeyondOpeningGroups(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, bool bResolvingVolley = false, bool bShooterB = false)
{
    int64 Round = 0;
    if (Revision(Projection, TEXT("battle_round"), Round) && Round > 1 &&
        MatchesInteger(Context, TEXT("battle_round"), Round)) { return true; }
    if (IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) &&
        IsString(Context, TEXT("phase"), TEXT("fight"))) { return true; }
    if (ScoutBoardHasComponents(Projection, Models, State)) { return true; }
    // Other formations keep their existing finite decisions. Count only
    // members already joined to a visible card, a placed token and its
    // unit. Incomplete cards clear PlacedUnitId and cannot qualify.
    for (const TCHAR* Unit : {TEXT("army-alpha:scout-redeploy-unit"), TEXT("army-beta:scout-redeploy-unit")})
    {
        const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), Unit);
        const auto Details = Object(Projection, TEXT("model_display_by_id"));
        TArray<FString> Members;
        FString Sheet;
        if (!StringIds(Card, TEXT("model_instance_ids"), Members) || Members.IsEmpty() ||
            !String(Card, TEXT("datasheet_id"), Sheet) || !SafeId(Sheet)) { continue; }
        if (Exact(Sheet, TEXT("core-intercessor-like-infantry")) && Members.Num() <= 5) { continue; }
        if (!Members.ContainsByPredicate([&](const FString& Id)
        {
            return !IsString(Object(Details, *Id), TEXT("datasheet_id"), *Sheet) ||
                !State.Models.ContainsByPredicate([&](const FLiveCoreModel& M)
                { return Exact(M.Id, Id) && Exact(M.PlacedUnitId, Unit); });
        })) { return true; }
    }
    if (Models)
    {
        for (const auto& Pair : Models->Values)
        {
            if (Pair.Value->Type != EJson::Object) { continue; }
            const auto Row = Pair.Value->AsObject();
            // A destroyed Scout can retain a pose. Other deployed units
            // must not mask that casualty by increasing the board total.
            if (!IsString(Row, TEXT("state"), TEXT("destroyed"))) { continue; }
            const bool bAlpha = IsString(Row, TEXT("owner_player_id"), TEXT("player-a"));
            if ((bAlpha || (!bResolvingVolley && IsString(Row, TEXT("owner_player_id"), TEXT("player-b")))) &&
                IsString(Row, TEXT("rules_unit_instance_id"), bAlpha ? TEXT("army-alpha:scout-redeploy-unit") :
                    TEXT("army-beta:scout-redeploy-unit"))) { return true; }
        }
    }
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    if (!State.PublicPoints || !Array(Projection, TEXT("public_stratagem_use_records"), Uses)) { return false; }
    if (OtherOpeningLedger(Projection, bShooterB)) { return true; }
    for (const auto& Value : *Uses)
    {
        if (Value->Type != EJson::Object) { continue; }
        const auto Use = Value->AsObject();
        const bool bA = IsString(Use, TEXT("player_id"), TEXT("player-a"));
        if (!bA && !IsString(Use, TEXT("player_id"), TEXT("player-b"))) { continue; }
        if ((bA ? State.PublicPoints->CommandA : State.PublicPoints->CommandB) == 0 &&
            MatchesInteger(Use, TEXT("battle_round"), 1) && MatchesInteger(Use, TEXT("command_point_cost"), 1) &&
            SnapDebit(Projection, Use, bA ? TEXT("player-a") : TEXT("player-b"))) { return true; }
    }
    return false;
}

// Core can offer the same units other shooting types. Route a coherent
// alternative to the existing finite controls, never a mixed volley.
bool OtherScoutVolley(const TArray<TSharedPtr<FJsonValue>>& Options, bool bShooterB)
{
    if (Options.Num() < 2) { return false; }
    FString Kind;
    for (const auto& Option : Options)
    {
        const auto Group = Object(Object(Option->AsObject(), TEXT("payload")), TEXT("gathered_group"));
        const auto Signature = Object(Group, TEXT("signature"));
        FString Type;
        TArray<FString> Rules;
        if (!String(Signature, TEXT("shooting_type"), Type) || (!Kind.IsEmpty() && !Exact(Kind, Type)) ||
            !StringIds(Signature, TEXT("targeting_rule_ids"), Rules)) { return false; }
        Kind = Type;
        const auto HasRule = [&Rules](const TCHAR* Rule)
        { return Rules.ContainsByPredicate([Rule](const FString& Item) { return Exact(Item, Rule); }); };
        if (HasRule(TEXT("core:snap-shooting")) || HasRule(TEXT("core:fire-overwatch"))) { return false; }
        if (Exact(Type, TEXT("assault")) != HasRule(TEXT("weapon-ability:assault")) ||
            Exact(Type, TEXT("close_quarters")) != HasRule(TEXT("weapon-ability:close-quarters"))) { return false; }
    }
    return Exact(Kind, TEXT("close_quarters")) || Exact(Kind, TEXT("indirect")) ||
        (Exact(Kind, TEXT("normal")) && Options.Num() > (bShooterB ? 2 : 5)) ||
        (Exact(Kind, TEXT("assault")) && (bShooterB || Options.Num() > 4));
}

bool ScoutGroupPair(const TSharedPtr<FJsonObject>& Context, const FLiveCoreState& State,
    const TArray<TSharedPtr<FJsonValue>>& Options, const TCHAR* Shooter, const TCHAR* Target)
{
    if (IsString(Context, TEXT("attacking_unit_instance_id"), Shooter) &&
        IsString(Context, TEXT("target_unit_instance_id"), Target)) { return true; }
    // Check the underlying rifle and target too. A damaged unit reference
    // must not enable raw submission or suppress an unrelated pairing.
    for (const auto& Value : Options)
    {
        const auto Group = Object(Object(Value->AsObject(), TEXT("payload")), TEXT("gathered_group"));
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!IsString(Group, TEXT("target_unit_instance_id"), Target) ||
            !Array(Group, TEXT("contributions"), Rows)) { continue; }
        for (const auto& Row : *Rows)
        {
            FString Bearer;
            if (Row->Type == EJson::Object && IsString(Row->AsObject(), TEXT("wargear_id"), TEXT("core-bolt-rifle")) &&
                String(Row->AsObject(), TEXT("attacker_model_instance_id"), Bearer) &&
                State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
                { return Exact(Model.Id, Bearer) && Exact(Model.PlacedUnitId, Shooter); }))
            { return true; }
        }
    }
    return false;
}

bool IsInPhaseScoutGroupOffer(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Context,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    constexpr const TCHAR* Kind = TEXT("select_attack_weapon_group");
    if (!Exact(State.RequestType, Kind) && !IsString(Context, TEXT("submission_kind"), Kind) &&
        !Options.ContainsByPredicate([&](const auto& Option)
        { return IsString(Object(Option->AsObject(), TEXT("payload")), TEXT("submission_kind"), Kind); })) { return false; }
    constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    constexpr const TCHAR* Beta = TEXT("army-beta:scout-redeploy-unit");
    const bool bShooterB = ScoutGroupPair(Context, State, Options, Beta, Alpha);
    if (!bShooterB && !ScoutGroupPair(Context, State, Options, Alpha, Beta)) { return false; }
    if (BeyondOpeningGroups(Projection, Context, Models, State, false, bShooterB)) { return false; }
    if (!OtherScoutVolley(Options, bShooterB)) { return true; }
    // An extra row alone cannot turn a damaged pair into a different volley.
    return bShooterB && !WeaponGroupInteraction(Object(Projection, TEXT("pending_decision")), Alpha, State.Options, true);
}

// These are the Core profile's serialized fields. Check their shapes without
// recalculating hit thresholds, weapon stats or damage in the client.
bool ScoutGroupProfile(const TSharedPtr<FJsonObject>& Signature)
{
    FString Value;
    TArray<FString> Tokens;
    if (!Signature || Signature->Values.Num() != 14 ||
        !String(Signature, TEXT("hit_basis"), Value) || Value.TrimStartAndEnd().IsEmpty() ||
        !ExactStrings(Signature, TEXT("wound_roll_modifiers"), {}) ||
        !StringIds(Signature, TEXT("weapon_rule_tokens"), Tokens) || Tokens.IsEmpty()) { return false; }
    for (const TCHAR* Key : {TEXT("strength"), TEXT("armor_penetration"), TEXT("damage")})
    {
        TSharedPtr<FJsonObject> Stat;
        E01::FReadError Error;
        if (!String(Signature, Key, Value) || !E01::ParseObject(Value, Stat, Error) || !Stat || Stat->Values.IsEmpty())
        { return false; }
    }
    return true;
}

bool ScoutGroupRules(const TSharedPtr<FJsonObject>& Signature, const FLiveCoreWeaponGroups& Groups, int64 Attacks)
{
    if (Groups.bOverwatchSnap)
    {
        return Attacks == 2 && IsString(Signature, TEXT("shooting_type"), TEXT("snap")) &&
            (ExactStrings(Signature, TEXT("targeting_rule_ids"), {TEXT("core:fire-overwatch"), TEXT("core:snap-shooting")}) ||
                ExactStrings(Signature, TEXT("targeting_rule_ids"),
                    {TEXT("core-rules:benefit-of-cover"), TEXT("core:fire-overwatch"), TEXT("core:snap-shooting")}));
    }

    // Core supplies both the count and the sorted group signature. Check
    // them together without inferring abilities from position or movement.
    TArray<FString> Rules;
    if (!Groups.IsInPhaseSquad() || (Attacks != 2 && Attacks != 3) ||
        !IsString(Signature, TEXT("shooting_type"), Groups.IsAssault() ? TEXT("assault") : TEXT("normal")) ||
        !IsString(Signature, TEXT("hit_basis"), TEXT("hit_target:3")) ||
        !StringIds(Signature, TEXT("targeting_rule_ids"), Rules)) { return false; }
    int32 Index = 0;
    if (!Rules.IsEmpty() && Exact(Rules[0], TEXT("core-rules:benefit-of-cover"))) { ++Index; }
    if (Groups.IsAssault())
    {
        TArray<FString> Tokens;
        if (!Rules.IsValidIndex(Index) || !Exact(Rules[Index], TEXT("weapon-ability:assault")) ||
            !StringIds(Signature, TEXT("weapon_rule_tokens"), Tokens) ||
            !Tokens.ContainsByPredicate([](const FString& Token) { return Exact(Token, TEXT("keyword:Assault")); }))
        { return false; }
        ++Index;
    }
    if (Attacks == 3)
    {
        if (!Rules.IsValidIndex(Index) || !Exact(Rules[Index], TEXT("weapon-ability:rapid-fire:1"))) { return false; }
        ++Index;
    }
    return Index == Rules.Num();
}

bool ScoutGroupLabel(const TSharedPtr<FJsonObject>& Option, const FLiveCoreOption& Entry, const FString& Sequence,
    const FLiveCoreWeaponGroups& Groups, const FLiveCoreState& State, TSet<int64>& Pools, TSet<FString>& Weapons,
    TSet<FString>& Bearers, TSet<FString>& Positions, FString& Label)
{
    const bool bInPhase = Groups.IsInPhaseSquad();
    const auto Payload = Object(Option, TEXT("payload"));
    const auto Group = Object(Payload, TEXT("gathered_group"));
    const auto Signature = Object(Group, TEXT("signature"));
    const TArray<TSharedPtr<FJsonValue>> *Indices = nullptr, *Contributions = nullptr;
    E01::FReadError Error;
    bool bCharacter = true;
    int64 Attacks = 0;
    if (!Option || Option->Values.Num() != 3 || !Exact(Entry.Label, Entry.Id) || !Entry.Id.StartsWith(TEXT("attack-group:"), ESearchCase::CaseSensitive) ||
        Entry.Id.Len() != 29 ||
        !IsString(Payload, TEXT("submission_kind"), TEXT("select_attack_weapon_group")) ||
        !IsString(Payload, TEXT("sequence_id"), *Sequence) ||
        !IsString(Payload, TEXT("target_unit_instance_id"), *Groups.TargetId) ||
        !IsString(Group, TEXT("group_id"), *Entry.Id) || !IsString(Group, TEXT("target_unit_instance_id"), *Groups.TargetId) ||
        !Boolean(Group, TEXT("target_has_character"), bCharacter) || bCharacter ||
        Group->Values.Num() != 7 || Payload->Values.Num() != 4 || !Array(Group, TEXT("pool_indices"), Indices) ||
        Indices->IsEmpty() || Indices->Num() > (bInPhase ? 5 : 1) ||
        !Array(Group, TEXT("contributions"), Contributions) || Contributions->Num() != Indices->Num() ||
        (*Contributions)[0]->Type != EJson::Object || !Revision((*Contributions)[0]->AsObject(), TEXT("attacks"), Attacks) ||
        !ScoutGroupProfile(Signature) || !ScoutGroupRules(Signature, Groups, Attacks) ||
        !MatchesInteger(Group, TEXT("total_attacks"), Attacks * Contributions->Num()) ||
        !MatchesInteger(Signature, TEXT("hit_roll_modifier"), 0) ||
        !Null(Signature, TEXT("firing_deck_source_unit_instance_id")) || !Null(Signature, TEXT("firing_deck_source_model_instance_id")))
    { return false; }
    for (int32 I = 13; I < Entry.Id.Len(); ++I)
    {
        if (!FChar::IsHexDigit(Entry.Id[I]) || FChar::IsUpper(Entry.Id[I])) { return false; }
    }
    // Indices refer to the original pools. Pool 4 can survive into a pair
    // from a five-Scout declaration. Core can also gather several bearers.
    const FLiveCoreModel* Model = nullptr;
    for (int32 I = 0; I < Indices->Num(); ++I)
    {
        int64 Pool = -1;
        if (!E01::ReadExactRevision((*Indices)[I], Pool, Error) || Pool < 0 || Pool >= (bInPhase ? 5 : 4) ||
            Pools.Contains(Pool) || (*Contributions)[I]->Type != EJson::Object) { return false; }
        const auto Row = (*Contributions)[I]->AsObject();
        FString Bearer, Weapon;
        if (!MatchesInteger(Row, TEXT("pool_index"), Pool) || !MatchesInteger(Row, TEXT("attacks"), Attacks) ||
            !String(Row, TEXT("attacker_model_instance_id"), Bearer) || Bearers.Contains(Bearer) ||
            !String(Row, TEXT("weapon_instance_id"), Weapon) || !ScoringAlias(Weapon, TEXT("weapon-instance:")) || Weapons.Contains(Weapon) ||
            !IsString(Row, TEXT("target_unit_instance_id"), *Groups.TargetId) ||
            Row->Values.Num() != 9 || !IsString(Row, TEXT("wargear_id"), TEXT("core-bolt-rifle")) ||
            !IsString(Row, TEXT("weapon_profile_id"), TEXT("core-bolt-rifle:standard")) ||
            !Null(Row, TEXT("firing_deck_source_unit_instance_id")) || !Null(Row, TEXT("firing_deck_source_model_instance_id")) ||
            (I == 0 && !IsString(Signature, TEXT("attacker_model_instance_id"), *Bearer)))
        { return false; }
        Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
        {
            return Exact(Item.Id, Bearer) && Exact(Item.PlacedUnitId, Groups.ShooterId) &&
                Exact(Item.OwnerPlayerId, Groups.ViewerId);
        });
        if (!Model) { return false; }
        Pools.Add(Pool);
        Weapons.Add(Weapon);
        Bearers.Add(Bearer);
    }
    const auto CountTargets = [&](const TCHAR* Key)
    {
        TArray<FString> Ids;
        if (!StringIds(Signature, Key, Ids)) { return 0; }
        for (const auto& Id : Ids)
        {
            if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
                { return Exact(Item.Id, Id) && Exact(Item.PlacedUnitId, Groups.TargetId) &&
                    Exact(Item.OwnerPlayerId, Exact(Groups.ViewerId, TEXT("player-b")) ? TEXT("player-a") : TEXT("player-b")); }))
            { return 0; }
        }
        return Ids.Num();
    };
    const int32 Visible = CountTargets(TEXT("target_visible_model_ids"));
    const int32 InRange = CountTargets(TEXT("target_in_range_model_ids"));
    if (!Model || !Visible || !InRange) { return false; }
    const FString Position = FString::Printf(TEXT("X %.2f   Y %.2f"), Model->PositionInches.X, Model->PositionInches.Y);
    Positions.Add(Position);
    Label = Position + FString::Printf(TEXT("\n%d attacks   /   %d visible   /   %d in range"),
        static_cast<int32>(Attacks), Visible, InRange);
    return true;
}

// B's group choice and A's save share the public Overwatch evidence. Only
// allocation of a replacement die also requires A's paid Command Re-roll.
bool PaidSnapEvidence(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, const FString& Shooter, const FString& CurrentWindow = FString(),
    const TSharedPtr<FJsonObject>& Reroll = nullptr)
{
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    const auto& Points = State.PublicPoints;
    if (!Points || Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
        !Exact(Points->SessionId, State.SessionId) || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) ||
        Points->CommandA != (Reroll ? 0 : 1) || Points->CommandB != 0 ||
        !Array(Projection, TEXT("public_stratagem_use_records"), Uses) || Uses->Num() != (Reroll ? 2 : 1)) { return false; }

    TSharedPtr<FJsonObject> Overwatch, Command;
    for (const auto& Row : *Uses)
    {
        if (Row->Type != EJson::Object) { return false; }
        const auto Use = Row->AsObject();
        FString Source, Result, Window;
        if (!String(Use, TEXT("request_id"), Source) || !ScoringAlias(Source, TEXT("view-request-")) || Exact(Source, State.RequestId) ||
            !String(Use, TEXT("result_id"), Result) || !ScoringAlias(Result, TEXT("view-result-")) ||
            !String(Use, TEXT("timing_window_id"), Window) || !ScoringAlias(Window, TEXT("view-window-")) || Exact(Window, CurrentWindow) ||
            IsString(Reroll, TEXT("request_id"), *Source) || IsString(Reroll, TEXT("decision_id"), *Result)) { return false; }
        if (IsString(Use, TEXT("player_id"), TEXT("player-b"))) { Overwatch = Use; }
        else { Command = Use; }
    }
    if (!PaidOverwatch(Projection, Overwatch, Models, State, Shooter)) { return false; }
    if (!Reroll) { return true; }
    for (const TCHAR* Key : {TEXT("request_id"), TEXT("result_id"), TEXT("timing_window_id")})
    {
        FString Id;
        if (!String(Command, Key, Id) || IsString(Overwatch, Key, *Id)) { return false; }
    }
    return IsString(Command, TEXT("stratagem_id"), TEXT("command-reroll")) &&
        IsString(Command, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:command-reroll")) &&
        IsString(Command, TEXT("handler_id"), TEXT("core:command-reroll")) &&
        IsString(Command, TEXT("selected_option_id"), TEXT("use-stratagem:command-reroll:target:army-alpha:scout-redeploy-unit")) &&
        PaidSnapUse(Projection, Command, TEXT("player-a"), TEXT("army-alpha:scout-redeploy-unit"));
}

// The other units may be on the battlefield or in reserve. Bind only
// the two participating squads to their placed models and public cards.
bool InPhaseScoutEvidence(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, const FString& TargetId, bool bResolvingVolley = false, bool bSecondTurn = false)
{
    const auto Cards = Object(Projection, TEXT("unit_display_by_id"));
    const auto Details = Object(Projection, TEXT("model_display_by_id"));
    constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    constexpr const TCHAR* Sheet = TEXT("core-intercessor-like-infantry");
    if (!Models || !Exact(TargetId, TEXT("army-beta:scout-redeploy-unit"))) { return false; }
    // The two Scout cards keep their owners when B fires. No other deployed
    // unit contributes to either count.
    int32 AlphaCount = 0, BetaCount = 0;
    for (const auto& Model : State.Models)
    {
        const bool bAlpha = Exact(Model.PlacedUnitId, Alpha);
        if (!bAlpha && !Exact(Model.PlacedUnitId, TargetId)) { continue; }
        if (!Exact(Model.OwnerPlayerId, bAlpha ? TEXT("player-a") : TEXT("player-b")) ||
            !IsString(Object(Cards, *Model.PlacedUnitId), TEXT("datasheet_id"), Sheet) ||
            !IsString(Object(Details, *Model.Id), TEXT("datasheet_id"), Sheet)) { return false; }
        if (bAlpha) { ++AlphaCount; }
        else { ++BetaCount; }
    }
    // The next rifle can fire after losses. ConsistentPlacedMembership already
    // joins the entire visible card to the board, including non-token rows.
    int32 Destroyed = 0;
    if (bResolvingVolley)
    {
        TArray<FString> Members;
        if (BetaCount == 0 || !StringIds(Object(Cards, *TargetId), TEXT("model_instance_ids"), Members) ||
            Members.Num() != 5) { return false; }
        for (const auto& Id : Members)
        {
            const auto Row = Object(Models, *Id);
            const auto Detail = Object(Details, *Id);
            const bool bDestroyed = IsString(Row, TEXT("state"), TEXT("destroyed"));
            const auto Wounds = InspectorWounds(Detail, bDestroyed);
            if (!IsString(Detail, TEXT("datasheet_id"), Sheet) || !Wounds || Wounds->Starting != 2 ||
                (!bDestroyed && !IsString(Row, TEXT("state"), TEXT("placed")))) { return false; }
            if (bDestroyed) { ++Destroyed; }
        }
    }
    const int32 ExpectedCP = bSecondTurn ? 2 : 1;
    const auto& Points = State.PublicPoints;
    return Points && Points->Revision == State.ProjectionRevision && Points->ProjectionVersion == State.ProjectionVersion &&
        Exact(Points->SessionId, State.SessionId) && Exact(Points->ViewerPlayerId, State.ViewerPlayerId) &&
        Points->CommandA == ExpectedCP && Points->CommandB == ExpectedCP && ExactStrings(Projection, TEXT("public_stratagem_use_records"), {}) &&
        AlphaCount == 5 && BetaCount + Destroyed == 5;
}

bool SecondTurnScoutState(const FLiveCoreState& State)
{
    int32 AlphaCount = 0, BetaCount = 0;
    for (const auto& Model : State.Models)
    {
        if (Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")))
        {
            if (!Exact(Model.OwnerPlayerId, TEXT("player-a"))) { return false; }
            ++AlphaCount;
        }
        else if (Exact(Model.PlacedUnitId, TEXT("army-beta:scout-redeploy-unit")))
        {
            if (!Exact(Model.OwnerPlayerId, TEXT("player-b"))) { return false; }
            ++BetaCount;
        }
    }
    const auto& Points = State.PublicPoints;
    return AlphaCount == 5 && BetaCount == 5 && Exact(State.Phase, TEXT("battle / shooting")) && Exact(State.ViewerPlayerId, TEXT("player-b")) &&
        State.Options.Num() == 2 && Points && Points->CommandA == 2 && Points->CommandB == 2 &&
        Points->VictoryA == 0 && Points->VictoryB == 0 && Points->Revision == State.ProjectionRevision &&
        Points->ProjectionVersion == State.ProjectionVersion && Exact(Points->SessionId, State.SessionId) &&
        Exact(Points->ViewerPlayerId, State.ViewerPlayerId);
}

bool SecondTurnScoutOrder(const FLiveCoreState& State, const FLiveCoreWeaponGroups& Groups)
{
    return Groups.InPhaseSquad == ELiveCoreInPhaseSquad::Normal && !Groups.bOverwatchSnap &&
        Exact(Groups.ViewerId, State.ViewerPlayerId) && Exact(Groups.ShooterId, TEXT("army-beta:scout-redeploy-unit")) &&
        Exact(Groups.TargetId, TEXT("army-alpha:scout-redeploy-unit")) && SecondTurnScoutState(State);
}

bool SecondTurnScoutEvidence(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State)
{
    return ScoutCommandGrants(Projection, 2) &&
        InPhaseScoutEvidence(Projection, Models, State, TEXT("army-beta:scout-redeploy-unit"), false, true);
}

bool BindScoutGroups(bool bInPhase, const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request,
    const TSharedPtr<FJsonObject>& Models, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, FLiveCoreState& State)
{
    const auto Context = Object(Request, TEXT("payload"));
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    FLiveCoreWeaponGroups Groups;
    if (bInPhase)
    {
        if (Options.IsEmpty()) { return false; }
        const auto First = Object(Object(Options[0]->AsObject(), TEXT("payload")), TEXT("gathered_group"));
        const auto Signature = Object(First, TEXT("signature"));
        if (IsString(Signature, TEXT("shooting_type"), TEXT("assault"))) { Groups.InPhaseSquad = ELiveCoreInPhaseSquad::Assault; }
        else if (IsString(Signature, TEXT("shooting_type"), TEXT("normal"))) { Groups.InPhaseSquad = ELiveCoreInPhaseSquad::Normal; }
        else { return false; }
    }
    Groups.bOverwatchSnap = !bInPhase;
    const bool bSecondTurn = bInPhase && Exact(State.ViewerPlayerId, TEXT("player-b"));
    const bool bShooterB = bSecondTurn || !bInPhase;
    const TCHAR* Actor = bShooterB ? TEXT("player-b") : TEXT("player-a");
    Groups.ViewerId = Actor;
    const TCHAR* SequencePrefix = bInPhase ? TEXT("attack-sequence:") : TEXT("out-of-phase-attack-sequence:");
    FString Sequence;
    const int32 MaxGroups = bInPhase && !Groups.IsAssault() ? 5 : 4;
    if (!Models || Game.IsEmpty() || Options.Num() < 2 || Options.Num() > MaxGroups || !Exact(State.ViewerPlayerId, Actor) ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !IsString(Request, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Projection, TEXT("current_battle_phase"), bInPhase ? TEXT("shooting") : TEXT("movement")) ||
        !IsString(Projection, TEXT("active_player_id"), bInPhase ? Actor : TEXT("player-a")) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !IsString(Context, TEXT("game_id"), *Game) || !MatchesInteger(Context, TEXT("battle_round"), 1) ||
        !IsString(Context, TEXT("phase"), TEXT("shooting")) || !IsString(Context, TEXT("attacker_player_id"), Actor) ||
        !IsString(Context, TEXT("submission_kind"), TEXT("select_attack_weapon_group")) ||
        !String(Context, TEXT("sequence_id"), Sequence) || !SafeId(Sequence) ||
        !Sequence.StartsWith(SequencePrefix, ESearchCase::CaseSensitive) || Sequence.Len() <= FCString::Strlen(SequencePrefix) ||
        !String(Context, TEXT("attacking_unit_instance_id"), Groups.ShooterId) ||
        !Exact(Groups.ShooterId, bShooterB ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit")) ||
        !String(Context, TEXT("target_unit_instance_id"), Groups.TargetId) ||
        !Exact(Groups.TargetId, bShooterB ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit")) || Context->Values.Num() != 9 ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !IsString(BoardUI, TEXT("request_id"), *State.RequestId) ||
        !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {*Groups.TargetId}) ||
        !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(BoardUI, TEXT("measurement_overlays"), {}) || !ExactStrings(BoardUI, TEXT("path_overlays"), {}) ||
        BoardUI->Values.Num() != 5 || !WeaponGroupInteraction(Request, Groups.TargetId, State.Options, true))
    { return false; }

    if (bSecondTurn)
    {
        if (!SecondTurnScoutOrder(State, Groups) || !SecondTurnScoutEvidence(Projection, Models, State)) { return false; }
    }
    else if (!(bInPhase ? InPhaseScoutEvidence(Projection, Models, State, Groups.TargetId) :
        PaidSnapEvidence(Projection, Models, State, Groups.ShooterId))) { return false; }

    TSet<int64> Pools;
    TSet<FString> Weapons, Bearers, Positions;
    Groups.OptionLabels.SetNum(Options.Num());
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        if (!ScoutGroupLabel(Options[I]->AsObject(), State.Options[I], Sequence, Groups, State,
            Pools, Weapons, Bearers, Positions, Groups.OptionLabels[I])) { return false; }
    }
    // A multi-bearer group or a remaining pair from a larger B volley keeps
    // the issued finite controls after all contributions have been checked.
    if (Pools.Num() != Options.Num()) { return true; }
    if (bSecondTurn && (!Pools.Contains(0) || !Pools.Contains(1))) { return true; }
    if ((bSecondTurn || Options.Num() == 5) && Positions.Num() != Options.Num()) { return false; }
    if (bInPhase) { Groups.SquadGameId = Game; }
    else { Groups.SnapGameId = Game; }
    Groups.SessionId = State.SessionId;
    Groups.ProjectionVersion = State.ProjectionVersion;
    Groups.RequestId = State.RequestId;
    Groups.Revision = State.ProjectionRevision;
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        Groups.OptionIds.Add(State.Options[I].Id);
        State.Options[I].Label = Groups.OptionLabels[I];
        State.Options[I].bRequiresScoutGroup = true;
    }
    State.WeaponGroups = MoveTemp(Groups);
    return true;
}

bool HasScoutGroups(const FLiveCoreState& State)
{
    return State.WeaponGroups && (State.WeaponGroups->bOverwatchSnap || State.WeaponGroups->IsInPhaseSquad());
}

// A refreshed projection can carry the same request, revision and option IDs.
// A labelled Scout control is valid only for the delivery that bound its rifle.
bool CurrentScoutGroups(const FLiveCoreState& State)
{
    if (!State.WeaponGroups || !State.bHasSession || State.bBusy || State.bUnknown || State.bHandoffPending ||
        State.bCanReconcile || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !Exact(State.RequestType, TEXT("select_attack_weapon_group"))) { return false; }
    const auto& Groups = State.WeaponGroups.GetValue();
    const bool bInPhase = Groups.IsInPhaseSquad();
    if (bInPhase == Groups.bOverwatchSnap || State.SessionRevision != State.ProjectionRevision ||
        Groups.Revision != State.ProjectionRevision || Groups.ProjectionVersion != State.ProjectionVersion ||
        !Exact(State.SessionId, Groups.SessionId) || !Exact(State.RequestId, Groups.RequestId) ||
        !Exact(State.ViewerPlayerId, Groups.ViewerId) || Groups.OptionIds.Num() != State.Options.Num() ||
        Groups.OptionLabels.Num() != State.Options.Num()) { return false; }
    if (bInPhase && Exact(Groups.ViewerId, TEXT("player-b")))
    {
        if (!SecondTurnScoutOrder(State, Groups)) { return false; }
    }
    else if (!Exact(Groups.ViewerId, bInPhase ? TEXT("player-a") : TEXT("player-b"))) { return false; }
    for (int32 I = 0; I < State.Options.Num(); ++I)
    {
        const auto& Item = State.Options[I];
        if (!Item.bRequiresScoutGroup || !Item.bAvailable || !Exact(Groups.OptionIds[I], Item.Id) ||
            !Exact(Groups.OptionLabels[I], Item.Label)) { return false; }
    }
    return true;
}

// Recognize the defender's opportunity before generic finite dispatch. One
// damaged copy of the roll or phase must not expose the unverified options.
bool IsOverwatchArmour(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Payload,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State)
{
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Window = Object(Payload, TEXT("opportunity_window"));
    if (!IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) &&
        !IsString(Context, TEXT("phase"), TEXT("movement"))) { return false; }
    const auto Timing = Object(Window, TEXT("timing_window"));
    const auto Descriptor = Object(Timing, TEXT("descriptor"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Spec = Object(Object(Object(Trigger, TEXT("dice_roll_state")), TEXT("original_result")), TEXT("spec"));

    const auto Armour = [](const TSharedPtr<FJsonObject>& Row)
    { return IsString(Row, TEXT("roll_type"), OverwatchArmourKind.RollType); };
    bool bArmour = Armour(Trigger) || Armour(Spec) || Armour(Object(Window, TEXT("metadata"))) ||
        IsString(Descriptor, TEXT("source_step"), OverwatchArmourKind.RollType);
    for (const auto& Value : Options)
    {
        const auto Choice = Object(Value->AsObject(), TEXT("payload"));
        const auto Action = Object(Object(Choice, TEXT("opportunity_submission")), TEXT("action"));
        if (Armour(Object(Object(Choice, TEXT("context")), TEXT("trigger_payload"))) ||
            Armour(Object(Action, TEXT("target_spec")))) { bArmour = true; break; }
    }
    if (!bArmour) { return false; }

    // Other turns and squads retain their ordinary finite buttons. Check
    // independent copies so a single damaged field cannot bypass validation.
    int64 Round = 0;
    if ((IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) &&
        IsString(Context, TEXT("active_player_id"), TEXT("player-b")) &&
        IsString(Timing, TEXT("active_player_id"), TEXT("player-b"))) ||
        (Revision(Projection, TEXT("battle_round"), Round) && Round > 1 &&
        MatchesInteger(Context, TEXT("battle_round"), Round) && MatchesInteger(Timing, TEXT("battle_round"), Round)))
    { return false; }

    FString Target;
    const auto IsPlaced = [&State](const TCHAR* Owner, const FString& Unit)
    {
        return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.OwnerPlayerId, Owner) && Exact(Model.PlacedUnitId, Unit); });
    };
    if (String(Trigger, TEXT("affected_unit_instance_id"), Target) && !Target.IsEmpty() &&
        !Exact(Target, TEXT("army-alpha:scout-redeploy-unit")) && IsPlaced(TEXT("player-a"), Target) &&
        IsString(Object(Descriptor, TEXT("metadata")), TEXT("affected_unit_instance_id"), *Target))
    { return false; }
    const TCHAR* Shooter = TEXT("army-beta:scout-redeploy-unit");
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    if (!IsPlaced(TEXT("player-b"), Shooter) && Array(Projection, TEXT("public_stratagem_use_records"), Uses) &&
        !Uses->ContainsByPredicate([Shooter](const TSharedPtr<FJsonValue>& Row)
        {
            return Row->Type == EJson::Object && IsString(Object(Row->AsObject(), TEXT("target_binding")),
                TEXT("target_unit_instance_id"), Shooter);
        }))
    { return false; }
    return true;
}

// The save spec identifies an A model and an out-of-phase attack. Its
// position in the batch does not identify the die or the selected rifle.
bool OverwatchArmourReason(const TSharedPtr<FJsonObject>& Trigger, const FString& Target, const FLiveCoreState& State)
{
    const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
    const auto Spec = Object(Object(Roll, TEXT("original_result")), TEXT("spec"));
    FString Reason, Model, Attack, Sequence, Step, Pool, Index;
    return String(Spec, TEXT("reason"), Reason) && Reason.RemoveFromStart(TEXT("armour save for "), ESearchCase::CaseSensitive) &&
        Reason.Split(TEXT(" from out-of-phase-attack-sequence:"), &Model, &Attack, ESearchCase::CaseSensitive) &&
        Attack.Split(TEXT(":pool-"), &Sequence, &Step, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && SafeId(Sequence) &&
        Step.Split(TEXT(":attack-"), &Pool, &Index, ESearchCase::CaseSensitive) &&
        (Exact(Pool, TEXT("001")) || Exact(Pool, TEXT("002")) || Exact(Pool, TEXT("003")) || Exact(Pool, TEXT("004"))) &&
        (Exact(Index, TEXT("001")) || Exact(Index, TEXT("002"))) &&
        State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
        { return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, TEXT("player-a")) && Exact(Item.PlacedUnitId, Target); });
}

// RerollChoices has already joined the option to its legal action, target
// and roll, independently of option order. Check the paid catalog and the
// two complete option envelopes for the current 49.4 Scout fixture.
bool ScoutRollOptions(const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreRollOffer& Roll)
{
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Choice = Object(Option, TEXT("payload"));
        const auto Submission = Object(Choice, TEXT("opportunity_submission"));
        const auto Action = Object(Submission, TEXT("action"));
        if (Option->Values.Num() != 3 || !Submission || Submission->Values.Num() != 7 ||
            !Action || Action->Values.Num() != 10) { return false; }
        if (!IsString(Option, TEXT("option_id"), *Roll.RerollOption))
        {
            if (Choice->Values.Num() != 2) { return false; }
            continue;
        }
        const auto Catalog = Object(Choice, TEXT("catalog_record"));
        const auto Definition = Object(Catalog, TEXT("definition"));
        const auto Spec = Object(Definition, TEXT("target_spec"));
        const auto Binding = Object(Choice, TEXT("target_binding"));
        const auto Target = Object(Action, TEXT("target_spec"));
        const auto Details = Object(Action, TEXT("payload"));
        FString Record;
        bool bEnumerable = false;
        if (Choice->Values.Num() != 6 || !Binding || Binding->Values.Num() != 3 ||
            !Target || Target->Values.Num() != 3 || !Details || Details->Values.Num() != 3 ||
            !String(Catalog, TEXT("record_id"), Record) || !ScoringAlias(Record, TEXT("view-record-")) ||
            !Null(Catalog, TEXT("detachment_id")) || !IsString(Definition, TEXT("category"), TEXT("battle_tactic")) ||
            !IsString(Definition, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:command-reroll")) ||
            !MatchesInteger(Definition, TEXT("command_point_cost"), Roll.Cost) || !Null(Definition, TEXT("effect_payload")) ||
            !PaidStratagemPolicy(Object(Definition, TEXT("restriction_policy"))) ||
            !Boolean(Spec, TEXT("enumerable"), bEnumerable) || !bEnumerable ||
            !IsString(Spec, TEXT("target_policy_id"), TEXT("command_reroll_unit"))) { return false; }
    }
    return true;
}

// Use each surviving copy to recognize the offer, then require all of
// them to agree in ScoutRollOffer. A missing card can clear the inspector
// membership without removing the squad from the authoritative board.
bool IsScoutAttackRoll(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Payload,
    const TSharedPtr<FJsonObject>& Models, const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State, bool bArmour)
{
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Window = Object(Payload, TEXT("opportunity_window"));
    const auto Descriptor = Object(Object(Window, TEXT("timing_window")), TEXT("descriptor"));
    bool bShooting = IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting"));
    constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    constexpr const TCHAR* Beta = TEXT("army-beta:scout-redeploy-unit");
    const auto IsAttack = [bArmour](const TSharedPtr<FJsonObject>& Part, const TCHAR* Key)
    {
        return bArmour ? IsString(Part, Key, ScoutArmourKind.RollType) :
            IsString(Part, Key, ScoutHitKind.RollType) || IsString(Part, Key, ScoutWoundKind.RollType);
    };
    bool bAttack = IsAttack(Descriptor, TEXT("source_step")) ||
        IsAttack(Object(Window, TEXT("metadata")), TEXT("roll_type"));
    bool bAlpha = false, bBeta = false;
    const auto InspectTarget = [&](const TSharedPtr<FJsonObject>& Target)
    {
        bAttack |= IsAttack(Target, TEXT("roll_type"));
        bAlpha |= IsString(Target, TEXT("affected_unit_instance_id"), Alpha);
        bBeta |= IsString(Target, TEXT("affected_unit_instance_id"), Beta);
    };
    // Recognize a rifle hit from any issued copy. The offer reader then
    // requires every copy to agree before enabling either action.
    bool bInPhaseHit = false;
    const auto InspectRoll = [&](const TSharedPtr<FJsonObject>& Roll)
    {
        const auto Spec = Object(Object(Roll, TEXT("original_result")), TEXT("spec"));
        bAttack |= IsAttack(Spec, TEXT("roll_type"));
        FString Reason;
        bInPhaseHit |= String(Spec, TEXT("reason"), Reason) &&
            Reason.StartsWith(TEXT("Hit roll for core-bolt-rifle:standard attack attack-sequence:"), ESearchCase::CaseSensitive);
    };
    const auto InspectContext = [&](const TSharedPtr<FJsonObject>& Part)
    {
        const auto Trigger = Object(Part, TEXT("trigger_payload"));
        InspectRoll(Object(Trigger, TEXT("dice_roll_state")));
        bShooting |= IsString(Part, TEXT("phase"), TEXT("shooting"));
        InspectTarget(Trigger);
    };
    InspectContext(Context);
    InspectTarget(Object(Descriptor, TEXT("metadata")));
    const TArray<TSharedPtr<FJsonValue>>* Actions = nullptr;
    if (Array(Window, TEXT("legal_actions"), Actions))
    {
        for (const auto& Value : *Actions)
        {
            if (Value->Type != EJson::Object) { continue; }
            const auto Action = Value->AsObject();
            InspectTarget(Object(Action, TEXT("target_spec")));
            InspectRoll(Object(Object(Action, TEXT("payload")), TEXT("roll_state")));
        }
    }
    for (const auto& Value : Options)
    {
        const auto Choice = Object(Value->AsObject(), TEXT("payload"));
        InspectContext(Object(Choice, TEXT("context")));
        const auto Action = Object(Object(Choice, TEXT("opportunity_submission")), TEXT("action"));
        InspectTarget(Object(Action, TEXT("target_spec")));
        InspectRoll(Object(Object(Action, TEXT("payload")), TEXT("roll_state")));
    }
    // The issued die identifies its squad independently of the viewer.
    // Never dispatch contradictory copies as ordinary finite choices.
    if (!bShooting || !bAttack || !Models) { return false; }
    if (bAlpha && bBeta) { return true; }
    const bool bShooterB = !bArmour && bBeta;
    const TCHAR* Unit = bArmour || bShooterB ? Beta : Alpha;
    if ((bArmour ? !bBeta : (!bAlpha && !bShooterB)) || (bShooterB && !bInPhaseHit) ||
        BeyondOpeningGroups(Projection, Context, Models, State, !bShooterB, bShooterB))
    { return false; }
    if (bArmour && IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting")))
    {
        // Return fire can itself occur during Shooting. Match its reason
        // across the trigger, both actions and the paid option's context.
        const auto Trigger = Object(Context, TEXT("trigger_payload"));
        const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
        const auto Spec = Object(Object(Roll, TEXT("original_result")), TEXT("spec"));
        FString Reason, Model, Source, WindowId, Fingerprint;
        FLiveCoreRollOffer Other;
        Other.UnitId = Unit;
        if (IsString(Trigger, TEXT("affected_unit_instance_id"), Unit) &&
            IsString(Spec, TEXT("actor_id"), TEXT("player-b")) && IsString(Spec, TEXT("roll_type"), ScoutArmourKind.RollType) &&
            String(Spec, TEXT("reason"), Reason) && Reason.RemoveFromStart(TEXT("armour save for "), ESearchCase::CaseSensitive) &&
            Reason.Split(TEXT(" from out-of-phase-attack-sequence:"), &Model, &Source, ESearchCase::CaseSensitive) &&
            Source.Contains(TEXT(":pool-"), ESearchCase::CaseSensitive) && Source.Contains(TEXT(":attack-"), ESearchCase::CaseSensitive) &&
            State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            { return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, TEXT("player-b")) && Exact(Item.PlacedUnitId, Unit); }) &&
            String(Window, TEXT("window_id"), WindowId) && String(Payload, TEXT("legal_action_fingerprint"), Fingerprint) &&
            RerollChoices(ScoutArmourKind, Options, Context, Window, WindowId, Fingerprint, TEXT("player-b"), Other))
        { return false; }
    }
    const TCHAR* Opponent = bArmour || bShooterB ? Alpha : Beta;
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->AsObject();
        if (IsString(Row, TEXT("state"), TEXT("placed")) &&
            (IsString(Row, TEXT("rules_unit_instance_id"), Opponent) ||
             IsString(Row, TEXT("unit_instance_id"), Opponent))) { return true; }
    }
    return false;
}

bool ScoutAttackIndex(const TSharedPtr<FJsonObject>& Trigger, bool bWound, int32& Attack, const FLiveCoreState* Defence)
{
    const auto Roll = Object(Trigger, TEXT("dice_roll_state"));
    const auto Spec = Object(Object(Roll, TEXT("original_result")), TEXT("spec"));
    FString Reason, Sequence, Step, Pool, Index;
    if (!String(Spec, TEXT("reason"), Reason)) { return false; }
    if (Defence)
    {
        FString Representative, Source;
        if (!Reason.RemoveFromStart(TEXT("armour save for "), ESearchCase::CaseSensitive) ||
            !Reason.Split(TEXT(" from attack-sequence:"), &Representative, &Source, ESearchCase::CaseSensitive) ||
            !Defence->Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            {
                return Exact(Model.Id, Representative) && Exact(Model.OwnerPlayerId, TEXT("player-b")) &&
                    Exact(Model.PlacedUnitId, TEXT("army-beta:scout-redeploy-unit"));
            })) { return false; }
        Reason = MoveTemp(Source);
    }
    else if (!Reason.RemoveFromStart(bWound ? TEXT("Wound roll for core-bolt-rifle:standard attack attack-sequence:")
        : TEXT("Hit roll for core-bolt-rifle:standard attack attack-sequence:"), ESearchCase::CaseSensitive)) { return false; }
    if (!Reason.Split(TEXT(":pool-"), &Sequence, &Step, ESearchCase::CaseSensitive) || !SafeId(Sequence) ||
        !Step.Split(TEXT(":attack-"), &Pool, &Index, ESearchCase::CaseSensitive) ||
        (!Exact(Pool, TEXT("001")) && !Exact(Pool, TEXT("002")) && !Exact(Pool, TEXT("003")) && !Exact(Pool, TEXT("004")) && !Exact(Pool, TEXT("005"))))
    { return false; }
    // Core numbers attacks across a gathered pool, including Rapid Fire
    // and combined rifles. Read the issued ordinal, never infer a roll count.
    if (Index.Len() != 3) { return false; }
    Attack = 0;
    for (const TCHAR Digit : Index)
    {
        if (Digit < TEXT('0') || Digit > TEXT('9')) { return false; }
        Attack = Attack * 10 + (Digit - TEXT('0'));
    }
    return Attack > 0;
}

enum class EScoutDie { Attack, Armour, Overwatch };

TOptional<FLiveCoreScoutRoll> ScoutRollOffer(EScoutDie Mode, const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request, const TSharedPtr<FJsonObject>& Models,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& Game, const FLiveCoreState& State)
{
    const bool bInPhase = Mode != EScoutDie::Overwatch;
    const bool bArmour = Mode == EScoutDie::Armour;
    const bool bShooterB = Mode == EScoutDie::Attack && Exact(State.ViewerPlayerId, TEXT("player-b"));
    const TCHAR* Viewer = bArmour || bShooterB ? TEXT("player-b") : TEXT("player-a");
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Window = Object(Payload, TEXT("opportunity_window"));
    const auto Timing = Object(Window, TEXT("timing_window"));
    const auto UI = Object(Request, TEXT("interaction"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const auto Constraints = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    FString WindowId, Anchor, RollId, Hash, Fingerprint, DeclineId;
    if (!Exact(State.ViewerPlayerId, Viewer) || !IsString(Request, TEXT("actor_id"), Viewer) ||
        !IsString(Projection, TEXT("game_id"), *Game) || !Exact(State.RequestType, TEXT("use_stratagem")) ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) || !PairOpportunity(Request, Options) ||
        Request->Values.Num() != 8 || UI->Values.Num() != 9 || Constraints->Values.Num() != 12 ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Resolve Opportunity")) ||
        !IsString(Hints, TEXT("decline_label"), TEXT("Decline")) || Hints->Values.Num() != 2 ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        !IsString((*Variants)[0]->AsObject(), TEXT("display_label"), TEXT("Resolve Opportunity")) ||
        (*Variants)[0]->AsObject()->Values.Num() != 5 ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {}) || !ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !Null(Constraints, TEXT("proposal_schema_ref")) || !Null(Constraints, TEXT("exact_model_count")) ||
        !Null(Constraints, TEXT("maximum_distance_in")) || !Null(Constraints, TEXT("minimum_enemy_distance_in")) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")) || !Null(Constraints, TEXT("must_preserve_coherency")) ||
        !IsString(BoardUI, TEXT("request_id"), *State.RequestId) || !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {}) ||
        !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) || !ExactStrings(BoardUI, TEXT("measurement_overlays"), {}) ||
        !ExactStrings(BoardUI, TEXT("path_overlays"), {}) || BoardUI->Values.Num() != 5 ||
        !String(Window, TEXT("window_id"), WindowId) || !ScoringAlias(WindowId, TEXT("view-window-")) ||
        !String(Timing, TEXT("trigger_event_id"), Anchor) || !ScoringAlias(Anchor, TEXT("view-event-")) ||
        !String(Trigger, TEXT("roll_id"), RollId) || !ScoringAlias(RollId, TEXT("view-roll-")) ||
        !String(Window, TEXT("state_hash"), Hash) || !FightHexId(Hash) ||
        !String(Payload, TEXT("legal_action_fingerprint"), Fingerprint) || !FightHexId(Fingerprint) ||
        !String(Window, TEXT("default_action_id"), DeclineId) || !MatchesInteger(Window, TEXT("revision"), 1) ||
        Window->Values.Num() != 13 || Timing->Values.Num() != 7 || Context->Values.Num() != 8 || Payload->Values.Num() != 6 ||
        !(bShooterB ? SecondTurnScoutState(State) && SecondTurnScoutEvidence(Projection, Models, State) :
            bInPhase ? InPhaseScoutEvidence(Projection, Models, State, TEXT("army-beta:scout-redeploy-unit"), true)
               : PaidSnapEvidence(Projection, Models, State, TEXT("army-beta:scout-redeploy-unit"), WindowId))) { return {}; }

    FString Descriptor;
    if (bInPhase && (!String(Object(Timing, TEXT("descriptor")), TEXT("descriptor_id"), Descriptor) ||
        !SafeId(Descriptor))) { return {}; }
    int32 Attack = 0;
    // Use the issued type for this die. RerollOffer requires the other
    // copies, timing, action, catalog and original D6 to agree with it.
    const bool bWound = Mode == EScoutDie::Attack && IsString(Trigger, TEXT("roll_type"), ScoutWoundKind.RollType);
    const auto& Kind = !bInPhase ? OverwatchArmourKind : bArmour ? ScoutArmourKind :
        bWound ? ScoutWoundKind : ScoutHitKind;
    const auto Roll = RerollOffer(Kind, Projection, Request, Options, Game, State.ViewerPlayerId);
    if (!Roll || Roll->Cost != 1 || !SafeId(Roll->RerollOption) ||
        (bShooterB && bWound) ||
        !Exact(Roll->UnitId, bArmour || bShooterB ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit")) ||
        !(bInPhase ? ScoutAttackIndex(Trigger, bWound, Attack, bArmour ? &State : nullptr) :
            OverwatchArmourReason(Trigger, Roll->UnitId, State)) ||
        !ScoutRollOptions(Options, *Roll)) { return {}; }
    return FLiveCoreScoutRoll{Roll->First, Roll->Cost, Roll->UnitId, DeclineId, Roll->RerollOption,
        Game, State.RequestId, State.ProjectionRevision, Attack, bWound};
}

bool FiniteEntityInteraction(const TSharedPtr<FJsonObject>& UI, const TCHAR* Kind)
{
    const auto Limits = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    return UI->Values.Num() == 9 && IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        IsString(UI, TEXT("interaction_kind"), TEXT("entity_selection")) && IsString(UI, TEXT("submission_kind"), TEXT("finite")) &&
        Null(UI, TEXT("proposal_kind")) && ExactStrings(UI, TEXT("selected_entity_ids"), {}) &&
        ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_entities")}) &&
        IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Selection")) && Null(Hints, TEXT("decline_label")) && Hints->Values.Num() == 2 &&
        ExactStrings(Limits, TEXT("entity_kinds"), {Kind}) && Limits->Values.Num() == 12 &&
        MatchesInteger(Limits, TEXT("minimum_selections"), 1) && MatchesInteger(Limits, TEXT("maximum_selections"), 1) &&
        ExactStrings(Limits, TEXT("placement_kinds"), {}) && Null(Limits, TEXT("exact_model_count")) &&
        Null(Limits, TEXT("maximum_distance_in")) && Null(Limits, TEXT("minimum_enemy_distance_in")) &&
        Null(Limits, TEXT("must_preserve_coherency")) && Null(Limits, TEXT("may_enter_engagement_range")) &&
        Null(Limits, TEXT("proposal_schema_ref")) && IsString(Limits, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) &&
        Variant->Values.Num() == 5 && IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("entity_selection")) && Null(Variant, TEXT("proposal_schema_ref")) &&
        IsString(Variant, TEXT("display_label"), TEXT("Confirm Selection")) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_entities")});
}

namespace HeroicCharge
{
constexpr const TCHAR* Source = TEXT("gw-11e-core-stratagems:core:heroic-intervention");
constexpr const TCHAR* Decision = TEXT("select_charging_unit");
constexpr const TCHAR* A = TEXT("player-a");
constexpr const TCHAR* B = TEXT("player-b");
using FRow = TSharedPtr<FJsonObject>;

// Only the reviewed three-unit encounter needs the paid confirmation. A damaged
// copy of a card or the payment must not send that offer through ordinary Submit.
bool Mentions(const FRow& View, const FRow& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FLiveCoreState& State)
{
    const bool bSelect = IsString(Pending, TEXT("decision_type"), Decision);
    if (!bSelect && !Options.ContainsByPredicate([](const auto& Item)
        { return IsString(Object(Item->AsObject(), TEXT("payload")), TEXT("submission_kind"), Decision); }))
    { return false; }
    // Core retains earlier uses in the ledger. A Fall Back interruption in
    // Movement, a later round or an ordinary Charge must keep its finite choices.
    // A copy can disagree about the actor or phase. Inspect the issued unit
    // and payment before relying on the outer fields to exclude this route.
    const bool bInterrupted = IsString(Pending, TEXT("actor_id"), A) &&
        IsString(View, TEXT("current_battle_phase"), TEXT("charge")) && IsString(View, TEXT("active_player_id"), B);
    int64 Round = 0;
    if (Revision(View, TEXT("battle_round"), Round) && Round > 1 &&
        MatchesInteger(Object(Pending, TEXT("payload")), TEXT("battle_round"), Round)) { return false; }
    if (bSelect && IsString(View, TEXT("active_player_id"), A) && Options.ContainsByPredicate([](const auto& Item)
        { return IsString(Item->AsObject(), TEXT("option_id"), TEXT("complete_charge_phase")); })) { return false; }
    // If a battle model disappears while the three display cards remain,
    // require the full board join below. A genuinely different roster keeps
    // its existing finite controls.
    const auto Display = Object(View, TEXT("model_display_by_id"));
    if (State.Models.Num() + State.UnplacedModelCount != 3 && (!Display || Display->Values.Num() != 3)) { return false; }
    // A real flight pair lists the same flying models on both alternatives.
    // An extra row alone cannot reclassify a paid single-unit confirmation.
    if (bInterrupted && Options.Num() > 1)
    {
        const auto UI = Object(Pending, TEXT("interaction"));
        TArray<FString> Candidates, GroundModels, FlightModels;
        if (Options.Num() != 2 || !FiniteEntityInteraction(UI, TEXT("unit")) ||
            !StringIds(Object(UI, TEXT("constraints")), TEXT("candidate_option_ids"), Candidates) ||
            Candidates.Num() != Options.Num()) { return true; }
        const auto Ground = Object(Options[0]->AsObject(), TEXT("payload"));
        const auto Flight = Object(Options[1]->AsObject(), TEXT("payload"));
        bool bGround = false, bFlight = false;
        if (!IsString(Options[0]->AsObject(), TEXT("option_id"), *Candidates[0]) ||
            !IsString(Options[1]->AsObject(), TEXT("option_id"), *Candidates[1]) ||
            !Exact(Candidates[1], Candidates[0] + TEXT(":take_to_the_skies")) ||
            !IsString(Ground, TEXT("submission_kind"), Decision) || !IsString(Flight, TEXT("submission_kind"), Decision) ||
            Field(Ground, TEXT("modifier_ignore_context")) || Field(Flight, TEXT("modifier_ignore_context")) ||
            !IsString(Ground, TEXT("unit_instance_id"), *Candidates[0]) ||
            !IsString(Flight, TEXT("unit_instance_id"), *Candidates[0]) ||
            !Boolean(Ground, TEXT("take_to_the_skies"), bGround) || bGround ||
            !Boolean(Flight, TEXT("take_to_the_skies"), bFlight) || !bFlight ||
            !StringIds(Ground, TEXT("flying_model_instance_ids"), GroundModels) || GroundModels.IsEmpty() ||
            !StringIds(Flight, TEXT("flying_model_instance_ids"), FlightModels) || GroundModels.Num() != FlightModels.Num())
        { return true; }
        for (int32 Index = 0; Index < GroundModels.Num(); ++Index)
        {
            if (!Exact(GroundModels[Index], FlightModels[Index])) { return true; }
        }
        return false;
    }
    // Only distinguish a different unit when its identities agree. A broken
    // identity in this offer still has to pass through the strict reader.
    FString Unit;
    const auto Option = Options.Num() == 1 ? Options[0]->AsObject() : nullptr;
    const auto Data = Object(Option, TEXT("payload"));
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    if (String(Option, TEXT("option_id"), Unit) && IsString(Data, TEXT("unit_instance_id"), *Unit) &&
        IsString(Object(Data, TEXT("eligibility_context")), TEXT("unit_instance_id"), *Unit) &&
        Array(View, TEXT("public_stratagem_use_records"), Uses))
    {
        for (const auto& Item : *Uses)
        {
            const auto Use = Item->Type == EJson::Object ? Item->AsObject() : nullptr;
            if (!IsString(Use, TEXT("handler_id"), TEXT("core:heroic-intervention")) ||
                !IsString(Use, TEXT("source_id"), Source) || !IsString(Use, TEXT("player_id"), A) ||
                !IsString(Use, TEXT("active_player_id"), B) || !MatchesInteger(Use, TEXT("battle_round"), 1) ||
                !IsString(Use, TEXT("phase"), TEXT("charge")) ||
                !IsString(Object(Use, TEXT("target_binding")), TEXT("target_unit_instance_id"), *Unit)) { continue; }
            const TArray<TSharedPtr<FJsonValue>> *Modifiers = nullptr, *Sources = nullptr;
            if ((Array(Use, TEXT("command_point_modifier_ids"), Modifiers) && !Modifiers->IsEmpty() &&
                    Array(Use, TEXT("command_point_modifier_source_ids"), Sources) && !Sources->IsEmpty()) ||
                (IsString(Object(Use, TEXT("effect_selection")), TEXT("mode"), TEXT("leap_to_defend")) &&
                    MatchesInteger(Use, TEXT("command_point_cost"), 1))) { return false; }
            const auto Units = Object(View, TEXT("unit_display_by_id"));
            const auto Cards = Object(View, TEXT("model_display_by_id"));
            for (const auto& Model : State.Models)
            {
                FString Sheet;
                if (Model.Wounds && Model.Wounds->Remaining < Model.Wounds->Starting) { return false; }
                if (String(Object(Units, *Model.PlacedUnitId), TEXT("datasheet_id"), Sheet) &&
                    IsString(Object(Cards, *Model.Id), TEXT("datasheet_id"), *Sheet) &&
                    !Exact(Sheet, Exact(Model.PlacedUnitId, Unit) ? TEXT("000002622") : TEXT("000002642"))) { return false; }
            }
            FString UseId;
            if (String(Use, TEXT("use_id"), UseId) && Uses->ContainsByPredicate([&](const auto& Other)
            {
                FString OtherId, OtherSource;
                return Other->Type == EJson::Object && String(Other->AsObject(), TEXT("use_id"), OtherId) &&
                    !Exact(UseId, OtherId) && String(Other->AsObject(), TEXT("source_id"), OtherSource) &&
                    (!Exact(OtherSource, Source) || IsString(Other->AsObject(), TEXT("player_id"), B));
            })) { return false; }
            return true;
        }
    }
    return bSelect && bInterrupted;
}

bool Paid(const FRow& View, const FString& UnitId, const FString& RequestId)
{
    const TArray<TSharedPtr<FJsonValue>> *Uses = nullptr, *Ledgers = nullptr;
    if (!Array(View, TEXT("public_stratagem_use_records"), Uses) || Uses->Num() != 1 ||
        (*Uses)[0]->Type != EJson::Object || !Array(View, TEXT("public_command_point_ledgers"), Ledgers)) { return false; }
    const auto Use = (*Uses)[0]->AsObject();
    const auto Binding = Object(Use, TEXT("target_binding"));
    const auto Mode = Object(Use, TEXT("effect_selection"));
    FString UseId, Transaction, Prior, Result;
    bool bResolved = false;
    if (!IsString(Use, TEXT("handler_id"), TEXT("core:heroic-intervention")) ||
        !IsString(Use, TEXT("stratagem_id"), TEXT("heroic-intervention")) || !IsString(Use, TEXT("source_id"), Source) ||
        !IsString(Use, TEXT("selected_option_id"), TEXT("submit_parameterized_payload")) ||
        !IsString(Use, TEXT("phase"), TEXT("charge")) || !MatchesInteger(Use, TEXT("battle_round"), 1) ||
        !IsString(Use, TEXT("active_player_id"), B) || !IsString(Use, TEXT("player_id"), A) ||
        !String(Use, TEXT("request_id"), Prior) || !SafeId(Prior) || Exact(Prior, RequestId) ||
        !String(Use, TEXT("result_id"), Result) || !SafeId(Result) || Exact(Result, Prior) ||
        !String(Use, TEXT("use_id"), UseId) || !SafeId(UseId) ||
        !String(Use, TEXT("command_point_transaction_id"), Transaction) || !SafeId(Transaction) || Exact(Transaction, UseId) ||
        !MatchesInteger(Use, TEXT("command_point_cost"), 2) || !ExactStrings(Use, TEXT("command_point_modifier_ids"), {}) ||
        !ExactStrings(Use, TEXT("command_point_modifier_source_ids"), {}) || !Null(Use, TEXT("unresolved_reason")) ||
        !Boolean(Use, TEXT("effects_resolved"), bResolved) || !bResolved ||
        !IsString(Mode, TEXT("mode"), TEXT("into_the_fray")) || Mode->Values.Num() != 1 ||
        !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) || !IsString(Binding, TEXT("target_player_id"), A) ||
        !IsString(Binding, TEXT("target_unit_instance_id"), *UnitId) || Binding->Values.Num() != 3 ||
        !ExactStrings(Use, TEXT("targeted_unit_instance_ids"), {*UnitId}) ||
        !ExactStrings(Use, TEXT("affected_unit_instance_ids"), {*UnitId})) { return false; }
    // ReadPublicPoints has already verified both ledgers and their player IDs.
    for (const auto& Item : *Ledgers)
    {
        const auto Ledger = Item->AsObject();
        if (!IsString(Ledger, TEXT("player_id"), A)) { continue; }
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!Array(Ledger, TEXT("transactions"), Rows) || Rows->IsEmpty()) { return false; }
        for (int32 I = 0; I < Rows->Num(); ++I)
        {
            if ((*Rows)[I]->Type != EJson::Object) { return false; }
            const auto Tx = (*Rows)[I]->AsObject();
            if (I + 1 < Rows->Num())
            {
                if (IsString(Tx, TEXT("transaction_id"), *Transaction) || IsString(Tx, TEXT("source_id"), *UseId)) { return false; }
                continue;
            }
            double Amount = 0;
            bool bExempt = true;
            return IsString(Tx, TEXT("transaction_id"), *Transaction) && IsString(Tx, TEXT("player_id"), A) &&
                IsString(Tx, TEXT("source_kind"), TEXT("stratagem_spend")) && IsString(Tx, TEXT("source_id"), *UseId) &&
                MatchesInteger(Tx, TEXT("battle_round"), 1) && Number(Tx, TEXT("amount"), Amount) && Amount == -2 &&
                Boolean(Tx, TEXT("cap_exempt"), bExempt) && !bExempt;
        }
    }
    return false;
}

TSharedPtr<const FLiveCoreHeroicCharge> Read(const FRow& View, const FRow& Pending, const FRow& Models,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State, const FString& Game)
{
    if (!Exact(State.ViewerPlayerId, A) || !Exact(State.RequestType, Decision) || !SafeId(State.RequestId) ||
        Game.IsEmpty() || Options.Num() != 1 || State.Options.Num() != 1 || !State.Options[0].bAvailable ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !MatchesInteger(View, TEXT("battle_round"), 1) || !IsString(View, TEXT("current_battle_phase"), TEXT("charge")) ||
        !IsString(View, TEXT("active_player_id"), B) || !Null(View, TEXT("pending_proposal")) ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) || Pending->Values.Num() != 8 ||
        !State.PublicPoints || State.PublicPoints->CommandA != 0 || State.PublicPoints->CommandB != 2) { return {}; }
    const auto Request = Object(Pending, TEXT("payload"));
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Option = Options[0]->AsObject();
    const auto Data = Object(Option, TEXT("payload"));
    const auto Eligible = Object(Data, TEXT("eligibility_context"));
    const TArray<TSharedPtr<FJsonValue>> *Refs = nullptr, *Targets = nullptr;
    const auto& Choice = State.Options[0];
    for (const auto& Part : {Request, Data})
    {
        if (!IsString(Part, TEXT("game_id"), *Game) || !MatchesInteger(Part, TEXT("battle_round"), 1) ||
            !IsString(Part, TEXT("phase"), TEXT("charge")) || !IsString(Part, TEXT("active_player_id"), A)) { return {}; }
    }
    if (Request->Values.Num() != 4 || Option->Values.Num() != 3 || !SafeId(Choice.Id) ||
        Choice.Label.TrimStartAndEnd().IsEmpty() || !IsString(Data, TEXT("unit_instance_id"), *Choice.Id) ||
        !OrdinaryCharge(Data, Choice.Id, A, 1) || !Array(Eligible, TEXT("target_candidates"), Targets) ||
        Targets->Num() != 1 || !FiniteEntityInteraction(UI, TEXT("unit")) ||
        !ExactStrings(Object(UI, TEXT("constraints")), TEXT("candidate_option_ids"), {*Choice.Id}) ||
        !IsString(Board, TEXT("request_id"), *State.RequestId) || !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) ||
        !Array(Board, TEXT("legal_candidate_refs"), Refs) || Refs->Num() != 1 || (*Refs)[0]->Type != EJson::Object ||
        !IsString((*Refs)[0]->AsObject(), TEXT("reference_kind"), TEXT("decision_option")) ||
        !IsString((*Refs)[0]->AsObject(), TEXT("reference_id"), *Choice.Id) || !Paid(View, Choice.Id, State.RequestId)) { return {}; }
    FLiveCoreHeroicCharge Offer;
    TArray<FLiveCoreFrayBinding::FMember> Members;
    const auto Target = (*Targets)[0]->AsObject();
    if (Target->Values.Num() != 4 || !String(Target, TEXT("target_unit_instance_id"), Offer.TargetId) ||
        !FrayBoard(View, Models, State, Members, Offer.UnitId) || !Exact(Offer.UnitId, Choice.Id)) { return {}; }
    for (const auto& Member : Members)
    {
        if (Exact(Member.UnitId, Offer.UnitId)) { Offer.ModelId = Member.ModelId; }
        if (Exact(Member.UnitId, Offer.TargetId) && Exact(Member.Owner, B)) { Offer.TargetModelId = Member.ModelId; }
    }
    if (Offer.ModelId.IsEmpty() || Offer.TargetModelId.IsEmpty()) { return {}; }
    Offer.Label = Choice.Label;
    Offer.SessionId = State.SessionId;
    Offer.GameId = Game;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    Offer.RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending);
    if (Offer.RequestDigest.IsEmpty()) { return {}; }
    return MakeShared<FLiveCoreHeroicCharge>(MoveTemp(Offer));
}
}

namespace ScoutChoice
{
constexpr const TCHAR* Decision = TEXT("select_damage_allocation_model");
constexpr const TCHAR* Shooter = TEXT("army-beta:scout-redeploy-unit");
constexpr const TCHAR* Target = TEXT("army-alpha:scout-redeploy-unit");
constexpr const TCHAR* Rifle = TEXT("core-bolt-rifle:standard");
constexpr const TCHAR* SequencePrefix = TEXT("out-of-phase-attack-sequence:");

// Only history establishes the preceding declaration and decision. The
// current die carries its own original result and any replacement.
bool Save(const TSharedPtr<FJsonObject>& Payload, const FLiveCoreState& State,
    FLiveCoreScoutAllocation& Result, TSharedPtr<FJsonObject>& Reroll)
{
    const TCHAR* Attacker = Result.bInPhase ? TEXT("player-a") : TEXT("player-b");
    const TCHAR* Defender = Result.bInPhase ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* FiringUnit = Result.bInPhase ? Target : Shooter;
    const TCHAR* DefendingUnit = Result.bInPhase ? Shooter : Target;
    const TCHAR* Prefix = Result.bInPhase ? TEXT("attack-sequence:") : SequencePrefix;
    const auto Attack = Object(Payload, TEXT("attack_context"));
    const auto Die = Object(Payload, TEXT("save_die"));
    const auto Roll = Object(Die, TEXT("roll_state"));
    const auto Original = Object(Roll, TEXT("original_result"));
    const auto Spec = Object(Original, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    FString Sequence, ContextId, Weapon, Bearer, RollId, Reason, Representative, Source;
    const TArray<TSharedPtr<FJsonValue>>* Rerolls = nullptr;
    int64 Pool = 0, Index = 0, Value = 0, Initial = 0;
    bool bHit = false, bWound = false, bPsychic = true;
    if (!Attack || Attack->Values.Num() != 20 || !Die || Die->Values.Num() != 3 ||
        !Exact(OfferDigest(Attack), OfferDigest(Object(Die, TEXT("attack_context")))) ||
        !IsString(Attack, TEXT("source_phase"), TEXT("shooting")) ||
        !IsString(Attack, TEXT("attacker_player_id"), Attacker) ||
        !IsString(Attack, TEXT("defender_player_id"), Defender) ||
        !IsString(Attack, TEXT("attacking_unit_instance_id"), FiringUnit) ||
        !IsString(Attack, TEXT("target_unit_instance_id"), DefendingUnit) ||
        !IsString(Attack, TEXT("weapon_profile_id"), Rifle) || !String(Attack, TEXT("weapon_instance_id"), Weapon) ||
        !ScoringAlias(Weapon, TEXT("weapon-instance:")) || !String(Attack, TEXT("attacker_model_instance_id"), Bearer) ||
        !String(Attack, TEXT("sequence_id"), Sequence) || !Sequence.StartsWith(Prefix, ESearchCase::CaseSensitive) ||
        !SafeId(Sequence.Mid(FCString::Strlen(Prefix))) ||
        !Revision(Attack, TEXT("pool_index"), Pool) || Pool > (Result.bInPhase ? 4 : 1) ||
        !Revision(Attack, TEXT("attack_index"), Index) || Index > (Result.bInPhase ? 998 : 1) ||
        !MatchesInteger(Attack, TEXT("generated_hit_index"), 0) || !String(Attack, TEXT("attack_context_id"), ContextId) ||
        !Exact(ContextId, FString::Printf(TEXT("%s:pool-%03d:attack-%03d"), *Sequence,
            static_cast<int32>(Pool + 1), static_cast<int32>(Index + 1))) ||
        !Boolean(Attack, TEXT("is_psychic_attack"), bPsychic) || bPsychic ||
        !ExactStrings(Attack, TEXT("selected_weapon_ability_ids"), {}) ||
        !MatchesInteger(Object(Attack, TEXT("hit_roll")), TEXT("minimum_unmodified_success"), Result.bInPhase ? 2 : 6) ||
        !Boolean(Object(Attack, TEXT("hit_roll")), TEXT("successful"), bHit) || !bHit ||
        !Boolean(Object(Attack, TEXT("wound_roll")), TEXT("successful"), bWound) || !bWound ||
        !Null(Attack, TEXT("allocation")) || !ExactStrings(Attack, TEXT("save_options"), {}) ||
        !Revision(Die, TEXT("value"), Value) || Value < 1 || Value > 6 ||
        !SingleDie(Roll, TEXT("current_values"), Value) || !MatchesInteger(Roll, TEXT("current_total"), Value) ||
        !Array(Roll, TEXT("rerolls"), Rerolls) || Rerolls->Num() > 1 || !Null(Roll, TEXT("result_override")) || Roll->Values.Num() != 5 ||
        !Revision(Original, TEXT("total"), Initial) || Initial < 1 || Initial > 6 || !SingleDie(Original, TEXT("values"), Initial) ||
        !IsString(Original, TEXT("source"), TEXT("rng")) || Original->Values.Num() != 5 ||
        !String(Original, TEXT("roll_id"), RollId) || !ScoringAlias(RollId, TEXT("view-roll-")) ||
        !IsString(Spec, TEXT("actor_id"), Defender) || !IsString(Spec, TEXT("roll_type"), OverwatchArmourKind.RollType) ||
        !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) || Spec->Values.Num() != 5 ||
        !MatchesInteger(Expression, TEXT("quantity"), 1) || !MatchesInteger(Expression, TEXT("sides"), 6) ||
        !MatchesInteger(Expression, TEXT("modifier"), 0) || Expression->Values.Num() != 3 ||
        !String(Spec, TEXT("reason"), Reason) || !Reason.Split(TEXT(" from "), &Representative, &Source, ESearchCase::CaseSensitive) ||
        !Representative.RemoveFromStart(TEXT("armour save for "), ESearchCase::CaseSensitive) || !Exact(Source, ContextId))
    { return false; }

    // The reason identifies a pre-choice representative. It never selects the recipient.
    const auto Placed = [&](const FString& Id, const TCHAR* Unit, const TCHAR* Owner)
    {
        return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.Id, Id) && Exact(Model.PlacedUnitId, Unit) && Exact(Model.OwnerPlayerId, Owner); });
    };
    if (!Placed(Bearer, FiringUnit, Attacker)) { return false; }
    if (Result.bInPhase)
    {
        // Saves are rolled before the ordered allocations. A previous die
        // can remove the representative while its group remains in play.
        TArray<FString> Members;
        const auto Damage = Object(Attack, TEXT("damage_profile"));
        if (!Rerolls->IsEmpty() || !MatchesInteger(Damage, TEXT("fixed_damage"), 1) ||
            !Null(Damage, TEXT("dice_expression")) || Damage->Values.Num() != 2 ||
            !StringIds(Object(Payload, TEXT("allocation_group")), TEXT("model_ids"), Members) ||
            !Members.ContainsByPredicate([&](const FString& Id) { return Exact(Id, Representative); })) { return false; }
    }
    else if (!Placed(Representative, DefendingUnit, Defender)) { return false; }
    Result.Die = static_cast<int32>(Value);
    if (Rerolls->IsEmpty()) { return Initial == Value; }

    if ((*Rerolls)[0]->Type != EJson::Object) { return false; }
    Reroll = (*Rerolls)[0]->AsObject();
    const auto Replacement = Object(Reroll, TEXT("replacement_result"));
    const auto NewSpec = Object(Replacement, TEXT("spec"));
    FString Request, DecisionId, NewId;
    if (Reroll->Values.Num() != 4 || !SingleDie(Reroll, TEXT("selected_indices"), 0) ||
        !String(Reroll, TEXT("request_id"), Request) || !ScoringAlias(Request, TEXT("view-request-")) || Exact(Request, State.RequestId) ||
        !String(Reroll, TEXT("decision_id"), DecisionId) || !ScoringAlias(DecisionId, TEXT("view-result-")) ||
        !String(Replacement, TEXT("roll_id"), NewId) || !ScoringAlias(NewId, TEXT("view-roll-")) || Exact(NewId, RollId) ||
        Replacement->Values.Num() != 5 || !IsString(Replacement, TEXT("source"), TEXT("rng")) ||
        !SingleDie(Replacement, TEXT("values"), Value) || !MatchesInteger(Replacement, TEXT("total"), Value) ||
        !IsString(NewSpec, TEXT("actor_id"), TEXT("player-a")) || NewSpec->Values.Num() != 5 ||
        !IsString(NewSpec, TEXT("roll_type"), TEXT("attack_sequence.save.armour.reroll")) ||
        !ExactStrings(NewSpec, TEXT("reroll_forbidden_rule_ids"), {}) ||
        !Exact(OfferDigest(Object(NewSpec, TEXT("expression"))), OfferDigest(Expression)) ||
        !IsString(NewSpec, TEXT("reason"), *(TEXT("Reroll selected dice for ") + Reason)))
    { return false; }
    Result.OriginalDie = static_cast<int32>(Initial);
    return true;
}
}

// Route independent copies to the stricter reader. A consistent other attack,
// squad or group stays on the ordinary finite path.
bool IsScoutAllocation(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Payload,
    const TSharedPtr<FJsonObject>& Models, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FLiveCoreState& State, bool& bInPhase)
{
    using namespace ScoutChoice;
    if (!Exact(State.RequestType, Decision) && !IsString(Payload, TEXT("selection_kind"), TEXT("damage_allocation_model")) &&
        !Options.ContainsByPredicate([](const TSharedPtr<FJsonValue>& Row)
        { return IsString(Object(Row->AsObject(), TEXT("payload")), TEXT("submission_kind"), ScoutChoice::Decision); }))
    { return false; }

    const auto Attack = Object(Payload, TEXT("attack_context"));
    const auto Copy = Object(Object(Payload, TEXT("save_die")), TEXT("attack_context"));
    const auto Context = Object(Payload, TEXT("allocation_context"));
    const auto Group = Object(Payload, TEXT("allocation_group"));
    const auto BothOther = [&](const TCHAR* Key, const TCHAR* Expected)
    {
        FString Other;
        return String(Attack, Key, Other) && !Exact(Other, Expected) && IsString(Copy, Key, *Other);
    };
    FString Sequence, SavedSequence;
    const bool bHasAttack = String(Attack, TEXT("sequence_id"), Sequence);
    const bool bHasCopy = String(Copy, TEXT("sequence_id"), SavedSequence);
    const bool bNormal = IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting"));
    const bool bSnap = Sequence.StartsWith(SequencePrefix, ESearchCase::CaseSensitive) ||
        SavedSequence.StartsWith(SequencePrefix, ESearchCase::CaseSensitive);
    const bool bInTurn = Sequence.StartsWith(TEXT("attack-sequence:"), ESearchCase::CaseSensitive) ||
        SavedSequence.StartsWith(TEXT("attack-sequence:"), ESearchCase::CaseSensitive);
    // Out-of-phase shooting can interrupt Shooting itself. When both
    // sequences match, retain the existing out-of-phase dispatcher below.
    // Its Scout reader still requires Movement for our Overwatch workflow.
    const bool bOutOfPhase = bSnap && bHasAttack && bHasCopy && Exact(Sequence, SavedSequence);
    if (bOutOfPhase && bNormal && !BothOther(TEXT("weapon_profile_id"), Rifle))
    {
        // The echoed sequence alone cannot distinguish return fire from
        // a corrupted Normal save. Check the actual attack and roll as well.
        const auto Roll = Object(Object(Payload, TEXT("save_die")), TEXT("roll_state"));
        const auto Spec = Object(Object(Roll, TEXT("original_result")), TEXT("spec"));
        FString AttackId, Reason;
        if (!Exact(OfferDigest(Attack), OfferDigest(Copy)) ||
            !String(Attack, TEXT("attack_context_id"), AttackId) ||
            !AttackId.StartsWith(Sequence + TEXT(":pool-"), ESearchCase::CaseSensitive) ||
            !String(Spec, TEXT("reason"), Reason) ||
            !Reason.EndsWith(TEXT(" from ") + AttackId, ESearchCase::CaseSensitive))
        {
            bInPhase = true;
            return true;
        }
    }
    if ((bNormal && !bOutOfPhase) || bInTurn)
    {
        // Fight also uses in-turn sequences. Keep other attacks independent.
        if (!bNormal && IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) &&
            IsString(Attack, TEXT("source_phase"), TEXT("fight")) && IsString(Copy, TEXT("source_phase"), TEXT("fight")))
        { return false; }
        bInPhase = true;
        // A conflicting phase or sequence must reach the strict reader before
        // the reversed sides of Overwatch can look like unrelated units.
        if (!bNormal || bSnap || !bInTurn || !bHasAttack || !bHasCopy || !Exact(Sequence, SavedSequence)) { return true; }
        if (BothOther(TEXT("weapon_profile_id"), Rifle) ||
            BeyondOpeningGroups(Projection, Projection, Models, State, true)) { return false; }
        if (!BothOther(TEXT("attacking_unit_instance_id"), Target) &&
            !BothOther(TEXT("target_unit_instance_id"), Shooter)) { return true; }

        // Both attack copies come from the same source. Only treat the pair
        // as another match-up when the bearer and recipients corroborate it.
        FString Firing, Defending, Bearer, Attacker, Defender;
        TArray<FString> Offered;
        const auto Joined = [&](const FString& Id, const FString& Owner, const FString& Unit)
        {
            return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            { return Exact(Model.Id, Id) && Exact(Model.OwnerPlayerId, Owner) && Exact(Model.PlacedUnitId, Unit); });
        };
        if (!Exact(OfferDigest(Attack), OfferDigest(Copy)) ||
            !String(Attack, TEXT("attacker_player_id"), Attacker) || !String(Attack, TEXT("defender_player_id"), Defender) ||
            !String(Attack, TEXT("attacking_unit_instance_id"), Firing) || !String(Attack, TEXT("attacker_model_instance_id"), Bearer) ||
            !Joined(Bearer, Attacker, Firing) || !String(Attack, TEXT("target_unit_instance_id"), Defending) ||
            !IsString(Context, TEXT("target_unit_instance_id"), *Defending) || !IsString(Group, TEXT("target_unit_instance_id"), *Defending) ||
            !StringIds(Payload, TEXT("legal_model_ids"), Offered) || Offered.IsEmpty() || Offered.Num() != State.Options.Num())
        { return true; }
        for (int32 I = 0; I < Offered.Num(); ++I)
        {
            if (!Exact(Offered[I], State.Options[I].Id) || !Joined(Offered[I], Defender, Defending)) { return true; }
        }
        return false;
    }
    if (!IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) && !bSnap) { return false; }
    if (BothOther(TEXT("weapon_profile_id"), Rifle) ||
        (BothOther(TEXT("attacker_player_id"), TEXT("player-b")) && BothOther(TEXT("defender_player_id"), TEXT("player-a"))))
    { return false; }
    const TArray<TSharedPtr<FJsonValue>>* Uses = nullptr;
    int64 Round = 0;
    if (Array(Projection, TEXT("public_stratagem_use_records"), Uses) && Revision(Projection, TEXT("battle_round"), Round))
    {
        for (const auto& Value : *Uses)
        {
            if (Value->Type != EJson::Object) { continue; }
            const auto Use = Value->AsObject();
            if (!MatchesInteger(Use, TEXT("battle_round"), Round)) { continue; }
            if (Round > 1 && IsString(Use, TEXT("stratagem_id"), TEXT("fire-overwatch"))) { return false; }
            // In a pool of wounds another, untouched die may sort first
            // after A spent CP. Never attribute that payment to this die.
            if (IsString(Use, TEXT("stratagem_id"), TEXT("command-reroll")) && IsString(Use, TEXT("player_id"), TEXT("player-a")) &&
                State.PublicPoints && State.PublicPoints->CommandA == 0 &&
                ExactStrings(Object(Object(Payload, TEXT("save_die")), TEXT("roll_state")), TEXT("rerolls"), {}))
            {
                FLiveCoreScoutAllocation Current;
                TSharedPtr<FJsonObject> Reroll;
                if (Save(Payload, State, Current, Reroll) && !Reroll) { return false; }
            }
        }
    }
    const auto Placed = [&](const TCHAR* Owner, const FString& Unit)
    {
        return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
        { return Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit); });
    };
    FString Other;
    if (BothOther(TEXT("target_unit_instance_id"), Target) && String(Attack, TEXT("target_unit_instance_id"), Other) &&
        IsString(Context, TEXT("target_unit_instance_id"), *Other) && IsString(Group, TEXT("target_unit_instance_id"), *Other) &&
        Placed(TEXT("player-a"), Other))
    { return false; }
    if (BothOther(TEXT("attacking_unit_instance_id"), Shooter) && String(Attack, TEXT("attacking_unit_instance_id"), Other) &&
        Placed(TEXT("player-b"), Other))
    { return false; }
    int64 Pool = 0;
    if (Revision(Attack, TEXT("pool_index"), Pool) && Pool > 1 && MatchesInteger(Copy, TEXT("pool_index"), Pool)) { return false; }
    // A later die can arrive with the whole group already allocated. The
    // saved group predates that update, so use the current allocation context.
    TArray<FString> Legal, Members, Alive, Wounded, Prior;
    if (StringIds(Context, TEXT("already_allocated_model_ids"), Prior) && Prior.Num() == 5 &&
        StringIds(Group, TEXT("model_ids"), Members) && Members.Num() == Prior.Num())
    {
        bool bSameGroup = true;
        for (const auto& Id : Prior)
        {
            if (!Members.ContainsByPredicate([&](const FString& Member) { return Exact(Member, Id); })) { bSameGroup = false; break; }
        }
        if (bSameGroup) { return false; }
    }
    Members.Reset();
    if (Options.Num() != 5 && StringIds(Payload, TEXT("legal_model_ids"), Legal) && Legal.Num() == Options.Num() &&
        StringIds(Group, TEXT("model_ids"), Members) && StringIds(Context, TEXT("alive_model_ids"), Alive) &&
        ((Members.Num() != 5 && Alive.Num() != 5) ||
         (StringIds(Context, TEXT("wounded_model_ids"), Wounded) && Wounded.Num() == Options.Num() && !Wounded.IsEmpty())))
    { return false; }
    return true;
}

// A group's membership and wound flags describe the earlier save batch.
// Validate current identities against the board, never against an old pose.
bool ScoutDefenders(const TSharedPtr<FJsonObject>& Projection, const FLiveCoreState& State,
    const TSharedPtr<FJsonObject>& Group, const TSharedPtr<FJsonObject>& Context, bool bWasWounded,
    const TArray<FString>& Members, const TArray<FString>& Alive, const TArray<FString>& Legal)
{
    const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), ScoutChoice::Shooter);
    TArray<FString> All, Wounded, Prior, GroupWounded, GroupPrior;
    if (!StringIds(Card, TEXT("model_instance_ids"), All) || !MatchesInteger(Group, TEXT("save"), 3) ||
        !Null(Group, TEXT("invulnerable_save")) || !StringIds(Group, TEXT("wounded_model_ids"), GroupWounded) ||
        bWasWounded != !GroupWounded.IsEmpty() || !StringIds(Group, TEXT("already_allocated_model_ids"), GroupPrior) ||
        !StringIds(Context, TEXT("wounded_model_ids"), Wounded) || !StringIds(Context, TEXT("already_allocated_model_ids"), Prior) ||
        Legal.Num() < 2 || Members.IsEmpty()) { return false; }
    const auto Contains = [](const TArray<FString>& Ids, const FString& Id)
    { return Ids.ContainsByPredicate([&](const FString& Other) { return Exact(Id, Other); }); };
    const auto Subset = [&](const TArray<FString>& Smaller, const TArray<FString>& Larger)
    { return !Smaller.ContainsByPredicate([&](const FString& Id) { return !Contains(Larger, Id); }); };
    if (!Subset(Members, All) || !Subset(Alive, All) || !Subset(Prior, Alive) || !Subset(Wounded, Alive) ||
        !Subset(GroupWounded, Members) || !Subset(GroupPrior, Members) ||
        (!GroupPrior.IsEmpty() && GroupPrior.Num() != Members.Num()) ||
        (!Prior.IsEmpty() && Prior.Num() != Alive.Num())) { return false; }
    for (const auto& Id : All)
    {
        const auto* Token = State.Models.FindByPredicate([&](const FLiveCoreModel& Model)
        { return Exact(Model.Id, Id) && Exact(Model.PlacedUnitId, ScoutChoice::Shooter); });
        if (Contains(Alive, Id) != (Token != nullptr)) { return false; }
        if (!Token) { continue; }
        if (!Contains(Members, Id) || !Token->Wounds ||
            Contains(Wounded, Id) != (Token->Wounds->Remaining < Token->Wounds->Starting) ||
            (Contains(GroupWounded, Id) && !Contains(Wounded, Id)) ||
            (Contains(GroupPrior, Id) && !Contains(Prior, Id))) { return false; }
    }
    // Verify the offered recipients only. Core resolves a forced single
    // recipient itself and remains the sole source of selectable options.
    const auto& Offered = Wounded.IsEmpty() ? Alive : Wounded;
    return Legal.Num() == Offered.Num() && Subset(Legal, Offered);
}

TOptional<FLiveCoreScoutAllocation> ScoutAllocationOffer(bool bInPhase, const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request, const TSharedPtr<FJsonObject>& Models,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& Game, const FLiveCoreState& State)
{
    using namespace ScoutChoice;
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Group = Object(Payload, TEXT("allocation_group"));
    const auto Context = Object(Payload, TEXT("allocation_context"));
    const auto UI = Object(Request, TEXT("interaction"));
    const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const TArray<TSharedPtr<FJsonValue>>* Refs = nullptr;
    TArray<FString> Legal, Candidates, Members, Alive;
    FString GroupId;
    bool bWounded = true;
    FLiveCoreScoutAllocation Result;
    Result.bInPhase = bInPhase;
    const TCHAR* Defender = bInPhase ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Unit = bInPhase ? Shooter : Target;
    const int32 Count = bInPhase ? Options.Num() : 5;
    TSharedPtr<FJsonObject> Reroll;
    if (!Models || Game.IsEmpty() || !IsString(Projection, TEXT("game_id"), *Game) ||
        !Exact(State.ViewerPlayerId, Defender) || !Exact(State.RequestType, Decision) ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) || !IsString(Request, TEXT("actor_id"), Defender) ||
        !IsString(Request, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) || Request->Values.Num() != 8 ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("current_battle_phase"), bInPhase ? TEXT("shooting") : TEXT("movement")) || !MatchesInteger(Projection, TEXT("battle_round"), 1) ||
        !IsString(Projection, TEXT("active_player_id"), TEXT("player-a")) || !Null(Projection, TEXT("pending_proposal")) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !IsString(Payload, TEXT("selection_kind"), TEXT("damage_allocation_model")) || Payload->Values.Num() != 6 ||
        !Save(Payload, State, Result, Reroll) ||
        !(bInPhase ? InPhaseScoutEvidence(Projection, Models, State, Unit, true) :
            PaidSnapEvidence(Projection, Models, State, Shooter, FString(), Reroll)) ||
        !FiniteEntityInteraction(UI, TEXT("model")) || !IsString(Board, TEXT("request_id"), *State.RequestId) ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(Board, TEXT("path_overlays"), {}) ||
        !ExactStrings(Board, TEXT("measurement_overlays"), {}) || !Array(Board, TEXT("legal_candidate_refs"), Refs) ||
        Board->Values.Num() != 5 || Refs->Num() != Count || Options.Num() != Count || State.Options.Num() != Count ||
        !IsString(Context, TEXT("target_unit_instance_id"), Unit) || Context->Values.Num() != 7 || !Null(Context, TEXT("attacker_constraint")) ||
        !ExactStrings(Context, TEXT("attached_unit_bodyguard_model_ids"), {}) || !ExactStrings(Context, TEXT("attached_unit_character_model_ids"), {}) ||
        !IsString(Group, TEXT("target_unit_instance_id"), Unit) || Group->Values.Num() != 14 ||
        !String(Group, TEXT("group_id"), GroupId) || GroupId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Group, TEXT("role"), TEXT("non_character")) || !Boolean(Group, TEXT("wounded"), bWounded) || (!bInPhase && bWounded) ||
        !ExactStrings(Group, TEXT("bodyguard_model_ids"), {}) || !ExactStrings(Group, TEXT("character_model_ids"), {}) ||
        !StringIds(Payload, TEXT("legal_model_ids"), Legal) || Legal.Num() != Count ||
        !StringIds(Object(UI, TEXT("constraints")), TEXT("candidate_option_ids"), Candidates) || Candidates.Num() != Count ||
        !StringIds(Group, TEXT("model_ids"), Members) || !StringIds(Context, TEXT("alive_model_ids"), Alive)) { return {}; }
    if (bInPhase)
    {
        if (!ScoutDefenders(Projection, State, Group, Context, bWounded, Members, Alive, Legal)) { return {}; }
    }
    else
    {
        if (Members.Num() != 5 || Alive.Num() != 5) { return {}; }
        for (const auto& Row : {Group, Context})
        {
            if (!ExactStrings(Row, TEXT("wounded_model_ids"), {}) || !ExactStrings(Row, TEXT("already_allocated_model_ids"), {})) { return {}; }
        }
    }
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto& Entry = State.Options[I];
        const auto Row = Options[I]->AsObject();
        const auto Choice = Object(Row, TEXT("payload"));
        const auto Ref = (*Refs)[I]->Type == EJson::Object ? (*Refs)[I]->AsObject() : nullptr;
        const auto Match = [&](const FString& Id) { return Exact(Entry.Id, Id); };
        const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
        { return Match(Item.Id) && Exact(Item.PlacedUnitId, Unit) && Exact(Item.OwnerPlayerId, Defender); });
        if (!Model || !Model->Wounds || (!bInPhase && Model->Wounds->Remaining != Model->Wounds->Starting) ||
            !MatchesInteger(Group, TEXT("wounds"), Model->Wounds->Starting) || !Match(Entry.Label) ||
            !Match(Legal[I]) || !Match(Candidates[I]) || !Members.ContainsByPredicate(Match) || !Alive.ContainsByPredicate(Match) ||
            !IsString(Ref, TEXT("reference_kind"), TEXT("decision_option")) || !IsString(Ref, TEXT("reference_id"), *Entry.Id) ||
            Ref->Values.Num() != 2 || Row->Values.Num() != 3 || !IsString(Choice, TEXT("submission_kind"), Decision) ||
            !IsString(Choice, TEXT("selected_model_id"), *Entry.Id) || Choice->Values.Num() != 2) { return {}; }
        const FString Label = FString::Printf(TEXT("X %.2f   Y %.2f"), Model->PositionInches.X, Model->PositionInches.Y);
        if (Result.Labels.Contains(Label)) { return {}; }
        Result.ModelIds.Add(Entry.Id);
        Result.Labels.Add(Label);
    }
    Result.GameId = Game;
    Result.RequestId = State.RequestId;
    Result.Revision = State.ProjectionRevision;
    return Result;
}

TSharedPtr<const FLiveCoreStratagemBinding> OverwatchBinding(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Timing = Object(Object(Payload, TEXT("reaction_window")), TEXT("timing_window"));
    const auto Catalog = Object(Proposal, TEXT("catalog_record"));
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto Spec = Object(Definition, TEXT("target_spec"));
    constexpr const TCHAR* Source = TEXT("gw-11e-core-stratagems:core:fire-overwatch");
    int64 Cost = 0;
    FString Record;
    // IsDeclineWindow checked the trigger, timing and all three proposal copies.
    if (!Exact(State.ViewerPlayerId, TEXT("player-b")) || !State.PublicPoints || State.PublicPoints->CommandB != 1 ||
        !IsString(Context, TEXT("active_player_id"), TEXT("player-a")) || !MatchesInteger(Context, TEXT("battle_round"), 1) ||
        Context->Values.Num() != 8 || !Null(Timing, TEXT("trigger_event_id")) ||
        !String(Catalog, TEXT("record_id"), Record) || !ScoringAlias(Record, TEXT("view-record-")) ||
        !IsString(Catalog, TEXT("availability_kind"), TEXT("core")) ||
        !Null(Catalog, TEXT("detachment_id")) || !IsString(Definition, TEXT("source_id"), Source) ||
        !IsString(Definition, TEXT("name"), TEXT("Fire Overwatch")) || Definition->Values.Num() != 15 ||
        !IsString(Definition, TEXT("category"), TEXT("strategic_ploy")) ||
        !Revision(Definition, TEXT("command_point_cost"), Cost) || Cost != 1 ||
        !IsString(Definition, TEXT("when_descriptor"), TEXT("End of your opponent\u2019s Movement phase.")) ||
        !IsString(Definition, TEXT("target_descriptor"), TEXT("One friendly unengaged unit (excluding TITANIC units).")) ||
        !IsString(Definition, TEXT("effect_descriptor"), TEXT("Your unit shoots using Snap Shooting (15.09).")) ||
        !IsString(Definition, TEXT("restrictions_descriptor"), TEXT("matched play same stratagem per phase")) ||
        !Null(Definition, TEXT("effect_payload")) || !Null(Object(Definition, TEXT("timing")), TEXT("timing_window_id")) ||
        !PaidStratagemPolicy(Object(Definition, TEXT("restriction_policy"))) ||
        !ExactStrings(Definition, TEXT("eligible_roll_types"), {}) ||
        !ExactStrings(Spec, TEXT("required_keywords"), {}) || !ExactStrings(Spec, TEXT("required_keywords_any"), {}) ||
        !ExactStrings(Spec, TEXT("required_faction_keywords"), {}) || !ExactStrings(Spec, TEXT("excluded_keywords"), {}) ||
        !ExactStrings(Spec, TEXT("excluded_faction_keywords"), {}) || Spec->Values.Num() != 8) { return {}; }

    // This non-enumerable proposal takes its friendly ID from the public board.
    // Never send a model ID, a physical component alias or an inferred enemy.
    FString Proposed;
    if (!ScoutBoard(Projection, Models, State, Proposed)) { return {}; }
    return MakeShared<FLiveCoreStratagemBinding>(FLiveCoreStratagemBinding{
        Context, Catalog, {Proposed, static_cast<int32>(Cost)}});
}

// After B's normal activation, show only the sole target named by Core.
// A decline on either profile remains independent of the optional 49.4 binding.
TSharedPtr<const FLiveCoreCounterOffer> CounterOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models,
    const FString& SessionId, const FLiveCoreState& State, bool bDiagnostic)
{
    if (!Exact(State.ViewerPlayerId, TEXT("player-a")) || !BothFightVehicles(Models)) { return {}; }
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Proposal, TEXT("context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    const auto Selection = Object(Trigger, TEXT("fought_selection"));
    const auto Reaction = Object(Payload, TEXT("reaction_window"));
    const auto Timing = Object(Reaction, TEXT("timing_window"));
    const auto Interaction = Object(Pending, TEXT("interaction"));
    const auto Constraints = Object(Interaction, TEXT("constraints"));
    FString Event, Request, Result, Enemy;
    TArray<FString> Eligible;
    if (!MatchesInteger(Context, TEXT("battle_round"), 1) || Context->Values.Num() != 8 ||
        !IsString(Context, TEXT("active_player_id"), TEXT("player-b")) ||
        !String(Trigger, TEXT("trigger_event_id"), Event) || !SafeId(Event) ||
        !IsString(Timing, TEXT("trigger_event_id"), *Event) || Trigger->Values.Num() != 4 ||
        !String(Trigger, TEXT("fought_unit_instance_id"), Enemy) ||
        !StringIds(Trigger, TEXT("eligible_unit_instance_ids"), Eligible) || Eligible.Num() != 1 ||
        !IsString(Selection, TEXT("unit_instance_id"), *Enemy) || Selection->Values.Num() != 9 ||
        !IsString(Selection, TEXT("player_id"), TEXT("player-b")) || !MatchesInteger(Selection, TEXT("battle_round"), 1) ||
        !IsString(Selection, TEXT("ordering_band"), TEXT("fights_first")) ||
        !IsString(Selection, TEXT("fight_type"), TEXT("normal")) || !Null(Selection, TEXT("interrupt_id")) ||
        !ExactStrings(Selection, TEXT("eligibility_reasons"),
            {TEXT("charged_this_turn"), TEXT("engaged_at_fight_step_start"), TEXT("currently_engaged")}) ||
        !String(Selection, TEXT("request_id"), Request) || !SafeId(Request) || Exact(Request, State.RequestId) ||
        !String(Selection, TEXT("result_id"), Result) || !SafeId(Result) || Exact(Result, Request) || Exact(Result, State.RequestId) ||
        !ExactStrings(Interaction, TEXT("selected_entity_ids"), {}) ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1))
    { return {}; }
    for (const auto& Model : State.Models)
    {
        const auto& Unit = Exact(Model.OwnerPlayerId, State.ViewerPlayerId) ? Eligible[0] : Enemy;
        if (!Model.Wounds.IsSet() || !IsString(Object(Models, *Model.Id), TEXT("unit_instance_id"), *Unit)) { return {}; }
        // Only the reviewed pair of visible Lords of Skulls has a normal decline control.
        if (!bDiagnostic && (!Exact(Model.PlacedUnitId, Unit) || Model.Wounds->Starting != 24 ||
            !IsString(Object(Object(Projection, TEXT("unit_display_by_id")), *Unit), TEXT("datasheet_id"), TEXT("000002642")) ||
            !IsString(Object(Object(Projection, TEXT("model_display_by_id")), *Model.Id), TEXT("datasheet_id"), TEXT("000002642"))))
        { return {}; }
    }

    const auto Catalog = Object(Proposal, TEXT("catalog_record"));
    const auto Definition = Object(Catalog, TEXT("definition"));
    const auto Target = Object(Definition, TEXT("target_spec"));
    const auto Effect = Object(Definition, TEXT("effect_payload"));
    const auto Policy = Object(Definition, TEXT("restriction_policy"));
    FString Record;
    int64 Cost = 0;
    bool bOpponent = false, bRestricted = false;
    if (!String(Catalog, TEXT("record_id"), Record) || !SafeId(Record) ||
        !IsString(Catalog, TEXT("availability_kind"), TEXT("core")) || !Null(Catalog, TEXT("detachment_id")) ||
        !IsString(Definition, TEXT("name"), TEXT("Counteroffensive")) ||
        !IsString(Definition, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:counteroffensive")) ||
        !IsString(Definition, TEXT("category"), TEXT("strategic_ploy")) ||
        !Revision(Definition, TEXT("command_point_cost"), Cost) || Cost != 2 ||
        !Null(Object(Definition, TEXT("timing")), TEXT("timing_window_id")) ||
        !ExactStrings(Definition, TEXT("eligible_roll_types"), {}) ||
        !Boolean(Policy, TEXT("same_stratagem_per_phase"), bRestricted) || !bRestricted ||
        !Boolean(Effect, TEXT("requires_opponent_turn"), bOpponent) || !bOpponent || Effect->Values.Num() != 1 ||
        !ExactStrings(Target, TEXT("required_keywords"), {}) || !ExactStrings(Target, TEXT("required_keywords_any"), {}) ||
        !ExactStrings(Target, TEXT("required_faction_keywords"), {}) || !ExactStrings(Target, TEXT("excluded_keywords"), {}) ||
        !ExactStrings(Target, TEXT("excluded_faction_keywords"), {}) || Target->Values.Num() != 8) { return {}; }
    FLiveCoreCounterOffer Offer{
        {SessionId, State.ViewerPlayerId, State.RequestId, State.ProjectionRevision, State.ProjectionVersion, bDiagnostic},
        Eligible[0], static_cast<int32>(Cost)};

    // The diagnostic and the 49.4 decline need no target payload. Only retain Core's
    // two complete objects for the reviewed 2 CP response. Never reconstruct either.
    if (!bDiagnostic && State.PublicPoints && State.PublicPoints->CommandA == 2 &&
        // Core projects record_id into the viewer’s namespace. The definition’s
        // source_id stays public and is checked independently above.
        ScoringAlias(Record, TEXT("view-record-")) && Definition->Values.Num() == 15 &&
        IsString(Definition, TEXT("when_descriptor"),
            TEXT("Fight step of your opponent's Fight phase, just after an enemy unit has resolved its attacks.")) &&
        IsString(Definition, TEXT("target_descriptor"), TEXT("one eligible unit from the player's army that can fight")) &&
        IsString(Definition, TEXT("effect_descriptor"), TEXT("the target unit fights next")) &&
        IsString(Definition, TEXT("restrictions_descriptor"), TEXT("matched play same stratagem per phase")) &&
        PaidStratagemPolicy(Policy))
    {
        Offer.Binding = MakeShared<FLiveCoreStratagemBinding>(FLiveCoreStratagemBinding{Context, Catalog, {Offer.EligibleUnitId, Offer.Cost}});
    }
    return MakeShared<FLiveCoreCounterOffer>(MoveTemp(Offer));
}

constexpr const TCHAR* ShadowsHook = TEXT("warhammer_40000_11th:aeldari:army_rule:flitting_shadows");
constexpr const TCHAR* SwiftHook = TEXT("warhammer_40000_11th:aeldari:army_rule:swift_as_the_wind");
constexpr const TCHAR* DeclineMoveGrant = TEXT("decline_movement_action_grant");

// Preserve the existing finite route for other grant families and movement modes.
// A stale decision type alone must not turn an identifiable grant into a raw button.
bool IsBattleFocusWindow(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Payload,
    const FLiveCoreState& State)
{
    FString Unit;
    const bool bGrant = State.RequestType.TrimStartAndEnd().Equals(TEXT("select_movement_action_grant"), ESearchCase::IgnoreCase);
    const bool bMovement = Field(Payload, TEXT("available_grants")) &&
        (Field(Payload, TEXT("movement_phase_action")) || Field(Payload, TEXT("movement_mode")));
    // Flitting Shadows also has a separate Charge declaration hook.
    if (!bGrant && !bMovement) { return false; }
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    if (String(Payload, TEXT("unit_instance_id"), Unit) && IsString(Object(Units, *Unit), TEXT("datasheet_id"), TEXT("000000592")))
    { return true; }
    return State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
    {
        const FString Id = Option.Id.TrimStartAndEnd();
        return Id.Equals(ShadowsHook, ESearchCase::IgnoreCase) || Id.Equals(SwiftHook, ESearchCase::IgnoreCase);
    });
}

bool BattleFocusContext(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TSharedPtr<FJsonObject>& Request, const FString& Game, const FLiveCoreState& State, FLiveCoreBattleFocus& Out,
    const TCHAR* Action = TEXT("normal_move"), bool bGeneric = false)
{
    const auto Board = Object(Projection, TEXT("battlefield_view"));
    const auto Interaction = Object(Board, TEXT("interaction"));
    const auto Models = Object(Object(Board, TEXT("authoritative")), TEXT("models_by_id"));
    int64 Round = 0;
    if (!SafeId(Game) || !IsString(Request, TEXT("game_id"), *Game) ||
        !IsString(Pending, TEXT("actor_id"), *State.ViewerPlayerId) || Pending->Values.Num() != 8 ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("active_player_id"), *State.ViewerPlayerId) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round <= 0 ||
        !MatchesInteger(Request, TEXT("battle_round"), Round) || !IsString(Request, TEXT("phase"), TEXT("movement")) ||
        !IsString(Request, TEXT("movement_phase_action"), Action) ||
        !String(Request, TEXT("source_decision_request_id"), Out.ActionRequest) ||
        !ScoringAlias(Out.ActionRequest, TEXT("view-request-")) || Exact(Out.ActionRequest, State.RequestId) ||
        !String(Request, TEXT("source_decision_result_id"), Out.ActionResult) ||
        !ScoringAlias(Out.ActionResult, TEXT("view-result-")) ||
        !String(Request, TEXT("unit_instance_id"), Out.UnitId) || !SafeId(Out.UnitId) ||
        !IsString(Interaction, TEXT("request_id"), *State.RequestId) ||
        !ExactStrings(Interaction, TEXT("selected_or_acting_entity_ids"), {*Out.UnitId}) ||
        !ExactStrings(Interaction, TEXT("legal_candidate_refs"), {})) { return false; }

    // A generic offer already passed the rules-unit membership check. It
    // never enables the ordinary five-Ranger presentation or a path editor.
    if (bGeneric) { return true; }
    const auto Unit = Object(Object(Projection, TEXT("unit_display_by_id")), *Out.UnitId);
    TArray<FString> Members;
    if (!IsString(Unit, TEXT("datasheet_id"), TEXT("000000592")) ||
        !StringIds(Unit, TEXT("model_instance_ids"), Members) || Members.Num() != 5) { return false; }
    TArray<FLiveCoreModel> Squad;
    for (const auto& Model : State.Models)
    {
        const auto Row = Object(Models, *Model.Id);
        if (!IsString(Row, TEXT("unit_instance_id"), *Out.UnitId)) { continue; }
        FString Id;
        if (!Exact(Model.OwnerPlayerId, State.ViewerPlayerId) || !IsString(Row, TEXT("rules_unit_instance_id"), *Out.UnitId) ||
            Field(Row, TEXT("split_origin")) || !InspectorDetail(Projection, Row, Model, Id) ||
            !Exact(Id, Out.UnitId) || !MatchesUnitLocation(Row, ELiveCoreUnitLocation::Battlefield, FString())) { return false; }
        Squad.Add_GetRef(Model).PlacedUnitId = Id;
    }
    return Squad.Num() == Members.Num() && ConsistentPlacedMembership(Projection, Models, Squad);
}

// Verify the entire issued effect and cost before using either description.
// Neither the movement allowance nor token accounting is calculated locally.
bool ReadBattleFocusGrant(const TSharedPtr<FJsonObject>& Grant, const FString& Player, FLiveCoreBattleFocus& Out,
    const TCHAR* Action = TEXT("normal_move"), bool bRefund = false)
{
    const bool bShadows = IsString(Grant, TEXT("hook_id"), ShadowsHook);
    const TCHAR* Maneuver = bShadows ? TEXT("flitting_shadows") : TEXT("swift_as_the_wind");
    const TCHAR* Label = bShadows ? TEXT("Battle Focus: Flitting Shadows") : TEXT("Battle Focus: Swift as the Wind");
    FString& Digest = bShadows ? Out.ShadowsDigest : Out.SwiftDigest;
    bool bAuto = true, bVertical = true, bForbidden = false;
    if ((!bShadows && !IsString(Grant, TEXT("hook_id"), SwiftHook)) || !Digest.IsEmpty() || Grant->Values.Num() != 14 ||
        !IsString(Grant, TEXT("source_id"), TEXT("phase17f:phase17e:aeldari:army-rule")) ||
        !IsString(Grant, TEXT("label"), Label) || !ExactStrings(Grant, TEXT("granted_ranged_weapon_keywords"), {}) ||
        !MatchesInteger(Grant, TEXT("movement_bonus_inches"), bShadows ? 0 : 2) ||
        !Null(Grant, TEXT("movement_bonus_dice_expression")) || !Null(Grant, TEXT("fixed_advance_inches")) ||
        !Boolean(Grant, TEXT("ignores_vertical_distance"), bVertical) || bVertical ||
        !Boolean(Grant, TEXT("automatic"), bAuto) || bAuto || !Null(Grant, TEXT("rule_frequency_usage")) ||
        !IsString(Grant, TEXT("unit_effect_expiration"), bShadows ? TEXT("end_turn") : TEXT("end_phase"))) { return false; }
    const auto Replay = Object(Grant, TEXT("replay_payload"));
    const auto Spend = Object(Grant, TEXT("decision_effect_payload"));
    const auto Effect = Object(Grant, TEXT("unit_effect_payload"));
    for (const auto& Row : {Replay, Spend, Effect})
    {
        if (!IsString(Row, TEXT("unit_instance_id"), *Out.UnitId) || !IsString(Row, TEXT("maneuver"), Maneuver) ||
            !IsString(Row, TEXT("movement_action_request_id"), *Out.ActionRequest) ||
            !IsString(Row, TEXT("movement_action_result_id"), *Out.ActionResult)) { return false; }
    }
    if (bRefund)
    {
        // No local refund roll or path support. Preserve the original finite
        // option only for the published conditional leader descriptor.
        const auto Refund = Object(Spend, TEXT("faction_resource_refund_roll"));
        FString SourceEffect, SourceRule;
        if (!IsString(Refund, TEXT("descriptor_id"), TEXT("catalog-ir:faction-resource-refund-roll")) ||
            !String(Refund, TEXT("source_effect_id"), SourceEffect) || !String(Refund, TEXT("source_rule_id"), SourceRule) ||
            !IsString(Refund, TEXT("resource_kind"), TEXT("battle_focus_token")) ||
            !IsString(Refund, TEXT("operation"), TEXT("gain")) || !IsString(Refund, TEXT("roll_expression"), TEXT("D6")) ||
            !MatchesInteger(Refund, TEXT("amount"), 1) || !MatchesInteger(Refund, TEXT("success_threshold"), 3) ||
            Refund->Values.Num() != 8) { return false; }
    }
    if (Replay->Values.Num() != 6 || Spend->Values.Num() != (bRefund ? 8 : 7) || Effect->Values.Num() != 6 ||
        !IsString(Replay, TEXT("effect_kind"), TEXT("aeldari_agile_manoeuvre")) ||
        !IsString(Replay, TEXT("movement_phase_action"), Action) ||
        !IsString(Spend, TEXT("effect_kind"), TEXT("aeldari_battle_focus_token_spent")) ||
        !IsString(Spend, TEXT("turn_player_id"), *Player) || !MatchesInteger(Spend, TEXT("battle_focus_token_cost"), 1) ||
        !IsString(Effect, TEXT("effect_kind"), TEXT("aeldari_agile_manoeuvre"))) { return false; }
    if (bShadows ? (!Boolean(Effect, TEXT("fire_overwatch_forbidden"), bForbidden) || !bForbidden)
                 : !MatchesInteger(Effect, TEXT("movement_bonus_inches"), 2)) { return false; }
    Digest = OfferDigest(Grant);
    return !Digest.IsEmpty();
}

bool BattleFocusInteraction(const TSharedPtr<FJsonObject>& UI, const FString& Unit, const TArray<FLiveCoreOption>& Options)
{
    const auto Constraints = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    TArray<FString> Candidates;
    if (!IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) || UI->Values.Num() != 9 ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("opportunity_window")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {*Unit}) || !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_option")}) ||
        !IsString(Hints, TEXT("confirm_label"), TEXT("Resolve Opportunity")) || !IsString(Hints, TEXT("decline_label"), TEXT("Decline")) ||
        Hints->Values.Num() != 2 || !StringIds(Constraints, TEXT("candidate_option_ids"), Candidates) ||
        Candidates.Num() != Options.Num() || Constraints->Values.Num() != 12 ||
        !MatchesInteger(Constraints, TEXT("minimum_selections"), 1) || !MatchesInteger(Constraints, TEXT("maximum_selections"), 1) ||
        !ExactStrings(Constraints, TEXT("entity_kinds"), {}) || !ExactStrings(Constraints, TEXT("placement_kinds"), {}) ||
        !Null(Constraints, TEXT("maximum_distance_in")) || !Null(Constraints, TEXT("minimum_enemy_distance_in")) ||
        !Null(Constraints, TEXT("exact_model_count")) || !Null(Constraints, TEXT("must_preserve_coherency")) ||
        !Null(Constraints, TEXT("may_enter_engagement_range")) || !Null(Constraints, TEXT("proposal_schema_ref")) ||
        !IsString(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object) { return false; }
    for (int32 Index = 0; Index < Candidates.Num(); ++Index)
    { if (!Exact(Candidates[Index], Options[Index].Id)) { return false; } }
    const auto Variant = (*Variants)[0]->AsObject();
    return Variant->Values.Num() == 5 && IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("opportunity_window")) && Null(Variant, TEXT("proposal_schema_ref")) &&
        IsString(Variant, TEXT("display_label"), TEXT("Resolve Opportunity")) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_option")});
}

// Movement names a rules unit. A formation has one such ID across multiple
// physical cards. Only use the links disclosed by the current viewer.
bool BattleFocusMembers(const TSharedPtr<FJsonObject>& Projection, const FString& Unit,
    const FString& Player, bool& bFiveRangers)
{
    const auto Models = Object(Object(Object(Projection, TEXT("battlefield_view")), TEXT("authoritative")), TEXT("models_by_id"));
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    if (!Models || !Units) { return false; }
    TMap<FString, int32> Components;
    int32 Placed = 0;
    for (const auto& Pair : Models->Values)
    {
        const auto Row = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        if (!IsString(Row, TEXT("rules_unit_instance_id"), *Unit))
        {
            if (IsString(Row, TEXT("unit_instance_id"), *Unit)) { return false; }
            continue;
        }
        FString Physical, Model;
        if (!String(Row, TEXT("unit_instance_id"), Physical) || !SafeId(Physical) ||
            !String(Row, TEXT("model_instance_id"), Model) || !SafeId(Model) ||
            !FStringView(*Pair.Key, Pair.Key.Len()).Equals(Model, ESearchCase::CaseSensitive) ||
            !IsString(Row, TEXT("owner_player_id"), *Player)) { return false; }
        ++Components.FindOrAdd(Physical);
        if (IsString(Row, TEXT("state"), TEXT("placed"))) { ++Placed; }
        else if (!IsString(Row, TEXT("state"), TEXT("destroyed")) && !IsString(Row, TEXT("state"), TEXT("removed"))) { return false; }
    }
    const bool bSingle = Components.Num() == 1;
    if (!Placed || bSingle != Components.Contains(Unit) || (!bSingle && Field(Units, *Unit))) { return false; }

    for (const auto& Part : Components)
    {
        if (bSingle && !Exact(Part.Key, Unit)) { return false; }
        const auto Card = Object(Units, *Part.Key);
        TArray<FString> Members;
        FString Sheet;
        bool bHidden = true;
        if (!IsString(Card, TEXT("unit_instance_id"), *Part.Key) || !IsString(Card, TEXT("owner_player_id"), *Player) ||
            !IsString(Card, TEXT("visible_status"), TEXT("visible")) ||
            !Boolean(Object(Card, TEXT("redaction")), TEXT("hidden"), bHidden) || bHidden ||
            !String(Card, TEXT("datasheet_id"), Sheet) || !SafeId(Sheet) ||
            !StringIds(Card, TEXT("model_instance_ids"), Members) || Members.Num() != Part.Value) { return false; }
        for (const auto& Member : Members)
        {
            const auto Row = Object(Models, *Member);
            if (!SafeId(Member) || !IsString(Row, TEXT("model_instance_id"), *Member) ||
                !IsString(Row, TEXT("unit_instance_id"), *Part.Key) || !IsString(Row, TEXT("rules_unit_instance_id"), *Unit))
            { return false; }
        }
        bFiveRangers = bSingle && Exact(Unit, Part.Key) && Exact(Sheet, TEXT("000000592")) && Members.Num() == 5 && Placed == 5;
    }
    return true;
}

TOptional<FLiveCoreBattleFocus> BattleFocusOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, const FLiveCoreState& State, bool& bGeneric)
{
    FLiveCoreBattleFocus Out;
    const auto Request = Object(Pending, TEXT("payload"));
    const TArray<TSharedPtr<FJsonValue>>* Grants = nullptr;
    FString Timing, Unit, Action, Mode;
    if (!String(Request, TEXT("unit_instance_id"), Unit) || !SafeId(Unit) ||
        !String(Request, TEXT("movement_phase_action"), Action) || !String(Request, TEXT("movement_mode"), Mode)) { return {}; }
    const bool bNormal = Exact(Action, TEXT("normal_move"));
    const bool bFlight = Exact(Mode, TEXT("fly_take_to_skies"));
    if (!(bNormal || Exact(Action, TEXT("advance")) || Exact(Action, TEXT("fall_back"))) ||
        (!bFlight && !Exact(Mode, bNormal ? FString(TEXT("normal")) : Action))) { return {}; }

    bool bFiveRangers = false;
    if (!BattleFocusMembers(Projection, Unit, State.ViewerPlayerId, bFiveRangers)) { return {}; }
    bGeneric = !bNormal || bFlight || !bFiveRangers;
    if (!BattleFocusContext(Projection, Pending, Request, Game, State, Out, *Action, bGeneric) || Request->Values.Num() != 11 ||
        !Null(Projection, TEXT("pending_proposal")) || !IsString(Request, TEXT("active_player_id"), *State.ViewerPlayerId) ||
        !String(Request, TEXT("timing_participant_id"), Timing) ||
        !ScoringAlias(Timing, TEXT("movement-grant:")) ||
        !BattleFocusInteraction(Object(Pending, TEXT("interaction")), Out.UnitId, State.Options) ||
        !Array(Request, TEXT("available_grants"), Grants) || Grants->Num() < 1 || (!bGeneric && Grants->Num() > 2) ||
        Options.Num() != Grants->Num() + 1) { return {}; }
    TMap<FString, FString> Offered;
    for (const auto& Entry : *Grants)
    {
        const auto Grant = Entry->Type == EJson::Object ? Entry->AsObject() : nullptr;
        FString Hook;
        if (!String(Grant, TEXT("hook_id"), Hook) || !SafeId(Hook) || Offered.Contains(Hook)) { return {}; }
        if (Exact(Hook, ShadowsHook) || Exact(Hook, SwiftHook))
        {
            const bool bRefund = Field(Object(Grant, TEXT("decision_effect_payload")), TEXT("faction_resource_refund_roll")).IsValid();
            if (!ReadBattleFocusGrant(Grant, State.ViewerPlayerId, Out, *Action, bRefund)) { return {}; }
            bGeneric |= bRefund;
            Offered.Add(Hook, Exact(Hook, ShadowsHook) ? Out.ShadowsDigest : Out.SwiftDigest);
        }
        else if (bGeneric) { Offered.Add(Hook, OfferDigest(Grant)); }
        else { return {}; }
    }
    bool bDecline = false;
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Choice = Object(Option, TEXT("payload"));
        const TArray<TSharedPtr<FJsonValue>>* Selected = nullptr;
        if (Option->Values.Num() != 3 || !IsString(Choice, TEXT("submission_kind"), TEXT("select_movement_action_grant")) ||
            Choice->Values.Num() != 7 || !IsString(Choice, TEXT("unit_instance_id"), *Out.UnitId) ||
            !IsString(Choice, TEXT("movement_phase_action"), *Action) || !IsString(Choice, TEXT("movement_mode"), *Mode) ||
            !IsString(Choice, TEXT("source_decision_request_id"), *Out.ActionRequest) ||
            !IsString(Choice, TEXT("source_decision_result_id"), *Out.ActionResult) ||
            !Array(Choice, TEXT("selected_movement_action_grants"), Selected)) { return {}; }
        if (IsString(Option, TEXT("option_id"), DeclineMoveGrant))
        {
            if (!Selected->IsEmpty() || !IsString(Option, TEXT("label"), TEXT("Decline Movement Action Grant"))) { return {}; }
            bDecline = true;
            continue;
        }
        if (Selected->Num() != 1 || (*Selected)[0]->Type != EJson::Object) { return {}; }
        const auto Grant = (*Selected)[0]->AsObject();
        FString Id, Label;
        if (!String(Option, TEXT("option_id"), Id) || !IsString(Grant, TEXT("hook_id"), *Id) ||
            !String(Option, TEXT("label"), Label) || !IsString(Grant, TEXT("label"), *Label) ||
            !Offered.Contains(Id) || Offered[Id].IsEmpty() || !Exact(OfferDigest(Grant), Offered[Id])) { return {}; }
    }
    if (!bDecline) { return {}; }
    return Out;
}

// The finite choice may present both grants. The current path must name exactly one.
bool BindBattleFocusMove(const FLiveCoreBattleFocus& Focus, FLiveCoreDeploymentRequest& Offer)
{
    const bool bShadows = !Focus.ShadowsDigest.IsEmpty();
    const bool bSwift = !Focus.SwiftDigest.IsEmpty();
    if (!Focus.bPathPending || bShadows == bSwift) { return false; }
    Offer.Action = bShadows ? ELiveCoreGroundAction::FlittingShadows : ELiveCoreGroundAction::SwiftAsTheWind;
    Offer.FlittingGrantDigest = Focus.ShadowsDigest;
    Offer.SwiftGrantDigest = Focus.SwiftDigest;
    return true;
}

TOptional<FLiveCoreBattleFocus> BattleFocusPath(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const FString& Game, const FLiveCoreState& State)
{
    FLiveCoreBattleFocus Out;
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Request = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Request, TEXT("context"));
    const TArray<TSharedPtr<FJsonValue>>* Grants = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    FString Hash;
    if (!IsString(Request, TEXT("proposal_kind"), TEXT("normal_move")) ||
        !BattleFocusContext(Projection, Pending, Request, Game, State, Out) || Request->Values.Num() != 14 ||
        Payload->Values.Num() != 1 || !IsString(Request, TEXT("decision_type"), *State.RequestType) ||
        !IsString(Request, TEXT("actor_id"), *State.ViewerPlayerId) || !IsString(Request, TEXT("request_id"), *State.RequestId) ||
        !String(Request, TEXT("spatial_context_hash"), Hash) || !FightHexId(Hash) || !ExactStrings(Request, TEXT("placement_kinds"), {}) ||
        !Exact(OfferDigest(Object(Projection, TEXT("pending_proposal"))), OfferDigest(Request)) ||
        !IsString(Context, TEXT("source_selected_option_id"), TEXT("normal_move")) || Context->Values.Num() != 4 ||
        !IsString(Context, TEXT("movement_mode"), TEXT("normal")) ||
        !Array(Context, TEXT("selected_movement_action_grants"), Grants) || Grants->Num() != 1 ||
        (*Grants)[0]->Type != EJson::Object || !ReadBattleFocusGrant((*Grants)[0]->AsObject(), State.ViewerPlayerId, Out) ||
        !ExactStrings(Context, TEXT("selected_movement_action_grant_hook_ids"), {Out.ShadowsDigest.IsEmpty() ? SwiftHook : ShadowsHook}) ||
        !Array(Pending, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object) { return {}; }
    const auto Option = (*Options)[0]->AsObject();
    FLiveCoreDeploymentRequest Shape;
    Shape.UnitId = Out.UnitId;
    Out.bPathPending = true;
    if (!BindBattleFocusMove(Out, Shape) || !IsString(Option, TEXT("option_id"), TEXT("submit_parameterized_payload")) ||
        !GroundInteraction(Pending, Option, Shape)) { return {}; }
    return Out;
}

// Only enrich Core-issued choices. A new projection always owns its own
// reaction. A payment never creates a local movement request or rolls a die.
namespace Fury
{
constexpr const TCHAR* Source = TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:goaded-to-fury");
constexpr const TCHAR* Trigger = TEXT("just_after_enemy_unit_has_shot");
constexpr const TCHAR* Pay = TEXT("use-stratagem:goaded-to-fury:target:");
// Published IR identity of the one reviewed Core 49.3.0 rule.
constexpr const TCHAR* RuleIdentity = TEXT("52593b25af76583a164c5a647cd57bc0324457d9eb3c435612e3dd54410188aa");

using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;

bool Flag(const FObject& Row, const TCHAR* Name, bool Expected)
{
    bool bValue = false;
    return Boolean(Row, Name, bValue) && bValue == Expected;
}

FObject Only(const FObject& Row, const TCHAR* Name)
{
    const FArray* Items = nullptr;
    return Array(Row, Name, Items) && Items->Num() == 1 && (*Items)[0]->Type == EJson::Object ?
        (*Items)[0]->AsObject() : nullptr;
}

// A corrupt copy of the source or decision type must not turn this into
// generic submit buttons. Leave unrelated stratagems and movement unchanged.
bool Mentions(const FObject& Pending, const FArray& Options)
{
    // Candidate IDs and option rows are independent copies. A lost use
    // row must not expose a generic decline on a damaged payment window.
    const auto Request = Object(Pending, TEXT("payload"));
    const auto Constraints = Object(Object(Pending, TEXT("interaction")), TEXT("constraints"));
    const FArray* Candidates = nullptr;
    if (Array(Constraints, TEXT("candidate_option_ids"), Candidates))
    {
        for (const auto& Candidate : *Candidates)
        {
            if (Candidate->Type == EJson::String && Candidate->AsString().TrimStartAndEnd().StartsWith(Pay, ESearchCase::IgnoreCase))
            { return true; }
        }
    }
    const auto Tagged = [](const FObject& Row)
    {
        FString Value;
        return (String(Row, TEXT("source_rule_id"), Value) && Value.TrimStartAndEnd().Equals(Source, ESearchCase::IgnoreCase)) ||
            (String(Row, TEXT("source_id"), Value) && Value.TrimStartAndEnd().Equals(Source, ESearchCase::IgnoreCase));
    };
    if (Tagged(Object(Request, TEXT("descriptor"))) ||
        (Tagged(Request) && Field(Request, TEXT("triggered_movement_kind")))) { return true; }
    const FArray* Units = nullptr;
    if (Array(Request, TEXT("eligible_units"), Units))
    {
        for (const auto& Value : *Units)
        {
            if (Value->Type == EJson::Object && Tagged(Value->AsObject())) { return true; }
        }
    }
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Body = Object(Option, TEXT("payload"));
        const auto Definition = Object(Object(Body, TEXT("catalog_record")), TEXT("definition"));
        FString Id;
        if (Tagged(Object(Body, TEXT("descriptor"))) || Tagged(Object(Body, TEXT("eligible_unit"))) ||
            Tagged(Definition) || Tagged(Object(Object(Definition, TEXT("effect_payload")), TEXT("rule_ir"))) ||
            (String(Option, TEXT("option_id"), Id) && Id.TrimStartAndEnd().StartsWith(Pay, ESearchCase::IgnoreCase)) ||
            (String(Definition, TEXT("stratagem_id"), Id) && Id.TrimStartAndEnd().Equals(TEXT("goaded-to-fury"), ESearchCase::IgnoreCase)))
        { return true; }
    }
    return false;
}

// A missing card or battlefield row cannot turn a priced reaction into
// unvalidated generic buttons. Only a positively different roster opts out.
bool NeedsValidation(const FObject& Projection)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    if (!Units || Units->Values.Num() < 2) { return true; }
    const auto Cards = Object(Projection, TEXT("model_display_by_id"));
    const auto Models = Object(Object(Object(Projection, TEXT("battlefield_view")), TEXT("authoritative")), TEXT("models_by_id"));
    if (!Cards || !Models) { return true; }
    TSet<FString> Claimed;
    bool bRangers = false, bForgefiend = false;
    int32 RangerCount = 0;
    for (const auto& Entry : Units->Values)
    {
        const auto Card = Entry.Value->Type == EJson::Object ? Entry.Value->AsObject() : nullptr;
        FString Sheet;
        TArray<FString> Members;
        if (!String(Card, TEXT("datasheet_id"), Sheet) || !SafeId(Sheet) ||
            !IsString(Card, TEXT("unit_instance_id"), *Entry.Key) ||
            !IsString(Card, TEXT("visible_status"), TEXT("visible")) ||
            !StringIds(Card, TEXT("model_instance_ids"), Members) || Members.IsEmpty()) { return true; }
        // Only opt out for genuine extra units, never a second claim on
        // a placed model or an extra card unsupported by the public board.
        for (const auto& Member : Members)
        {
            const auto Row = Object(Models, *Member);
            const auto Detail = Object(Cards, *Member);
            if (!SafeId(Member) || Claimed.Contains(Member) ||
                !IsString(Row, TEXT("model_instance_id"), *Member) || !IsString(Row, TEXT("unit_instance_id"), *Entry.Key) ||
                !IsString(Detail, TEXT("model_instance_id"), *Member) || !IsString(Detail, TEXT("unit_instance_id"), *Entry.Key) ||
                !IsString(Detail, TEXT("datasheet_id"), *Sheet))
            { return true; }
            Claimed.Add(Member);
        }
        if (Exact(Sheet, TEXT("000000592"))) { bRangers = true; RangerCount = Members.Num(); }
        if (Exact(Sheet, TEXT("000002638"))) { bForgefiend = true; }
    }
    if (Claimed.Num() != Cards->Values.Num() || Claimed.Num() != Models->Values.Num()) { return true; }
    return Units->Values.Num() == 2 && bRangers && bForgefiend && RangerCount == 5;
}

// PlacedUnitId includes the public card, model, owner and rules-unit joins.
// Ignore the hit count. The shooting trigger includes declared targets even on a miss.
bool MatchesUnits(const FObject& Projection, const FLiveCoreState& State, const FLiveCoreFuryReaction& Reaction,
    const FString& Actor, const FString& Active)
{
    const auto Units = Object(Projection, TEXT("unit_display_by_id"));
    const auto Cards = Object(Projection, TEXT("model_display_by_id"));
    if (!Units || Units->Values.Num() != 2 || !Cards || Cards->Values.Num() != 6 ||
        !SafeId(Reaction.UnitId) || !SafeId(Reaction.OpponentId) || State.Models.Num() != 6 ||
        State.UnplacedModelCount != 0 || !IsString(Object(Units, *Reaction.UnitId), TEXT("datasheet_id"), TEXT("000002638")) ||
        !IsString(Object(Units, *Reaction.OpponentId), TEXT("datasheet_id"), TEXT("000000592"))) { return false; }
    int32 Rangers = 0;
    for (const auto& Model : State.Models)
    {
        const auto Card = Object(Cards, *Model.Id);
        if (!IsString(Card, TEXT("datasheet_id"), Exact(Model.PlacedUnitId, Reaction.OpponentId) ?
            TEXT("000000592") : TEXT("000002638"))) { return false; }
        if (Exact(Model.PlacedUnitId, Reaction.OpponentId))
        {
            if (!Exact(Model.OwnerPlayerId, Active) || Model.RadiusInches <= 0) { return false; }
            ++Rangers;
        }
        else if (!Exact(Model.PlacedUnitId, Reaction.UnitId) || !Exact(Model.OwnerPlayerId, Actor) || !Model.Ellipse)
        { return false; }
    }
    return Rangers == 5;
}

bool GrantParameters(const FArray* Params)
{
    if (!Params || Params->Num() != 5) { return false; }
    // The rule contract emits parameters in key order.
    const auto Param = [Params](int32 Index, const TCHAR* Key) -> FObject
    {
        const auto& Value = (*Params)[Index];
        const auto Row = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        return IsString(Row, TEXT("key"), Key) && Row->Values.Num() == 2 ? Row : nullptr;
    };
    return IsString(Param(0, TEXT("ability")), TEXT("value"), TEXT("triggered_normal_move")) &&
        IsString(Param(1, TEXT("movement_kind")), TEXT("value"), TEXT("surge")) &&
        Flag(Param(2, TEXT("one_per_phase")), TEXT("value"), true) &&
        MatchesInteger(Param(3, TEXT("roll_sides")), TEXT("value"), 6) &&
        IsString(Param(4, TEXT("source_step")), TEXT("value"), Trigger);
}

bool Catalog(const FObject& Record)
{
    const auto Definition = Object(Record, TEXT("definition"));
    const auto Timing = Object(Definition, TEXT("timing"));
    const auto Target = Object(Definition, TEXT("target_spec"));
    const auto Effect = Object(Definition, TEXT("effect_payload"));
    const auto Rule = Object(Effect, TEXT("rule_ir"));
    const auto Clause = Only(Rule, TEXT("clauses"));
    const auto Grant = Only(Clause, TEXT("effects"));
    FString RecordId;
    const FArray* Params = nullptr;
    if (!String(Record, TEXT("record_id"), RecordId) || !ScoringAlias(RecordId, TEXT("view-record-")) ||
        !IsString(Record, TEXT("availability_kind"), TEXT("detachment")) || !Flag(Record, TEXT("disabled"), false) ||
        !IsString(Record, TEXT("detachment_id"), TEXT("brazen-engines")) ||
        !IsString(Definition, TEXT("name"), TEXT("Goaded to Fury")) ||
        !IsString(Definition, TEXT("stratagem_id"), TEXT("goaded-to-fury")) || !IsString(Definition, TEXT("source_id"), Source) ||
        !IsString(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) ||
        !IsString(Definition, TEXT("category"), TEXT("strategic_ploy")) || !MatchesInteger(Definition, TEXT("command_point_cost"), 1) ||
        !IsString(Timing, TEXT("trigger_kind"), Trigger) || !IsString(Timing, TEXT("phase"), TEXT("shooting")) ||
        !Null(Timing, TEXT("timing_window_id")) || !IsString(Target, TEXT("target_kind"), TEXT("friendly_unit")) ||
        !IsString(Target, TEXT("target_policy_id"), TEXT("canonical_friendly_rules_unit")) || !Flag(Target, TEXT("enumerable"), true) ||
        !ExactStrings(Target, TEXT("required_keywords"), {TEXT("DAEMON"), TEXT("VEHICLE")}) ||
        !ExactStrings(Target, TEXT("excluded_keywords"), {TEXT("TITANIC")}) ||
        !ExactStrings(Target, TEXT("excluded_faction_keywords"), {}) || !ExactStrings(Target, TEXT("required_faction_keywords"), {}) ||
        !ExactStrings(Target, TEXT("required_keywords_any"), {}) || Target->Values.Num() != 8 ||
        !IsString(Effect, TEXT("target_required_trigger_context_list_key"), TEXT("targeted_unit_instance_ids")) ||
        Effect->Values.Num() != 4 ||
        !Flag(Effect, TEXT("requires_opponent_turn"), true) || !Flag(Effect, TEXT("target_requires_surge_eligibility"), true) ||
        !IsString(Rule, TEXT("source_id"), Source) || !IsString(Rule, TEXT("rule_id"), *(FString(Source) + TEXT(":rule"))) ||
        !IsString(Rule, TEXT("ir_hash"), RuleIdentity) || !ExactStrings(Rule, TEXT("diagnostics"), {}) ||
        !IsString(Clause, TEXT("clause_id"), TEXT("targeted-vehicle-surge")) ||
        !ExactStrings(Clause, TEXT("diagnostics"), {}) || !ExactStrings(Clause, TEXT("conditions"), {}) ||
        !Null(Clause, TEXT("trigger")) || !Null(Clause, TEXT("duration")) ||
        !IsString(Clause, TEXT("template_id"), TEXT("phase17c:grant-ability")) ||
        !ExactStrings(Object(Clause, TEXT("target")), TEXT("parameters"), {}) ||
        !IsString(Object(Clause, TEXT("target")), TEXT("kind"), TEXT("friendly_unit")) ||
        !Null(Clause, TEXT("unsupported_reason")) || !IsString(Grant, TEXT("kind"), TEXT("grant_ability")) ||
        !Array(Grant, TEXT("parameters"), Params)) { return false; }

    return GrantParameters(Params);
}

// The public viewer can omit the internal completion event. If present,
// it must be the issued event alias. Targeting alone permits a reaction.
bool ShootingTrigger(const FObject& Shot, const FString& Active, const FString& Unit, FString& Shooter)
{
    FString Sequence, Completion;
    return IsString(Shot, TEXT("shooting_player_id"), *Active) &&
        String(Shot, TEXT("attack_sequence_id"), Sequence) && SafeId(Sequence) &&
        (!Field(Shot, TEXT("attack_sequence_completed_event_id")) ||
            (String(Shot, TEXT("attack_sequence_completed_event_id"), Completion) && ScoringAlias(Completion, TEXT("view-event-")))) &&
        String(Shot, TEXT("shot_unit_instance_id"), Shooter) && SafeId(Shooter) &&
        ExactStrings(Shot, TEXT("targeted_unit_instance_ids"), {*Unit}) &&
        (ExactStrings(Shot, TEXT("hit_target_unit_instance_ids"), {}) ||
            ExactStrings(Shot, TEXT("hit_target_unit_instance_ids"), {*Unit})) &&
        ExactStrings(Shot, TEXT("destroyed_target_unit_instance_ids"), {}) &&
        ExactStrings(Shot, TEXT("destroyed_enemy_unit_instance_ids"), {});
}

bool EchoesShot(const FObject& Payload, const FObject& Shot)
{
    if (!Payload || !Shot || !Null(Payload, TEXT("effect_selection"))) { return false; }
    // Core copies the shooting payload into the grant and adds four fields.
    const auto Echo = MakeShared<FJsonObject>();
    Echo->Values = Payload->Values;
    for (const TCHAR* Key : {TEXT("stratagem_id"), TEXT("stratagem_use_id"), TEXT("effect_selection"), TEXT("stratagem_context")})
    { Echo->RemoveField(Key); }
    return Exact(OfferDigest(Echo), OfferDigest(Shot));
}

bool Payment(const FObject& Request, const FObject& Use, const FObject& Pass,
    const FString& Game, const FString& Actor, const FString& Active, int64 Round, FLiveCoreFuryReaction& Out)
{
    const auto Context = Object(Request, TEXT("stratagem_context"));
    const auto Shot = Object(Context, TEXT("trigger_payload"));
    const auto Choice = Object(Use, TEXT("payload"));
    const auto Binding = Object(Choice, TEXT("target_binding"));
    const auto Decline = Object(Pass, TEXT("payload"));
    FString Window, Participant;
    if (!Flag(Request, TEXT("finite"), true) || Request->Values.Num() != 3 ||
        !String(Request, TEXT("timing_participant_id"), Participant) || !ScoringAlias(Participant, TEXT("view-derived-")) ||
        !IsString(Context, TEXT("game_id"), *Game) || !MatchesInteger(Context, TEXT("battle_round"), Round) ||
        !IsString(Context, TEXT("phase"), TEXT("shooting")) || !IsString(Context, TEXT("player_id"), *Actor) ||
        !IsString(Context, TEXT("active_player_id"), *Active) || !IsString(Context, TEXT("trigger_kind"), Trigger) ||
        !String(Context, TEXT("timing_window_id"), Window) || !ScoringAlias(Window, TEXT("view-window-")) || Context->Values.Num() != 8 ||
        !IsString(Pass, TEXT("option_id"), TEXT("decline_stratagem_window")) ||
        !IsString(Pass, TEXT("label"), TEXT("Decline Stratagem Window")) ||
        !IsString(Decline, TEXT("submission_kind"), TEXT("decline_stratagem_window")) || Decline->Values.Num() != 1 ||
        !IsString(Use, TEXT("label"), TEXT("Goaded to Fury")) || !IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) ||
        !Null(Choice, TEXT("effect_selection")) || Choice->Values.Num() != 5 ||
        !Exact(OfferDigest(Context), OfferDigest(Object(Choice, TEXT("context")))) ||
        !IsString(Binding, TEXT("target_kind"), TEXT("friendly_unit")) || !IsString(Binding, TEXT("target_player_id"), *Actor) ||
        !String(Binding, TEXT("target_unit_instance_id"), Out.UnitId) || Binding->Values.Num() != 3 ||
        !ShootingTrigger(Shot, Active, Out.UnitId, Out.OpponentId) ||
        !IsString(Use, TEXT("option_id"), *(Pay + Out.UnitId)) || !Catalog(Object(Choice, TEXT("catalog_record")))) { return false; }

    // Targeted and hit are different. A miss can still leave the targeted defender a reaction.
    Out.Cost = 1;
    return true;
}

// Read the grant from this viewer's selection. A refresh or reopening can
// land here directly, so no previous payment is assumed or remembered.
bool GrantMatches(const FObject& Replay, const FString& Unit, const FString& Game, const FString& Actor,
    const FString& Active, int64 Round)
{
    const auto Execution = Object(Replay, TEXT("generic_rule_execution_result"));
    const auto Effect = Object(Replay, TEXT("generic_rule_effect"));
    const auto Ability = Object(Effect, TEXT("effect"));
    const auto Context = Object(Effect, TEXT("context"));
    const auto Payload = Object(Context, TEXT("trigger_payload"));
    const auto Window = Object(Payload, TEXT("stratagem_context"));
    const auto Shot = Object(Window, TEXT("trigger_payload"));
    FString UseId, Shooter, Timing, RuleHash;
    const FArray* Params = nullptr;
    return IsString(Execution, TEXT("source_id"), Source) && IsString(Execution, TEXT("status"), TEXT("applied")) &&
        IsString(Execution, TEXT("rule_id"), *(FString(Source) + TEXT(":rule"))) &&
        String(Execution, TEXT("rule_ir_hash"), RuleHash) && Exact(RuleHash, RuleIdentity) &&
        ExactStrings(Execution, TEXT("applied_clause_ids"), {TEXT("targeted-vehicle-surge")}) &&
        ExactStrings(Execution, TEXT("command_point_transactions"), {}) && ExactStrings(Execution, TEXT("victory_point_transactions"), {}) &&
        Exact(OfferDigest(Only(Execution, TEXT("effect_payloads"))), OfferDigest(Effect)) &&
        IsString(Effect, TEXT("rule_ir_hash"), *RuleHash) && IsString(Effect, TEXT("rule_id"), *(FString(Source) + TEXT(":rule"))) &&
        IsString(Effect, TEXT("effect_kind"), TEXT("generic_rule_execution")) && MatchesInteger(Effect, TEXT("effect_index"), 0) &&
        IsString(Object(Effect, TEXT("target")), TEXT("kind"), TEXT("friendly_unit")) &&
        IsString(Effect, TEXT("source_id"), Source) && IsString(Effect, TEXT("clause_id"), TEXT("targeted-vehicle-surge")) &&
        ExactStrings(Effect, TEXT("target_unit_instance_ids"), {*Unit}) &&
        IsString(Ability, TEXT("kind"), TEXT("grant_ability")) && Array(Ability, TEXT("parameters"), Params) && GrantParameters(Params) &&
        IsString(Context, TEXT("game_id"), *Game) && IsString(Context, TEXT("player_id"), *Actor) &&
        IsString(Context, TEXT("active_player_id"), *Active) && MatchesInteger(Context, TEXT("battle_round"), Round) &&
        IsString(Context, TEXT("phase"), TEXT("shooting")) && IsString(Context, TEXT("source_unit_instance_id"), *Unit) &&
        IsString(Context, TEXT("target_player_id"), *Actor) && ExactStrings(Context, TEXT("target_unit_instance_ids"), {*Unit}) &&
        String(Context, TEXT("timing_window_id"), Timing) && ScoringAlias(Timing, TEXT("view-window-")) &&
        String(Replay, TEXT("stratagem_use_id"), UseId) && !UseId.TrimStartAndEnd().IsEmpty() &&
        IsString(Payload, TEXT("stratagem_use_id"), *UseId) && IsString(Payload, TEXT("stratagem_id"), TEXT("goaded-to-fury")) &&
        IsString(Window, TEXT("game_id"), *Game) && IsString(Window, TEXT("player_id"), *Actor) &&
        IsString(Window, TEXT("active_player_id"), *Active) && MatchesInteger(Window, TEXT("battle_round"), Round) &&
        IsString(Window, TEXT("phase"), TEXT("shooting")) && IsString(Window, TEXT("trigger_kind"), Trigger) &&
        IsString(Window, TEXT("timing_window_id"), *Timing) &&
        ShootingTrigger(Shot, Active, Unit, Shooter) && EchoesShot(Payload, Shot);
}

bool Distance(const FObject& Replay, int32 Inches, const FString& Actor)
{
    const auto Roll = Object(Replay, TEXT("distance_roll"));
    const auto Initial = Object(Roll, TEXT("original_result"));
    const auto Spec = Object(Initial, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    const auto MatchesDie = [Inches](const FObject& Row, const TCHAR* Key)
    {
        const FArray* Items = nullptr;
        int64 Face = 0;
        E01::FReadError Error;
        return Array(Row, Key, Items) && Items->Num() == 1 && E01::ReadExactRevision((*Items)[0], Face, Error) &&
            Face == Inches;
    };
    FString RollId;
    return IsString(Replay, TEXT("effect_kind"), TEXT("generic_rule_ir_triggered_normal_move")) &&
        String(Initial, TEXT("roll_id"), RollId) && ScoringAlias(RollId, TEXT("view-roll-")) &&
        IsString(Initial, TEXT("source"), TEXT("rng")) && IsString(Spec, TEXT("actor_id"), *Actor) &&
        IsString(Spec, TEXT("roll_type"), TEXT("generic_rule_ir_triggered_normal_move")) &&
        MatchesInteger(Expression, TEXT("quantity"), 1) && MatchesInteger(Expression, TEXT("sides"), 6) &&
        MatchesInteger(Expression, TEXT("modifier"), 0) && ExactStrings(Roll, TEXT("rerolls"), {}) &&
        Null(Roll, TEXT("result_override")) && MatchesDie(Initial, TEXT("values")) && MatchesDie(Roll, TEXT("current_values")) &&
        MatchesInteger(Initial, TEXT("total"), Inches) && MatchesInteger(Roll, TEXT("current_total"), Inches);
}

// The same grant is delivered again with a path. Validate it from the
// current projection even when the game was opened directly at that path.
bool SurgeDetails(const FObject& Descriptor, const FObject& Unit, const FString& Game,
    const FString& Actor, const FString& Active, int64 Round, FLiveCoreFuryReaction& Out)
{
    const auto Replay = Object(Unit, TEXT("replay_payload"));
    const auto Timing = Object(Descriptor, TEXT("trigger_timing"));
    FString Event;
    double Inches = 0.0;
    if (!IsString(Descriptor, TEXT("source_rule_id"), Source) || Descriptor->Values.Num() != 9 ||
        !IsString(Descriptor, TEXT("movement_kind"), TEXT("surge")) || !IsString(Descriptor, TEXT("movement_mode"), TEXT("normal")) ||
        !Flag(Descriptor, TEXT("optional"), true) || !Flag(Descriptor, TEXT("one_per_phase"), true) ||
        !Flag(Descriptor, TEXT("allow_battle_shocked"), false) || !Flag(Descriptor, TEXT("allow_within_engagement_range"), false) ||
        !Number(Descriptor, TEXT("max_distance_inches"), Inches) || Inches < 1 || Inches > 6 || Inches != static_cast<int32>(Inches) ||
        !IsString(Timing, TEXT("phase"), TEXT("shooting")) || !IsString(Timing, TEXT("source_step"), Trigger) ||
        !IsString(Timing, TEXT("window_kind"), TEXT("rule_trigger")) || Timing->Values.Num() != 4 ||
        !String(Timing, TEXT("source_event_id"), Event) || !ScoringAlias(Event, TEXT("view-event-")) ||
        !String(Unit, TEXT("unit_instance_id"), Out.UnitId) || !IsString(Unit, TEXT("source_id"), Source) ||
        !IsString(Unit, TEXT("hook_id"), TEXT("generic:rule-ir")) || Unit->Values.Num() != 8 ||
        !Null(Unit, TEXT("decision_effect_payload")) || !Null(Unit, TEXT("distance_reroll_permission")) ||
        !Null(Unit, TEXT("distance_roll_state")) || !MatchesInteger(Unit, TEXT("distance_roll_bonus_inches"), 0) ||
        !Distance(Replay, static_cast<int32>(Inches), Actor) ||
        !GrantMatches(Replay, Out.UnitId, Game, Actor, Active, Round)) { return false; }

    // The shooter is the only opposing unit on the supported board. Verify
    // the supplied target against this ID at both the choice and path stages.
    const auto Grant = Object(Replay, TEXT("generic_rule_effect"));
    Out.DistanceInches = static_cast<int32>(Inches);
    return String(Object(Object(Grant, TEXT("context")), TEXT("trigger_payload")),
        TEXT("shot_unit_instance_id"), Out.OpponentId);
}

bool Selection(const FObject& Request, const FObject& Use, const FObject& Pass,
    const FString& Game, const FString& Actor, const FString& Active, int64 Round, FLiveCoreFuryReaction& Out)
{
    const auto Descriptor = Object(Request, TEXT("descriptor"));
    const auto Unit = Only(Request, TEXT("eligible_units"));
    const auto Timing = Object(Descriptor, TEXT("trigger_timing"));
    const auto Choice = Object(Use, TEXT("payload"));
    const auto Decline = Object(Pass, TEXT("payload"));
    double Penalty = 0.0;
    if (!IsString(Request, TEXT("game_id"), *Game) || !MatchesInteger(Request, TEXT("battle_round"), Round) ||
        !IsString(Request, TEXT("current_phase"), TEXT("shooting")) || !IsString(Request, TEXT("player_id"), *Actor) ||
        !IsString(Request, TEXT("active_player_id"), *Active) || Request->Values.Num() != 12 ||
        !Flag(Request, TEXT("requires_movement_proposal"), true) || !IsString(Request, TEXT("movement_phase_action"), TEXT("surge_move")) ||
        !SurgeDetails(Descriptor, Unit, Game, Actor, Active, Round, Out)) { return false; }

    const FString DescriptorDigest = OfferDigest(Descriptor);
    const FString TimingDigest = OfferDigest(Timing);
    for (const auto& Part : {Request, Choice, Decline})
    {
        if (!IsString(Part, TEXT("source_rule_id"), Source) || !IsString(Part, TEXT("triggered_movement_kind"), TEXT("surge")) ||
            !Exact(TimingDigest, OfferDigest(Object(Part, TEXT("trigger_timing")))) ||
            (Part != Request && (!IsString(Part, TEXT("displacement_kind"), TEXT("surge_move")) ||
                !Exact(DescriptorDigest, OfferDigest(Object(Part, TEXT("descriptor"))))))) { return false; }
    }
    if (!IsString(Pass, TEXT("option_id"), TEXT("decline_triggered_movement")) ||
        !IsString(Pass, TEXT("label"), TEXT("Decline Triggered Movement")) || !Null(Decline, TEXT("movement_phase_action")) ||
        !Flag(Decline, TEXT("declined"), true) || !Flag(Decline, TEXT("requires_movement_proposal"), false) ||
        Decline->Values.Num() != 8 || Choice->Values.Num() != 14 ||
        !IsString(Choice, TEXT("unit_instance_id"), *Out.UnitId) || !Exact(OfferDigest(Unit), OfferDigest(Object(Choice, TEXT("eligible_unit")))) ||
        !IsString(Choice, TEXT("movement_phase_action"), TEXT("surge_move")) || !Flag(Choice, TEXT("requires_movement_proposal"), true) ||
        !Flag(Choice, TEXT("take_to_the_skies"), false) || !ExactStrings(Choice, TEXT("flying_model_instance_ids"), {}) ||
        !Number(Choice, TEXT("flight_penalty_inches"), Penalty) || Penalty != 0 ||
        !IsString(Choice, TEXT("surge_target_unit_instance_id"), *Out.OpponentId) ||
        !ExactStrings(Choice, TEXT("closest_target_unit_instance_ids"), {*Out.OpponentId}) ||
        !IsString(Use, TEXT("option_id"), *(TEXT("surge:") + Out.UnitId + TEXT(":target:") + Out.OpponentId)) ||
        !IsString(Use, TEXT("label"), *(TEXT("Surge ") + Out.UnitId + TEXT(" towards ") + Out.OpponentId))) { return false; }
    return true;
}

TOptional<FLiveCoreFuryReaction> Read(const FObject& Projection, const FObject& Pending,
    const FArray& Options, const FString& Game, const FLiveCoreState& State)
{
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const bool bPayment = Exact(State.RequestType, TEXT("use_stratagem"));
    const auto& Actor = State.ViewerPlayerId;
    FString Active;
    int64 Round = 0;
    if ((!bPayment && !Exact(State.RequestType, TEXT("select_triggered_movement"))) ||
        !PairOpportunity(Pending, Options) || Pending->Values.Num() != 8 || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !IsString(BoardUI, TEXT("request_id"), *State.RequestId) || !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {}) ||
        !SafeId(Game) || !IsString(Projection, TEXT("game_id"), *Game) || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) || !Null(Projection, TEXT("pending_proposal")) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("shooting")) ||
        !String(Projection, TEXT("active_player_id"), Active) || !KnownPlayer(Active) || Exact(Active, Actor) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1) { return {}; }

    // Compare against the issued IDs. Sending a choice still goes through
    // SelectOfferedOption with the original current request and option IDs.
    auto Use = Options[0]->AsObject();
    auto Pass = Options[1]->AsObject();
    if (IsString(Use, TEXT("option_id"), bPayment ? TEXT("decline_stratagem_window") : TEXT("decline_triggered_movement")))
    { Swap(Use, Pass); }
    if (Use->Values.Num() != 3 || Pass->Values.Num() != 3) { return {}; }
    FLiveCoreFuryReaction Result;
    const auto Request = Object(Pending, TEXT("payload"));
    const bool bBound = bPayment ? Payment(Request, Use, Pass, Game, Actor, Active, Round, Result) :
        Selection(Request, Use, Pass, Game, Actor, Active, Round, Result);
    if (!bBound || !MatchesUnits(Projection, State, Result, Actor, Active)) { return {}; }
    return Result;
}

// The proposal retains the finite target. Only the witness is editable.
// DeploymentOffer validates the common request, its second copy and the path editor.
bool Path(const FObject& Projection, const FObject& Pending, const FObject& Proposal,
    const FLiveCoreState& State, FLiveCoreDeploymentRequest& Offer)
{
    const auto Context = Object(Proposal, TEXT("context"));
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const auto& Actor = State.ViewerPlayerId;
    FLiveCoreFuryReaction Reaction;
    FString Active, Game, SelectionId, OriginalResult, SourceResult;
    int64 Round = 0;
    if (Pending->Values.Num() != 8 ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) || !IsString(BoardUI, TEXT("request_id"), *State.RequestId) ||
        !ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !String(Projection, TEXT("game_id"), Game) || !SafeId(Game) || !Revision(Projection, TEXT("battle_round"), Round) ||
        !String(Projection, TEXT("active_player_id"), Active) || !KnownPlayer(Active) || Exact(Active, Actor) ||
        !IsString(Proposal, TEXT("movement_phase_action"), TEXT("surge_move")) || !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !IsString(Context, TEXT("context_kind"), TEXT("triggered_movement")) || Context->Values.Num() != 8 ||
        !Flag(Context, TEXT("take_to_the_skies"), false) ||
        !String(Context, TEXT("selection_request_id"), SelectionId) || !ScoringAlias(SelectionId, TEXT("view-request-")) ||
        Exact(SelectionId, State.RequestId) || !IsString(Proposal, TEXT("source_decision_request_id"), *SelectionId) ||
        // A recorded invalid path replaces the source result while keeping
        // the original selection result. Both belong to the proposal digest.
        !String(Context, TEXT("selection_result_id"), OriginalResult) || !ScoringAlias(OriginalResult, TEXT("view-result-")) ||
        !String(Proposal, TEXT("source_decision_result_id"), SourceResult) || !ScoringAlias(SourceResult, TEXT("view-result-")) ||
        !SurgeDetails(Object(Context, TEXT("descriptor")), Object(Context, TEXT("selected_unit")), Game, Actor, Active, Round, Reaction) ||
        !MatchesUnits(Projection, State, Reaction, Actor, Active) ||
        !IsString(Proposal, TEXT("unit_instance_id"), *Reaction.UnitId) ||
        !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {*Reaction.UnitId}) ||
        !IsString(Context, TEXT("surge_target_unit_instance_id"), *Reaction.OpponentId) ||
        !IsString(Context, TEXT("selection_option_id"), *(TEXT("surge:") + Reaction.UnitId + TEXT(":target:") + Reaction.OpponentId)))
    { return false; }

    Offer.Action = ELiveCoreGroundAction::FurySurge;
    Offer.FuryLimitInches = Reaction.DistanceInches;
    Offer.FuryTargetId = Reaction.OpponentId;
    return true;
}
}

constexpr const TCHAR* RangerSource = TEXT("data-package:core-v2:court-of-slaughter-anvanth-bridge:2026-08:Datasheets_abilities:000000592:4");
constexpr const TCHAR* RangerHook = TEXT("catalog-ir:movement-end-reactive-normal-move");
constexpr const TCHAR* RangerDecline = TEXT("decline_triggered_movement");

// Other abilities use the same decision family. Keep their existing finite UI.
// Recognize any copy so a conflicting source cannot fall back to generic buttons.
bool MentionsRangers(const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    auto Matches = [](const TSharedPtr<FJsonObject>& Row)
    {
        return IsString(Row, TEXT("source_rule_id"), RangerSource) ||
            IsString(Object(Row, TEXT("descriptor")), TEXT("source_rule_id"), RangerSource) ||
            IsString(Object(Row, TEXT("eligible_unit")), TEXT("source_id"), RangerSource);
    };
    if (Matches(Request)) { return true; }
    const TArray<TSharedPtr<FJsonValue>>* Units = nullptr;
    if (Array(Request, TEXT("eligible_units"), Units))
    {
        for (const auto& Value : *Units)
        {
            if (Value->Type == EJson::Object && IsString(Value->AsObject(), TEXT("source_id"), RangerSource)) { return true; }
        }
    }
    for (const auto& Value : Options)
    {
        if (Matches(Object(Value->AsObject(), TEXT("payload")))) { return true; }
    }
    return false;
}

// Path of the Outcast is an optional triggered Normal Move. Core supplies
// the allowance in the descriptor even though the proposal is named surge_move.
bool RangerDetails(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Descriptor,
    const TSharedPtr<FJsonObject>& Unit, const FLiveCoreState& State, FLiveCoreRangerReaction& Out)
{
    const auto Timing = Object(Descriptor, TEXT("trigger_timing"));
    const auto Replay = Object(Unit, TEXT("replay_payload"));
    const auto Distance = Object(Replay, TEXT("distance_spec"));
    const auto Dice = Object(Distance, TEXT("dice_expression"));
    FString Event, Enemy;
    double Limit = 0.0;
    bool bOptional = false, bShock = false, bEngaged = true, bOnce = true;
    if (!IsString(Descriptor, TEXT("source_rule_id"), RangerSource) || Descriptor->Values.Num() != 9 ||
        !IsString(Descriptor, TEXT("movement_kind"), TEXT("triggered")) || !IsString(Descriptor, TEXT("movement_mode"), TEXT("normal")) ||
        !Boolean(Descriptor, TEXT("optional"), bOptional) || !bOptional ||
        !Boolean(Descriptor, TEXT("allow_battle_shocked"), bShock) || !bShock ||
        !Boolean(Descriptor, TEXT("allow_within_engagement_range"), bEngaged) || bEngaged ||
        !Boolean(Descriptor, TEXT("one_per_phase"), bOnce) || bOnce ||
        !Number(Descriptor, TEXT("max_distance_inches"), Limit) || Limit < 1.0 || Limit > 6.0 || Limit != static_cast<int32>(Limit) ||
        !IsString(Timing, TEXT("phase"), TEXT("movement")) || Timing->Values.Num() != 4 ||
        !IsString(Timing, TEXT("source_step"), TEXT("after_enemy_unit_ends_move")) ||
        !IsString(Timing, TEXT("window_kind"), TEXT("rule_trigger")) ||
        !String(Timing, TEXT("source_event_id"), Event) || !ScoringAlias(Event, TEXT("view-event-")) ||
        !String(Unit, TEXT("unit_instance_id"), Out.UnitId) || !SafeId(Out.UnitId) || Unit->Values.Num() != 8 ||
        !IsString(Unit, TEXT("source_id"), RangerSource) || !IsString(Unit, TEXT("hook_id"), RangerHook) ||
        !Null(Unit, TEXT("decision_effect_payload")) || !Null(Unit, TEXT("distance_reroll_permission")) ||
        !Null(Unit, TEXT("distance_roll_state")) || !MatchesInteger(Unit, TEXT("distance_roll_bonus_inches"), 0) ||
        !IsString(Replay, TEXT("consumer_id"), RangerHook) || !IsString(Replay, TEXT("trigger_event_id"), *Event) ||
        !(IsString(Replay, TEXT("movement_phase_action"), TEXT("normal_move")) ||
            IsString(Replay, TEXT("movement_phase_action"), TEXT("advance")) ||
            IsString(Replay, TEXT("movement_phase_action"), TEXT("fall_back"))) ||
        !String(Replay, TEXT("triggering_unit_instance_id"), Enemy) || !SafeId(Enemy) || Exact(Enemy, Out.UnitId) ||
        !IsString(Replay, TEXT("source_component_unit_instance_id"), *Out.UnitId) ||
        !IsString(Replay, TEXT("source_rules_unit_instance_id"), *Out.UnitId) ||
        !MatchesInteger(Replay, TEXT("distance_bonus_inches"), 0) || !IsString(Distance, TEXT("kind"), TEXT("dice")) ||
        !Null(Distance, TEXT("fixed_distance_inches")) || !MatchesInteger(Dice, TEXT("quantity"), 1) ||
        !MatchesInteger(Dice, TEXT("sides"), 6) || !MatchesInteger(Dice, TEXT("modifier"), 0)) { return false; }

    // The roster deliberately suppresses all groups on an ambiguous board.
    // Recheck the reacting squad itself so an unrelated split cannot hide a choice.
    const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), *Out.UnitId);
    const auto Models = Object(Object(Object(Projection, TEXT("battlefield_view")), TEXT("authoritative")), TEXT("models_by_id"));
    if (!Models || !IsString(Card, TEXT("datasheet_id"), TEXT("000000592"))) { return false; }
    TArray<FLiveCoreModel> Squad;
    bool bMover = false;
    for (const auto& Model : State.Models)
    {
        const auto Row = Object(Models, *Model.Id);
        if (IsString(Row, TEXT("unit_instance_id"), *Out.UnitId))
        {
            FString UnitId;
            if (!Exact(Model.OwnerPlayerId, State.ViewerPlayerId) || !InspectorDetail(Projection, Row, Model, UnitId) ||
                !Exact(UnitId, Out.UnitId) || !MatchesUnitLocation(Row, ELiveCoreUnitLocation::Battlefield, FString())) { return false; }
            Squad.Add_GetRef(Model).PlacedUnitId = Out.UnitId;
        }
        if (IsString(Row, TEXT("rules_unit_instance_id"), *Enemy) &&
            IsString(Projection, TEXT("active_player_id"), *Model.OwnerPlayerId)) { bMover = true; }
    }
    Out.DistanceInches = static_cast<int32>(Limit);
    return bMover && !Squad.IsEmpty() && ConsistentPlacedMembership(Projection, Models, Squad);
}

bool RangerWindow(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TSharedPtr<FJsonObject>& Request, const FString& Game, const FLiveCoreState& State)
{
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    int64 Round = 0;
    FString Active;
    return String(Projection, TEXT("active_player_id"), Active) && KnownPlayer(Active) && !Exact(Active, State.ViewerPlayerId) &&
        IsString(Pending, TEXT("actor_id"), *State.ViewerPlayerId) &&
        Pending->Values.Num() == 8 && ScoringAlias(State.RequestId, TEXT("view-request-")) &&
        IsString(BoardUI, TEXT("request_id"), *State.RequestId) && ExactStrings(BoardUI, TEXT("legal_candidate_refs"), {}) &&
        ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) &&
        IsString(Projection, TEXT("stage"), TEXT("battle")) && Null(Projection, TEXT("current_setup_step")) &&
        IsString(Projection, TEXT("current_battle_phase"), TEXT("movement")) &&
        Revision(Projection, TEXT("battle_round"), Round) && Round > 0 &&
        SafeId(Game) && IsString(Request, TEXT("game_id"), *Game) && MatchesInteger(Request, TEXT("battle_round"), Round) &&
        IsString(Request, TEXT("movement_phase_action"), TEXT("surge_move"));
}

TOptional<FLiveCoreRangerReaction> RangerOffer(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& Game, const FLiveCoreState& State)
{
    const auto Request = Object(Pending, TEXT("payload"));
    const auto Descriptor = Object(Request, TEXT("descriptor"));
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const TArray<TSharedPtr<FJsonValue>>* Units = nullptr;
    FString Active;
    bool bRequires = false;
    if (!RangerWindow(Projection, Pending, Request, Game, State) || !PairOpportunity(Pending, Options) ||
        !Null(Projection, TEXT("pending_proposal")) || !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {}) ||
        !String(Projection, TEXT("active_player_id"), Active) || !IsString(Request, TEXT("active_player_id"), *Active) ||
        !IsString(Request, TEXT("current_phase"), TEXT("movement")) || !IsString(Request, TEXT("player_id"), *State.ViewerPlayerId) ||
        !IsString(Request, TEXT("source_rule_id"), RangerSource) ||
        !IsString(Request, TEXT("triggered_movement_kind"), TEXT("triggered")) || Request->Values.Num() != 12 ||
        !Boolean(Request, TEXT("requires_movement_proposal"), bRequires) || !bRequires ||
        !Array(Request, TEXT("eligible_units"), Units) || Units->Num() != 1 || (*Units)[0]->Type != EJson::Object) { return {}; }

    const auto Unit = (*Units)[0]->AsObject();
    FLiveCoreRangerReaction Reaction;
    if (!RangerDetails(Projection, Descriptor, Unit, State, Reaction)) { return {}; }
    const FString Timing = OfferDigest(Object(Descriptor, TEXT("trigger_timing")));
    if (!Exact(Timing, OfferDigest(Object(Request, TEXT("trigger_timing"))))) { return {}; }
    const FString Digest = OfferDigest(Descriptor);
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Choice = Object(Option, TEXT("payload"));
        if (Option->Values.Num() != 3 || !IsString(Choice, TEXT("source_rule_id"), RangerSource) ||
            !IsString(Choice, TEXT("triggered_movement_kind"), TEXT("triggered")) ||
            !IsString(Choice, TEXT("displacement_kind"), TEXT("triggered_move")) ||
            !Exact(Digest, OfferDigest(Object(Choice, TEXT("descriptor")))) ||
            !Exact(Timing, OfferDigest(Object(Choice, TEXT("trigger_timing")))) ||
            !Boolean(Choice, TEXT("requires_movement_proposal"), bRequires)) { return {}; }

        bool bFlight = true;
        double Penalty = 0;
        // Check both ID/payload associations. Submission always uses the actual
        // option ID in this delivery, never a reconstructed unit reference.
        if (IsString(Option, TEXT("option_id"), RangerDecline))
        {
            bool bDecline = false;
            if (!IsString(Option, TEXT("label"), TEXT("Decline Triggered Movement")) || bRequires || Choice->Values.Num() != 8 ||
                !Null(Choice, TEXT("movement_phase_action")) || !Boolean(Choice, TEXT("declined"), bDecline) || !bDecline) { return {}; }
        }
        else if (!IsString(Option, TEXT("option_id"), *(TEXT("triggered:") + Reaction.UnitId)) ||
            !IsString(Option, TEXT("label"), *(TEXT("Triggered ") + Reaction.UnitId)) || !bRequires || Choice->Values.Num() != 12 ||
            !Boolean(Choice, TEXT("take_to_the_skies"), bFlight) || bFlight || !ExactStrings(Choice, TEXT("flying_model_instance_ids"), {}) ||
            !Number(Choice, TEXT("flight_penalty_inches"), Penalty) || Penalty != 0.0 ||
            !IsString(Choice, TEXT("movement_phase_action"), TEXT("surge_move")) ||
            !IsString(Choice, TEXT("unit_instance_id"), *Reaction.UnitId) ||
            !Exact(OfferDigest(Unit), OfferDigest(Object(Choice, TEXT("eligible_unit"))))) { return {}; }
    }
    return Reaction;
}

// Describe the next *current* request, independently of whether this client
// sent the choice. Keep this separate from any editable deployment action.
TOptional<FLiveCoreRangerReaction> RangerPath(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const FString& Game, const FLiveCoreState& State)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Request = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Request, TEXT("context"));
    const auto UI = Object(Pending, TEXT("interaction"));
    const auto BoardUI = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    FLiveCoreRangerReaction Reaction;
    FString Selection, Result, OriginalResult, Hash;
    bool bFlight = true;
    if (!IsString(Request, TEXT("proposal_kind"), TEXT("surge_move")) || Request->Values.Num() != 14 ||
        Payload->Values.Num() != 1 || !RangerWindow(Projection, Pending, Request, Game, State) ||
        !IsString(Request, TEXT("request_id"), *State.RequestId) || !IsString(Request, TEXT("actor_id"), *State.ViewerPlayerId) ||
        !IsString(Request, TEXT("decision_type"), *State.RequestType) || !IsString(Request, TEXT("phase"), TEXT("movement")) ||
        !String(Request, TEXT("spatial_context_hash"), Hash) || !FightHexId(Hash) || !ExactStrings(Request, TEXT("placement_kinds"), {}) ||
        !Exact(OfferDigest(Object(Projection, TEXT("pending_proposal"))), OfferDigest(Request)) ||
        !String(Request, TEXT("source_decision_request_id"), Selection) || !ScoringAlias(Selection, TEXT("view-request-")) ||
        Exact(Selection, State.RequestId) || !String(Request, TEXT("source_decision_result_id"), Result) ||
        !ScoringAlias(Result, TEXT("view-result-")) ||
        !IsString(Context, TEXT("context_kind"), TEXT("triggered_movement")) || Context->Values.Num() != 7 ||
        // A recorded invalid path keeps the original selection but the proposal
        // source becomes the rejected result. Both aliases are bound by OfferDigest.
        !IsString(Context, TEXT("selection_request_id"), *Selection) ||
        !String(Context, TEXT("selection_result_id"), OriginalResult) || !ScoringAlias(OriginalResult, TEXT("view-result-")) ||
        !Boolean(Context, TEXT("take_to_the_skies"), bFlight) || bFlight ||
        !RangerDetails(Projection, Object(Context, TEXT("descriptor")), Object(Context, TEXT("selected_unit")), State, Reaction) ||
        !IsString(Request, TEXT("unit_instance_id"), *Reaction.UnitId) ||
        !IsString(Context, TEXT("selection_option_id"), *(TEXT("triggered:") + Reaction.UnitId)) ||
        !ExactStrings(BoardUI, TEXT("selected_or_acting_entity_ids"), {*Reaction.UnitId}) ||
        !IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("interaction_kind"), TEXT("path_editor")) || !IsString(UI, TEXT("proposal_kind"), TEXT("surge_move")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("parameterized")) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {*Reaction.UnitId}) ||
        !ExactStrings(UI, TEXT("required_inputs"), {TEXT("model_paths"), TEXT("final_poses")}) ||
        !Array(Pending, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object ||
        !IsString((*Options)[0]->AsObject(), TEXT("option_id"), TEXT("submit_parameterized_payload")) ||
        !IsString(Object((*Options)[0]->AsObject(), TEXT("payload")), TEXT("submission_kind"), TEXT("parameterized"))) { return {}; }
    Reaction.bPathPending = true;
    return Reaction;
}

TOptional<FLiveCoreDeploymentRequest> DeploymentOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TSharedPtr<FJsonObject>& Models,
    const FString& SessionId, const FLiveCoreState& State, bool bAllow494)
{
    FLiveCoreDeploymentRequest Offer;
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    if (Exact(State.RequestType, TEXT("submit_scout_move"))) { Offer.Action = ELiveCoreGroundAction::ScoutMove; }
    else if (Exact(State.RequestType, TEXT("submit_scout_reserve_setup"))) { Offer.Action = ELiveCoreGroundAction::ScoutReserveSetup; }
    else if (Exact(State.RequestType, TEXT("submit_redeploy_placement"))) { Offer.Action = ELiveCoreGroundAction::Redeployment; }
    else if (Exact(State.RequestType, TEXT("submit_placement_proposal")))
    {
        if (IsString(Proposal, TEXT("proposal_kind"), TEXT("deep_strike_placement"))) { Offer.Action = ELiveCoreGroundAction::DeepStrike; }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("disembark_placement")))
        {
            const auto Context = Object(Proposal, TEXT("context"));
            if (IsString(Context, TEXT("disembark_mode"), TEXT("rapid_disembark")))
            { Offer.Action = ELiveCoreGroundAction::RapidDisembark; }
            else if (IsString(Context, TEXT("disembark_mode"), TEXT("tactical_disembark")))
            { Offer.Action = ELiveCoreGroundAction::TacticalDisembark; }
            else { return {}; }
        }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("strategic_reserves_placement")))
        { Offer.Action = ELiveCoreGroundAction::StrategicReserves; }
        else { return {}; }
    }
    else if (Exact(State.RequestType, TEXT("submit_movement_proposal")))
    {
        if (IsString(Proposal, TEXT("proposal_kind"), TEXT("normal_move")))
        {
            Offer.Action = ELiveCoreGroundAction::NormalMove;
            if (State.BattleFocus)
            {
                const auto& Focus = State.BattleFocus.GetValue();
                if (!IsString(Proposal, TEXT("unit_instance_id"), *Focus.UnitId) ||
                    !BindBattleFocusMove(Focus, Offer)) { return {}; }
            }
        }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("surge_move")))
        {
            if (State.RangerReaction && State.RangerReaction->bPathPending &&
                IsString(Proposal, TEXT("unit_instance_id"), *State.RangerReaction->UnitId))
            {
                Offer.Action = ELiveCoreGroundAction::RangerMove;
                Offer.RangerLimitInches = State.RangerReaction->DistanceInches;
            }
            else if (!Fury::Path(Projection, Pending, Proposal, State, Offer)) { return {}; }
        }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("advance"))) { Offer.Action = ELiveCoreGroundAction::Advance; }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("fall_back")))
        {
            const auto Context = Object(Proposal, TEXT("context"));
            const auto* Form = FallBackByOption(Context, TEXT("source_selected_option_id"));
            if (!Form || !String(Context, TEXT("fall_back_mode"), Offer.FallBackMode) ||
                !Exact(Offer.FallBackMode, Form->Mode)) { return {}; }
            Offer.Action = Form->Action;
        }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("charge_move"))) { Offer.Action = ELiveCoreGroundAction::ChargeMove; }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("pile_in"))) { Offer.Action = ELiveCoreGroundAction::PileIn; }
        else if (IsString(Proposal, TEXT("proposal_kind"), TEXT("consolidate"))) { Offer.Action = ELiveCoreGroundAction::Consolidate; }
        else { return {}; }
    }
    Offer.SessionId = SessionId;
    Offer.Revision = State.ProjectionRevision;
    Offer.PlayerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    FString SourceRequest, SourceResult;
    if (!Array(Pending, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object ||
        !IsString((*Options)[0]->AsObject(), TEXT("option_id"), TEXT("submit_parameterized_payload")) ||
        !Proposal.IsValid() || Payload->Values.Num() != 1 || !IsString(Proposal, TEXT("request_id"), *Offer.RequestId) ||
        !IsString(Proposal, TEXT("decision_type"), Offer.DecisionType()) || !IsString(Proposal, TEXT("actor_id"), *Offer.PlayerId) ||
        !IsString(Proposal, TEXT("proposal_kind"), Offer.ProposalKind()) ||
        !String(Proposal, TEXT("game_id"), Offer.GameId) || !IsString(Projection, TEXT("game_id"), *Offer.GameId) ||
        !String(Proposal, TEXT("source_decision_request_id"), SourceRequest) || !String(Proposal, TEXT("source_decision_result_id"), SourceResult) ||
        !String(Proposal, TEXT("unit_instance_id"), Offer.UnitId))
    { return {}; }

    // Single-model Strategic Reserves still uses its original editor on both profiles.
    // A group with one method needs the same board and delivery guards as a group with two.
    const bool bDual = Offer.IsStrategicReserves() && BothArrivalMethods(Proposal);
    const TArray<TSharedPtr<FJsonValue>>* ArrivalIds = nullptr;
    if (bDual || (Offer.IsStrategicReserves() &&
        Array(Object(Proposal, TEXT("context")), TEXT("model_instance_ids"), ArrivalIds) && ArrivalIds->Num() > 1))
    {
        const auto Board = Object(Projection, TEXT("battlefield_view"));
        const auto Interaction = Object(Board, TEXT("interaction"));
        if (!bAllow494 || Pending->Values.Num() != 8 ||
            !ScoringAlias(SourceRequest, TEXT("view-request-")) || !ScoringAlias(SourceResult, TEXT("view-result-")) ||
            !ScoringAlias(Offer.RequestId, TEXT("view-request-")) ||
            !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
            !IsString(Interaction, TEXT("request_id"), *Offer.RequestId) ||
            !ExactStrings(Interaction, TEXT("selected_or_acting_entity_ids"), {*Offer.UnitId}) ||
            !ExactStrings(Interaction, TEXT("legal_candidate_refs"), {}) ||
            !ExactStrings(Interaction, TEXT("measurement_overlays"), {}) ||
            !ExactStrings(Interaction, TEXT("path_overlays"), {})) { return {}; }
        Offer.ArrivalMethods = MakeShared<FLiveCoreArrivalMethods>(
            FLiveCoreArrivalMethods{State.ProjectionVersion, OfferDigest(Board), bDual});
    }

    TArray<FString> ModelIds;
    if (Offer.IsBattleMove() || Offer.IsMovementPlacement())
    {
        // These are opaque viewer aliases. Reject blanks without changing any issued identity.
        if (SourceRequest.TrimStartAndEnd().IsEmpty() || SourceResult.TrimStartAndEnd().IsEmpty() ||
            Offer.RequestId.TrimStartAndEnd().IsEmpty() || Offer.GameId.TrimStartAndEnd().IsEmpty() ||
            Offer.UnitId.TrimStartAndEnd().IsEmpty() || Exact(SourceRequest, Offer.RequestId) ||
            !BattleProposal(Projection, Proposal, Models, Offer, ModelIds, bAllow494 ? &State : nullptr) ||
            !GroundInteraction(Pending, (*Options)[0]->AsObject(), Offer)) { return {}; }
    }
    else
    {
        if (!SetupProposal(Projection, Proposal, Offer, ModelIds)) { return {}; }
        // Scout reserve setup uses Core's parameterized prebattle placement variant.
        if (Offer.IsScoutReserveSetup() &&
            (!GroundInteraction(Pending, (*Options)[0]->AsObject(), Offer, ModelIds.Num()) ||
             SourceRequest.TrimStartAndEnd().IsEmpty() || SourceResult.TrimStartAndEnd().IsEmpty() ||
             Offer.RequestId.TrimStartAndEnd().IsEmpty() || Offer.GameId.TrimStartAndEnd().IsEmpty() ||
             Offer.UnitId.TrimStartAndEnd().IsEmpty() || Exact(SourceRequest, Offer.RequestId) ||
             ModelIds.ContainsByPredicate([](const FString& Id) { return Id.TrimStartAndEnd().IsEmpty(); })))
        { return {}; }
    }

    // Setup and Movement placement proposals publish their own ordered inventories. For battle
    // paths the current rules actor on each placed row supplies membership.
    for (const auto& Pair : Models->Values)
    {
        const auto Model = Pair.Value->AsObject();
        if (Offer.IsBattleMove())
        {
            if (IsString(Model, TEXT("state"), TEXT("destroyed")) || IsString(Model, TEXT("state"), TEXT("removed"))) { continue; }
            // A missing actor key could silently omit a member. Do not infer
            // it from a roster, a model ID prefix or another viewer.
            FString Physical, Rules;
            if (!String(Model, TEXT("unit_instance_id"), Physical) ||
                (!String(Model, TEXT("rules_unit_instance_id"), Rules) &&
                (IsString(Model, TEXT("state"), TEXT("placed")) || !Null(Model, TEXT("rules_unit_instance_id"))))) { return {}; }
            if (!Exact(Physical, Offer.UnitId) && !Exact(Rules, Offer.UnitId)) { continue; }
            // The common checks below require both IDs, rejecting attached,
            // ambiguous or partly unplaced inventories instead of guessing.
            if (ModelIds.Num() == FLiveCoreDeploymentRequest::MaxMembers) { return {}; }
            ModelIds.Emplace(Pair.Key.Len(), *Pair.Key);
            continue;
        }
        if (Offer.IsMovementPlacement() || Offer.IsScoutReserveSetup())
        {
            FString Physical, Rules;
            if (!String(Model, TEXT("unit_instance_id"), Physical) || Physical.TrimStartAndEnd().IsEmpty() ||
                (!Null(Model, TEXT("rules_unit_instance_id")) &&
                    (!String(Model, TEXT("rules_unit_instance_id"), Rules) || Rules.TrimStartAndEnd().IsEmpty())))
            { return {}; }
            if (Offer.IsDisembark() && (Exact(Physical, Offer.TransportUnitId) || Exact(Rules, Offer.TransportUnitId)))
            {
                // Display support is broader than the verified disembark workflow.
                double TransportRadius;
                const auto Location = Object(Model, TEXT("state_context"));
                FVector PositionInches;
                if (!Offer.TransportDigest.IsEmpty() || !CenteredCircle(Model, TransportRadius) ||
                    !Exact(Physical, Offer.TransportUnitId) ||
                    !Exact(Rules, Offer.TransportUnitId) || !IsString(Model, TEXT("owner_player_id"), *Offer.PlayerId) ||
                    FStringView(*Pair.Key, Pair.Key.Len()).TrimStartAndEnd().IsEmpty() || Field(Model, TEXT("split_origin")).IsValid() ||
                    !IsString(Model, TEXT("state"), TEXT("placed")) ||
                    !Null(Location, TEXT("reserve_kind")) || !Null(Location, TEXT("transport_unit_instance_id")) ||
                    Location->Values.Num() != 2 ||
                    !Position(Object(Object(Model, TEXT("pose")), TEXT("position")), PositionInches) ||
                    PositionInches.Z != 0.0) { return {}; }
                Offer.TransportDigest = OfferDigest(Model);
                continue;
            }
        }
        if (!IsString(Model, TEXT("unit_instance_id"), *Offer.UnitId) &&
            !IsString(Model, TEXT("rules_unit_instance_id"), *Offer.UnitId)) { continue; }
        const FStringView Key(*Pair.Key, Pair.Key.Len());
        if (!ModelIds.ContainsByPredicate([Key](const FString& Id)
            { return Key.Equals(Id, ESearchCase::CaseSensitive); })) { return {}; }
    }
    if (ModelIds.IsEmpty() || (Offer.RequiresSingleMover() && ModelIds.Num() != 1)) { return {}; }
    const bool bSingleOrdinary = ModelIds.Num() == 1 &&
        (Offer.IsNormalMove() || Offer.IsAdvance() || Offer.Action == ELiveCoreGroundAction::Deployment);

    for (const FString& Id : ModelIds)
    {
        const auto Model = Object(Models, *Id);
        FLiveCoreModel Support;
        if (!IsString(Model, TEXT("model_instance_id"), *Id) || !IsString(Model, TEXT("owner_player_id"), *Offer.PlayerId) ||
            !IsString(Model, TEXT("unit_instance_id"), *Offer.UnitId) || !IsString(Model, TEXT("rules_unit_instance_id"), *Offer.UnitId) ||
            Field(Model, TEXT("split_origin")).IsValid() || !DisplaySupport(Model, Support) ||
            (Support.Ellipse.IsSet() && !bSingleOrdinary && !Offer.IsFurySurge()) ||
            (Support.Rectangle.IsSet() && !bSingleOrdinary && !Offer.RequiresSingleMover()))
        { return {}; }
        if (bSingleOrdinary && (Support.Ellipse.IsSet() || Support.Rectangle.IsSet()))
        {
            const auto Location = Object(Model, TEXT("state_context"));
            const auto Board = Object(Projection, TEXT("battlefield_view"));
            const auto Interaction = Object(Board, TEXT("interaction"));
            if (!IsString(Interaction, TEXT("request_id"), *Offer.RequestId) ||
                !ExactStrings(Interaction, TEXT("selected_or_acting_entity_ids"), {*Offer.UnitId}) ||
                !ExactStrings(Interaction, TEXT("legal_candidate_refs"), {}) ||
                Exact(SourceRequest, SourceResult) || Exact(SourceResult, Offer.RequestId) ||
                !Location || Location->Values.Num() != 2 || !Null(Location, TEXT("reserve_kind")) ||
                !Null(Location, TEXT("transport_unit_instance_id"))) { return {}; }
            if (Offer.IsNormalMove() || Offer.IsAdvance())
            {
                const auto Context = Object(Proposal, TEXT("context"));
                if (!ExactStrings(Context, TEXT("selected_movement_action_grant_hook_ids"), {}) ||
                    !ExactStrings(Context, TEXT("selected_movement_action_grants"), {})) { return {}; }
            }
            else if (!OrdinaryDeployment(Projection, Proposal, Pending, (*Options)[0]->AsObject(), Offer) ||
                     !SafeId(SourceRequest) || !SafeId(SourceResult) || Exact(SourceRequest, Offer.RequestId))
            { return {}; }
            Offer.OrdinaryBoardDigest = OfferDigest(Board);
        }
        FLiveCoreDeploymentMember Member{Id, Support.RadiusInches};
        Member.Rectangle = Support.Rectangle;
        Member.Ellipse = Support.Ellipse;
        if (Offer.RequiresPlacedStart())
        {
            // ReadProjection has already validated this model's pose and facing.
            const auto Pose = Object(Model, TEXT("pose"));
            FVector Start = FVector::ZeroVector;
            if (!IsString(Model, TEXT("state"), TEXT("placed")) ||
                !Position(Object(Pose, TEXT("position")), Start) || Start.Z != 0.0 ||
                !Number(Pose, TEXT("facing_degrees"), Member.StartFacingDegrees)) { return {}; }
            Member.StartInches = FVector2D(Start.X, Start.Y);
            Member.PlacedPoseDigest = OfferDigest(Pose);
        }
        else if (Offer.IsDisembark())
        {
            const auto Location = Object(Model, TEXT("state_context"));
            if (!IsString(Model, TEXT("state"), TEXT("embarked")) || !Null(Model, TEXT("pose")) ||
                !Null(Location, TEXT("reserve_kind")) || !IsString(Location, TEXT("transport_unit_instance_id"), *Offer.TransportUnitId) ||
                Location->Values.Num() != 2) { return {}; }
        }
        else if (Offer.IsReserveArrival() || Offer.IsScoutReserveSetup())
        {
            const auto Context = Object(Model, TEXT("state_context"));
            if (!IsString(Model, TEXT("state"), TEXT("reserves")) || !Null(Model, TEXT("pose")) ||
                !IsString(Context, TEXT("reserve_kind"), Offer.ReserveKind()) ||
                !Null(Context, TEXT("transport_unit_instance_id")) || Context->Values.Num() != 2) { return {}; }
        }
        else if (!IsString(Model, TEXT("state"), TEXT("undeployed")) || !Null(Model, TEXT("pose"))) { return {}; }
        Offer.Members.Add(MoveTemp(Member));
    }

    if (Offer.bTwoReachable)
    {
        const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
        if (!IsString(Board, TEXT("request_id"), *Offer.RequestId) ||
            !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {*Offer.UnitId}) ||
            !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
            !ExactStrings(Projection, TEXT("nested_interaction_requests"), {})) { return {}; }
    }
    Offer.ArmyId = DisclosedArmyId(State, Offer.PlayerId);
    if (Offer.ArmyId.IsEmpty() || !Offer.HasPlacementContext()) { return {}; }
    Offer.ProposalDigest = OfferDigest(Proposal);
    if (!Exact(Offer.ProposalDigest, OfferDigest(Object(Projection, TEXT("pending_proposal"))))) { return {}; }
    return Offer;
}
}

bool FLiveCoreOption::OffersDesperateEscape() const
{
    return bAvailable && Exact(Id, EscapeVariant.OptionId);
}

const TCHAR* FLiveCoreDeploymentRequest::FallBackLabel() const
{
    if (IsOrderedRetreat()) { return OrderedVariant.Label; }
    return IsDesperateEscape() ? EscapeVariant.Label : TEXT("");
}

bool FLiveCoreDeploymentRequest::HasPlacementContext() const
{
    if (bCombatDisembarkOffered != IsTacticalDisembark()) { return false; }
    if (IsDisembark())
    {
        if (Members.Num() != 1 || TransportUnitId.TrimStartAndEnd().IsEmpty() ||
            Exact(UnitId, TransportUnitId) || TransportDigest.IsEmpty()) { return false; }
    }
    else if (!TransportUnitId.IsEmpty() || !TransportDigest.IsEmpty()) { return false; }
    if (ArrivalMethods)
    {
        if (!IsStrategicReserves() || ArrivalMethods->ProjectionVersion == 0 || ArrivalMethods->BoardDigest.IsEmpty() ||
            Members.Num() < 2 || Members.Num() > MaxMembers || !KnownPlayer(PlayerId) ||
            !SafeId(ArmyId) || !SafeId(UnitId) || !SafeId(GameId) || !SafeId(RequestId) ||
            Members.ContainsByPredicate([](const auto& Member)
            { return !SafeId(Member.ModelId) || !Member.HasSupport(); })) { return false; }
    }
    else if (IsStrategicReserves() && Members.Num() != 1) { return false; }
    if (HasEllipticalMember() && !IsEllipticalDeployment() && !IsEllipticalNormalMove() && !IsEllipticalAdvance() && !IsFurySurge()) { return false; }
    if ((IsRectangularDeployment() || IsEllipticalDeployment()) &&
        (!SafeId(RequestId) || !SafeId(GameId) || !SafeId(RulesetHash) || !SafeId(ArmyId))) { return false; }
    if (RequiresOrdinaryBoard())
    {
        if (OrdinaryBoardDigest.IsEmpty() || !KnownPlayer(PlayerId) || !SafeId(UnitId) ||
            !SafeId(Members[0].ModelId)) { return false; }
    }
    else if (!OrdinaryBoardDigest.IsEmpty()) { return false; }
    if (RequiresSingleMover() || RequiresOrdinaryBoard())
    {
        if (Members.Num() != 1 || !Members[0].HasSupport() || Members[0].ModelId.TrimStartAndEnd().IsEmpty()) { return false; }
    }
    else if (Members.ContainsByPredicate([](const auto& Member) { return Member.Rectangle.IsSet(); })) { return false; }
    const bool bShadows = !FlittingGrantDigest.IsEmpty();
    const bool bSwift = !SwiftGrantDigest.IsEmpty();
    if (IsFlittingShadows() != bShadows || IsSwiftAsTheWind() != bSwift) { return false; }
    if (IsBattleFocusMove())
    {
        if (!KnownPlayer(PlayerId) || !SafeId(UnitId) || Members.Num() != 5 ||
            BattleFocusBoardDigest.IsEmpty() ||
            Members.ContainsByPredicate([](const auto& Member)
            { return !SafeId(Member.ModelId) || !Member.HasSupport(); })) { return false; }
    }
    else if (!BattleFocusBoardDigest.IsEmpty()) { return false; }
    if (IsRangerMove())
    {
        if (!KnownPlayer(PlayerId) || !SafeId(UnitId) || RangerBoardDigest.IsEmpty() ||
            RangerLimitInches < 1 || RangerLimitInches > 6 || Members.IsEmpty() || Members.Num() > MaxMembers ||
            Members.ContainsByPredicate([](const auto& Member)
            { return !SafeId(Member.ModelId) || !Member.HasSupport(); })) { return false; }
    }
    else if (RangerLimitInches != 0 || !RangerBoardDigest.IsEmpty()) { return false; }
    if (IsFurySurge())
    {
        if (!KnownPlayer(PlayerId) || !SafeId(UnitId) || !SafeId(FuryTargetId) || Exact(UnitId, FuryTargetId) ||
            !Members[0].Ellipse || !SafeId(Members[0].ModelId) || FuryBoardDigest.IsEmpty() ||
            FuryLimitInches < 1 || FuryLimitInches > 6) { return false; }
    }
    else if (FuryLimitInches != 0 || !FuryTargetId.IsEmpty() || !FuryBoardDigest.IsEmpty()) { return false; }
    if (IsFallBack())
    {
        const auto& Form = IsDesperateEscape() ? EscapeVariant : OrderedVariant;
        if (!Exact(PlayerId, TEXT("player-a")) || !SafeId(UnitId) || !SafeId(Members[0].ModelId) ||
            !Members[0].Rectangle.IsSet() || RetreatBoardDigest.IsEmpty() || !Exact(FallBackMode, Form.Mode))
        { return false; }
    }
    else if (!FallBackMode.IsEmpty() || !RetreatBoardDigest.IsEmpty()) { return false; }
    if (bTwoReachable)
    {
        if (!IsChargeMove() || !ChargeDelivery || ChargeDelivery->ProjectionVersion == 0 ||
            (ChargeDecline && ChargeDecline->ProjectionVersion != ChargeDelivery->ProjectionVersion) || !Members[0].Rectangle ||
            !SafeId(ChargeTargetId) || !SafeId(UnitId) || !SafeId(Members[0].ModelId) ||
            (!SecondChargeTargetId.IsEmpty() && (!SafeId(SecondChargeTargetId) || Exact(SecondChargeTargetId, UnitId) ||
                ChargeTargetId.Compare(SecondChargeTargetId, ESearchCase::CaseSensitive) >= 0))) { return false; }
    }
    else if (!SecondChargeTargetId.IsEmpty() || ChargeDelivery.IsValid()) { return false; }
    if (IsChargeMove())
    {
        if (ChargeBoardDigest.IsEmpty() || ChargeTargetId.TrimStartAndEnd().IsEmpty() ||
            Exact(ChargeTargetId, UnitId) || !FMath::IsFinite(ChargeLimitInches) || ChargeLimitInches <= 0.0) { return false; }
    }
    else if (!ChargeTargetId.IsEmpty() || !ChargeBoardDigest.IsEmpty() || ChargeLimitInches != 0.0) { return false; }
    if (IsPileIn())
    {
        // Only the standard issued limit is supported. Core validates the path.
        if (PileInBoardDigest.IsEmpty() || PileInTargetId.TrimStartAndEnd().IsEmpty() ||
            Exact(PileInTargetId, UnitId) || PileInLimitInches != 3.0) { return false; }
    }
    else if (!PileInTargetId.IsEmpty() || !PileInBoardDigest.IsEmpty() || PileInLimitInches != 0.0) { return false; }
    if (IsConsolidate())
    {
        if (!KnownPlayer(PlayerId) || (!bOngoingConsolidation && !Exact(PlayerId, TEXT("player-b"))) ||
            !SafeId(UnitId) || !Members[0].Rectangle.IsSet() ||
            !SafeId(Members[0].ModelId) || ConsolidateBoardDigest.IsEmpty() || ConsolidateLimitInches != 3.0) { return false; }
    }
    else if (bOngoingConsolidation || !ConsolidateBoardDigest.IsEmpty() || ConsolidateLimitInches != 0.0) { return false; }
    if (IsAdvance())
    {
        if (AdvanceBonusInches < 1 || AdvanceBonusInches > 6 || AdvanceRollDigest.IsEmpty()) { return false; }
    }
    else if (AdvanceBonusInches != 0 || !AdvanceRollDigest.IsEmpty()) { return false; }
    if (IsBattleMove() || IsMovementPlacement())
    {
        if (!RulesetHash.IsEmpty() || !SourceRuleId.IsEmpty() || ScoutDistanceInches != 0.0) { return false; }
    }
    else if (RulesetHash.IsEmpty()) { return false; }
    else if (IsScoutMove())
    {
        if (!Exact(SourceRuleId, TEXT("core_rules:scouts")) ||
            !FMath::IsFinite(ScoutDistanceInches) || ScoutDistanceInches <= 0.0) { return false; }
    }
    else if (IsScoutReserveSetup())
    {
        if (ScoutDistanceInches != 0.0 || !Exact(SourceRuleId, TEXT("core_rules:scouts")) ||
            RulesetHash.TrimStartAndEnd().IsEmpty() || Members.IsEmpty() || Members.Num() > MaxMembers) { return false; }
    }
    else if (ScoutDistanceInches != 0.0 ||
        !Exact(SourceRuleId, IsRedeployment() ? TEXT("core_rules:redeploy") : TEXT("core_rules_deploy_armies")))
    { return false; }
    for (const auto& Member : Members)
    {
        const bool bOriginallyPlaced = !Member.PlacedPoseDigest.IsEmpty();
        if (bOriginallyPlaced != RequiresPlacedStart()) { return false; }
        if ((IsPathMove() || IsConsolidate()) && !IsEncodableGroundPose(Member.StartInches, Member.StartFacingDegrees)) { return false; }
    }
    return true;
}

bool FLiveCoreDeploymentRequest::Matches(const FLiveCoreDeploymentRequest& Other) const
{
    return Action == Other.Action && ScoutDistanceInches == Other.ScoutDistanceInches &&
        bCombatDisembarkOffered == Other.bCombatDisembarkOffered &&
        ArrivalMethods.IsValid() == Other.ArrivalMethods.IsValid() && RequiresArrivalChoice() == Other.RequiresArrivalChoice() &&
        (!ArrivalMethods || Exact(ArrivalMethods->BoardDigest, Other.ArrivalMethods->BoardDigest)) &&
        Exact(OrdinaryBoardDigest, Other.OrdinaryBoardDigest) &&
        Exact(BattleFocusBoardDigest, Other.BattleFocusBoardDigest) &&
        Exact(FlittingGrantDigest, Other.FlittingGrantDigest) && Exact(SwiftGrantDigest, Other.SwiftGrantDigest) &&
        FuryLimitInches == Other.FuryLimitInches && Exact(FuryTargetId, Other.FuryTargetId) &&
        Exact(FuryBoardDigest, Other.FuryBoardDigest) &&
        RangerLimitInches == Other.RangerLimitInches && Exact(RangerBoardDigest, Other.RangerBoardDigest) &&
        Exact(FallBackMode, Other.FallBackMode) && Exact(RetreatBoardDigest, Other.RetreatBoardDigest) &&
        Exact(ChargeBoardDigest, Other.ChargeBoardDigest) &&
        bTwoReachable == Other.bTwoReachable && Exact(SecondChargeTargetId, Other.SecondChargeTargetId) &&
        ChargeLimitInches == Other.ChargeLimitInches && Exact(ChargeTargetId, Other.ChargeTargetId) &&
        bOngoingConsolidation == Other.bOngoingConsolidation &&
        Exact(ConsolidateBoardDigest, Other.ConsolidateBoardDigest) &&
        ConsolidateLimitInches == Other.ConsolidateLimitInches &&
        Exact(PileInBoardDigest, Other.PileInBoardDigest) &&
        PileInLimitInches == Other.PileInLimitInches && Exact(PileInTargetId, Other.PileInTargetId) &&
        AdvanceBonusInches == Other.AdvanceBonusInches && Exact(AdvanceRollDigest, Other.AdvanceRollDigest) &&
        Revision == Other.Revision && Exact(SessionId, Other.SessionId) && Exact(PlayerId, Other.PlayerId) &&
        Exact(ArmyId, Other.ArmyId) && Exact(UnitId, Other.UnitId) && Members == Other.Members &&
        Exact(TransportUnitId, Other.TransportUnitId) && Exact(TransportDigest, Other.TransportDigest) &&
        Exact(RequestId, Other.RequestId) && Exact(GameId, Other.GameId) && Exact(RulesetHash, Other.RulesetHash) &&
        Exact(SourceRuleId, Other.SourceRuleId) && Exact(ProposalDigest, Other.ProposalDigest);
}

namespace LiveCoreAttackOutcome
{
using FObject = TSharedPtr<FJsonObject>;
using FValues = TArray<TSharedPtr<FJsonValue>>;

FString DecisionDigest(const FObject& Decision)
{
    // The view adds interaction metadata. decision_recorded contains these five fields.
    auto Wire = MakeShared<FJsonObject>();
    for (const TCHAR* Name : {TEXT("actor_id"), TEXT("decision_type"), TEXT("request_id"), TEXT("options"), TEXT("payload")})
    {
        auto Value = Field(Decision, Name);
        if (!Value) { return {}; }
        Wire->SetField(Name, Value);
    }
    return OfferDigest(Wire);
}

static bool Cursor(const FString& Token)
{
    if (Token.Len() != 64) { return false; }
    for (const TCHAR C : Token)
    {
        if (!(C >= TEXT('a') && C <= TEXT('z')) && !(C >= TEXT('A') && C <= TEXT('Z')) &&
            !(C >= TEXT('0') && C <= TEXT('9')) && C != TEXT('_') && C != TEXT('-')) { return false; }
    }
    return true;
}

// Call only after ReadOutcome has validated the command ID, operation, expected
// session, player, build, commit flags and checkpoint against the retained POST.
TOptional<FRange> ReadRange(const FObject& Receipt, int64 ExpectedRevision, bool bHitDecline)
{
    const auto Checkpoint = Object(Receipt, TEXT("checkpoint"));
    const auto Metadata = Object(Receipt, TEXT("session"));
    const auto Range = Object(Receipt, TEXT("event_range"));
    FRange Out;
    Out.FromRevision = ExpectedRevision;
    bool bAccepted = false, bCommitted = false;
    if (!Boolean(Receipt, TEXT("accepted"), bAccepted) || !bAccepted ||
        !Boolean(Receipt, TEXT("committed"), bCommitted) || !bCommitted ||
        !IsString(Receipt, TEXT("operation"), TEXT("submit_finite_decision")) ||
        !String(Metadata, TEXT("session_id"), Out.Session) || !String(Metadata, TEXT("game_id"), Out.Game) ||
        !IsString(Checkpoint, TEXT("visibility_role"), TEXT("player")) ||
        !String(Checkpoint, TEXT("viewer_player_id"), Out.Viewer) || !KnownPlayer(Out.Viewer) ||
        !Revision(Checkpoint, TEXT("session_revision"), Out.ToRevision) || ExpectedRevision < 0 ||
        Out.ToRevision - ExpectedRevision < (bHitDecline ? 4 : 6) || Out.ToRevision - ExpectedRevision > 500 ||
        !String(Checkpoint, TEXT("projection_state_hash"), Out.ProjectionHash) || Out.ProjectionHash.Len() != 64 ||
        !String(Range, TEXT("from_cursor"), Out.FromCursor) || !Cursor(Out.FromCursor) ||
        !String(Range, TEXT("to_cursor"), Out.ToCursor) || !Cursor(Out.ToCursor) ||
        Exact(Out.FromCursor, Out.ToCursor) || !IsString(Checkpoint, TEXT("event_cursor"), *Out.ToCursor)) { return {}; }
    for (const TCHAR C : Out.ProjectionHash)
    {
        if (!(C >= TEXT('a') && C <= TEXT('f')) && !(C >= TEXT('0') && C <= TEXT('9'))) { return {}; }
    }
    return Out;
}

// Call only on the next successful ReadProjection. Any intervening change skips the read.
FString NextDecisionDigest(const FObject& ProjectionEnvelope, const FRange& Range)
{
    const auto View = Object(ProjectionEnvelope, TEXT("projection"));
    const auto Next = Object(View, TEXT("pending_decision"));
    FString NextId, NextType;
    if (!IsString(ProjectionEnvelope, TEXT("session_id"), *Range.Session) ||
        !IsString(View, TEXT("game_id"), *Range.Game) || !IsString(View, TEXT("viewer_player_id"), *Range.Viewer) ||
        !MatchesInteger(ProjectionEnvelope, TEXT("session_revision"), Range.ToRevision) ||
        !IsString(ProjectionEnvelope, TEXT("event_cursor"), *Range.ToCursor) ||
        !IsString(ProjectionEnvelope, TEXT("projection_state_hash"), *Range.ProjectionHash) ||
        !String(Next, TEXT("request_id"), NextId) || !String(Next, TEXT("decision_type"), NextType) ||
        Exact(NextType, TEXT("select_dice_reroll"))) { return {}; }
    return DecisionDigest(Next);
}

static FObject OnlyObject(const FObject& Parent, const TCHAR* Name)
{
    const FValues* Items = nullptr;
    return Array(Parent, Name, Items) && Items->Num() == 1 && (*Items)[0]->Type == EJson::Object
        ? (*Items)[0]->AsObject() : nullptr;
}

static bool Numbers(const FObject& Parent, const TCHAR* Name, std::initializer_list<int64> Expected)
{
    const FValues* Items = nullptr;
    if (!Array(Parent, Name, Items) || Items->Num() != static_cast<int32>(Expected.size())) { return false; }
    int32 Index = 0;
    for (int64 NumberValue : Expected)
    {
        int64 Actual = 0;
        E01::FReadError Error;
        if (!E01::ReadExactRevision((*Items)[Index++], Actual, Error) || Actual != NumberValue) { return false; }
    }
    return true;
}

static TOptional<FResult> ReadResolution(const FRange& Range, const FChoice& Choice,
    const FObject& Record, const FObject& Replacement, const FObject& Roll,
    const FObject& Command, const FObject& Gathered)
{
    const auto Request = Object(Record, TEXT("request"));
    const auto Result = Object(Record, TEXT("result"));
    const auto Link = Object(Object(Request, TEXT("payload")), TEXT("command_reroll_context"));
    const auto Use = Object(Link, TEXT("stratagem_use"));
    const auto Initial = Object(Object(Link, TEXT("roll_state")), TEXT("original_result"));
    const auto Entry = OnlyObject(Roll, TEXT("rerolls"));
    FString RequestId, ResultId;
    if (Choice.RequestDigest.IsEmpty() || !Exact(OfferDigest(Request), Choice.RequestDigest) ||
        !IsString(Request, TEXT("actor_id"), *Range.Viewer) || !IsString(Result, TEXT("actor_id"), *Range.Viewer) ||
        !IsString(Request, TEXT("decision_type"), TEXT("select_dice_reroll")) ||
        !IsString(Result, TEXT("decision_type"), TEXT("select_dice_reroll")) ||
        !String(Request, TEXT("request_id"), RequestId) || !IsString(Result, TEXT("request_id"), *RequestId) ||
        !IsString(Entry, TEXT("request_id"), *RequestId) || !String(Result, TEXT("result_id"), ResultId) ||
        !IsString(Entry, TEXT("decision_id"), *ResultId) || !IsString(Result, TEXT("selected_option_id"), *Choice.OptionId) ||
        (Choice.Index != 0 && Choice.Index != 1) ||
        !Numbers(Object(Result, TEXT("payload")), TEXT("selected_indices"), {Choice.Index}) ||
        !Numbers(Entry, TEXT("selected_indices"), {Choice.Index})) { return {}; }

    // The original request was already checked by AttackDieOffer. Require its
    // exact use, original roll, decision result and updated roll in the echoes.
    int64 Round = 0;
    if (!Use || !Initial || !Revision(Use, TEXT("battle_round"), Round) ||
        !MatchesInteger(Command, TEXT("battle_round"), Round) || !IsString(Command, TEXT("game_id"), *Range.Game) ||
        !IsString(Command, TEXT("player_id"), *Range.Viewer) || !IsString(Command, TEXT("phase"), TEXT("shooting")) ||
        !Exact(OfferDigest(Object(Command, TEXT("reroll_request"))), Choice.RequestDigest) ||
        !Exact(OfferDigest(Object(Command, TEXT("reroll_result"))), OfferDigest(Result)) ||
        !Exact(OfferDigest(Object(Command, TEXT("stratagem_use"))), OfferDigest(Use)) ||
        !Exact(OfferDigest(Object(Command, TEXT("updated_roll_state"))), OfferDigest(Roll)) ||
        !Exact(OfferDigest(Object(Roll, TEXT("original_result"))), OfferDigest(Initial)) ||
        !Exact(OfferDigest(Object(Entry, TEXT("replacement_result"))), OfferDigest(Replacement)) ||
        !Null(Roll, TEXT("result_override"))) { return {}; }

    const auto Trigger = Object(Object(Link, TEXT("stratagem_context")), TEXT("trigger_payload"));
    FLiveCoreRollOffer Original;
    const auto Spec = Object(Replacement, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    FString OriginalId, ReplacementId;
    int64 Face = 0, Total = 0;
    if (!ReadInitialDice(AttackRollKind, Trigger, Range.Viewer, Original) || !String(Initial, TEXT("roll_id"), OriginalId) ||
        !String(Replacement, TEXT("roll_id"), ReplacementId) || ReplacementId.TrimStartAndEnd().IsEmpty() ||
        Exact(OriginalId, ReplacementId) || !IsString(Spec, TEXT("actor_id"), *Range.Viewer) ||
        !IsString(Spec, TEXT("roll_type"), TEXT("number_of_attacks_roll.reroll")) ||
        !MatchesInteger(Expression, TEXT("quantity"), 1) || !MatchesInteger(Expression, TEXT("sides"), 6) ||
        !MatchesInteger(Expression, TEXT("modifier"), 0) || !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) ||
        !Revision(Replacement, TEXT("total"), Face) || Face < 1 || Face > 6 ||
        !Numbers(Replacement, TEXT("values"), {Face}) || !Revision(Roll, TEXT("current_total"), Total)) { return {}; }
    const int64 First = Choice.Index == 0 ? Face : Original.First;
    const int64 Second = Choice.Index == 1 ? Face : Original.Second;
    if (!Numbers(Roll, TEXT("current_values"), {First, Second}) || Total != First + Second) { return {}; }

    // Core includes modifiers in attacks. Never calculate a bonus or use the
    // replacement roll ID to find the original pool.
    const auto Count = OnlyObject(Gathered, TEXT("counts"));
    FString Sequence, Group;
    int64 Attacks = 0;
    if (!String(Gathered, TEXT("sequence_id"), Sequence) || Sequence.TrimStartAndEnd().IsEmpty() ||
        !String(Gathered, TEXT("group_id"), Group) || Group.TrimStartAndEnd().IsEmpty() ||
        !MatchesInteger(Count, TEXT("pool_index"), 0) || !IsString(Count, TEXT("roll_id"), *OriginalId) ||
        !Revision(Count, TEXT("attacks"), Attacks) || Attacks > MAX_int32) { return {}; }
    return FResult{Choice.Index + 1, Choice.Index == 0 ? Original.First : Original.Second,
        static_cast<int32>(Face), static_cast<int32>(Total), static_cast<int32>(Attacks)};
}

template <int32 N>
static bool ReadEvents(const FString& Text, const FRange& Range, const FString& NextDigest,
    const TCHAR* (&Prefix)[N], FObject (&Payloads)[N], FObject& Next, bool bCharge, FObject* Opened = nullptr, FValues* Between = nullptr,
    bool bSave = false, const TCHAR* Tail = nullptr)
{
    FObject Root;
    FString Error;
    bool bMore = false, bResync = false;
    const FValues* Events = nullptr;
    if (NextDigest.IsEmpty() || !Parse(Text, Root, Error) ||
        !IsString(Root, TEXT("schema_version"), TEXT("event-delta-v6-viewer-identities")) ||
        !IsString(Root, TEXT("visibility_role"), TEXT("player")) ||
        !IsString(Root, TEXT("session_id"), *Range.Session) || !IsString(Root, TEXT("game_id"), *Range.Game) ||
        !IsString(Root, TEXT("supplied_cursor"), *Range.FromCursor) || !IsString(Root, TEXT("next_cursor"), *Range.ToCursor) ||
        !MatchesInteger(Root, TEXT("from_revision"), Range.FromRevision) ||
        !MatchesInteger(Root, TEXT("to_revision"), Range.ToRevision) ||
        !IsString(Root, TEXT("projection_state_hash"), *Range.ProjectionHash) ||
        !Boolean(Root, TEXT("has_more"), bMore) || bMore || !Boolean(Root, TEXT("resync_required"), bResync) || bResync ||
        !Null(Root, TEXT("command_id")) || !Null(Root, TEXT("resync_reason")) ||
        !Array(Root, TEXT("events"), Events) || Events->Num() < N + 1 || Events->Num() > 500 || (Opened && !bSave && !Tail && Events->Num() != N + 2) ||
        Events->Num() != Range.ToRevision - Range.FromRevision) { return false; }

    TSet<FString> Seen;
    for (int32 Index = 0; Index < Events->Num(); ++Index)
    {
        const auto& Value = (*Events)[Index];
        if (Value->Type != EJson::Object) { return false; }
        const auto Event = Value->AsObject();
        const auto Payload = Object(Event, TEXT("payload"));
        FString Id, Type;
        if (!Payload || !MatchesInteger(Event, TEXT("sequence_number"), Range.FromRevision + Index + 1) ||
            !String(Event, TEXT("event_id"), Id) || Id.TrimStartAndEnd().IsEmpty() || Seen.Contains(Id) || !String(Event, TEXT("event_type"), Type)) { return false; }
        Seen.Add(Id);
        if (Index < N)
        {
            if (!Exact(Type, Prefix[Index])) { return false; }
            Payloads[Index] = Payload;
        }
        else if (Opened && Index == Events->Num() - 1)
        {
            const TCHAR* Expected = Tail ? Tail : !bSave ? TEXT("fight_phase_start_faction_rule_requested") :
                IsString(Next, TEXT("decision_type"), TEXT("select_fight_activation"))
                    ? TEXT("fight_activation_selection_requested") : TEXT("fight_movement_requested");
            if (!Exact(Type, Expected)) { return false; }
            *Opened = Payload;
        }
        else if (Index == Events->Num() - (Opened ? 2 : 1))
        {
            Next = Payload;
            if (!Exact(Type, TEXT("decision_requested")) || !Exact(OfferDigest(Payload), NextDigest)) { return false; }
        }
        else if (Between) { Between->Add(Value); }
        else if (bCharge && (Type.StartsWith(TEXT("charge_"), ESearchCase::CaseSensitive) ||
            Exact(Type, TEXT("stratagem_window_declined")) || Exact(Type, TEXT("dice_rolled"))))
        { return false; }
        // Later attacks can also roll dice. Do not treat those as replacements.
        else if (Exact(Type, TEXT("decision_requested")) || Exact(Type, TEXT("decision_recorded")) ||
            Exact(Type, TEXT("dice_reroll_resolved")) || Exact(Type, TEXT("command_reroll_resolved")) ||
            Exact(Type, TEXT("ranged_attack_counts_gathered")) || Exact(Type, TEXT("command_points_spent")) ||
            Exact(Type, TEXT("stratagem_used"))) { return false; }
    }
    return true;
}

static bool MatchesDecline(const FRange& Range, const FChoice& Choice, const FObject& Record,
    const FObject& Declined, FLiveCoreRollOffer& Roll, int64& Round, FString& StateDigest,
    const FInitialRollKind& Kind = ChargeRollKind)
{
    const auto Request = Object(Record, TEXT("request"));
    const auto Result = Object(Record, TEXT("result"));
    const auto Context = Object(Object(Request, TEXT("payload")), TEXT("stratagem_context"));
    const auto Trigger = Object(Context, TEXT("trigger_payload"));
    FString Id, ResultId, Timing;
    const FValues* Options = nullptr;
    const bool bHit = &Kind == &FightHitKind;
    if (Choice.bSaveUse || Choice.bWoundUse || Choice.bFightUse || Choice.bHitDecline != bHit || Choice.bChargeDecline == bHit ||
        Choice.Index != INDEX_NONE || !Exact(Choice.OptionId, TEXT("decline_stratagem_window")) ||
        Choice.RequestDigest.IsEmpty() || !Exact(OfferDigest(Request), Choice.RequestDigest) ||
        !IsString(Request, TEXT("actor_id"), *Range.Viewer) || !IsString(Request, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !String(Request, TEXT("request_id"), Id) || !Array(Request, TEXT("options"), Options) || Options->Num() != 2 ||
        !IsString(Result, TEXT("request_id"), *Id) || !IsString(Result, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !IsString(Result, TEXT("actor_id"), *Range.Viewer) || !IsString(Result, TEXT("selected_option_id"), *Choice.OptionId) ||
        !String(Result, TEXT("result_id"), ResultId) || ResultId.TrimStartAndEnd().IsEmpty() ||
        !String(Context, TEXT("timing_window_id"), Timing) || !Revision(Context, TEXT("battle_round"), Round) || Round < 1 ||
        !ReadInitialDice(Kind, Trigger, Range.Viewer, Roll)) { return false; }
    for (const auto& Part : {Context, Declined})
    {
        if (!IsString(Part, TEXT("phase"), Kind.Phase) || !IsString(Part, TEXT("game_id"), *Range.Game) ||
            !MatchesInteger(Part, TEXT("battle_round"), Round) || !IsString(Part, TEXT("active_player_id"), *Range.Viewer) ||
            !IsString(Part, TEXT("player_id"), *Range.Viewer) || !IsString(Part, TEXT("timing_window_id"), *Timing) ||
            !IsString(Part, TEXT("trigger_kind"), TEXT("after_dice_roll"))) { return false; }
    }
    if (!IsString(Declined, TEXT("request_id"), *Id) || !IsString(Declined, TEXT("result_id"), *ResultId) ||
        !IsString(Declined, TEXT("decision_type"), TEXT("use_stratagem"))) { return false; }

    StateDigest = OfferDigest(Object(Trigger, TEXT("dice_roll_state")));
    for (const auto& Option : *Options)
    {
        if (Option->Type != EJson::Object) { return false; }
        if (IsString(Option->AsObject(), TEXT("option_id"), *Choice.OptionId))
        {
            const auto Payload = Object(Option->AsObject(), TEXT("payload"));
            return IsString(Payload, TEXT("submission_kind"), *Choice.OptionId) &&
                Exact(OfferDigest(Payload), OfferDigest(Object(Result, TEXT("payload"))));
        }
    }
    return false;
}

// The suspended phase contains a different player's earlier dice. Read only
// the new choice, roll and matching resolution from this viewer's command.
TOptional<FLiveCoreHeroicChargeRoll> ReadHeroicCharge(const FString& Text, const FRange& Range,
    const FChoice& Choice, const FString& NextDigest, bool bTargetOffer)
{
    using namespace HeroicCharge;
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("charging_unit_selected"), TEXT("dice_rolled"),
        TEXT("charge_roll_started"), TEXT("charge_roll_resolved"),
        bTargetOffer ? TEXT("charge_move_required") : TEXT("charge_no_move_possible")};
    const TCHAR* Tail = bTargetOffer ? TEXT("reaction_window_continued") : TEXT("battle_round_start_faction_rule_requested");
    FObject Rows[6], Next, Last;
    FValues Between;
    if (!Exact(Range.Viewer, A) || Choice.RequestDigest.IsEmpty() || !SafeId(Choice.HeroicTargetId) ||
        !SafeId(Choice.OptionId) || Exact(Choice.OptionId, Choice.HeroicTargetId) || Choice.Index != INDEX_NONE ||
        Choice.bChargeDecline || Choice.bSaveUse || Choice.bHitDecline || Choice.bFightUse || Choice.bWoundUse ||
        Range.FromRevision < 0 || Range.ToRevision < Range.FromRevision || Range.ToRevision - Range.FromRevision < 8 ||
        !ReadEvents(Text, Range, NextDigest, Prefix, Rows, Next, true, &Last, &Between, false, Tail)) { return {}; }
    const auto Request = Object(Rows[0], TEXT("request"));
    const auto Result = Object(Rows[0], TEXT("result"));
    const auto Option = OnlyObject(Request, TEXT("options"));
    const auto Body = Object(Option, TEXT("payload"));
    const auto Candidate = OnlyObject(Object(Body, TEXT("eligibility_context")), TEXT("target_candidates"));
    FString Id, ResultId, NextId, RollId;
    if (!Exact(OfferDigest(Request), Choice.RequestDigest) || !String(Request, TEXT("request_id"), Id) ||
        !IsString(Request, TEXT("actor_id"), A) || !IsString(Request, TEXT("decision_type"), Decision) ||
        !IsString(Option, TEXT("option_id"), *Choice.OptionId) ||
        !IsString(Candidate, TEXT("target_unit_instance_id"), *Choice.HeroicTargetId) ||
        !IsString(Result, TEXT("actor_id"), A) || !IsString(Result, TEXT("decision_type"), Decision) ||
        !IsString(Result, TEXT("request_id"), *Id) || !String(Result, TEXT("result_id"), ResultId) ||
        !SafeId(ResultId) || !IsString(Result, TEXT("selected_option_id"), *Choice.OptionId) ||
        !Exact(OfferDigest(Object(Result, TEXT("payload"))), OfferDigest(Body)) ||
        !IsString(Next, TEXT("actor_id"), A) || !String(Next, TEXT("request_id"), NextId) || Exact(Id, NextId) ||
        !IsString(Next, TEXT("decision_type"), bTargetOffer ? TEXT("select_charge_targets") : TEXT("select_faction_rule_battle_round_option")))
    { return {}; }

    const auto& Resolved = Rows[4];
    const auto Roll = Object(Resolved, TEXT("roll_result"));
    const auto SourceRequest = Object(Roll, TEXT("request"));
    const auto Dice = Object(Roll, TEXT("roll_state"));
    const auto Budget = Object(Roll, TEXT("movement_budget"));
    const auto Cap = Object(Budget, TEXT("roll_limit"));
    const auto Distances = Object(Roll, TEXT("reachable_target_distances_inches"));
    const TCHAR* Status = bTargetOffer ? TEXT("move_pending") : TEXT("no_move_possible");
    for (const auto& Link : {Rows[1], SourceRequest})
    {
        if (!IsString(Link, TEXT("game_id"), *Range.Game) || !MatchesInteger(Link, TEXT("battle_round"), 1) ||
            !IsString(Link, TEXT("unit_instance_id"), *Choice.OptionId) ||
            !IsString(Link, TEXT("source_decision_request_id"), *Id) ||
            !IsString(Link, TEXT("source_decision_result_id"), *ResultId)) { return {}; }
    }
    int64 Value = 0;
    bool bFlight = true, bMove = false;
    double Maximum = 0;
    if (!IsString(Rows[1], TEXT("phase"), TEXT("charge")) || !IsString(Rows[1], TEXT("active_player_id"), A) ||
        !String(SourceRequest, TEXT("request_id"), RollId) || !SafeId(RollId) || Exact(RollId, Id) || Exact(RollId, NextId) ||
        !IsString(SourceRequest, TEXT("player_id"), A) || !Boolean(SourceRequest, TEXT("take_to_the_skies"), bFlight) || bFlight ||
        !ExactStrings(SourceRequest, TEXT("roll_modifiers"), {}) || !ExactStrings(Dice, TEXT("rerolls"), {}) ||
        !IsString(Rows[2], TEXT("source"), TEXT("rng")) || !Exact(OfferDigest(Rows[2]), OfferDigest(Object(Dice, TEXT("original_result")))) ||
        !Exact(OfferDigest(SourceRequest), OfferDigest(Object(Rows[3], TEXT("charge_roll_request")))) ||
        !Exact(OfferDigest(Dice), OfferDigest(Object(Rows[3], TEXT("charge_roll_state")))) ||
        !Exact(OfferDigest(Resolved), OfferDigest(Rows[5])) || !IsString(Resolved, TEXT("phase"), TEXT("charge")) ||
        !IsString(Resolved, TEXT("phase_body_status"), Status) || !IsString(Resolved, TEXT("unit_instance_id"), *Choice.OptionId) ||
        !Boolean(Resolved, TEXT("charge_move_available"), bMove) || bMove != bTargetOffer ||
        !IsString(Roll, TEXT("status"), Status) || !Boolean(Roll, TEXT("move_available"), bMove) || bMove != bTargetOffer ||
        !ChargeDiceMatch(Roll, A) || !Revision(Roll, TEXT("value"), Value) || !ConsistentPairRoll(Roll, Value) ||
        !ExactStrings(Resolved, TEXT("charge_roll_modifiers"), {}) || !ExactStrings(Object(Roll, TEXT("modified_roll")), TEXT("modifiers"), {}) ||
        !ExactStrings(Budget, TEXT("distance_modifiers"), {}) || !IsString(Cap, TEXT("source_id"), Source) ||
        !MatchesInteger(Cap, TEXT("maximum"), 6) || !Number(Resolved, TEXT("maximum_distance_inches"), Maximum) || Maximum != Value ||
        !Exact(OfferDigest(Object(Budget, TEXT("modified_roll"))), OfferDigest(Object(Roll, TEXT("modified_roll")))) ||
        !Distances || !Exact(OfferDigest(Distances), OfferDigest(Object(Resolved, TEXT("reachable_target_distances_inches")))))
    { return {}; }
    const auto Context = Object(Next, TEXT("payload"));
    if (!IsString(Context, TEXT("game_id"), *Range.Game) || !MatchesInteger(Context, TEXT("battle_round"), bTargetOffer ? 1 : 2) ||
        !IsString(Context, TEXT("phase"), bTargetOffer ? TEXT("charge") : TEXT("command"))) { return {}; }
    if (bTargetOffer)
    {
        double Given, Gap;
        if (!Between.IsEmpty() || !IsString(Last, TEXT("next_request_id"), *NextId) ||
            !IsString(Last, TEXT("parent_phase"), TEXT("charge")) ||
            !IsString(Last, TEXT("parent_step"), TEXT("charge_phase_end_reactions")) ||
            !Exact(OfferDigest(Object(Last, TEXT("decision_record"))), OfferDigest(Rows[0])) ||
            !ExactStrings(Resolved, TEXT("reachable_target_unit_instance_ids"), {*Choice.HeroicTargetId}) ||
            Distances->Values.Num() != 1 || !Number(Distances, *Choice.HeroicTargetId, Gap) ||
            !Number(Candidate, TEXT("closest_distance_inches"), Given) || Gap != Given ||
            !IsString(Context, TEXT("unit_instance_id"), *Choice.OptionId) ||
            !Exact(OfferDigest(Roll), OfferDigest(Object(Context, TEXT("charge_roll")))) ||
            !Exact(OfferDigest(Budget), OfferDigest(Object(Context, TEXT("movement_budget")))) ||
            !Exact(OfferDigest(Distances), OfferDigest(Object(Context, TEXT("reachable_target_distances_inches"))))) { return {}; }
    }
    else
    {
        if (!Distances->Values.IsEmpty() || !ExactStrings(Resolved, TEXT("reachable_target_unit_instance_ids"), {}) ||
            Between.Num() < 4 || !IsString(Between[0]->AsObject(), TEXT("event_type"), TEXT("reaction_window_resolved")) ||
            !IsString(Between[1]->AsObject(), TEXT("event_type"), TEXT("reaction_parent_resumed")) ||
            !IsString(Between[2]->AsObject(), TEXT("event_type"), TEXT("interrupted_charge_completed")) ||
            !IsString(Last, TEXT("request_id"), *NextId) || !IsString(Last, TEXT("actor_id"), A) ||
            !IsString(Last, TEXT("game_id"), *Range.Game) || !MatchesInteger(Last, TEXT("battle_round"), 2) ||
            !IsString(Last, TEXT("decision_type"), TEXT("select_faction_rule_battle_round_option"))) { return {}; }
        const auto Reaction = Object(Between[0]->AsObject(), TEXT("payload"));
        const auto End = Object(Between[2]->AsObject(), TEXT("payload"));
        const auto ResolvedPhase = Object(End, TEXT("resolved_charge_phase"));
        const auto Interruption = Object(End, TEXT("source"));
        const auto Distance = OnlyObject(ResolvedPhase, TEXT("distance_states"));
        if (!Exact(OfferDigest(Reaction), OfferDigest(Object(Between[1]->AsObject(), TEXT("payload")))) ||
            !Exact(OfferDigest(Object(Reaction, TEXT("decision_record"))), OfferDigest(Rows[0])) ||
            !IsString(Interruption, TEXT("source_id"), Source) || !IsString(Interruption, TEXT("unit_instance_id"), *Choice.OptionId) ||
            !Exact(OfferDigest(Object(Interruption, TEXT("roll_limit"))), OfferDigest(Cap)) ||
            !IsString(ResolvedPhase, TEXT("active_player_id"), A) || !MatchesInteger(ResolvedPhase, TEXT("battle_round"), 1) ||
            !ExactStrings(ResolvedPhase, TEXT("selected_unit_ids"), {*Choice.OptionId}) ||
            !Exact(OfferDigest(Object(Distance, TEXT("roll_result"))), OfferDigest(Roll))) { return {}; }
        const auto Completed = Object(Between[3]->AsObject(), TEXT("payload"));
        if (!IsString(Between[3]->AsObject(), TEXT("event_type"), TEXT("charge_phase_completed")) ||
            !IsString(Completed, TEXT("game_id"), *Range.Game) || !IsString(Completed, TEXT("active_player_id"), B) ||
            !MatchesInteger(Completed, TEXT("battle_round"), 1) || !IsString(Completed, TEXT("phase"), TEXT("charge")) ||
            !IsString(Completed, TEXT("phase_body_status"), TEXT("charge_phase_complete"))) { return {}; }
        // Automatic end-of-turn events and the next round's pool are not Charge dice.
        for (int32 I = 4; I < Between.Num(); ++I)
        {
            FString Kind;
            const auto Row = Between[I]->AsObject();
            if (!String(Row, TEXT("event_type"), Kind) || Kind.StartsWith(TEXT("decision_")) ||
                Kind.StartsWith(TEXT("charge_")) || Kind.StartsWith(TEXT("charging_")) ||
                Kind.StartsWith(TEXT("interrupted_charge_")) || Kind.StartsWith(TEXT("reaction_")) ||
                Kind.StartsWith(TEXT("stratagem_")) || Exact(Kind, TEXT("command_points_spent")) ||
                (Kind.StartsWith(TEXT("dice_")) && (I + 1 != Between.Num() || !Exact(Kind, TEXT("dice_rolled")) ||
                    IsString(Object(Object(Row, TEXT("payload")), TEXT("spec")), TEXT("roll_type"), TEXT("charge_roll")))))
            { return {}; }
        }
    }
    const FValues* Faces = nullptr;
    if (!Array(Dice, TEXT("current_values"), Faces) || Faces->Num() != 2) { return {}; }
    return FLiveCoreHeroicChargeRoll{Choice.OptionId, static_cast<int32>((*Faces)[0]->AsNumber()),
        static_cast<int32>((*Faces)[1]->AsNumber()), static_cast<int32>(Value), bMove};
}

// This is a display-only annotation of a specific unmodified ground roll.
// A change of phase alone cannot tell us whether a Charge failed.
TOptional<FChargeResult> ReadChargeMiss(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("stratagem_window_declined"),
        TEXT("charge_roll_resolved"), TEXT("charge_no_move_possible"), TEXT("charge_phase_completed")};
    FObject Payloads[5], Next;
    if (!ReadEvents(Text, Range, NextDigest, Prefix, Payloads, Next, true)) { return {}; }
    FString NextPlayer, StateDigest;
    FLiveCoreRollOffer Roll;
    int64 Round = 0;
    if (!KnownPlayer(Range.Viewer) || !String(Next, TEXT("actor_id"), NextPlayer) ||
        !KnownPlayer(NextPlayer) || Exact(NextPlayer, Range.Viewer) ||
        !IsString(Next, TEXT("decision_type"), TEXT("select_movement_unit")) ||
        !MatchesDecline(Range, Choice, Payloads[0], Payloads[1], Roll, Round, StateDigest)) { return {}; }

    const auto& Completion = Payloads[4];
    if (!IsString(Completion, TEXT("game_id"), *Range.Game) ||
        !IsString(Completion, TEXT("active_player_id"), *Range.Viewer) ||
        !MatchesInteger(Completion, TEXT("battle_round"), Round) || !IsString(Completion, TEXT("phase"), TEXT("charge")) ||
        !IsString(Completion, TEXT("phase_body_status"), TEXT("charge_phase_complete")) ||
        !ExactStrings(Completion, TEXT("skipped_unit_ids"), {})) { return {}; }

    const auto& Resolved = Payloads[2];
    const auto Settled = Object(Resolved, TEXT("roll_result"));
    const auto Source = Object(Settled, TEXT("request"));
    const auto Modified = Object(Settled, TEXT("modified_roll"));
    const auto Budget = Object(Settled, TEXT("movement_budget"));
    bool bMove = true, bFlight = true;
    FString RequestId, SelectionRequest, SelectionResult;
    // The request alias and trigger's action alias are in different viewer namespaces.
    // Bind the original roll by its complete issued state and its player, unit and spec.
    if (!Exact(OfferDigest(Resolved), OfferDigest(Payloads[3])) || !IsString(Resolved, TEXT("phase"), TEXT("charge")) ||
        !IsString(Resolved, TEXT("phase_body_status"), TEXT("no_move_possible")) ||
        !IsString(Resolved, TEXT("unit_instance_id"), *Roll.UnitId) ||
        !Boolean(Resolved, TEXT("charge_move_available"), bMove) || bMove ||
        !ExactStrings(Resolved, TEXT("reachable_target_unit_instance_ids"), {}) ||
        !ExactStrings(Resolved, TEXT("charge_roll_modifiers"), {}) ||
        !IsString(Settled, TEXT("status"), TEXT("no_move_possible")) ||
        !Boolean(Settled, TEXT("move_available"), bMove) || bMove ||
        !IsString(Source, TEXT("unit_instance_id"), *Roll.UnitId) || !IsString(Source, TEXT("player_id"), *Range.Viewer) ||
        !IsString(Source, TEXT("game_id"), *Range.Game) || !MatchesInteger(Source, TEXT("battle_round"), Round) ||
        !String(Source, TEXT("request_id"), RequestId) || RequestId.TrimStartAndEnd().IsEmpty() ||
        !String(Source, TEXT("source_decision_request_id"), SelectionRequest) || SelectionRequest.TrimStartAndEnd().IsEmpty() ||
        !String(Source, TEXT("source_decision_result_id"), SelectionResult) || SelectionResult.TrimStartAndEnd().IsEmpty() ||
        !Boolean(Source, TEXT("take_to_the_skies"), bFlight) || bFlight || !ExactStrings(Source, TEXT("roll_modifiers"), {}) ||
        !Exact(OfferDigest(Object(Settled, TEXT("roll_state"))), StateDigest) || !ChargeDiceMatch(Settled, Range.Viewer) ||
        !SameChargeModifiers(Source, Modified) || !ExactStrings(Modified, TEXT("applied_modifier_ids"), {}) ||
        !MatchesInteger(Modified, TEXT("intrinsic_offset"), 0) || !MatchesInteger(Modified, TEXT("unbounded_value"), Roll.Total) ||
        !MatchesInteger(Modified, TEXT("modified_value"), Roll.Total) || !MatchesInteger(Modified, TEXT("final_value"), Roll.Total) ||
        !ExactStrings(Budget, TEXT("distance_modifiers"), {}) || !Null(Budget, TEXT("roll_limit")) ||
        !MatchesInteger(Settled, TEXT("value"), Roll.Total) ||
        !Exact(OfferDigest(Modified), OfferDigest(Object(Budget, TEXT("modified_roll"))))) { return {}; }
    for (const auto& Part : {Resolved, Settled})
    {
        const auto Distances = Object(Part, TEXT("reachable_target_distances_inches"));
        if (!Distances || !Distances->Values.IsEmpty()) { return {}; }
    }
    for (const auto& Part : {Resolved, Budget})
    {
        double Limit = 0;
        if (!Number(Part, TEXT("maximum_distance_inches"), Limit) || Limit != Roll.Total) { return {}; }
    }
    return FChargeResult{Roll.UnitId, {Roll.First, Roll.Second}, Roll.Total, bMove};
}

// Reuse the finite offer reader for the wire requests. The original projection
// already checked the interaction descriptor and both models for this viewer.
static TOptional<FLiveCoreFightStart> ShockSelection(const FRange& Range, const FChoice& Choice,
    const FObject& Record, const FObject& Selected, const FObject& Next, const FObject& Opened)
{
    const TCHAR* Kind = TEXT("select_faction_rule_fight_phase_start_option");
    const auto Request = Object(Record, TEXT("request"));
    const auto Result = Object(Record, TEXT("result"));
    const auto Context = Object(Request, TEXT("payload"));
    const auto ReadAbility = [&](const FObject& Wire, const FString& Actor, FString& Id) -> TOptional<FLiveCoreFightStart>
    {
        const FValues* Options = nullptr;
        if (!String(Wire, TEXT("request_id"), Id) || Id.TrimStartAndEnd().IsEmpty() ||
            !IsString(Wire, TEXT("decision_type"), Kind) || !IsString(Wire, TEXT("actor_id"), *Actor) ||
            !Array(Wire, TEXT("options"), Options) ||
            (Options->Num() != 2 && !(Options->Num() == 3 && Exact(Actor, Range.Viewer))) ||
            (*Options)[0]->Type != EJson::Object || (*Options)[1]->Type != EJson::Object) { return {}; }
        return FightAbility(Wire, *Options, Range.Game, Actor, Range.Viewer, 1);
    };

    FString RequestId, ResultId, RecordId, NextId;
    auto Offer = ReadAbility(Request, Range.Viewer, RequestId);
    const auto Reciprocal = ReadAbility(Next, TEXT("player-a"), NextId);
    if (!Offer || !Reciprocal) { return {}; }
    const bool bPair = !Offer->SecondTargetId.IsEmpty();
    if (bPair)
    {
        // The next source can be the other enemy when the chosen unit
        // has no matching ability of its own. Preserve the enemy set.
        const auto NextPayload = Object(Next, TEXT("payload"));
        FString Hash;
        if (!MatchesTerrorIds(*Reciprocal) || !Exact(Offer->Window, Reciprocal->Window) ||
            !ScoringAlias(NextId, TEXT("view-request-")) ||
            !String(Context, TEXT("rule_ir_hash"), Hash) || !IsString(NextPayload, TEXT("rule_ir_hash"), *Hash) ||
            !Exact(OfferDigest(Object(Context, TEXT("selection_clause"))),
                   OfferDigest(Object(NextPayload, TEXT("selection_clause"))))) { return {}; }
        if (Exact(Choice.OptionId, Offer->SecondSelectId))
        {
            Swap(Offer->SelectId, Offer->SecondSelectId);
            Swap(Offer->TargetId, Offer->SecondTargetId);
        }
    }
    if (!Exact(Offer->SelectId, Choice.OptionId) || Offer->Modifier != -1 ||
        !Exact(Offer->UnitId, Reciprocal->TargetId) ||
        (!Exact(Offer->TargetId, Reciprocal->UnitId) && !(bPair && Exact(Offer->SecondTargetId, Reciprocal->UnitId))) ||
        Exact(RequestId, NextId) || !Exact(OfferDigest(Request), Choice.RequestDigest) ||
        !String(Record, TEXT("record_id"), RecordId) || RecordId.TrimStartAndEnd().IsEmpty() || Record->Values.Num() != 3 ||
        !String(Result, TEXT("result_id"), ResultId) || ResultId.TrimStartAndEnd().IsEmpty() || Result->Values.Num() != 6 ||
        !IsString(Result, TEXT("decision_type"), Kind) || !IsString(Result, TEXT("actor_id"), *Range.Viewer) ||
        !IsString(Opened, TEXT("decision_type"), Kind) || !IsString(Opened, TEXT("actor_id"), TEXT("player-a")) ||
        !IsString(Opened, TEXT("request_id"), *NextId) || Opened->Values.Num() != 7) { return {}; }

    // Require the exact selected option's payload, including its effect and modifier.
    const FValues* Options = nullptr;
    if (!Array(Request, TEXT("options"), Options)) { return {}; }
    TSharedPtr<FJsonObject> Option;
    for (const auto& Row : *Options)
    {
        if (IsString(Row->AsObject(), TEXT("option_id"), *Choice.OptionId)) { Option = Row->AsObject(); }
    }
    const auto Payload = Object(Option, TEXT("payload"));
    bool bUsed = false;
    if (!IsString(Option, TEXT("option_id"), *Choice.OptionId) ||
        !Boolean(Payload, TEXT("use_ability"), bUsed) || !bUsed ||
        !Exact(OfferDigest(Payload), OfferDigest(Object(Result, TEXT("payload")))) ||
        !Boolean(Selected, TEXT("use_ability"), bUsed) || !bUsed || Selected->Values.Num() != 18 ||
        !IsString(Selected, TEXT("result_id"), *ResultId) || !IsString(Selected, TEXT("player_id"), *Range.Viewer) ||
        !IsString(Selected, TEXT("target_unit_instance_id"), *Offer->TargetId) ||
        !Null(Selected, TEXT("source_model_instance_id")) || !Null(Selected, TEXT("attack_sequence_id"))) { return {}; }
    for (const auto& Row : {Result, Selected})
    {
        if (!IsString(Row, TEXT("request_id"), *RequestId) || !IsString(Row, TEXT("selected_option_id"), *Choice.OptionId))
        { return {}; }
    }
    for (const auto& Row : {Opened, Selected})
    {
        if (!IsString(Row, TEXT("game_id"), *Range.Game) || !MatchesInteger(Row, TEXT("battle_round"), 1) ||
            !IsString(Row, TEXT("active_player_id"), *Range.Viewer) || !IsString(Row, TEXT("phase"), TEXT("fight")))
        { return {}; }
    }
    for (const TCHAR* Key : {TEXT("hook_id"), TEXT("catalog_record_id"), TEXT("source_rule_id"),
        TEXT("source_unit_instance_id"), TEXT("selection_clause_id")})
    {
        FString Value;
        if (!String(Context, Key, Value) || !IsString(Selected, Key, *Value)) { return {}; }
    }
    return Offer;
}

// The three stages repeat Core's complete selected-target context. Bind each
// echo to the original decision and require both final copies to agree.
static bool ShockContext(const FObject& Record, const FObject& Asked, const FObject& Applied,
    const FObject& Resolved, const FObject& Catalog, const FObject& Selected)
{
    const auto Request = Object(Record, TEXT("request"));
    const auto Result = Object(Record, TEXT("result"));
    const auto Payload = Object(Result, TEXT("payload"));
    const auto Effect = OnlyObject(Payload, TEXT("generic_rule_effect_records"));
    const auto Test = Object(Asked, TEXT("battle_shock_test_request"));
    const FString Resolution = OfferDigest(Resolved);
    FString Clause;
    if (!Test || !String(Effect, TEXT("effect_clause_id"), Clause) ||
        !Exact(Resolution, OfferDigest(Catalog)) || !Exact(Resolution, OfferDigest(OnlyObject(Selected, TEXT("persisting_effects")))) ||
        !Exact(OfferDigest(Test), OfferDigest(Object(Applied, TEXT("battle_shock_test_request")))) ||
        !ExactStrings(Applied, TEXT("phase_start_battle_shocked_unit_ids"), {}) ||
        Asked->Values.Num() != 25 || Applied->Values.Num() != 27 || Resolved->Values.Num() != 28) { return false; }

    const FString RequestHash = OfferDigest(Request), ResultHash = OfferDigest(Result);
    const FString PayloadHash = OfferDigest(Payload), EffectHash = OfferDigest(Object(Effect, TEXT("effect_payload")));
    for (const auto& Row : {Asked, Applied, Resolved})
    {
        for (const TCHAR* Key : {TEXT("game_id"), TEXT("phase"), TEXT("active_player_id"), TEXT("hook_id"),
            TEXT("catalog_record_id"), TEXT("source_rule_id"), TEXT("source_unit_instance_id"),
            TEXT("selection_clause_id"), TEXT("target_unit_instance_id")})
        {
            FString Value;
            if (!String(Selected, Key, Value) || !IsString(Row, Key, *Value)) { return false; }
        }
        FString Target;
        if (!MatchesInteger(Row, TEXT("battle_round"), 1) ||
            !IsString(Row, TEXT("source_kind"), TEXT("catalog_selected_target_effect")) ||
            !IsString(Row, TEXT("effect_clause_id"), *Clause) || !MatchesInteger(Row, TEXT("effect_index"), 0) ||
            !String(Row, TEXT("target_unit_instance_id"), Target) || !IsString(Row, TEXT("selected_target_unit_instance_id"), *Target) ||
            !IsString(Row, TEXT("target_player_id"), TEXT("player-a")) ||
            !IsString(Row, TEXT("target_identity_resolution"), TEXT("unchanged")) ||
            !Exact(OfferDigest(Object(Row, TEXT("effect_payload"))), EffectHash) ||
            !Exact(OfferDigest(Object(Row, TEXT("selected_target_decision_request"))), RequestHash) ||
            !Exact(OfferDigest(Object(Row, TEXT("selected_target_decision_result"))), ResultHash) ||
            !Exact(OfferDigest(Object(Row, TEXT("selected_target_payload"))), PayloadHash) ||
            !IsString(Row, TEXT("selected_target_final_event_type"), TEXT("catalog_selected_target_effect_selected")) ||
            !ExactStrings(Row, TEXT("selected_target_recorded_effects_before_battle_shock"), {}) ||
            !ExactStrings(Row, TEXT("selected_target_remaining_effect_records_after_battle_shock"), {}) ||
            !MatchesInteger(Row, TEXT("selected_target_remaining_effect_start_index"), 1)) { return false; }
    }
    return true;
}

static bool ShockDice(const FObject& Test, const FObject& Dice, const FObject& Result,
    const FString& Target, int32 (&Faces)[2], int64& RawTotal)
{
    const auto Spec = Object(Test, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    const auto State = Object(Result, TEXT("roll_state"));
    const auto Raw = Object(Object(Result, TEXT("modified_roll")), TEXT("unmodified"));
    FString RollId;
    const FValues* Values = nullptr;
    if (!IsString(Spec, TEXT("actor_id"), *Target) || !IsString(Spec, TEXT("roll_type"), TEXT("battle_shock_roll")) ||
        !IsString(Spec, TEXT("reason"), *(TEXT("Battle-shock test for ") + Target)) ||
        !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) || Spec->Values.Num() != 5 ||
        !MatchesInteger(Expression, TEXT("quantity"), 2) || !MatchesInteger(Expression, TEXT("sides"), 6) ||
        !MatchesInteger(Expression, TEXT("modifier"), 0) || Expression->Values.Num() != 3 ||
        !Exact(OfferDigest(Spec), OfferDigest(Object(Dice, TEXT("spec")))) ||
        !String(Dice, TEXT("roll_id"), RollId) || RollId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Dice, TEXT("source"), TEXT("rng")) || !Revision(Dice, TEXT("total"), RawTotal) ||
        !Array(Dice, TEXT("values"), Values) || Values->Num() != 2 || Dice->Values.Num() != 5) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        E01::FReadError Error;
        int64 Face = 0;
        if (!E01::ReadExactRevision((*Values)[Index], Face, Error) || Face < 1 || Face > 6) { return false; }
        Faces[Index] = static_cast<int32>(Face);
    }
    return RawTotal == Faces[0] + Faces[1] && Exact(OfferDigest(Object(State, TEXT("original_result"))), OfferDigest(Dice)) &&
        Numbers(State, TEXT("current_values"), {Faces[0], Faces[1]}) && MatchesInteger(State, TEXT("current_total"), RawTotal) &&
        ExactStrings(State, TEXT("rerolls"), {}) && Null(State, TEXT("result_override")) && State->Values.Num() == 5 &&
        IsString(Raw, TEXT("roll_id"), *RollId) && IsString(Raw, TEXT("roll_type"), TEXT("battle_shock_roll")) &&
        MatchesInteger(Raw, TEXT("value"), RawTotal) && Numbers(Raw, TEXT("component_values"), {Faces[0], Faces[1]}) &&
        Null(Raw, TEXT("result_override")) && Raw->Values.Num() == 5;
}

TOptional<FShockResult> ReadShock(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("battle_shock_test_requested"), TEXT("dice_rolled"),
        TEXT("battle_shock_modifier_applications_recorded"), TEXT("battle_shock_test_resolved"),
        TEXT("catalog_selected_target_battle_shock_resolved"), TEXT("catalog_selected_target_effect_selected")};
    FObject Rows[7], Next, Opened;
    if (Choice.bSaveUse || Choice.bWoundUse || Choice.bHitDecline || !Choice.bFightUse || Choice.bChargeDecline || Choice.Index != INDEX_NONE || !Exact(Range.Viewer, TEXT("player-b")) ||
        Choice.RequestDigest.IsEmpty() || !ReadEvents(Text, Range, NextDigest, Prefix, Rows, Next, false, &Opened)) { return {}; }
    const auto& [Record, Asked, Dice, Applied, Resolved, Catalog, Selected] = Rows;
    const auto Offer = ShockSelection(Range, Choice, Record, Selected, Next, Opened);
    if (!Offer || !ShockContext(Record, Asked, Applied, Resolved, Catalog, Selected)) { return {}; }

    const auto Test = Object(Asked, TEXT("battle_shock_test_request"));
    const auto Strength = Object(Test, TEXT("below_half_strength_context"));
    const auto Result = Object(Resolved, TEXT("battle_shock_result"));
    const auto Modified = Object(Result, TEXT("modified_roll"));
    const auto Application = OnlyObject(Applied, TEXT("battle_shock_modifier_applications"));
    const auto Modifier = OnlyObject(Application, TEXT("modifiers"));
    FString TestId, ResultId, Rule, ModifierId;
    int64 Wounds = 0, Leadership = 0, RawTotal = 0, Total = 0;
    FShockResult Out;
    Out.UnitId = Offer->TargetId;
    if (!String(Test, TEXT("request_id"), TestId) || TestId.TrimStartAndEnd().IsEmpty() ||
        IsString(Selected, TEXT("request_id"), *TestId) || IsString(Next, TEXT("request_id"), *TestId) ||
        !IsString(Test, TEXT("game_id"), *Range.Game) || !MatchesInteger(Test, TEXT("battle_round"), 1) ||
        !IsString(Test, TEXT("player_id"), TEXT("player-a")) || !IsString(Test, TEXT("unit_instance_id"), *Out.UnitId) ||
        !IsString(Test, TEXT("reason"), TEXT("forced_by_army_rule")) || Test->Values.Num() != 9 ||
        !Revision(Test, TEXT("leadership_target"), Leadership) || Leadership < 1 || Leadership > MAX_int32 ||
        !String(Result, TEXT("result_id"), ResultId) || ResultId.TrimStartAndEnd().IsEmpty() ||
        IsString(Selected, TEXT("result_id"), *ResultId) || Result->Values.Num() != 7 ||
        !Exact(OfferDigest(Test), OfferDigest(Object(Result, TEXT("request")))) ||
        !MatchesInteger(Result, TEXT("leadership_target"), Leadership) ||
        !ShockDice(Test, Dice, Result, Out.UnitId, Out.Values, RawTotal)) { return {}; }

    // Scope the annotation to the single intact target reported by Core.
    if (!IsString(Strength, TEXT("player_id"), TEXT("player-a")) || !IsString(Strength, TEXT("unit_instance_id"), *Out.UnitId) ||
        !MatchesInteger(Strength, TEXT("starting_model_count"), 1) || !MatchesInteger(Strength, TEXT("current_model_count"), 1) ||
        !Revision(Strength, TEXT("single_model_starting_wounds"), Wounds) || Wounds < 1 ||
        !MatchesInteger(Strength, TEXT("single_model_wounds_remaining"), Wounds) || Strength->Values.Num() != 9) { return {}; }
    for (const TCHAR* Key : {TEXT("is_below_starting_strength"), TEXT("is_at_half_strength"), TEXT("is_below_half_strength")})
    {
        bool bFlag = false;
        if (!Boolean(Strength, Key, bFlag) || bFlag) { return {}; }
    }

    // Cross-check the trace, then copy Core's final total and pass flag.
    bool bAuto = false;
    if (!String(Selected, TEXT("source_rule_id"), Rule) ||
        !IsString(Application, TEXT("hook_id"), TEXT("catalog-ir:selected-target-battle-shock-roll")) ||
        !IsString(Application, TEXT("source_id"), *Rule) || Application->Values.Num() != 3 ||
        !String(Modifier, TEXT("modifier_id"), ModifierId) || ModifierId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Modifier, TEXT("source_id"), *Rule) || !IsString(Modifier, TEXT("operation"), TEXT("add")) ||
        !IsMinusOne(Modifier, TEXT("operand")) || !MatchesInteger(Modifier, TEXT("priority"), 0) || Modifier->Values.Num() != 5 ||
        !Exact(OfferDigest(Modifier), OfferDigest(OnlyObject(Modified, TEXT("modifiers")))) ||
        !ExactStrings(Modified, TEXT("applied_modifier_ids"), {*ModifierId}) || !MatchesInteger(Modified, TEXT("intrinsic_offset"), 0) ||
        !Revision(Result, TEXT("total"), Total) || Total != RawTotal + Offer->Modifier || Modified->Values.Num() != 7 ||
        !MatchesInteger(Modified, TEXT("unbounded_value"), Total) || !MatchesInteger(Modified, TEXT("modified_value"), Total) ||
        !MatchesInteger(Modified, TEXT("final_value"), Total) || !Boolean(Resolved, TEXT("auto_passed"), bAuto) || bAuto ||
        !ExactStrings(Resolved, TEXT("cleared_battle_shocked_unit_ids"), {}) ||
        !Boolean(Result, TEXT("passed"), Out.bPassed) || Out.bPassed != (Total >= Leadership) ||
        !IsString(Resolved, TEXT("state_update"), Out.bPassed ? TEXT("not_required") : TEXT("recorded_battle_shocked"))) { return {}; }
    Out.Modifier = Offer->Modifier;
    Out.Total = static_cast<int32>(Total);
    Out.Leadership = static_cast<int32>(Leadership);
    return Out;
}

// The first Wound offer follows a batch of Core-issued dice. Its own trigger
// must be the first event in that batch. The other dice are never shown.
static bool MatchesWoundBatch(const FValues& Between, int32 Start, const FObject& Initial,
    const FString& Anchor, const FString& PreviousRoll, const FString& Viewer,
    const FString& ReasonPrefix, int32 LastAttack)
{
    if (Start >= Between.Num()) { return false; }
    TSet<FString> Seen;
    Seen.Add(PreviousRoll);
    int32 PriorAttack = 0;
    for (int32 Index = Start; Index < Between.Num(); ++Index)
    {
        const auto Event = Between[Index]->AsObject();
        const auto Roll = Object(Event, TEXT("payload"));
        const auto Spec = Object(Roll, TEXT("spec"));
        const auto Expression = Object(Spec, TEXT("expression"));
        FString Id, Reason;
        int64 Face = 0;
        if (!IsString(Event, TEXT("event_type"), TEXT("dice_rolled")) ||
            (Index == Start && (!IsString(Event, TEXT("event_id"), *Anchor) ||
                !Exact(OfferDigest(Roll), OfferDigest(Initial)))) ||
            !String(Roll, TEXT("roll_id"), Id) || !SafeId(Id) || Seen.Contains(Id) ||
            !IsString(Roll, TEXT("source"), TEXT("rng")) || !IsString(Spec, TEXT("actor_id"), *Viewer) ||
            !IsString(Spec, TEXT("roll_type"), FightWoundKind.RollType) ||
            !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) ||
            !MatchesInteger(Expression, TEXT("quantity"), 1) || !MatchesInteger(Expression, TEXT("sides"), 6) ||
            !MatchesInteger(Expression, TEXT("modifier"), 0) ||
            !Revision(Roll, TEXT("total"), Face) || Face < 1 || Face > 6 || !Numbers(Roll, TEXT("values"), {Face}) ||
            !String(Spec, TEXT("reason"), Reason) || Reason.Len() != ReasonPrefix.Len() + 3) { return false; }
        // Gaps are possible. Never infer the number of Hits from these indices.
        const int32 Attack = FCString::Atoi(*Reason.Right(3));
        if (Attack <= PriorAttack || Attack > LastAttack ||
            !Exact(Reason, ReasonPrefix + FString::Printf(TEXT("%03d"), Attack))) { return false; }
        PriorAttack = Attack;
        Seen.Add(Id);
    }
    return true;
}

// Only after both projections qualified as ordinary Fight roll opportunities.
// A declined re-roll is not evidence of success. Require the actual Hit step.
TOptional<FHitResult> ReadHit(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("stratagem_window_declined"), TEXT("attack_sequence_step")};
    FObject Rows[3], Next;
    FValues Between;
    FLiveCoreRollOffer Before, After;
    int64 Round = 0;
    FString StateDigest;
    if (!Exact(Range.Viewer, TEXT("player-b")) || Range.FromRevision < 0 || Range.ToRevision < Range.FromRevision ||
        Range.ToRevision - Range.FromRevision < 4 || Range.ToRevision - Range.FromRevision > 500 ||
        !ReadEvents(Text, Range, NextDigest, Prefix, Rows, Next, false, nullptr, &Between) ||
        !MatchesDecline(Range, Choice, Rows[0], Rows[1], Before, Round, StateDigest, FightHitKind) ||
        Round != 1 || StateDigest.IsEmpty()) { return {}; }

    const auto& Step = Rows[2];
    const auto Hit = Object(Step, TEXT("payload"));
    const auto State = Object(Hit, TEXT("roll_state"));
    const auto Original = Object(State, TEXT("original_result"));
    FString Sequence, Context, Weapon, RollId;
    bool bSkipped = false, bPsychic = false;
    int64 AttackIndex = 0;
    FHitResult Out;
    Out.Face = Before.First;
    if (!IsString(Step, TEXT("step"), TEXT("hit")) || !MatchesInteger(Step, TEXT("pool_index"), 0) ||
        !Revision(Step, TEXT("attack_index"), AttackIndex) || AttackIndex > 998 ||
        !String(Step, TEXT("sequence_id"), Sequence) || !SafeId(Sequence) ||
        !String(Step, TEXT("attack_context_id"), Context) || !SafeId(Context) ||
        !String(Hit, TEXT("weapon_profile_id"), Weapon) || !SafeId(Weapon) ||
        !Boolean(Hit, TEXT("skipped"), bSkipped) || bSkipped ||
        !Boolean(Hit, TEXT("is_psychic_attack"), bPsychic) || bPsychic ||
        !ExactStrings(Hit, TEXT("selected_weapon_ability_ids"), {}) ||
        !Exact(OfferDigest(State), StateDigest) || !String(Original, TEXT("roll_id"), RollId) || !SafeId(RollId) ||
        !IsString(Original, TEXT("source"), TEXT("rng")) || !MatchesInteger(Hit, TEXT("unmodified_roll"), Out.Face) ||
        !Boolean(Hit, TEXT("successful"), Out.bSuccessful) || !Boolean(Hit, TEXT("critical"), Out.bCritical) ||
        (Out.bCritical && !Out.bSuccessful)) { return {}; }

    // Core 49.3 embeds the weapon and attack context in the dice spec. Treat
    // format drift as unsupported. Do not derive a result from the reason.
    const int32 Attack = static_cast<int32>(AttackIndex) + 1;
    const FString Pool = Sequence + TEXT(":pool-001:attack-");
    const FString HitPrefix = TEXT("Hit roll for ") + Weapon + TEXT(" attack ");
    if (!Exact(Context, Pool + FString::Printf(TEXT("%03d"), Attack)) ||
        !IsString(Object(Original, TEXT("spec")), TEXT("reason"), *(HitPrefix + Context))) { return {}; }
    if (Out.bCritical)
    {
        if (Between.IsEmpty()) { return {}; }
        const auto Event = Between[0]->AsObject();
        const auto Critical = Object(Event, TEXT("payload"));
        if (!IsString(Event, TEXT("event_type"), TEXT("attack_sequence_step")) ||
            !IsString(Critical, TEXT("step"), TEXT("critical_hit")) ||
            !IsString(Critical, TEXT("sequence_id"), *Sequence) || !IsString(Critical, TEXT("attack_context_id"), *Context) ||
            !MatchesInteger(Critical, TEXT("attack_index"), AttackIndex) || !MatchesInteger(Critical, TEXT("pool_index"), 0) ||
            !Exact(OfferDigest(Object(Critical, TEXT("payload"))), OfferDigest(Hit))) { return {}; }
    }

    const auto NextPayload = Object(Next, TEXT("payload"));
    const auto Window = Object(NextPayload, TEXT("opportunity_window"));
    const auto Timing = Object(Window, TEXT("timing_window"));
    const auto NextContext = Object(NextPayload, TEXT("stratagem_context"));
    const auto Trigger = Object(NextContext, TEXT("trigger_payload"));
    const auto Initial = Object(Object(Trigger, TEXT("dice_roll_state")), TEXT("original_result"));
    const bool bWound = IsString(Trigger, TEXT("roll_type"), FightWoundKind.RollType);
    FString RequestId, WindowId, NextRoll, Anchor;
    if (!IsString(Next, TEXT("actor_id"), *Range.Viewer) || !IsString(Next, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !String(Next, TEXT("request_id"), RequestId) || !SafeId(RequestId) || IsString(Rows[1], TEXT("request_id"), *RequestId) ||
        !String(NextContext, TEXT("timing_window_id"), WindowId) || !SafeId(WindowId) ||
        IsString(Rows[1], TEXT("timing_window_id"), *WindowId) || !IsString(Window, TEXT("window_id"), *WindowId) ||
        !IsString(Timing, TEXT("window_id"), *WindowId) || !String(Timing, TEXT("trigger_event_id"), Anchor) ||
        Anchor.TrimStartAndEnd().IsEmpty() || !ExactStrings(Window, TEXT("anchor_event_ids"), {*Anchor}) ||
        !IsString(NextContext, TEXT("phase"), TEXT("fight")) || !IsString(NextContext, TEXT("game_id"), *Range.Game) ||
        !IsString(NextContext, TEXT("trigger_kind"), TEXT("after_dice_roll")) ||
        !MatchesInteger(NextContext, TEXT("battle_round"), Round) || !IsString(NextContext, TEXT("player_id"), *Range.Viewer) ||
        !IsString(NextContext, TEXT("active_player_id"), *Range.Viewer) ||
        !ReadInitialDice(bWound ? FightWoundKind : FightHitKind, Trigger, Range.Viewer, After) ||
        !Exact(After.UnitId, Before.UnitId) || !String(Trigger, TEXT("roll_id"), NextRoll) || !SafeId(NextRoll) ||
        Exact(NextRoll, RollId) || !IsString(Initial, TEXT("source"), TEXT("rng"))) { return {}; }

    const int32 Start = Out.bCritical ? 1 : 0;
    if (bWound)
    {
        const FString WoundPrefix = TEXT("Wound roll for ") + Weapon + TEXT(" attack ") + Pool;
        if (!MatchesWoundBatch(Between, Start, Initial, Anchor, RollId, Range.Viewer, WoundPrefix, Attack)) { return {}; }
    }
    else if (Between.Num() != Start || Attack == 999 ||
        !IsString(Object(Initial, TEXT("spec")), TEXT("reason"), *(HitPrefix + Pool + FString::Printf(TEXT("%03d"), Attack + 1))))
    { return {}; }
    return Out;
}

// Match only the live pair of public Fight windows. B remains active while
// A is offered the first grouped save. Never expose A's choices in B's HUD.
static bool FightRollWindow(const FRange& Range, const FObject& Request, const FInitialRollKind& Kind,
    const FString& Actor, FLiveCoreRollOffer& Roll)
{
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto Window = Object(Payload, TEXT("opportunity_window"));
    const auto Timing = Object(Window, TEXT("timing_window"));
    const FValues* Options = nullptr;
    FString Fingerprint, WindowId, RequestId;
    bool bFinite = false;
    if (!IsString(Request, TEXT("decision_type"), TEXT("use_stratagem")) || !IsString(Request, TEXT("actor_id"), *Actor) ||
        !String(Request, TEXT("request_id"), RequestId) || !SafeId(RequestId) ||
        !Array(Request, TEXT("options"), Options) || Options->Num() != 2 ||
        (*Options)[0]->Type != EJson::Object || (*Options)[1]->Type != EJson::Object ||
        !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite ||
        !IsString(Payload, TEXT("submission_family"), TEXT("opportunity_window")) ||
        !String(Payload, TEXT("legal_action_fingerprint"), Fingerprint) || Fingerprint.TrimStartAndEnd().IsEmpty() ||
        !String(Payload, TEXT("opportunity_window_id"), WindowId) || !SafeId(WindowId) ||
        !IsString(Context, TEXT("trigger_kind"), TEXT("after_dice_roll")) || !IsString(Context, TEXT("player_id"), *Actor) ||
        !IsString(Context, TEXT("timing_window_id"), *WindowId) || !IsString(Timing, TEXT("window_id"), *WindowId) ||
        !IsString(Window, TEXT("window_id"), *WindowId) || !IsString(Window, TEXT("acting_player_id"), TEXT("player-b")) ||
        !IsString(Window, TEXT("default_action_id"), TEXT("decline_stratagem_window")) ||
        !ExactStrings(Window, TEXT("eligible_player_ids"), {*Actor})) { return false; }
    for (const auto& Part : {Context, Timing})
    {
        if (!IsString(Part, TEXT("game_id"), *Range.Game) || !IsString(Part, TEXT("phase"), TEXT("fight")) ||
            !MatchesInteger(Part, TEXT("battle_round"), 1) || !IsString(Part, TEXT("active_player_id"), TEXT("player-b")))
        { return false; }
    }
    return ReadInitialDice(Kind, Object(Context, TEXT("trigger_payload")), Actor, Roll) &&
        RerollChoices(Kind, *Options, Context, Window, WindowId, Fingerprint, Actor, Roll);
}

static bool PaidFightUse(const FRange& Range, const FChoice& Choice, const FObject& Record,
    const FObject& Spent, const FObject& Use, const FLiveCoreRollOffer& Offer)
{
    const auto Request = Object(Record, TEXT("request"));
    const auto Result = Object(Record, TEXT("result"));
    const auto Payload = Object(Result, TEXT("payload"));
    const auto Definition = Object(Object(Payload, TEXT("catalog_record")), TEXT("definition"));
    const auto Transaction = Object(Spent, TEXT("transaction"));
    const FValues* Options = nullptr;
    FString RequestId, ResultId, WindowId, UseId, TransactionId, Source;
    bool bResolved = false, bExempt = false;
    if (!Exact(Offer.RerollOption, Choice.OptionId) || Offer.Cost != 1 ||
        !Array(Request, TEXT("options"), Options) || Options->Num() != 2 ||
        !String(Request, TEXT("request_id"), RequestId) || !IsString(Result, TEXT("request_id"), *RequestId) ||
        !IsString(Result, TEXT("actor_id"), *Range.Viewer) || !IsString(Result, TEXT("decision_type"), TEXT("use_stratagem")) ||
        !String(Result, TEXT("result_id"), ResultId) || !SafeId(ResultId) ||
        !IsString(Result, TEXT("selected_option_id"), *Choice.OptionId) ||
        !String(Object(Request, TEXT("payload")), TEXT("opportunity_window_id"), WindowId) ||
        !String(Definition, TEXT("source_id"), Source) || Source.TrimStartAndEnd().IsEmpty() ||
        !IsString(Use, TEXT("source_id"), *Source) || !IsString(Use, TEXT("request_id"), *RequestId) ||
        !IsString(Use, TEXT("result_id"), *ResultId) || !IsString(Use, TEXT("selected_option_id"), *Choice.OptionId) ||
        !IsString(Use, TEXT("timing_window_id"), *WindowId) || !IsString(Use, TEXT("active_player_id"), TEXT("player-b")) ||
        !IsString(Use, TEXT("phase"), TEXT("fight")) || !IsString(Use, TEXT("stratagem_id"), TEXT("command-reroll")) ||
        !IsString(Use, TEXT("handler_id"), TEXT("core:command-reroll")) ||
        !Boolean(Use, TEXT("effects_resolved"), bResolved) || !bResolved || !Null(Use, TEXT("unresolved_reason")) ||
        !Null(Use, TEXT("effect_selection")) || !Null(Use, TEXT("effect_payload")) ||
        !ExactStrings(Use, TEXT("affected_unit_instance_ids"), {*Offer.UnitId}) ||
        !ExactStrings(Use, TEXT("targeted_unit_instance_ids"), {*Offer.UnitId}) ||
        !Exact(OfferDigest(Object(Use, TEXT("target_binding"))), OfferDigest(Object(Payload, TEXT("target_binding")))) ||
        !String(Use, TEXT("use_id"), UseId) || !SafeId(UseId) || !MatchesInteger(Use, TEXT("command_point_cost"), Offer.Cost) ||
        !ExactStrings(Use, TEXT("command_point_modifier_ids"), {}) || !ExactStrings(Use, TEXT("command_point_modifier_source_ids"), {}) ||
        !String(Use, TEXT("command_point_transaction_id"), TransactionId) || !SafeId(TransactionId) ||
        !IsString(Spent, TEXT("status"), TEXT("applied")) || !Null(Spent, TEXT("insufficient_reason")) ||
        !MatchesInteger(Spent, TEXT("requested_amount"), Offer.Cost) || !MatchesInteger(Spent, TEXT("applied_amount"), Offer.Cost) ||
        !IsString(Transaction, TEXT("transaction_id"), *TransactionId) || !IsMinusOne(Transaction, TEXT("amount")) ||
        !Boolean(Transaction, TEXT("cap_exempt"), bExempt) || bExempt) { return false; }
    for (const auto& Part : {Use, Spent, Transaction})
    {
        if (!IsString(Part, TEXT("player_id"), *Range.Viewer) || !MatchesInteger(Part, TEXT("battle_round"), 1)) { return false; }
    }
    for (const auto& Part : {Spent, Transaction})
    {
        if (!IsString(Part, TEXT("source_kind"), TEXT("stratagem_spend")) || !IsString(Part, TEXT("source_id"), *UseId))
        { return false; }
    }
    // Check the complete submitted action, including the original window's price.
    for (const auto& Option : *Options)
    {
        if (IsString(Option->AsObject(), TEXT("option_id"), *Choice.OptionId))
        { return Exact(OfferDigest(Object(Option->AsObject(), TEXT("payload"))), OfferDigest(Payload)); }
    }
    return false;
}

static bool WoundDie(const FObject& Roll, const TCHAR* Kind, const FString& Actor,
    const FString& Reason, int32& Face, TSet<FString>& Seen, int32 Modifier = 0)
{
    const auto Spec = Object(Roll, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    FString Id;
    int64 Total = 0;
    if (!String(Roll, TEXT("roll_id"), Id) || !SafeId(Id) || Seen.Contains(Id) ||
        !IsString(Roll, TEXT("source"), TEXT("rng")) || !IsString(Spec, TEXT("actor_id"), *Actor) ||
        !IsString(Spec, TEXT("roll_type"), Kind) || !IsString(Spec, TEXT("reason"), *Reason) ||
        !ExactStrings(Spec, TEXT("reroll_forbidden_rule_ids"), {}) || !MatchesInteger(Expression, TEXT("quantity"), 1) ||
        !MatchesInteger(Expression, TEXT("sides"), 6) || !MatchesInteger(Expression, TEXT("modifier"), Modifier) ||
        !Revision(Roll, TEXT("total"), Total) || Total - Modifier < 1 || Total - Modifier > 6 ||
        !Numbers(Roll, TEXT("values"), {Total - Modifier})) { return false; }
    Seen.Add(Id);
    Face = static_cast<int32>(Total - Modifier);
    return true;
}

// A single D6 has no second user command. Core records its own die-selection
// result inside command_reroll_resolved. Bind that result separately.
static bool FightReplacement(const FRange& Range, const FObject& Request, const FObject& Use, const FObject& Die,
    const FObject& Updated, const FObject& Command, const FInitialRollKind& Kind,
    int32 OriginalFace, int32& Replacement, TSet<FString>& Seen)
{
    const auto Context = Object(Object(Request, TEXT("payload")), TEXT("stratagem_context"));
    const auto Original = Object(Object(Context, TEXT("trigger_payload")), TEXT("dice_roll_state"));
    const auto Initial = Object(Original, TEXT("original_result"));
    const auto Entry = OnlyObject(Updated, TEXT("rerolls"));
    const auto Reroll = Object(Command, TEXT("reroll_request"));
    const auto Result = Object(Command, TEXT("reroll_result"));
    const auto Payload = Object(Reroll, TEXT("payload"));
    const auto Link = Object(Payload, TEXT("command_reroll_context"));
    const auto Permission = Object(Payload, TEXT("permission"));
    FString RequestId, ResultId, WindowId, Source, RollId, Reason, Selected;
    const FValues *Options = nullptr, *Selections = nullptr;
    int64 Position = -1;
    E01::FReadError Error;
    if (!IsString(Command, TEXT("game_id"), *Range.Game) || !IsString(Command, TEXT("player_id"), *Range.Viewer) ||
        !MatchesInteger(Command, TEXT("battle_round"), 1) || !IsString(Command, TEXT("phase"), TEXT("fight")) ||
        !Exact(OfferDigest(Object(Command, TEXT("stratagem_use"))), OfferDigest(Use)) ||
        !Exact(OfferDigest(Object(Command, TEXT("updated_roll_state"))), OfferDigest(Updated)) ||
        !Exact(OfferDigest(Object(Link, TEXT("stratagem_use"))), OfferDigest(Use)) ||
        !Exact(OfferDigest(Object(Link, TEXT("stratagem_context"))), OfferDigest(Context)) ||
        !Exact(OfferDigest(Object(Link, TEXT("roll_state"))), OfferDigest(Original)) ||
        !String(Use, TEXT("source_id"), Source) || !IsString(Permission, TEXT("source_id"), *Source) ||
        !String(Use, TEXT("timing_window_id"), WindowId) || !IsString(Permission, TEXT("timing_window"), *WindowId) ||
        !IsString(Permission, TEXT("owning_player_id"), *Range.Viewer) ||
        !IsString(Permission, TEXT("eligible_roll_type"), Kind.RollType) ||
        !IsString(Permission, TEXT("component_selection_policy"), TEXT("whole_roll")) ||
        !Null(Permission, TEXT("allowed_component_selections")) || !IsString(Payload, TEXT("roll_type"), Kind.RollType) ||
        !String(Initial, TEXT("roll_id"), RollId) || !IsString(Payload, TEXT("roll_id"), *RollId) ||
        !Numbers(Payload, TEXT("current_values"), {OriginalFace}) ||
        !Array(Payload, TEXT("allowed_selections"), Selections) || Selections->Num() != 1 ||
        (*Selections)[0]->Type != EJson::Array || (*Selections)[0]->AsArray().Num() != 1 ||
        !E01::ReadExactRevision((*Selections)[0]->AsArray()[0], Position, Error) || Position != 0 ||
        !Array(Reroll, TEXT("options"), Options) || Options->Num() != 2 ||
        !String(Reroll, TEXT("request_id"), RequestId) || !SafeId(RequestId) || IsString(Request, TEXT("request_id"), *RequestId) ||
        !IsString(Result, TEXT("request_id"), *RequestId) || !IsString(Entry, TEXT("request_id"), *RequestId) ||
        !String(Result, TEXT("result_id"), ResultId) || !SafeId(ResultId) || IsString(Use, TEXT("result_id"), *ResultId) ||
        !IsString(Entry, TEXT("decision_id"), *ResultId) || !String(Result, TEXT("selected_option_id"), Selected) || !SafeId(Selected) ||
        !Numbers(Object(Result, TEXT("payload")), TEXT("selected_indices"), {0}) || !Numbers(Entry, TEXT("selected_indices"), {0}) ||
        !String(Object(Initial, TEXT("spec")), TEXT("reason"), Reason) ||
        !WoundDie(Die, *(FString(Kind.RollType) + TEXT(".reroll")), Range.Viewer, TEXT("Reroll selected dice for ") + Reason, Replacement, Seen) ||
        !Exact(OfferDigest(Object(Entry, TEXT("replacement_result"))), OfferDigest(Die)) ||
        !Exact(OfferDigest(Object(Updated, TEXT("original_result"))), OfferDigest(Initial)) || !Null(Updated, TEXT("result_override")) ||
        !MatchesInteger(Updated, TEXT("current_total"), Replacement) || !Numbers(Updated, TEXT("current_values"), {Replacement}))
    { return false; }
    for (const auto& Part : {Reroll, Result})
    {
        if (!IsString(Part, TEXT("decision_type"), TEXT("select_dice_reroll")) || !IsString(Part, TEXT("actor_id"), *Range.Viewer))
        { return false; }
    }
    bool bSelected = false, bPass = false;
    for (const auto& Option : *Options)
    {
        if (Option->Type != EJson::Object) { return false; }
        const auto Detail = Object(Option->AsObject(), TEXT("payload"));
        if (IsString(Option->AsObject(), TEXT("option_id"), *Selected))
        { bSelected = Exact(OfferDigest(Detail), OfferDigest(Object(Result, TEXT("payload")))); }
        else
        { bPass = IsString(Option->AsObject(), TEXT("option_id"), TEXT("decline")) && Numbers(Detail, TEXT("selected_indices"), {}); }
    }
    return bSelected && bPass;
}

// Scope the summary to the first Wound step only. Later wounds may have
// different faces and flags. Trace their group through to A's actual offer.
static bool WoundSteps(const FRange& Range, const FObject& First, const FObject& Updated,
    const FValues& Between, const FObject& Next, const FString& Target, TSet<FString>& Seen, FWoundResult& Out)
{
    FString Sequence, Weapon;
    if (!String(First, TEXT("sequence_id"), Sequence) || !SafeId(Sequence) ||
        !String(Object(First, TEXT("payload")), TEXT("weapon_profile_id"), Weapon) || !SafeId(Weapon) ||
        !Exact(OfferDigest(Object(Object(First, TEXT("payload")), TEXT("roll_state"))), OfferDigest(Updated))) { return false; }
    const FString Pool = Sequence + TEXT(":pool-001:");
    int32 CursorIndex = 0;
    const auto TakeStep = [&]() -> FObject
    {
        if (!Between.IsValidIndex(CursorIndex)) { return {}; }
        const auto Row = Between[CursorIndex++]->AsObject();
        const auto Step = Object(Row, TEXT("payload"));
        return IsString(Row, TEXT("event_type"), TEXT("attack_sequence_step")) &&
            IsString(Step, TEXT("sequence_id"), *Sequence) && MatchesInteger(Step, TEXT("pool_index"), 0)
            ? Step : nullptr;
    };
    FObject Step = First;
    int64 Prior = -1;
    TArray<FString> Successful;
    while (IsString(Step, TEXT("step"), TEXT("wound")))
    {
        const auto Detail = Object(Step, TEXT("payload"));
        const auto Roll = Object(Detail, TEXT("roll_state"));
        FString Id;
        int64 Index = 0;
        bool bSkipped = false, bPsychic = false, bSuccessful = false, bCritical = false;
        if (!MatchesInteger(Step, TEXT("pool_index"), 0) || !Revision(Step, TEXT("attack_index"), Index) ||
            Index <= Prior || Index > 6 || !String(Step, TEXT("attack_context_id"), Id) ||
            !Exact(Id, Pool + FString::Printf(TEXT("attack-%03d"), static_cast<int32>(Index + 1))) ||
            !IsString(Detail, TEXT("weapon_profile_id"), *Weapon) ||
            !Boolean(Detail, TEXT("skipped"), bSkipped) || bSkipped || !Boolean(Detail, TEXT("is_psychic_attack"), bPsychic) ||
            bPsychic || !ExactStrings(Detail, TEXT("selected_weapon_ability_ids"), {}) ||
            !Boolean(Detail, TEXT("successful"), bSuccessful) || !Boolean(Detail, TEXT("critical"), bCritical) ||
            (bCritical && !bSuccessful)) { return false; }
        int32 Face = 0;
        if (!WoundDie(Object(Roll, TEXT("original_result")), FightWoundKind.RollType, Range.Viewer,
            TEXT("Wound roll for ") + Weapon + TEXT(" attack ") + Id, Face, Seen)) { return false; }
        if (Prior < 0)
        {
            if (Face != Out.Original || !MatchesInteger(Detail, TEXT("unmodified_roll"), Out.Replacement)) { return false; }
            Out.bSuccessful = bSuccessful;
            Out.bCritical = bCritical;
        }
        else if (!ExactStrings(Roll, TEXT("rerolls"), {}) || !Null(Roll, TEXT("result_override")) ||
            !MatchesInteger(Roll, TEXT("current_total"), Face) || !Numbers(Roll, TEXT("current_values"), {Face}) ||
            !MatchesInteger(Detail, TEXT("unmodified_roll"), Face)) { return false; }
        if (bSuccessful) { Successful.Add(Id); }
        if (bCritical)
        {
            const auto Echo = TakeStep();
            if (!IsString(Echo, TEXT("step"), TEXT("critical_wound")) || !IsString(Echo, TEXT("attack_context_id"), *Id) ||
                !MatchesInteger(Echo, TEXT("attack_index"), Index) ||
                !Exact(OfferDigest(Object(Echo, TEXT("payload"))), OfferDigest(Detail))) { return false; }
        }
        Prior = Index;
        Step = TakeStep();
    }

    const auto Allocation = Object(Step, TEXT("payload"));
    const auto Group = OnlyObject(Allocation, TEXT("allocation_groups"));
    const FValues *Ids = nullptr, *Models = nullptr;
    bool bForced = false, bGrouped = false;
    FString GroupId;
    if (Prior < 0 || Successful.IsEmpty() || !IsString(Step, TEXT("step"), TEXT("allocate")) ||
        !MatchesInteger(Step, TEXT("attack_index"), 0) || !IsString(Step, TEXT("attack_context_id"), *(Pool + TEXT("grouped"))) ||
        !Boolean(Allocation, TEXT("forced"), bForced) || !bForced ||
        !Boolean(Allocation, TEXT("grouped_save_before_allocation"), bGrouped) || !bGrouped ||
        !String(Group, TEXT("group_id"), GroupId) || !ExactStrings(Allocation, TEXT("allocation_order_group_ids"), {*GroupId}) ||
        !Exact(OfferDigest(Group), OfferDigest(Object(Allocation, TEXT("allocation_group")))) ||
        !IsString(Group, TEXT("target_unit_instance_id"), *Target) ||
        !IsString(Object(Allocation, TEXT("allocation_context")), TEXT("target_unit_instance_id"), *Target) ||
        !Array(Group, TEXT("model_ids"), Models) || Models->Num() != 1 || (*Models)[0]->Type != EJson::String ||
        !Array(Allocation, TEXT("attack_context_ids"), Ids) || Ids->Num() != Successful.Num() ||
        Between.Num() - CursorIndex != Successful.Num()) { return false; }

    const auto Payload = Object(Next, TEXT("payload"));
    const auto Timing = Object(Object(Payload, TEXT("opportunity_window")), TEXT("timing_window"));
    const auto Trigger = Object(Object(Payload, TEXT("stratagem_context")), TEXT("trigger_payload"));
    const auto Initial = Object(Object(Trigger, TEXT("dice_roll_state")), TEXT("original_result"));
    const FString Model = (*Models)[0]->AsString();
    if (!SafeId(Model)) { return false; }
    for (int32 Index = 0; Index < Successful.Num(); ++Index)
    {
        const auto Event = Between[CursorIndex++]->AsObject();
        const auto Roll = Object(Event, TEXT("payload"));
        int32 Face = 0;
        FString EventId;
        if ((*Ids)[Index]->Type != EJson::String || !Exact((*Ids)[Index]->AsString(), Successful[Index]) ||
            !IsString(Event, TEXT("event_type"), TEXT("dice_rolled")) || !String(Event, TEXT("event_id"), EventId) ||
            (Index == 0 && (!IsString(Timing, TEXT("trigger_event_id"), *EventId) ||
                !Exact(OfferDigest(Roll), OfferDigest(Initial)))) ||
            !WoundDie(Roll, FightSaveKind.RollType, TEXT("player-a"),
                TEXT("invulnerable save for ") + Model + TEXT(" from ") + Successful[Index], Face, Seen)) { return false; }
    }
    return true;
}

TOptional<FWoundResult> ReadWound(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("command_points_spent"), TEXT("stratagem_used"),
        TEXT("dice_rolled"), TEXT("dice_reroll_resolved"), TEXT("command_reroll_resolved"), TEXT("attack_sequence_step")};
    FObject Rows[7], Next;
    FValues Between;
    if (Choice.bSaveUse || !Choice.bWoundUse || Choice.bHitDecline || Choice.bChargeDecline || Choice.bFightUse || Choice.Index != INDEX_NONE ||
        Choice.RequestDigest.IsEmpty() || !Exact(Range.Viewer, TEXT("player-b")) ||
        Range.FromRevision < 0 || Range.ToRevision < Range.FromRevision ||
        Range.ToRevision - Range.FromRevision < 10 || Range.ToRevision - Range.FromRevision > 500 ||
        !ReadEvents(Text, Range, NextDigest, Prefix, Rows, Next, false, nullptr, &Between)) { return {}; }
    const auto& [Record, Spent, Use, Die, Updated, Command, First] = Rows;
    const auto Request = Object(Record, TEXT("request"));
    FLiveCoreRollOffer Before, After;
    FString NextId, WindowId;
    if (!Exact(OfferDigest(Request), Choice.RequestDigest) ||
        !FightRollWindow(Range, Request, FightWoundKind, Range.Viewer, Before) ||
        !PaidFightUse(Range, Choice, Record, Spent, Use, Before) ||
        !FightRollWindow(Range, Next, FightSaveKind, TEXT("player-a"), After) || Exact(Before.UnitId, After.UnitId) ||
        !String(Next, TEXT("request_id"), NextId) || IsString(Request, TEXT("request_id"), *NextId) ||
        IsString(Object(Command, TEXT("reroll_request")), TEXT("request_id"), *NextId) ||
        !String(Object(Next, TEXT("payload")), TEXT("opportunity_window_id"), WindowId) ||
        IsString(Use, TEXT("timing_window_id"), *WindowId)) { return {}; }

    FWoundResult Out;
    Out.Original = Before.First;
    Out.Cost = Before.Cost;
    TSet<FString> Seen;
    if (!FightReplacement(Range, Request, Use, Die, Updated, Command, FightWoundKind,
        Out.Original, Out.Replacement, Seen) ||
        !WoundSteps(Range, First, Updated, Between, Next, After.UnitId, Seen, Out)) { return {}; }
    return Out;
}

// Resolve the recorded replacement by its complete roll state. Grouped saves
// are applied by updated face, then attack index. A lethal earlier throw can
// leave the paid die unused, in which case there is no result to display.
struct FSaveBatch
{
    FString Sequence, Weapon, Group, Defender, Model, Attacker, AttackingModel;
    FString LethalContext, DamageEvent, RemovalEvent;
    int64 Remaining = 24, EnemyRemaining = 24;
    TSet<FString> Rolls;
};

struct FSaveEvents
{
    const FValues& Rows;
    int32 Index = 0;

    bool Has(const TCHAR* Kind) const
    {
        return Rows.IsValidIndex(Index) && IsString(Rows[Index]->AsObject(), TEXT("event_type"), Kind);
    }

    FObject Take(const TCHAR* Kind, FString* EventId = nullptr)
    {
        if (!Has(Kind)) { return {}; }
        const auto Row = Rows[Index++]->AsObject();
        if (EventId && !String(Row, TEXT("event_id"), *EventId)) { return {}; }
        return Object(Row, TEXT("payload"));
    }
};

static bool SaveDamage(const FObject& Application, const FString& Unit, const FString& Model,
    const TCHAR* Kind, int64& Remaining)
{
    int64 Final, Requested, Lost, Excess;
    bool bDestroyed = false;
    if (!IsString(Application, TEXT("damage_kind"), Kind) ||
        !IsString(Application, TEXT("target_unit_instance_id"), *Unit) ||
        !IsString(Application, TEXT("model_instance_id"), *Model) ||
        !MatchesInteger(Application, TEXT("starting_wounds_remaining"), Remaining) ||
        !Revision(Application, TEXT("final_wounds_remaining"), Final) ||
        !Revision(Application, TEXT("requested_damage"), Requested) || Requested < 1 ||
        !Revision(Application, TEXT("wounds_lost"), Lost) || !Revision(Application, TEXT("excess_damage_lost"), Excess) ||
        Final + Lost != Remaining || Lost + Excess != Requested ||
        !Boolean(Application, TEXT("destroyed"), bDestroyed) || bDestroyed != (Final == 0)) { return false; }
    Remaining = Final;
    return true;
}

static bool SavePair(const FObject& Detail, const FObject& Damage, FSaveBatch& Batch, bool& bSuccessful)
{
    const auto Option = Object(Detail, TEXT("option"));
    const FValues* Options = nullptr;
    FString Kind, Rule;
    int64 Final, Target;
    if (!Detail || Detail->Values.Num() != 12 || !Damage || Damage->Values.Num() != 4 ||
        !IsString(Detail, TEXT("allocated_model_id"), *Batch.Model) ||
        !IsString(Detail, TEXT("allocation_group_id"), *Batch.Group) ||
        !IsString(Detail, TEXT("weapon_profile_id"), *Batch.Weapon) ||
        !IsString(Damage, TEXT("weapon_profile_id"), *Batch.Weapon) ||
        !Boolean(Detail, TEXT("successful"), bSuccessful) || !Revision(Detail, TEXT("final_roll"), Final) ||
        !Revision(Detail, TEXT("target_number"), Target) || Target < 1 ||
        !String(Detail, TEXT("resolution_rule"), Rule) || Rule.TrimStartAndEnd().IsEmpty() ||
        !String(Detail, TEXT("save_kind"), Kind) || (!Exact(Kind, TEXT("invulnerable")) && !Exact(Kind, TEXT("armour"))) ||
        !IsString(Option, TEXT("save_kind"), *Kind) || !MatchesInteger(Option, TEXT("characteristic_target_number"), Target) ||
        !Array(Detail, TEXT("save_options"), Options)) { return false; }
    // Cross-check Core's explicit verdict and chosen option, without computing
    // a save from the die, modifiers or target.
    const TCHAR* SuccessRule = Exact(Kind, TEXT("armour")) ? TEXT("armour_save") : TEXT("invulnerable_save");
    const bool bOne = MatchesInteger(Detail, TEXT("unmodified_roll"), 1);
    if (bSuccessful ? (bOne || !Exact(Rule, SuccessRule)) : !Exact(Rule, bOne ? TEXT("unmodified_1") : TEXT("failed")))
    { return false; }
    int32 Matches = 0;
    for (const auto& Value : *Options)
    {
        if (Value->Type != EJson::Object) { return false; }
        if (Exact(OfferDigest(Value->AsObject()), OfferDigest(Option))) { ++Matches; }
    }
    // Core can select armour for a die initially offered as an invulnerable
    // save. Bind the chosen option and the damage echo without judging the roll.
    auto Throw = MakeShared<FJsonObject>(*Detail);
    for (const TCHAR* Key : {TEXT("allocated_model_id"), TEXT("allocation_group_id"), TEXT("weapon_profile_id"), TEXT("save_options")})
    { Throw->RemoveField(Key); }
    if (Matches != 1 || !Exact(OfferDigest(Throw), OfferDigest(Object(Damage, TEXT("saving_throw"))))) { return false; }
    if (bSuccessful) { return Null(Damage, TEXT("damage_application")) && Null(Damage, TEXT("feel_no_pain")); }
    const auto Loss = Object(Damage, TEXT("damage_application"));
    const auto Mitigation = Object(Damage, TEXT("feel_no_pain"));
    int64 Amount;
    return SaveDamage(Loss, Batch.Defender, Batch.Model, TEXT("normal"), Batch.Remaining) &&
        Revision(Loss, TEXT("requested_damage"), Amount) && MatchesInteger(Mitigation, TEXT("ignored_wounds"), 0) &&
        MatchesInteger(Mitigation, TEXT("requested_wounds"), Amount) && MatchesInteger(Mitigation, TEXT("remaining_wounds"), Amount) &&
        ExactStrings(Mitigation, TEXT("rolls"), {}) && Null(Mitigation, TEXT("source"));
}

static bool GroupedSaves(FSaveEvents& Events, const FObject& Updated, FSaveBatch& Batch, FSaveResult& Out)
{
    int32 PriorFace = 0;
    int64 Prior = -1, First = 7, Paid = -1;
    TSet<int64> Indices;
    while (Events.Has(TEXT("attack_sequence_step")))
    {
        const auto Step = Events.Take(TEXT("attack_sequence_step"));
        const auto Detail = Object(Step, TEXT("payload"));
        const auto Roll = Object(Detail, TEXT("roll_state"));
        int64 Index;
        FString Id, EventId;
        if (Indices.IsEmpty() && (!String(Step, TEXT("sequence_id"), Batch.Sequence) || !SafeId(Batch.Sequence) ||
            !String(Detail, TEXT("weapon_profile_id"), Batch.Weapon) || !SafeId(Batch.Weapon) ||
            !Batch.Weapon.EndsWith(TEXT(":strike"), ESearchCase::CaseSensitive) ||
            !String(Detail, TEXT("allocated_model_id"), Batch.Model) || !SafeId(Batch.Model) ||
            !String(Detail, TEXT("allocation_group_id"), Batch.Group) || !SafeId(Batch.Group))) { return false; }
        if (!Step || Step->Values.Num() != 6 || !IsString(Step, TEXT("step"), TEXT("save")) ||
            !IsString(Step, TEXT("sequence_id"), *Batch.Sequence) || !MatchesInteger(Step, TEXT("pool_index"), 0) ||
            !Revision(Step, TEXT("attack_index"), Index) || Index > 6 || Indices.Contains(Index) ||
            !String(Step, TEXT("attack_context_id"), Id) ||
            !Exact(Id, Batch.Sequence + FString::Printf(TEXT(":pool-001:attack-%03d"), static_cast<int32>(Index + 1)))) { return false; }
        Indices.Add(Index);
        First = FMath::Min(First, Index);
        int32 Face = 0;
        const FString Reason = TEXT("invulnerable save for ") + Batch.Model + TEXT(" from ") + Id;
        if (!WoundDie(Object(Roll, TEXT("original_result")), FightSaveKind.RollType, TEXT("player-a"), Reason, Face, Batch.Rolls))
        { return false; }
        const bool bPaid = Exact(OfferDigest(Roll), OfferDigest(Updated));
        if (bPaid)
        {
            if (Paid >= 0 || Face != Out.Original) { return false; }
            Paid = Index;
            Face = Out.Replacement;
        }
        else if (!ExactStrings(Roll, TEXT("rerolls"), {}) || !Null(Roll, TEXT("result_override")) ||
            !MatchesInteger(Roll, TEXT("current_total"), Face) || !Numbers(Roll, TEXT("current_values"), {Face})) { return false; }

        const auto Damage = Events.Take(TEXT("attack_sequence_step"), &EventId);
        bool bSuccessful = false;
        if (Face < PriorFace || (Face == PriorFace && Index <= Prior) ||
            !MatchesInteger(Detail, TEXT("unmodified_roll"), Face) || !Damage || Damage->Values.Num() != 6 ||
            !IsString(Damage, TEXT("sequence_id"), *Batch.Sequence) || !IsString(Damage, TEXT("step"), TEXT("damage")) ||
            !MatchesInteger(Damage, TEXT("pool_index"), 0) || !MatchesInteger(Damage, TEXT("attack_index"), Index) ||
            !IsString(Damage, TEXT("attack_context_id"), *Id) ||
            !SavePair(Detail, Object(Damage, TEXT("payload")), Batch, bSuccessful)) { return false; }
        if (bPaid) { Out.bSuccessful = bSuccessful; }
        if (!Batch.Remaining)
        {
            Batch.LethalContext = Id;
            Batch.DamageEvent = EventId;
            break;
        }
        PriorFace = Face;
        Prior = Index;
    }
    return Paid == First;
}

static bool SavePhase(const FObject& Row, const FRange& Range)
{
    return IsString(Row, TEXT("game_id"), *Range.Game) && MatchesInteger(Row, TEXT("battle_round"), 1) &&
        IsString(Row, TEXT("phase"), TEXT("fight"));
}

static bool SaveRemoval(FSaveEvents& Events, const FRange& Range, const FObject& Deferred, FSaveBatch& Batch)
{
    const auto Resolved = Events.Take(TEXT("attack_sequence_attacks_resolved"));
    const auto Trigger = Events.Take(TEXT("dice_rolled"));
    const bool bCollateral = Events.Has(TEXT("dice_rolled"));
    const auto Die = bCollateral ? Events.Take(TEXT("dice_rolled")) : FObject();
    const auto Hit = bCollateral ? Events.Take(TEXT("deadly_demise_mortal_wounds_applied")) : FObject();
    const auto Reaction = Events.Take(TEXT("destruction_reaction_resolved"));
    const auto Removal = Events.Take(TEXT("model_destroyed"), &Batch.RemovalEvent);
    const auto Record = Object(Removal, TEXT("removal_record"));
    const auto Source = Object(Reaction, TEXT("selected_source"));
    const auto Demise = Object(Reaction, TEXT("deadly_demise"));
    const auto Descriptor = Object(Demise, TEXT("descriptor"));
    const auto Wounds = Object(Descriptor, TEXT("mortal_wounds"));
    const auto State = Object(Demise, TEXT("trigger_roll"));
    for (const auto& Row : {Deferred, Reaction, Removal})
    {
        if (!IsString(Row, TEXT("sequence_id"), *Batch.Sequence) ||
            !IsString(Row, TEXT("attack_context_id"), *Batch.LethalContext) ||
            !IsString(Row, TEXT("target_unit_instance_id"), *Batch.Defender) ||
            !IsString(Row, TEXT("model_instance_id"), *Batch.Model)) { return false; }
    }
    FString SourceId;
    int32 Face = 0;
    double Radius = 0.0;
    bool bTriggered = false;
    if (!IsString(Deferred, TEXT("damage_event_id"), *Batch.DamageEvent) ||
        !IsString(Resolved, TEXT("sequence_id"), *Batch.Sequence) || !MatchesInteger(Resolved, TEXT("pending_destruction_count"), 1) ||
        !IsString(Resolved, TEXT("attacker_player_id"), TEXT("player-b")) ||
        !IsString(Resolved, TEXT("attacking_unit_instance_id"), *Batch.Attacker) ||
        !String(Source, TEXT("source_id"), SourceId) || SourceId.TrimStartAndEnd().IsEmpty() ||
        !IsString(Source, TEXT("reaction_kind"), TEXT("deadly_demise")) ||
        !IsString(Reaction, TEXT("selected_reaction_kind"), TEXT("deadly_demise")) ||
        !Descriptor || Descriptor->Values.Num() != 3 || !Wounds || Wounds->Values.Num() != 2 ||
        !Exact(OfferDigest(Descriptor), OfferDigest(Object(Source, TEXT("payload")))) ||
        !Number(Descriptor, TEXT("range_inches"), Radius) || Radius != 6.0 ||
        !MatchesInteger(Descriptor, TEXT("trigger_roll_threshold"), 6) ||
        !IsString(Wounds, TEXT("kind"), TEXT("d6")) || !MatchesInteger(Wounds, TEXT("modifier"), 2) ||
        !Boolean(Demise, TEXT("triggered"), bTriggered) || bTriggered != bCollateral ||
        !IsString(Reaction, TEXT("execution_status"), bTriggered ? TEXT("resolved") : TEXT("resolved_no_effect")) ||
        !WoundDie(Trigger, TEXT("destruction_reaction.deadly_demise.trigger"), Range.Viewer,
            TEXT("Deadly Demise trigger for ") + SourceId + TEXT(" on ") + Batch.Model, Face, Batch.Rolls) ||
        bTriggered != (Face == 6) ||
        !Exact(OfferDigest(Trigger), OfferDigest(Object(State, TEXT("original_result")))) ||
        !MatchesInteger(State, TEXT("current_total"), Face) || !Numbers(State, TEXT("current_values"), {Face}) ||
        !ExactStrings(State, TEXT("rerolls"), {}) || !Null(State, TEXT("result_override")) ||
        !SavePhase(Removal, Range) || !IsString(Removal, TEXT("active_player_id"), TEXT("player-b")) ||
        !IsString(Removal, TEXT("damage_event_id"), *Batch.DamageEvent) || !IsString(Removal, TEXT("damage_kind"), TEXT("normal")) ||
        !IsString(Removal, TEXT("destroying_player_id"), TEXT("player-b")) ||
        !IsString(Removal, TEXT("attacking_unit_instance_id"), *Batch.Attacker) ||
        !IsString(Removal, TEXT("attacking_model_instance_id"), *Batch.AttackingModel) ||
        !IsString(Record, TEXT("source_event_id"), *Batch.DamageEvent) || !IsString(Record, TEXT("model_instance_id"), *Batch.Model) ||
        !IsString(Record, TEXT("source_phase"), TEXT("fight")) || !IsString(Record, TEXT("source_step"), TEXT("damage")) ||
        !IsString(Record, TEXT("removal_kind"), TEXT("destroyed"))) { return false; }
    if (!bCollateral) { return ExactStrings(Demise, TEXT("affected_target_unit_ids"), {}); }

    // Core records one D6+2. The face stays unmodified in current_values.
    const auto Application = Object(Hit, TEXT("mortal_wound_application"));
    const auto Roll = Object(Hit, TEXT("mortal_wound_roll"));
    const FValues* Losses = nullptr;
    const FString Reason = TEXT("Deadly Demise mortal wounds for ") + SourceId + TEXT(" into ") + Batch.Attacker;
    FString Rule;
    int64 Mortal = 0;
    if (!ExactStrings(Demise, TEXT("affected_target_unit_ids"), {*Batch.Attacker}) ||
        !WoundDie(Die, TEXT("destruction_reaction.deadly_demise.mortal_wounds"), Range.Viewer, Reason, Face, Batch.Rolls, 2) ||
        !Roll || Roll->Values.Num() != 5 || !Exact(OfferDigest(Die), OfferDigest(Object(Roll, TEXT("original_result")))) ||
        !Numbers(Roll, TEXT("current_values"), {Face}) || !MatchesInteger(Roll, TEXT("current_total"), Face + 2) ||
        !ExactStrings(Roll, TEXT("rerolls"), {}) || !Null(Roll, TEXT("result_override")) ||
        !String(Source, TEXT("source_rule_id"), Rule) || Rule.TrimStartAndEnd().IsEmpty() || !IsString(Hit, TEXT("source_rule_id"), *Rule) ||
        !Exact(OfferDigest(Source), OfferDigest(Object(Hit, TEXT("source")))) ||
        !IsString(Hit, TEXT("sequence_id"), *Batch.Sequence) || !IsString(Hit, TEXT("attack_context_id"), *Batch.LethalContext) ||
        !IsString(Hit, TEXT("target_unit_instance_id"), *Batch.Attacker) ||
        !IsString(Application, TEXT("target_unit_instance_id"), *Batch.Attacker) ||
        !Revision(Hit, TEXT("mortal_wounds"), Mortal) || Mortal != Face + 2 || !MatchesInteger(Application, TEXT("mortal_wounds"), Mortal) ||
        !MatchesInteger(Application, TEXT("ignored_mortal_wounds"), 0) ||
        !MatchesInteger(Application, TEXT("remaining_mortal_wounds_lost"), 0) ||
        !Array(Application, TEXT("applications"), Losses) || Losses->Num() != Mortal) { return false; }
    for (const auto& Loss : *Losses)
    {
        if (Loss->Type != EJson::Object || !MatchesInteger(Loss->AsObject(), TEXT("requested_damage"), 1) ||
            !SaveDamage(Loss->AsObject(), Batch.Attacker, Batch.AttackingModel, TEXT("mortal"), Batch.EnemyRemaining)) { return false; }
    }
    return Batch.EnemyRemaining > 0 && 24 - Batch.EnemyRemaining == Mortal;
}

static bool SaveCompletion(FSaveEvents& Events, const FRange& Range, FSaveBatch& Batch)
{
    const auto Deferred = Batch.Remaining ? FObject() : Events.Take(TEXT("attack_model_destruction_deferred"));
    const auto Attacked = Events.Take(TEXT("attack_sequence_models_attacked"));
    const FValues* Models = nullptr;
    if (!SavePhase(Attacked, Range) || !IsString(Attacked, TEXT("active_player_id"), TEXT("player-b")) ||
        !IsString(Attacked, TEXT("attack_phase"), TEXT("fight")) || !IsString(Attacked, TEXT("sequence_id"), *Batch.Sequence) ||
        !String(Attacked, TEXT("attacking_unit_instance_id"), Batch.Attacker) || !SafeId(Batch.Attacker) ||
        Exact(Batch.Defender, Batch.Attacker) || !Array(Attacked, TEXT("model_instance_ids"), Models) ||
        Models->Num() != 1 || (*Models)[0]->Type != EJson::String) { return false; }
    Batch.AttackingModel = (*Models)[0]->AsString();
    if (!SafeId(Batch.AttackingModel) || Exact(Batch.Model, Batch.AttackingModel) ||
        (!Batch.Remaining && !SaveRemoval(Events, Range, Deferred, Batch))) { return false; }
    const auto Complete = Events.Take(TEXT("attack_sequence_completed"));
    if (!IsString(Complete, TEXT("sequence_id"), *Batch.Sequence) ||
        !IsString(Complete, TEXT("attacker_player_id"), TEXT("player-b")) ||
        !IsString(Complete, TEXT("attacking_unit_instance_id"), *Batch.Attacker)) { return false; }
    if (!Batch.Remaining)
    {
        const auto Departure = Events.Take(TEXT("primary_battlefield_departure_recorded"));
        const auto Destruction = Events.Take(TEXT("primary_unit_destruction_recorded"));
        const auto Gone = Object(Departure, TEXT("primary_battlefield_departure_state"));
        const auto Killed = Object(Destruction, TEXT("primary_unit_destruction_state"));
        if (!SavePhase(Departure, Range) || !SavePhase(Destruction, Range) ||
            !IsString(Departure, TEXT("active_player_id"), TEXT("player-b")) ||
            !IsString(Destruction, TEXT("active_player_id"), TEXT("player-b")) ||
            !IsString(Gone, TEXT("owner_player_id"), *Range.Viewer) ||
            !IsString(Gone, TEXT("rules_unit_instance_id"), *Batch.Defender) ||
            !ExactStrings(Gone, TEXT("removed_model_instance_ids"), {*Batch.Model}) ||
            !IsString(Destruction, TEXT("source_model_destroyed_event_id"), *Batch.RemovalEvent) ||
            !IsString(Killed, TEXT("destroyed_player_id"), *Range.Viewer) ||
            !IsString(Killed, TEXT("destroying_player_id"), TEXT("player-b")) ||
            !IsString(Killed, TEXT("destroyed_unit_instance_id"), *Batch.Defender)) { return false; }
    }

    const auto Melee = Events.Take(TEXT("melee_attack_sequence_completed"));
    const auto Selected = Events.Take(TEXT("fight_selection_completed"));
    const auto Fought = Events.Take(TEXT("unit_has_fought"));
    const auto Activation = Events.Take(TEXT("fight_activation_completed"));
    bool bFought = false;
    FString RequestId, ResultId;
    if (!IsString(Melee, TEXT("phase_body_status"), TEXT("melee_attack_sequence_completed")) ||
        !IsString(Selected, TEXT("phase_body_status"), TEXT("fight_selection_completed")) ||
        !Boolean(Selected, TEXT("has_fought"), bFought) || !bFought ||
        !IsString(Fought, TEXT("phase_body_status"), TEXT("unit_fought")) ||
        !IsString(Selected, TEXT("attack_sequence_id"), *Batch.Sequence) ||
        !IsString(Fought, TEXT("attack_sequence_id"), *Batch.Sequence) ||
        !String(Activation, TEXT("request_id"), RequestId) || !SafeId(RequestId) ||
        !String(Activation, TEXT("result_id"), ResultId) || !SafeId(ResultId) || Exact(RequestId, ResultId) ||
        !IsString(Activation, TEXT("player_id"), TEXT("player-b")) || !MatchesInteger(Activation, TEXT("battle_round"), 1) ||
        !IsString(Activation, TEXT("unit_instance_id"), *Batch.Attacker) || !Null(Activation, TEXT("interrupt_id")) ||
        !IsString(Activation, TEXT("fight_type"), TEXT("normal")) || !IsString(Activation, TEXT("ordering_band"), TEXT("fights_first")) ||
        !ExactStrings(Activation, TEXT("eligibility_reasons"),
            {TEXT("charged_this_turn"), TEXT("engaged_at_fight_step_start"), TEXT("currently_engaged")})) { return false; }
    for (const auto& Row : {Melee, Selected, Fought})
    {
        if (!SavePhase(Row, Range) || !Exact(OfferDigest(Object(Row, TEXT("activation_selection"))), OfferDigest(Activation)))
        { return false; }
    }
    if (!Batch.Remaining)
    {
        const auto Step = Events.Take(TEXT("fight_step_completed"));
        if (!SavePhase(Step, Range) || !IsString(Step, TEXT("active_player_id"), TEXT("player-b")) ||
            !IsString(Step, TEXT("phase_body_status"), TEXT("fight_step_completed")) ||
            !IsString(Object(Step, TEXT("fight_phase_state")), TEXT("current_step"), TEXT("consolidate"))) { return false; }
    }
    return Events.Index == Events.Rows.Num();
}

static bool SaveOpening(const FObject& Next, const FObject& Opened, const FRange& Range, const FSaveBatch& Batch)
{
    const auto Payload = Object(Next, TEXT("payload"));
    const auto Option = OnlyObject(Next, TEXT("options"));
    const auto Selected = Object(Option, TEXT("payload"));
    FString Request, OptionId, Label;
    if (!String(Next, TEXT("request_id"), Request) || !SafeId(Request) ||
        !String(Option, TEXT("option_id"), OptionId) || !SafeId(OptionId) ||
        !String(Option, TEXT("label"), Label) || Label.TrimStartAndEnd().IsEmpty() ||
        !SavePhase(Opened, Range) || !IsString(Opened, TEXT("request_id"), *Request)) { return false; }
    if (Batch.Remaining)
    {
        const auto Eligible = OnlyObject(Payload, TEXT("eligible_contexts"));
        bool bPass = false;
        for (const auto& Turn : {Payload, Selected, Opened})
        {
            if (!SavePhase(Turn, Range) || !IsString(Turn, TEXT("active_player_id"), TEXT("player-b")) ||
                !IsString(Turn, TEXT("player_id"), *Range.Viewer) ||
                !IsString(Turn, TEXT("ordering_band"), TEXT("remaining_combats"))) { return false; }
        }
        return IsString(Next, TEXT("actor_id"), *Range.Viewer) &&
            IsString(Next, TEXT("decision_type"), TEXT("select_fight_activation")) &&
            IsString(Selected, TEXT("submission_kind"), TEXT("select_fight_activation")) &&
            IsString(Selected, TEXT("fight_type"), TEXT("normal")) && IsString(Selected, TEXT("unit_instance_id"), *Batch.Defender) &&
            IsString(Eligible, TEXT("unit_instance_id"), *Batch.Defender) && IsString(Eligible, TEXT("player_id"), *Range.Viewer) &&
            MatchesInteger(Eligible, TEXT("battle_round"), 1) && IsString(Eligible, TEXT("ordering_band"), TEXT("remaining_combats")) &&
            ExactStrings(Eligible, TEXT("eligibility_reasons"), {TEXT("engaged_at_fight_step_start"), TEXT("currently_engaged")}) &&
            Exact(OfferDigest(Eligible), OfferDigest(Object(Selected, TEXT("eligibility_context")))) &&
            Boolean(Payload, TEXT("eligible_pass_available"), bPass) && !bPass &&
            Boolean(Opened, TEXT("eligible_pass_available"), bPass) && !bPass &&
            IsString(Opened, TEXT("phase_body_status"), TEXT("fight_activation_required")) &&
            ExactStrings(Opened, TEXT("eligible_unit_ids"), {*Batch.Defender});
    }
    const auto Proposal = Object(Payload, TEXT("proposal_request"));
    const auto Context = Object(Proposal, TEXT("context"));
    const FValues* Markers = nullptr;
    FString Source, Result, Spatial;
    double Limit;
    if (!Exact(OptionId, TEXT("submit_parameterized_payload")) || !IsString(Selected, TEXT("submission_kind"), TEXT("parameterized")) ||
        !IsString(Opened, TEXT("phase_body_status"), TEXT("fight_consolidate_required")) ||
        !IsString(Opened, TEXT("player_id"), TEXT("player-b")) || !IsString(Opened, TEXT("unit_instance_id"), *Batch.Attacker) ||
        !IsString(Opened, TEXT("proposal_kind"), TEXT("consolidate")) || !SavePhase(Proposal, Range) ||
        !IsString(Proposal, TEXT("proposal_kind"), TEXT("consolidate")) || !IsString(Proposal, TEXT("movement_phase_action"), TEXT("consolidate")) ||
        !IsString(Proposal, TEXT("unit_instance_id"), *Batch.Attacker) || !ExactStrings(Proposal, TEXT("placement_kinds"), {}) ||
        !String(Proposal, TEXT("spatial_context_hash"), Spatial) || !FightHexId(Spatial) ||
        !String(Proposal, TEXT("source_decision_request_id"), Source) || !SafeId(Source) || Exact(Request, Source) ||
        !String(Proposal, TEXT("source_decision_result_id"), Result) || !SafeId(Result) || Exact(Request, Result) || Exact(Source, Result) ||
        !Context || Context->Values.Num() != 7 || !IsString(Context, TEXT("active_player_id"), TEXT("player-b")) ||
        !IsString(Context, TEXT("fight_movement_step"), TEXT("consolidate")) ||
        !IsString(Context, TEXT("movement_mode"), TEXT("consolidate")) || !ExactStrings(Context, TEXT("eligible_unit_ids"), {*Batch.Attacker}) ||
        !Number(Context, TEXT("maximum_distance_inches"), Limit) || Limit != 3.0 ||
        !ExactStrings(Context, TEXT("legal_consolidation_modes"), {TEXT("objective")}) ||
        !Array(Context, TEXT("objective_markers"), Markers) || Markers->Num() != 5) { return false; }
    for (const auto& Row : {Next, Proposal})
    {
        if (!IsString(Row, TEXT("decision_type"), TEXT("submit_movement_proposal")) ||
            !IsString(Row, TEXT("request_id"), *Request) || !IsString(Row, TEXT("actor_id"), TEXT("player-b"))) { return false; }
    }
    auto Echo = MakeShared<FJsonObject>(*Context);
    Echo->RemoveField(TEXT("active_player_id"));
    return Exact(OfferDigest(Echo), OfferDigest(Object(Opened, TEXT("context"))));
}

TOptional<FSaveResult> ReadSave(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest, const FSaveView* RefreshedView)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("command_points_spent"), TEXT("stratagem_used"),
        TEXT("dice_rolled"), TEXT("dice_reroll_resolved"), TEXT("command_reroll_resolved")};
    FObject Rows[6], Next, Opened;
    FValues Between;
    if (!Choice.bSaveUse || Choice.bWoundUse || Choice.bHitDecline || Choice.bChargeDecline || Choice.bFightUse ||
        Choice.Index != INDEX_NONE || Choice.RequestDigest.IsEmpty() || !Exact(Range.Viewer, TEXT("player-a")) ||
        Range.FromRevision < 0 || Range.ToRevision < Range.FromRevision ||
        Range.ToRevision - Range.FromRevision < 16 || Range.ToRevision - Range.FromRevision > 500 ||
        !ReadEvents(Text, Range, NextDigest, Prefix, Rows, Next, false, &Opened, &Between, true)) { return {}; }
    const auto& [Record, Spent, Use, Die, Updated, Command] = Rows;
    const auto Request = Object(Record, TEXT("request"));
    FLiveCoreRollOffer Offer;
    FString NextId;
    if (!Exact(OfferDigest(Request), Choice.RequestDigest) ||
        !FightRollWindow(Range, Request, FightSaveKind, Range.Viewer, Offer) ||
        !PaidFightUse(Range, Choice, Record, Spent, Use, Offer) || !SafeId(Offer.UnitId) ||
        !String(Next, TEXT("request_id"), NextId) || IsString(Request, TEXT("request_id"), *NextId) ||
        IsString(Object(Command, TEXT("reroll_request")), TEXT("request_id"), *NextId)) { return {}; }
    FSaveResult Out;
    Out.Original = Offer.First;
    Out.Cost = Offer.Cost;
    FSaveEvents Events{Between};
    FSaveBatch Batch;
    Batch.Defender = Offer.UnitId;
    if (!FightReplacement(Range, Request, Use, Die, Updated, Command, FightSaveKind,
            Out.Original, Out.Replacement, Batch.Rolls) ||
        !GroupedSaves(Events, Updated, Batch, Out) || !SaveCompletion(Events, Range, Batch) ||
        !SaveOpening(Next, Opened, Range, Batch)) { return {}; }
    if (RefreshedView && (!Exact(RefreshedView->Defender, Batch.Defender) || !Exact(RefreshedView->Model, Batch.Model) ||
        !Exact(RefreshedView->Attacker, Batch.Attacker) || !Exact(RefreshedView->AttackingModel, Batch.AttackingModel) ||
        RefreshedView->Remaining != Batch.Remaining || RefreshedView->EnemyRemaining != Batch.EnemyRemaining)) { return {}; }
    return Out;
}

// Destroyed models have no display token. Confirm the public wound record
// explicitly before treating an absent token as a casualty.
bool ConfirmSaveRemoval(const FObject& Projection, const FObject& Row)
{
    FLiveCoreModel Defender;
    if (!IsString(Row, TEXT("state"), TEXT("destroyed")) || !IsString(Row, TEXT("owner_player_id"), TEXT("player-a")) ||
        !String(Row, TEXT("model_instance_id"), Defender.Id)) { return false; }
    Defender.OwnerPlayerId = TEXT("player-a");
    FString DefenderUnit;
    const auto Wounds = InspectorWounds(InspectorDetail(Projection, Row, Defender, DefenderUnit), true);
    return Wounds.IsSet() && Wounds->Starting == 24 && Wounds->Remaining == 0;
}

// Never create B's controls in A's view. Match only publicly visible board
// rows at the two supported endpoints before asking for this receipt's events.
static bool SaveEndpoint(const FObject& Projection, const FObject& Models, const FObject& Pending,
    const FLiveCoreState& Candidate, FSaveView& View)
{
    using Presentation = ELiveCoreDecisionPresentation;
    bool bParameterized = false;
    if (!Models || Models->Values.Num() != 2 || !IsString(Projection, TEXT("stage"), TEXT("battle")) ||
        !Null(Projection, TEXT("current_setup_step")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("fight")) ||
        !MatchesInteger(Projection, TEXT("battle_round"), 1) || !IsString(Projection, TEXT("viewer_player_id"), TEXT("player-a")) ||
        !IsString(Projection, TEXT("active_player_id"), TEXT("player-b")) ||
        !Boolean(Pending, TEXT("is_parameterized"), bParameterized)) { return false; }
    View = FSaveView();
    for (const auto& Entry : Models->Values)
    {
        const auto Row = Entry.Value->AsObject();
        const bool bA = IsString(Row, TEXT("owner_player_id"), TEXT("player-a"));
        auto& Model = bA ? View.Model : View.AttackingModel;
        auto& Unit = bA ? View.Defender : View.Attacker;
        if (!Model.IsEmpty() || !String(Row, TEXT("model_instance_id"), Model) || !SafeId(Model) ||
            !String(Row, TEXT("unit_instance_id"), Unit) || !SafeId(Unit)) { return false; }
        if (!bA && !IsString(Row, TEXT("owner_player_id"), TEXT("player-b"))) { return false; }
        if (bA && IsString(Row, TEXT("state"), TEXT("destroyed")))
        {
            if (!ConfirmSaveRemoval(Projection, Row)) { return false; }
            View.Remaining = 0;
            continue;
        }
        const auto* Placed = Candidate.Models.FindByPredicate([&](const FLiveCoreModel& Item) { return Exact(Item.Id, Model); });
        if (!Placed || !Placed->Rectangle.IsSet() || !Placed->Wounds.IsSet() || Placed->Wounds->Starting != 24) { return false; }
        (bA ? View.Remaining : View.EnemyRemaining) = Placed->Wounds->Remaining;
    }
    if (View.Remaining > 0)
    {
        return Candidate.DecisionPresentation == Presentation::FiniteOptions && !bParameterized &&
            Candidate.Options.Num() == 1 && Candidate.Options[0].bAvailable &&
            Candidate.Options[0].OfferedUnit.IsSet() && Candidate.Options[0].OfferedUnit->bRemainingCombat &&
            IsString(Pending, TEXT("decision_type"), TEXT("select_fight_activation")) &&
            IsString(Pending, TEXT("actor_id"), TEXT("player-a")) && Null(Projection, TEXT("pending_proposal"));
    }
    const auto Proposal = Object(Object(Pending, TEXT("payload")), TEXT("proposal_request"));
    FLiveCoreDeploymentRequest Offer;
    Offer.PlayerId = TEXT("player-b");
    Offer.Action = ELiveCoreGroundAction::Consolidate;
    Offer.UnitId = View.Attacker;
    return Candidate.DecisionPresentation == Presentation::OtherActor && bParameterized &&
        IsString(Pending, TEXT("decision_type"), TEXT("submit_movement_proposal")) &&
        IsString(Pending, TEXT("actor_id"), TEXT("player-b")) && IsString(Proposal, TEXT("proposal_kind"), TEXT("consolidate")) &&
        IsString(Proposal, TEXT("unit_instance_id"), *View.Attacker) &&
        Exact(OfferDigest(Proposal), OfferDigest(Object(Projection, TEXT("pending_proposal")))) &&
        ConsolidateContext(Proposal, Offer, Object(Projection, TEXT("battlefield_view")), Models) && !Offer.bOngoingConsolidation;
}

TOptional<FResult> ReadDelta(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest)
{
    const TCHAR* Prefix[] = {TEXT("decision_recorded"), TEXT("dice_rolled"), TEXT("dice_reroll_resolved"),
        TEXT("command_reroll_resolved"), TEXT("ranged_attack_counts_gathered")};
    FObject Payloads[5];
    FObject Next;
    if (Choice.bSaveUse || Choice.bWoundUse || Choice.bHitDecline || Choice.bFightUse || Choice.bChargeDecline || !ReadEvents(Text, Range, NextDigest, Prefix, Payloads, Next, false)) { return {}; }
    return ReadResolution(Range, Choice, Payloads[0], Payloads[1], Payloads[2], Payloads[3], Payloads[4]);
}
}

bool FLiveCoreObjective::HasDisplayData() const
{
    // Keep the same diameter limit as the public numeric reader in this file.
    return SafeId(Id) && SafeId(Role) && !PositionInches.ContainsNaN() &&
        FMath::IsFinite(RadiusInches) && RadiusInches > 0.0 && RadiusInches <= 500000.0;
}

bool FLiveCoreFinalResult::HasPublicOutcome() const
{
    // Reject contradictory final rows. Only Core's explicit result can name a winner.
    if (BattleRound <= 0 || VictoryA < 0 || VictoryB < 0 || RawVictoryA < VictoryA || RawVictoryB < VictoryB ||
        WinnerPlayerIds.Num() != (bDraw ? 2 : 1) ||
        !KnownPlayer(WinnerPlayerIds[0])) { return false; }
    if (bDraw)
    {
        return VictoryA == VictoryB && KnownPlayer(WinnerPlayerIds[1]) &&
            !Exact(WinnerPlayerIds[0], WinnerPlayerIds[1]);
    }
    return Exact(WinnerPlayerIds[0], TEXT("player-a")) ? VictoryA > VictoryB : VictoryB > VictoryA;
}

namespace LiveCoreProtocol
{
ECoreProfile ParseCoreProfile(const TCHAR* CommandLine)
{
    // FParse::Value alone would accept the first occurrence and hide conflicting selections.
    if (!CommandLine) { return ECoreProfile::Invalid; }
    ECoreProfile Selected = ECoreProfile::Core493;
    bool bSeen = false;
    while (*CommandLine)
    {
        while (FChar::IsWhitespace(*CommandLine)) { ++CommandLine; }
        const bool bQuoted = *CommandLine == TEXT('"');
        FString Argument;
        FParse::Token(CommandLine, Argument, false);
        if (!Argument.StartsWith(TEXT("-WarhammerCoreVersion")) && !Argument.StartsWith(TEXT("WarhammerCoreVersion")) &&
            !Argument.StartsWith(TEXT("/WarhammerCoreVersion")) && !Argument.StartsWith(TEXT("--WarhammerCoreVersion")))
        { continue; }
        // Token strips quotes around a whole argument but retains quotes around a value.
        if (bSeen || (bQuoted && (CommandLine[-1] != TEXT('"') || (*CommandLine && !FChar::IsWhitespace(*CommandLine)))) ||
            !Argument.RemoveFromStart(TEXT("-WarhammerCoreVersion=")))
        { return ECoreProfile::Invalid; }
        bSeen = true;
        if (Argument == TEXT("49.4.0") || Argument == TEXT("\"49.4.0\"")) { Selected = ECoreProfile::Core494; }
        else if (Argument != TEXT("49.3.0") && Argument != TEXT("\"49.3.0\"")) { return ECoreProfile::Invalid; }
    }
    return Selected;
}

bool ValidateEndpoint(const FString& Input, FString& OutEndpoint, FString& OutError)
{
    FString S = Input;
    if (S.EndsWith(TEXT("/"))) { S.LeftChopInline(1); }
    const FString Prefix(TEXT("http://127.0.0.1:"));
    if (!S.StartsWith(Prefix, ESearchCase::CaseSensitive)) { OutError = TEXT("Use an explicit loopback development URL: http://127.0.0.1:<port>."); return false; }
    const FString PortText = S.Mid(Prefix.Len());
    if (PortText.IsEmpty() || PortText.Len() > 5) { OutError = TEXT("Core port must be 1–65535."); return false; }
    for (TCHAR C : PortText) { if (C < TEXT('0') || C > TEXT('9')) { OutError = TEXT("Core endpoint must contain only a loopback host and numeric port."); return false; } }
    const int32 Port = FCString::Atoi(*PortText);
    if (Port <= 0 || Port > 65535) { OutError = TEXT("Core port must be 1–65535."); return false; }
    OutEndpoint = Prefix + FString::FromInt(Port); OutError.Reset(); return true;
}

bool ValidateSessionId(const FString& Input, FString& OutError)
{
    if (!SafeId(Input) || Exact(Input, TEXT(".")) || Exact(Input, TEXT("..")))
    {
        OutError = TEXT("Enter the exact Core session ID (up to 256 letters, digits, '-', '_', '.', or ':'); spaces and URL syntax are unsupported.");
        return false;
    }
    OutError.Reset(); return true;
}

bool ReadCreatedSession(const FString& Text, FMetadata& OutMetadata, FString& OutError, ECoreProfile Profile)
{
    TSharedPtr<FJsonObject> O; FMetadata Candidate;
    if (!Parse(Text, O, OutError)) { return false; }
    if (!Identity(O, Profile) || !String(O, TEXT("session_id"), Candidate.SessionId) || !SafeId(Candidate.SessionId) ||
        !String(O, TEXT("game_id"), Candidate.GameId) || Candidate.GameId.TrimStartAndEnd().IsEmpty() || !Revision(O, TEXT("session_revision"), Candidate.Revision) ||
        Candidate.Revision != 0 || !IsString(O, TEXT("session_state"), TEXT("created")) || !Scope(Object(O, TEXT("visibility")), true))
    {
        OutError = TEXT("Created session identity, revision or administrator scope differs from the selected Core build."); return false;
    }
    OutMetadata = MoveTemp(Candidate); OutError.Reset(); return true;
}

static bool ReadFinalResult(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer,
    FMetadata& Candidate)
{
    const auto Reason = Object(Metadata, TEXT("terminal_reason"));
    const auto Status = Object(Metadata, TEXT("lifecycle_status"));
    const auto Payload = Object(Status, TEXT("payload"));
    FString Message;
    FLiveCoreFinalResult Result;
    const TArray<TSharedPtr<FJsonValue>>* Scores = nullptr;
    if (!IsString(Reason, TEXT("code"), TEXT("game_complete")) || Reason->Values.Num() != 2 ||
        !String(Reason, TEXT("message"), Message) || Message.TrimStartAndEnd().IsEmpty() ||
        !IsString(Status, TEXT("message"), *Message) || !IsString(Status, TEXT("stage"), TEXT("complete")) ||
        !IsString(Status, TEXT("status_kind"), TEXT("terminal")) || Status->Values.Num() != 7 ||
        !Null(Status, TEXT("pending_request_id")) || !Null(Status, TEXT("decision_type")) || !Null(Status, TEXT("actor_id")) ||
        !String(Metadata, TEXT("projection_state_hash"), Result.ProjectionHash) || !FightHexId(Result.ProjectionHash) ||
        !IsString(Payload, TEXT("game_id"), *Candidate.GameId) ||
        !Revision(Payload, TEXT("battle_round"), Result.BattleRound) || Result.BattleRound <= 0 ||
        !MatchesInteger(Payload, TEXT("game_length_battle_rounds"), Result.BattleRound) ||
        !Array(Payload, TEXT("final_scores"), Scores) || Scores->Num() != 2 ||
        !Boolean(Payload, TEXT("is_draw"), Result.bDraw) ||
        !StringIds(Payload, TEXT("winner_player_ids"), Result.WinnerPlayerIds)) { return false; }

    for (const auto& Item : *Scores)
    {
        const auto Row = Item.IsValid() && Item->Type == EJson::Object ? Item->AsObject() : nullptr;
        FString Player;
        int64 Total;
        if (!String(Row, TEXT("player_id"), Player) || !KnownPlayer(Player) || Row->Values.Num() != 2 ||
            !Revision(Row, TEXT("victory_points"), Total) || Total > MAX_int32) { return false; }
        int32& Score = Exact(Player, TEXT("player-a")) ? Result.VictoryA : Result.VictoryB;
        if (Score != INDEX_NONE) { return false; }
        Score = static_cast<int32>(Total);
    }
    // The projection hash covers the board, not lifecycle metadata. Match the
    // final rows to Core's audit here, then bind its raw balances to the board.
    const TArray<TSharedPtr<FJsonValue>>* Audited = nullptr;
    FString ResultId;
    if (!String(Payload, TEXT("result_id"), ResultId) || ResultId.TrimStartAndEnd().IsEmpty() ||
        !Array(Object(Payload, TEXT("scoring_audit")), TEXT("player_scores"), Audited) || Audited->Num() != 2)
    { return false; }
    for (const auto& Item : *Audited)
    {
        const auto Row = Item.IsValid() && Item->Type == EJson::Object ? Item->AsObject() : nullptr;
        FString Player;
        int64 Raw;
        if (!String(Row, TEXT("player_id"), Player) || !KnownPlayer(Player) ||
            !Revision(Row, TEXT("raw_victory_points"), Raw) || Raw > MAX_int32) { return false; }
        const bool bA = Exact(Player, TEXT("player-a"));
        int32& Balance = bA ? Result.RawVictoryA : Result.RawVictoryB;
        if (Balance != INDEX_NONE || !MatchesInteger(Row, TEXT("victory_points"), bA ? Result.VictoryA : Result.VictoryB))
        { return false; }
        Balance = static_cast<int32>(Raw);
    }
    if (!Result.HasPublicOutcome()) { return false; }
    Result.SessionId = Candidate.SessionId;
    Result.GameId = Candidate.GameId;
    Result.ViewerPlayerId = Viewer;
    Result.Revision = Candidate.Revision;
    Candidate.FinalResult = MoveTemp(Result);
    return true;
}

bool ReadDelayedSpectator(const TArray<uint8>& Body, const FString& ExpectedSessionId,
    int64 MinimumRevision, ECoreProfile Profile, FDelayedSpectatorDetails& Out)
{
    FString Text, Error, GameId;
    TSharedPtr<FJsonObject> Root;
    FDelayedSpectatorDetails Candidate;
    if (!ValidateSessionId(ExpectedSessionId, Error) || !DecodeUtf8(Body, Text) || !Parse(Text, Root, Error) ||
        !Identity(Root, Profile) || !IsString(Root, TEXT("session_id"), *ExpectedSessionId) ||
        !String(Root, TEXT("game_id"), GameId) || !Exact(TEXT("session-") + GameId, ExpectedSessionId) ||
        !Revision(Root, TEXT("session_revision"), Candidate.Revision) || Candidate.Revision < MinimumRevision ||
        !Null(Root, TEXT("last_activity_at"))) { return false; }

    const auto Policy = Object(Root, TEXT("visibility"));
    int64 Delay;
    bool bMutate, bSubmit, bOmniscient;
    if (!IsString(Policy, TEXT("role"), TEXT("delayed_spectator")) || Policy->Values.Num() != 6 ||
        !Null(Policy, TEXT("player_id")) || !Revision(Policy, TEXT("delay_revisions"), Delay) || Delay != 1 ||
        !Boolean(Policy, TEXT("may_mutate_lifecycle"), bMutate) || bMutate ||
        !Boolean(Policy, TEXT("may_submit_decision"), bSubmit) || bSubmit ||
        !Boolean(Policy, TEXT("omniscient"), bOmniscient) || bOmniscient) { return false; }

    // Core chooses the delayed snapshot. Just after start it can still be "created".
    // Never retain a message, pending identity, result payload, hash or cursor.
    const auto Status = Object(Root, TEXT("lifecycle_status"));
    if (!String(Root, TEXT("session_state"), Candidate.Lifecycle) ||
        !String(Status, TEXT("stage"), Candidate.Stage)) { return false; }
    const bool bSetup = Exact(Candidate.Stage, TEXT("setup"));
    // The opt-in observer covers delayed setup only. Preserve the 49.3 lifecycle policy.
    if (Profile == ECoreProfile::Core494 && !bSetup) { return false; }
    const bool bAdvanced = IsString(Status, TEXT("status_kind"), TEXT("advanced"));
    if (Exact(Candidate.Lifecycle, TEXT("created")))
    {
        if (!bSetup || !bAdvanced || !Null(Root, TEXT("terminal_reason"))) { return false; }
    }
    else if (Exact(Candidate.Lifecycle, TEXT("active")))
    {
        // A committed rejection can be the preceding delayed snapshot.
        // The observer still sees only the session state, stage and revision.
        const bool bActiveStatus = bAdvanced || IsString(Status, TEXT("status_kind"), TEXT("waiting_for_decision")) ||
            IsString(Status, TEXT("status_kind"), TEXT("invalid")) || IsString(Status, TEXT("status_kind"), TEXT("unsupported"));
        if ((!bSetup && !Exact(Candidate.Stage, TEXT("battle"))) || !bActiveStatus ||
            !Null(Root, TEXT("terminal_reason"))) { return false; }
    }
    else if (Exact(Candidate.Lifecycle, TEXT("terminal")))
    {
        if (!Exact(Candidate.Stage, TEXT("complete")) || !IsString(Status, TEXT("status_kind"), TEXT("terminal")) ||
            !IsString(Object(Root, TEXT("terminal_reason")), TEXT("code"), TEXT("game_complete"))) { return false; }
    }
    else { return false; }
    Out = MoveTemp(Candidate);
    return true;
}

bool ReadExistingSession(const FString& Text, const FString& ExpectedSessionId, FMetadata& OutMetadata, FString& OutError,
    const FString& ExpectedViewerPlayerId, ECoreProfile Profile)
{
    if (!KnownPlayer(ExpectedViewerPlayerId)) { OutError = TEXT("Unsupported expected player identity."); return false; }
    if (!ValidateSessionId(ExpectedSessionId, OutError)) { return false; }
    TSharedPtr<FJsonObject> O; FMetadata Candidate;
    if (!Parse(Text, O, OutError)) { return false; }
    const auto Visibility = Object(O, TEXT("visibility"));
    bool bMayMutateLifecycle, bMaySubmitDecision, bOmniscient;
    int64 DelayRevisions;
    if (!Identity(O, Profile) || !String(O, TEXT("session_id"), Candidate.SessionId) || !Exact(Candidate.SessionId, ExpectedSessionId) ||
        !String(O, TEXT("game_id"), Candidate.GameId) || Candidate.GameId.TrimStartAndEnd().IsEmpty() || !Revision(O, TEXT("session_revision"), Candidate.Revision) ||
        !Scope(Visibility, false, ExpectedViewerPlayerId) || !Revision(Visibility, TEXT("delay_revisions"), DelayRevisions) || DelayRevisions != 0 ||
        !Boolean(Visibility, TEXT("may_mutate_lifecycle"), bMayMutateLifecycle) || bMayMutateLifecycle ||
        !Boolean(Visibility, TEXT("may_submit_decision"), bMaySubmitDecision) || !bMaySubmitDecision ||
        !Boolean(Visibility, TEXT("omniscient"), bOmniscient) || bOmniscient || !Null(O, TEXT("last_activity_at")))
    {
        OutError = TEXT("Existing session identity, revision or expected authenticated player scope differs from the selected Core build.");
        return false;
    }
    FString Lifecycle;
    if (!String(O, TEXT("session_state"), Lifecycle))
    { OutError = TEXT("Existing session metadata has no supported lifecycle state."); return false; }
    const auto Status = Object(O, TEXT("lifecycle_status"));
    if (Exact(Lifecycle, TEXT("terminal")))
    {
        if (!ReadFinalResult(O, ExpectedViewerPlayerId, Candidate))
        { OutError = TEXT("Core supplied an unsupported or inconsistent final game result."); return false; }
    }
    else if (!Exact(Lifecycle, TEXT("active")) || !Null(O, TEXT("terminal_reason")) ||
        IsString(Status, TEXT("status_kind"), TEXT("terminal")) || IsString(Status, TEXT("stage"), TEXT("complete")))
    {
        OutError = TEXT("Only active games and verified completed games can be opened.");
        return false;
    }
    OutMetadata = MoveTemp(Candidate); OutError.Reset(); return true;
}

// Read only visible mission IDs and state for this viewer. Selection
// payloads, including owner-only instructions, are never display strings.
static FString TacticalTitle(const FString& Id)
{
    static const TCHAR* Titles[] = {
        TEXT("A Grievous Blow"), TEXT("A Tempting Target"), TEXT("Assassination"), TEXT("Beacon"),
        TEXT("Behind Enemy Lines"), TEXT("Bring It Down"), TEXT("Burden of Trust"), TEXT("Centre Ground"),
        TEXT("Cleanse"), TEXT("Defend Stronghold"), TEXT("Display of Might"), TEXT("Engage on All Fronts"),
        TEXT("Forward Position"), TEXT("No Prisoners"), TEXT("Outflank"), TEXT("Overwhelming Force"),
        TEXT("Plunder"), TEXT("Secure No Man's Land")
    };
    for (const TCHAR* Title : Titles)
    {
        const auto Key = FString(Title).ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT(" "), TEXT("-"));
        if (Exact(Id, Key)) { return Title; }
    }
    return {};
}

static bool RevealedTactical(const TSharedPtr<FJsonObject>& Projection, const FString& Viewer)
{
    const TArray<TSharedPtr<FJsonValue>>* Choices = nullptr;
    if (!Array(Projection, TEXT("public_secondary_mission_choices"), Choices)) { return false; }
    bool bFound = false;
    for (const auto& V : *Choices)
    {
        if (V->Type != EJson::Object) { return false; }
        const auto Choice = V->AsObject();
        if (!IsString(Choice, TEXT("player_id"), *Viewer)) { continue; }
        bool bSelected = false, bHidden = true;
        if (bFound || !Boolean(Choice, TEXT("selected"), bSelected) || !bSelected ||
            !Boolean(Choice, TEXT("hidden"), bHidden) || bHidden ||
            !IsString(Choice, TEXT("mode"), TEXT("tactical")) ||
            !ExactStrings(Choice, TEXT("fixed_mission_ids"), {})) { return false; }
        bFound = true;
    }
    return bFound;
}

// Core #877 on 49.3 and 49.4. discard events can publish the entire selection. Only keep
// the titles eligible for these controls, never a copy of the selection.
static bool NoPrivateTacticalChoice(const TSharedPtr<FJsonObject>& Card, const FString& Id)
{
    if (Null(Card, TEXT("selection_payload"))) { return true; }
    const auto Selection = Object(Card, TEXT("selection_payload"));
    bool bResolved = false;
    FString Objective;
    const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
    // A Tempting Target is chosen publicly. Resolution flags and scoring record
    // references carry no unit choice. A skipped guard still resolves an objective.
    return Selection && Selection->Values.Num() == 7 &&
        Null(Selection, TEXT("beacon_unit_instance_id")) &&
        Null(Selection, TEXT("guard_selection_battle_round")) &&
        ExactStrings(Selection, TEXT("guarded_objective_unit_ids"), {}) &&
        ExactStrings(Selection, TEXT("resolved_guard_objective_ids"), {}) &&
        (Null(Selection, TEXT("tempting_objective_id")) || (Exact(Id, TEXT("a-tempting-target")) &&
            String(Selection, TEXT("tempting_objective_id"), Objective))) &&
        Boolean(Selection, TEXT("when_drawn_resolved"), bResolved) &&
        Array(Selection, TEXT("resolved_objective_control_record_ids"), Records) &&
        !Records->ContainsByPredicate([](const auto& Record) { return Record->Type != EJson::String || Record->AsString().IsEmpty(); });
}

static TArray<FString> ActiveTacticalCards(const TSharedPtr<FJsonObject>& Projection, const FString& Viewer,
    TSet<FString>& PublicDiscards)
{
    const TArray<TSharedPtr<FJsonValue>>* Cards = nullptr;
    int64 Round = 0;
    if (!IsString(Projection, TEXT("stage"), TEXT("battle")) || !Revision(Projection, TEXT("battle_round"), Round) ||
        !RevealedTactical(Projection, Viewer) || !Array(Projection, TEXT("public_secondary_mission_card_states"), Cards))
    { return {}; }
    TArray<FString> Titles;
    for (const auto& V : *Cards)
    {
        if (V->Type != EJson::Object) { continue; }
        const auto Card = V->AsObject();
        bool bHidden = true;
        if (!IsString(Card, TEXT("player_id"), *Viewer) || !IsString(Card, TEXT("mode"), TEXT("tactical")) ||
            !Boolean(Card, TEXT("hidden"), bHidden) || bHidden || !IsString(Card, TEXT("status"), TEXT("active"))) { continue; }
        FString Id, Source;
        int64 Origin = 0;
        if (!String(Card, TEXT("secondary_mission_id"), Id) || !Revision(Card, TEXT("battle_round"), Origin) ||
            Origin < 1 || Origin > Round || !String(Card, TEXT("source_result_id"), Source) || Source.TrimStartAndEnd().IsEmpty() ||
            !Null(Card, TEXT("scored_transaction_id")) || !Null(Card, TEXT("discarded_result_id"))) { return {}; }
        FString Title = TacticalTitle(Id);
        if (Title.IsEmpty() || Titles.Contains(Title)) { return {}; }
        if (NoPrivateTacticalChoice(Card, Id)) { PublicDiscards.Add(Title); }
        Titles.Add(MoveTemp(Title));
    }
    return Titles;
}

// Ordinary single and multi-card discards also publish full card states.
static bool PublicDiscardSet(const TSharedPtr<FJsonObject>& Choice, const FString& OptionId,
    const FString& Viewer, const TSet<FString>& PublicDiscards)
{
    const TArray<TSharedPtr<FJsonValue>>* Ids = nullptr;
    if (!IsString(Choice, TEXT("player_id"), *Viewer) || !Array(Choice, TEXT("secondary_mission_ids"), Ids) ||
        Ids->IsEmpty() || Ids->Num() > PublicDiscards.Num()) { return false; }
    TArray<FString> Targets;
    for (const auto& Id : *Ids)
    {
        if (Id->Type != EJson::String || !PublicDiscards.Contains(TacticalTitle(Id->AsString())) ||
            Targets.Contains(Id->AsString())) { return false; }
        Targets.Add(Id->AsString());
    }
    return Exact(OptionId, TEXT("discard:") + FString::Join(Targets, TEXT("+")));
}

namespace Pledge
{
constexpr const TCHAR* Type = TEXT("submit_faction_rule_battle_round_quantity");
constexpr const TCHAR* Label = TEXT("Pledge enemy units destroyed this battle round");
constexpr const TCHAR* ProfileId = TEXT("000004077:fulgrim-epic-hero");

// This first editor supports the two Warlords at the opening Command step.
// Match the model Core selected to the visible card and the acting player's roster.
static bool MatchesBoard(const FLiveCoreState& State, const FLiveCorePledgeOffer& Offer)
{
    const auto& Points = State.PublicPoints;
    if (!Points || Points->CommandA || Points->CommandB || Points->VictoryA || Points->VictoryB ||
        !Exact(Points->SessionId, Offer.SessionId) || !Exact(Points->ViewerPlayerId, Offer.ViewerId) ||
        Points->Revision != Offer.Revision || Points->ProjectionVersion != Offer.ProjectionVersion ||
        State.Models.Num() != 2 || State.UnplacedModelCount || !State.bHasPublicArmyRosters ||
        State.PublicArmyRosters.Num() != 2) { return false; }

    const auto* Roster = State.PublicArmyRosters.FindByPredicate([](const auto& R)
        { return Exact(R.PlayerId, TEXT("player-a")); });
    if (!Roster || !State.PublicArmyRosters.ContainsByPredicate([](const auto& R)
            { return Exact(R.PlayerId, TEXT("player-b")); }) ||
        !Exact(Roster->FactionId, TEXT("emperors-children")) || Roster->DetachmentIds.Num() != 1 ||
        !Exact(Roster->DetachmentIds[0], TEXT("coterie-of-the-conceited")) ||
        !Roster->Warlord || Roster->Warlord->ModelIndex != 1 || !Exact(Roster->Warlord->ModelProfileId, ProfileId) ||
        Roster->UnitSelectionIds.Num() != 1 || !Exact(Roster->UnitSelectionIds[0], Roster->Warlord->UnitSelectionId))
    { return false; }

    bool bFound = false;
    for (const auto& Model : State.Models)
    {
        if (!Model.Wounds || Model.Wounds->Starting != 16 || Model.Wounds->Remaining != 16 ||
            !SafeId(Model.PlacedUnitId)) { return false; }
        if (Exact(Model.Id, Offer.ModelId))
        {
            if (bFound || !Exact(Model.OwnerPlayerId, Offer.ViewerId) || !Exact(Model.PlacedUnitId, Offer.UnitId))
            { return false; }
            bFound = true;
        }
        else if (!Exact(Model.OwnerPlayerId, TEXT("player-b")) || Exact(Model.PlacedUnitId, Offer.UnitId))
        { return false; }
    }
    return bFound;
}

static bool Interaction(const TSharedPtr<FJsonObject>& Request, const FString& ModelId)
{
    constexpr const TCHAR* Schema = TEXT("proposal-payload.schema.json#/$defs/battle_round_quantity");
    constexpr const TCHAR* Submit = TEXT("submit_parameterized_payload");
    const auto UI = Object(Request, TEXT("interaction"));
    const auto Limits = Object(UI, TEXT("constraints"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(Request, TEXT("options"), Options) || Options->Num() != 1 || (*Options)[0]->Type != EJson::Object ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 || (*Variants)[0]->Type != EJson::Object)
    { return false; }
    const auto Option = (*Options)[0]->AsObject();
    const auto Payload = Object(Option, TEXT("payload"));
    const auto Variant = (*Variants)[0]->AsObject();
    return IsString(Option, TEXT("option_id"), Submit) && Option->Values.Num() == 3 &&
        IsString(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) &&
        IsString(Payload, TEXT("submission_kind"), TEXT("parameterized")) && Payload->Values.Num() == 1 &&
        UI->Values.Num() == 9 && IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        IsString(UI, TEXT("interaction_kind"), TEXT("quantity_selection")) &&
        IsString(UI, TEXT("submission_kind"), TEXT("parameterized")) &&
        IsString(UI, TEXT("proposal_kind"), TEXT("battle_round_quantity")) &&
        ExactStrings(UI, TEXT("selected_entity_ids"), {*ModelId}) && ExactStrings(UI, TEXT("required_inputs"), {TEXT("quantity")}) &&
        IsString(Hints, TEXT("confirm_label"), TEXT("Confirm Quantity")) && Null(Hints, TEXT("decline_label")) &&
        Hints->Values.Num() == 2 && Variant->Values.Num() == 5 &&
        IsString(Variant, TEXT("variant_id"), TEXT("battle_round_quantity")) &&
        IsString(Variant, TEXT("interaction_kind"), TEXT("quantity_selection")) &&
        IsString(Variant, TEXT("display_label"), TEXT("Confirm Quantity")) &&
        IsString(Variant, TEXT("proposal_schema_ref"), Schema) && ExactStrings(Variant, TEXT("required_inputs"), {TEXT("quantity")}) &&
        ExactStrings(Limits, TEXT("candidate_option_ids"), {Submit}) && Limits->Values.Num() == 12 &&
        ExactStrings(Limits, TEXT("entity_kinds"), {}) && ExactStrings(Limits, TEXT("placement_kinds"), {}) &&
        Null(Limits, TEXT("exact_model_count")) && Null(Limits, TEXT("maximum_distance_in")) &&
        Null(Limits, TEXT("minimum_enemy_distance_in")) && Null(Limits, TEXT("may_enter_engagement_range")) &&
        Null(Limits, TEXT("must_preserve_coherency")) && Null(Limits, TEXT("minimum_selections")) &&
        Null(Limits, TEXT("maximum_selections")) && IsString(Limits, TEXT("proposal_schema_ref"), Schema) &&
        IsString(Limits, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json"));
}

static TSharedPtr<const FLiveCorePledgeOffer> Read(const TSharedPtr<FJsonObject>& View,
    const TSharedPtr<FJsonObject>& Request, const FLiveCoreState& State, const FString& GameId)
{
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Proposal = Object(View, TEXT("pending_proposal"));
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    FLiveCorePledgeOffer Offer;
    Offer.SessionId = State.SessionId;
    Offer.GameId = GameId;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    if (!Exact(Offer.ViewerId, TEXT("player-a")) || !SafeId(Offer.SessionId) || !SafeId(GameId) ||
        !SafeId(Offer.RequestId) || Exact(Offer.RequestId, TEXT("hidden-request")) ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !IsString(View, TEXT("current_battle_phase"), TEXT("command")) ||
        !ExactStrings(View, TEXT("player_ids"), {TEXT("player-a"), TEXT("player-b")}) ||
        !IsString(View, TEXT("active_player_id"), *Offer.ViewerId) ||
        !Revision(View, TEXT("battle_round"), Offer.Round) || Offer.Round != 1 ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) || Request->Values.Num() != 8 ||
        !String(Payload, TEXT("model_instance_id"), Offer.ModelId) || !SafeId(Offer.ModelId) ||
        !String(Payload, TEXT("label"), Offer.Label) || !Exact(Offer.Label, Label) || Payload->Values.Num() != 6 ||
        !IsString(Proposal, TEXT("request_id"), *Offer.RequestId) || !IsString(Proposal, TEXT("actor_id"), *Offer.ViewerId) ||
        !IsString(Proposal, TEXT("decision_type"), Type) || Proposal->Values.Num() != 9 ||
        !IsString(Board, TEXT("request_id"), *Offer.RequestId) || Board->Values.Num() != 5 ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {*Offer.ModelId}) ||
        !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) || !ExactStrings(Board, TEXT("path_overlays"), {}) ||
        !ExactStrings(Board, TEXT("measurement_overlays"), {}) || !Interaction(Request, Offer.ModelId))
    { return {}; }

    // The context is flat on this request. The separate proposal adds only its identities.
    for (const auto& Context : {Payload, Proposal})
    {
        if (!IsString(Context, TEXT("game_id"), *GameId) || !MatchesInteger(Context, TEXT("battle_round"), Offer.Round) ||
            !IsString(Context, TEXT("label"), Label) || !IsString(Context, TEXT("model_instance_id"), *Offer.ModelId) ||
            !IsString(Context, TEXT("hook_id"), TEXT("warhammer_40000_11th:emperors_children:coterie:pledges:start")) ||
            !IsString(Context, TEXT("source_rule_id"),
                TEXT("gw-11e-faction-detachments-2026-27:detachment:emperors-children:coterie-of-the-conceited")))
        { return {}; }
    }
    for (const auto& Model : State.Models)
    {
        const auto Card = Object(Object(View, TEXT("model_display_by_id")), *Model.Id);
        const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *Model.PlacedUnitId);
        if (!IsString(Card, TEXT("model_profile_id"), ProfileId) ||
            !IsString(Card, TEXT("datasheet_id"), TEXT("000004077")) ||
            !IsString(Unit, TEXT("datasheet_id"), TEXT("000004077")) ||
            !ExactStrings(Unit, TEXT("model_instance_ids"), {*Model.Id})) { return {}; }
        if (Exact(Model.Id, Offer.ModelId)) { Offer.UnitId = Model.PlacedUnitId; }
    }
    if (!MatchesBoard(State, Offer)) { return {}; }
    return MakeShared<FLiveCorePledgeOffer>(MoveTemp(Offer));
}
}

bool CanReviewPledge(const FLiveCoreState& State)
{
    const auto& Offer = State.CoteriePledge;
    return Offer && State.DecisionPresentation == ELiveCoreDecisionPresentation::CoteriePledge &&
        State.bHasSession && !State.bBusy && !State.bUnknown && !State.bCanReconcile && !State.bHandoffPending &&
        !State.bDisplayDeclineSnapshot && !State.FinalResult && State.Options.IsEmpty() &&
        !State.Deployment && !State.Melee && !State.Shooting && !State.HeroicIntervention && !State.Overwatch &&
        !State.Counteroffensive && Exact(State.Phase, TEXT("battle / command")) &&
        Exact(State.ViewerPlayerId, TEXT("player-a")) && Exact(State.ViewerPlayerId, Offer->ViewerId) &&
        Exact(State.RequestType, Pledge::Type) && Exact(State.RequestId, Offer->RequestId) &&
        Exact(State.SessionId, Offer->SessionId) && State.SessionRevision >= 0 &&
        State.SessionRevision < E01::MaximumExactRevision && State.SessionRevision == State.ProjectionRevision &&
        State.ProjectionRevision == Offer->Revision && State.ProjectionVersion == Offer->ProjectionVersion &&
        Offer->ProjectionVersion != 0 && Offer->Round == 1 && Exact(Offer->Label, Pledge::Label) &&
        Pledge::MatchesBoard(State, *Offer);
}

bool ParsePledgeQuantity(const FString& Text, int64& OutQuantity)
{
    // Core sets no upper limit. Restrict this client to its exact integer wire range.
    if (Text.IsEmpty() || Text.Len() > 16) { return false; }
    int64 Value = 0;
    for (const TCHAR Digit : Text)
    {
        if (Digit < TEXT('0') || Digit > TEXT('9')) { return false; }
        Value = Value * 10 + (Digit - TEXT('0'));
    }
    if (Value > E01::MaximumExactRevision) { return false; }
    OutQuantity = Value;
    return true;
}

static bool TacticalInteraction(const TSharedPtr<FJsonObject>& Request, const TCHAR* Kind,
    const TArray<FLiveCoreOption>& Options)
{
    const auto UI = Object(Request, TEXT("interaction"));
    const auto Limits = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Ids = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!IsString(UI, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) ||
        !IsString(UI, TEXT("submission_kind"), TEXT("finite")) || !Null(UI, TEXT("proposal_kind")) ||
        !IsString(UI, TEXT("interaction_kind"), Kind) ||
        !ExactStrings(UI, TEXT("required_inputs"), {TEXT("selected_option")}) ||
        !ExactStrings(UI, TEXT("selected_entity_ids"), {}) ||
        !Array(Limits, TEXT("candidate_option_ids"), Ids) || Ids->Num() != Options.Num() ||
        !ExactStrings(Limits, TEXT("entity_kinds"), {}) || !Null(Limits, TEXT("proposal_schema_ref")) ||
        !IsString(Limits, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json")) ||
        !MatchesInteger(Limits, TEXT("minimum_selections"), 1) || !MatchesInteger(Limits, TEXT("maximum_selections"), 1) ||
        !Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    for (int32 Index = 0; Index < Ids->Num(); ++Index)
    {
        const auto& Id = (*Ids)[Index];
        if (Id->Type != EJson::String || !Exact(Id->AsString(), Options[Index].Id)) { return false; }
    }
    const auto Variant = (*Variants)[0]->AsObject();
    return IsString(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        IsString(Variant, TEXT("interaction_kind"), Kind) && Null(Variant, TEXT("proposal_schema_ref")) &&
        ExactStrings(Variant, TEXT("required_inputs"), {TEXT("selected_option")});
}

static bool CommandInteraction(const TSharedPtr<FJsonObject>& Request, const FLiveCoreState& State, bool bOpportunity)
{
    const TCHAR* Confirm = bOpportunity ? TEXT("Resolve Opportunity") : TEXT("Confirm Option");
    if (!TacticalInteraction(Request, bOpportunity ? TEXT("opportunity_window") : TEXT("finite_option_list"), State.Options)) { return false; }
    const auto UI = Object(Request, TEXT("interaction"));
    const auto Hints = Object(UI, TEXT("display_hints"));
    const auto Limits = Object(UI, TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Variants = nullptr;
    if (!Array(UI, TEXT("submission_variants"), Variants) || Variants->Num() != 1 ||
        (*Variants)[0]->Type != EJson::Object) { return false; }
    const auto Variant = (*Variants)[0]->AsObject();
    return UI->Values.Num() == 9 && IsString(Hints, TEXT("confirm_label"), Confirm) &&
        (bOpportunity ? IsString(Hints, TEXT("decline_label"), TEXT("Decline")) : Null(Hints, TEXT("decline_label"))) &&
        Hints->Values.Num() == 2 && Variant->Values.Num() == 5 &&
        IsString(Variant, TEXT("display_label"), Confirm) && Limits->Values.Num() == 12 &&
        ExactStrings(Limits, TEXT("placement_kinds"), {}) && Null(Limits, TEXT("exact_model_count")) &&
        Null(Limits, TEXT("maximum_distance_in")) && Null(Limits, TEXT("minimum_enemy_distance_in")) &&
        Null(Limits, TEXT("may_enter_engagement_range")) && Null(Limits, TEXT("must_preserve_coherency"));
}

namespace CommandModes
{
constexpr TCHAR Type[] = TEXT("select_faction_rule_command_phase_start_option");
constexpr TCHAR Hook[] = TEXT("catalog-ir:command-phase-ability-mode");
constexpr TCHAR Kind[] = TEXT("catalog_command_phase_ability_mode");
constexpr TCHAR OptionPrefix[] = TEXT("catalog-ir:command-phase-ability-mode:");

// This decision type is shared by unrelated faction hooks. Check both payload copies
// before routing so a damaged request cannot expose these modes as generic actions.
static bool Mentions(const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options)
{
    const auto IsMode = [](const TSharedPtr<FJsonObject>& Row)
    {
        return IsString(Row, TEXT("hook_id"), Hook) || IsString(Row, TEXT("submission_kind"), Kind) ||
            Field(Row, TEXT("available_mode_source_rule_ids")) || Field(Row, TEXT("selected_mode_source_rule_id")) ||
            Field(Row, TEXT("selected_mode_name")) || Field(Row, TEXT("selected_mode_semantic"));
    };
    if (IsMode(Object(Request, TEXT("payload")))) { return true; }
    const auto Limits = Object(Object(Request, TEXT("interaction")), TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Ids = nullptr;
    if (Array(Limits, TEXT("candidate_option_ids"), Ids) && Ids->ContainsByPredicate([](const auto& Id)
        { return Id->Type == EJson::String && Id->AsString().StartsWith(OptionPrefix); })) { return true; }
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        FString Id;
        if (IsMode(Object(Option, TEXT("payload"))) ||
            (String(Option, TEXT("option_id"), Id) && Id.StartsWith(OptionPrefix)))
        { return true; }
    }
    return false;
}

static bool TextField(const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, FString& Out)
{
    if (!String(Row, Key, Out) || Out.TrimStartAndEnd().IsEmpty()) { return false; }
    for (TCHAR C : Out) { if (C < TEXT(' ') || C == 127) { return false; } }
    return true;
}

static bool MatchesOptionSource(const FString& Id, const FString& ModelId)
{
    // Viewer aliases are opaque. A literal catalog ID also identifies the physical source.
    if (!Id.StartsWith(OptionPrefix)) { return true; }
    const FString Prefix = FString(OptionPrefix) + ModelId + TEXT(":");
    return Id.StartsWith(Prefix, ESearchCase::CaseSensitive) && !Id.Mid(Prefix.Len()).TrimStartAndEnd().IsEmpty();
}

static bool OffBoardSource(const TSharedPtr<FJsonObject>& Model, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreAbilityModes& Offer)
{
    if (MatchesUnitLocation(Model, ELiveCoreUnitLocation::Reserve, FString())) { return true; }
    const auto Context = Object(Model, TEXT("state_context"));
    if (!Context || Context->Values.Num() != 2 || !Null(Model, TEXT("pose"))) { return false; }
    if (IsString(Model, TEXT("state"), TEXT("embarked")))
    {
        // An arrived unit can embark with its original reserve kind still recorded.
        FString Transport;
        return TextField(Context, TEXT("transport_unit_instance_id"), Transport) &&
            !Exact(Transport, Offer.UnitId) && !Exact(Transport, Offer.RulesUnitId) &&
            (Null(Context, TEXT("reserve_kind")) || KnownReserveKind(Context));
    }
    // Core keys the reserve record by rules unit. A separate attached component
    // can be undeployed while the root carries the reserve status.
    if (!IsString(Model, TEXT("state"), TEXT("undeployed")) || Exact(Offer.UnitId, Offer.RulesUnitId) ||
        !Null(Context, TEXT("reserve_kind")) || !Null(Context, TEXT("transport_unit_instance_id"))) { return false; }
    for (const auto& Pair : Models->Values)
    {
        const auto Root = Pair.Value->AsObject();
        if (IsString(Root, TEXT("unit_instance_id"), *Offer.RulesUnitId) &&
            IsString(Root, TEXT("rules_unit_instance_id"), *Offer.RulesUnitId) &&
            IsString(Root, TEXT("owner_player_id"), *Offer.ViewerId) &&
            MatchesUnitLocation(Root, ELiveCoreUnitLocation::Reserve, FString())) { return true; }
    }
    return false;
}

static bool BindSource(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Models,
    const FLiveCoreState& State, FLiveCoreAbilityModes& Offer)
{
    const auto Model = Object(Models, *Offer.ModelId);
    const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *Offer.UnitId);
    const auto Card = Object(Object(View, TEXT("model_display_by_id")), *Offer.ModelId);
    FString Name, Profile, Sheet;
    TArray<FString> Members;
    // Attached models keep their physical component card even when the rules unit differs.
    if (!IsString(Model, TEXT("owner_player_id"), *Offer.ViewerId) ||
        !IsString(Model, TEXT("unit_instance_id"), *Offer.UnitId) ||
        !IsString(Model, TEXT("rules_unit_instance_id"), *Offer.RulesUnitId) ||
        !VisibleCardForUnit(Unit, Offer.UnitId) || !VisibleCardForUnit(Card, Offer.UnitId) ||
        !IsString(Unit, TEXT("owner_player_id"), *Offer.ViewerId) ||
        !StringIds(Unit, TEXT("model_instance_ids"), Members) ||
        !Members.ContainsByPredicate([&](const auto& Id) { return Exact(Id, Offer.ModelId); }) ||
        !IsString(Card, TEXT("model_instance_id"), *Offer.ModelId) ||
        !String(Unit, TEXT("datasheet_id"), Sheet) || !IsString(Card, TEXT("datasheet_id"), *Sheet) ||
        !String(Card, TEXT("model_profile_id"), Profile) || !TextField(Unit, TEXT("unit_display_name"), Name))
    { return false; }
    Offer.bPlaced = IsString(Model, TEXT("state"), TEXT("placed"));
    if (Offer.bPlaced)
    {
        const auto* Token = State.Models.FindByPredicate([&](const auto& Row) { return Exact(Row.Id, Offer.ModelId); });
        if (!MatchesUnitLocation(Model, ELiveCoreUnitLocation::Battlefield, FString()) ||
            !Token || (!Token->PlacedUnitId.IsEmpty() && !Exact(Token->PlacedUnitId, Offer.UnitId))) { return false; }
        // This optional ordinary-unit link can be empty on a board with attached components.
        Offer.PlacedUnitId = Token->PlacedUnitId;
    }
    else if (!OffBoardSource(Model, Models, Offer)) { return false; }

    // The roster is optional. Only identify a Warlord when a sole selection
    // and a sole bearer make the profile and one-based index unambiguous.
    const auto* Roster = State.PublicArmyRosters.FindByPredicate(
        [&](const auto& Row) { return Exact(Row.PlayerId, Offer.ViewerId); });
    const bool bWarlord = Members.Num() == 1 && Roster && Roster->UnitSelectionIds.Num() == 1 &&
        Roster->Warlord && Roster->Warlord->ModelIndex == 1 && Exact(Roster->Warlord->ModelProfileId, Profile) &&
        Exact(Roster->Warlord->UnitSelectionId, Roster->UnitSelectionIds[0]) &&
        Exact(Offer.UnitId, Roster->ArmyId + TEXT(":") + Roster->Warlord->UnitSelectionId);
    Offer.Summary = FString::Printf(TEXT("Your %s   /   %s\nUnit   /   %s"),
        bWarlord ? TEXT("Warlord") : TEXT("unit"), *Name, *Offer.UnitId);
    if (Members.Num() > 1) { Offer.Summary += TEXT("\nModel   /   ") + Offer.ModelId; }
    Offer.Summary += TEXT("\n\nChoose one mode during your opponent's Command phase. Submit now sends it immediately.");
    return true;
}

static TSharedPtr<const FLiveCoreAbilityModes> Read(const TSharedPtr<FJsonObject>& View,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FString& Game)
{
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Payload = Object(Request, TEXT("payload"));
    FLiveCoreAbilityModes Offer;
    Offer.SessionId = State.SessionId;
    Offer.GameId = Game;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    TArray<FString> Rules, Players;
    FString Hash;
    bool bNonActive = false;
    if (!Exact(State.RequestType, Type) || !SafeId(Game) || !SafeId(Offer.SessionId) ||
        !ScoringAlias(Offer.RequestId, TEXT("view-request-")) || Request->Values.Num() != 8 ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !IsString(View, TEXT("current_battle_phase"), TEXT("command")) || !Null(View, TEXT("pending_proposal")) ||
        !Revision(View, TEXT("battle_round"), Offer.Round) || Offer.Round < 1 ||
        !String(View, TEXT("active_player_id"), Offer.ActivePlayerId) || !KnownPlayer(Offer.ActivePlayerId) ||
        Exact(Offer.ActivePlayerId, Offer.ViewerId) || !StringIds(View, TEXT("player_ids"), Players) || Players.Num() != 2 ||
        !KnownPlayer(Players[0]) || !KnownPlayer(Players[1]) || !ExactStrings(View, TEXT("nested_interaction_requests"), {}) ||
        !IsString(Board, TEXT("request_id"), *Offer.RequestId) || Board->Values.Num() != 5 ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(Board, TEXT("path_overlays"), {}) || !ExactStrings(Board, TEXT("measurement_overlays"), {}) ||
        !CommandInteraction(Request, State, true) || !Payload || Payload->Values.Num() != 16 ||
        !IsString(Payload, TEXT("hook_id"), Hook) || !IsString(Payload, TEXT("submission_kind"), Kind) ||
        !IsString(Payload, TEXT("game_id"), *Game) || !MatchesInteger(Payload, TEXT("battle_round"), Offer.Round) ||
        !IsString(Payload, TEXT("phase"), TEXT("command")) || !IsString(Payload, TEXT("player_id"), *Offer.ViewerId) ||
        !IsString(Payload, TEXT("active_player_id"), *Offer.ActivePlayerId) ||
        !Boolean(Payload, TEXT("actor_may_be_non_active"), bNonActive) || !bNonActive ||
        !String(Payload, TEXT("source_rule_ir_hash"), Hash) || !FightHexId(Hash) ||
        !TextField(Payload, TEXT("source_model_instance_id"), Offer.ModelId) ||
        !TextField(Payload, TEXT("source_unit_instance_id"), Offer.UnitId) ||
        !TextField(Payload, TEXT("source_rules_unit_instance_id"), Offer.RulesUnitId) ||
        !BindSource(View, Models, State, Offer) || !StringIds(Payload, TEXT("available_mode_source_rule_ids"), Rules) ||
        Rules.Num() < 2 || Rules.Num() != Options.Num()) { return {}; }

    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto Option = Options[I]->AsObject();
        const auto Row = Object(Option, TEXT("payload"));
        const auto& Item = State.Options[I];
        FLiveCoreAbilityModes::FChoice Choice;
        if (!Item.bAvailable || Option->Values.Num() != 3 || !Row || Row->Values.Num() != 17 ||
            !MatchesInteger(Row, TEXT("battle_round"), Offer.Round) ||
            !TextField(Option, TEXT("option_id"), Choice.Id) || !MatchesOptionSource(Choice.Id, Offer.ModelId) ||
            !TextField(Row, TEXT("selected_mode_name"), Choice.Label) ||
            !Exact(Choice.Label, Item.Label) || !TextField(Row, TEXT("selected_mode_source_rule_id"), Choice.RuleId) ||
            !Exact(Choice.RuleId, Rules[I]) || !String(Row, TEXT("selected_mode_semantic"), Choice.Semantic)) { return {}; }
        for (const TCHAR* Key : {TEXT("submission_kind"), TEXT("hook_id"), TEXT("game_id"), TEXT("phase"),
            TEXT("active_player_id"), TEXT("player_id"), TEXT("catalog_record_id"), TEXT("clause_id"), TEXT("source_rule_id"),
            TEXT("source_rule_ir_hash"), TEXT("source_model_instance_id"), TEXT("source_unit_instance_id"),
            TEXT("source_rules_unit_instance_id")})
        {
            FString Value;
            if (!TextField(Payload, Key, Value) || !IsString(Row, Key, *Value)) { return {}; }
        }
        // Only describe Core's descriptor. No local modifier, range, duration or target calculation.
        if (Exact(Choice.Semantic, TEXT("defensive_hit_roll_modifier"))) { Choice.Description = TEXT("Defensive Hit roll modifier"); }
        else if (Exact(Choice.Semantic, TEXT("fights_first"))) { Choice.Description = TEXT("Fights First"); }
        else if (Exact(Choice.Semantic, TEXT("fall_back_leadership_denial_aura"))) { Choice.Description = TEXT("Fall Back Leadership test aura"); }
        else { return {}; }
        Offer.Choices.Add(MoveTemp(Choice));
    }
    return MakeShared<FLiveCoreAbilityModes>(MoveTemp(Offer));
}
}

namespace Unshakeable
{
constexpr TCHAR Name[] = TEXT("UNSHAKEABLE OPPONENTS");
constexpr TCHAR Stratagem[] = TEXT("000010015003");
constexpr TCHAR Activation[] = TEXT("phase17s:stratagem:emperors-children:coterie-of-the-conceited:000010015003");
constexpr TCHAR Prefix[] = TEXT("use-stratagem:000010015003:target:");
constexpr TCHAR Decline[] = TEXT("decline_stratagem_window");
constexpr TCHAR DeclineLabel[] = TEXT("Decline Stratagem Window");

static bool IdentifiesChoice(const FLiveCoreOption& Item)
{
    return Item.bRequiresUnshakeable || Item.Id.StartsWith(Prefix);
}

// Check each copy independently. The shared use_stratagem type and free decline
// alone do not identify this opportunity.
static bool Mentions(const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FLiveCoreState& State)
{
    const auto Limits = Object(Object(Request, TEXT("interaction")), TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Ids = nullptr;
    FString Participant;
    // Sequencing uses the same label for a next: participant.
    if (State.Options.ContainsByPredicate(IdentifiesChoice) ||
        (Exact(State.RequestType, TEXT("use_stratagem")) && State.Options.ContainsByPredicate(
            [](const auto& Item) { return Item.Label.Equals(Name, ESearchCase::IgnoreCase); })) ||
        (String(Object(Request, TEXT("payload")), TEXT("timing_participant_id"), Participant) && Participant.Contains(Activation)) ||
        (Array(Limits, TEXT("candidate_option_ids"), Ids) && Ids->ContainsByPredicate([](const auto& Id)
        { return Id->Type == EJson::String && Id->AsString().StartsWith(Prefix); }))) { return true; }
    for (const auto& Value : Options)
    {
        const auto Choice = Object(Value->AsObject(), TEXT("payload"));
        const auto Definition = Object(Object(Choice, TEXT("catalog_record")), TEXT("definition"));
        if (IsString(Definition, TEXT("stratagem_id"), Stratagem) || IsString(Definition, TEXT("name"), Name) ||
            IsString(Object(Definition, TEXT("effect_payload")), TEXT("activation_profile_id"), Activation)) { return true; }
    }
    return false;
}

static bool ReadCost(const TSharedPtr<FJsonObject>& Record, int32& Out)
{
    const auto Definition = Object(Record, TEXT("definition"));
    const auto Timing = Object(Definition, TEXT("timing"));
    const auto Spec = Object(Definition, TEXT("target_spec"));
    FString RecordId;
    int64 Cost = 0;
    bool bDisabled = true, bEnumerable = false;
    if (!CommandModes::TextField(Record, TEXT("record_id"), RecordId) ||
        !Boolean(Record, TEXT("disabled"), bDisabled) || bDisabled ||
        !IsString(Record, TEXT("availability_kind"), TEXT("detachment")) ||
        !IsString(Record, TEXT("detachment_id"), TEXT("coterie-of-the-conceited")) ||
        !IsString(Definition, TEXT("stratagem_id"), Stratagem) || !IsString(Definition, TEXT("name"), Name) ||
        !IsString(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) ||
        !Revision(Definition, TEXT("command_point_cost"), Cost) || Cost != 1 ||
        !IsString(Object(Definition, TEXT("effect_payload")), TEXT("activation_profile_id"), Activation) ||
        !IsString(Timing, TEXT("phase"), TEXT("command")) || !IsString(Timing, TEXT("trigger_kind"), TEXT("during_phase")) ||
        !Null(Timing, TEXT("timing_window_id")) || Timing->Values.Num() != 3 ||
        !IsString(Spec, TEXT("target_policy_id"), TEXT("friendly_unit")) ||
        !IsString(Spec, TEXT("target_kind"), TEXT("friendly_unit")) || !Boolean(Spec, TEXT("enumerable"), bEnumerable) ||
        !bEnumerable) { return false; }
    Out = static_cast<int32>(Cost);
    return true;
}

// Core embeds the actual unit ID in the finite option. Do not impose the
// compact board inspector's ASCII alphabet or accept a truncated map key.
static bool EntityId(const FString& Id)
{
    if (Id.IsEmpty() || Id.Len() > 4096 || !Exact(Id, Id.TrimStartAndEnd())) { return false; }
    for (TCHAR C : Id) { if (C < TEXT(' ') || C == 127) { return false; } }
    return true;
}

static bool MatchesUnit(const FLiveCoreState& State, const FLiveCoreUnshakeable& Offer)
{
    if (!Offer.PlacedUnitId.IsEmpty() && !Exact(Offer.TargetId, Offer.PlacedUnitId)) { return false; }
    // The inspector's optional group link may be empty. The raw membership
    // has already been checked against this exact model, unit and viewer.
    bool bFound = false;
    for (const auto& Model : State.Models)
    {
        if (!Exact(Model.PlacedUnitId, Offer.TargetId) && !Exact(Model.Id, Offer.ModelId)) { continue; }
        if (bFound || !Exact(Model.PlacedUnitId, Offer.PlacedUnitId) || !Exact(Model.Id, Offer.ModelId) ||
            !Exact(Model.OwnerPlayerId, Offer.ViewerId)) { return false; }
        bFound = true;
    }
    return bFound;
}

static bool CanSubmitOther(const FLiveCoreState& State, const FString& Viewer, const FString& Game)
{
    const auto& Other = State.OtherUnshakeable;
    if (!Other || Other->OtherOptionIds.Num() < 2 || Other->OtherOptionIds.Num() != State.Options.Num() ||
        Other->OtherOptionLabels.Num() != State.Options.Num() ||
        !State.BattleTurn || !Exact(State.BattleTurn->ActorId, Viewer) ||
        State.BattleTurn->ProjectionVersion != State.ProjectionVersion || State.BattleTurn->Revision != State.ProjectionRevision ||
        !Exact(State.BattleTurn->RequestId, State.RequestId) || !Exact(State.BattleTurn->SessionId, State.SessionId) ||
        !Exact(Other->GameId, Game) || !Exact(Other->ViewerId, Viewer) || !Exact(State.ViewerPlayerId, Viewer) ||
        !Exact(Other->SessionId, State.SessionId) || !Exact(Other->RequestId, State.RequestId) ||
        !Exact(State.RequestType, TEXT("use_stratagem")) || !Exact(State.Phase, TEXT("battle / command")) ||
        State.bCanReconcile || State.bHandoffPending || State.bDisplayDeclineSnapshot || State.FinalResult ||
        State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || Other->Cost != 1 ||
        Other->ProjectionVersion != State.ProjectionVersion || Other->Revision != State.SessionRevision ||
        Other->Revision != State.ProjectionRevision) { return false; }
    for (int32 I = 0; I < State.Options.Num(); ++I)
    {
        const auto& Item = State.Options[I];
        if (!Item.bAvailable || Item.bRequiresUnshakeable || !Exact(Item.Id, Other->OtherOptionIds[I]) ||
            !Exact(Item.Label, Other->OtherOptionLabels[I])) { return false; }
    }
    return true;
}

static TSharedPtr<const FLiveCoreUnshakeable> Read(const TSharedPtr<FJsonObject>& View,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSharedPtr<FJsonObject>& Models, const FLiveCoreState& State, const FString& Game)
{
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto& Viewer = State.ViewerPlayerId;
    TArray<FString> Players;
    FString Window, Turn;
    bool bFinite = false;
    int64 Round = 0;
    if (!SafeId(Game) || !SafeId(State.SessionId) || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !Exact(State.RequestType, TEXT("use_stratagem")) || Request->Values.Num() != 8 || Options.Num() < 2 ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !StringIds(View, TEXT("player_ids"), Players) || Players.Num() != 2 || !KnownPlayer(Players[0]) || !KnownPlayer(Players[1]) ||
        !IsString(View, TEXT("current_battle_phase"), TEXT("command")) || !String(View, TEXT("active_player_id"), Turn) || !KnownPlayer(Turn) ||
        !Revision(View, TEXT("battle_round"), Round) || Round < 1 || !Null(View, TEXT("pending_proposal")) ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) || !IsString(Board, TEXT("request_id"), *State.RequestId) ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(Board, TEXT("path_overlays"), {}) || !ExactStrings(Board, TEXT("measurement_overlays"), {}) ||
        !CommandInteraction(Request, State, true) || !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite ||
        !CommandModes::TextField(Context, TEXT("timing_window_id"), Window) ||
        Context->Values.Num() != 7 || !IsString(Context, TEXT("game_id"), *Game) || !MatchesInteger(Context, TEXT("battle_round"), Round) ||
        !IsString(Context, TEXT("player_id"), *Viewer) || !IsString(Context, TEXT("active_player_id"), *Turn) ||
        !IsString(Context, TEXT("phase"), TEXT("command")) || !IsString(Context, TEXT("trigger_kind"), TEXT("during_phase"))) { return {}; }

    const FString Participant = FString::Printf(TEXT("stratagem:command-stratagems:%s:%lld:%s:%s:")
        TEXT("gw-11e-phase17s-faction-stratagem-activation-2026-27:%s:phase:command"),
        *Game, static_cast<long long>(Round), *Turn, *Viewer, Activation);
    // A timing participant polls its own record. Core can subsequently
    // open a separate phase window without a participant. The window
    // ID is viewer-specific and checked against each submitted context.
    const bool bPhaseWindow = Payload->Values.Num() == 2;
    if (bPhaseWindow)
    {
        if (!Exact(Turn, Viewer)) { return {}; }
    }
    else if (Payload->Values.Num() != 3 || !IsString(Payload, TEXT("timing_participant_id"), *Participant)) { return {}; }

    FLiveCoreUnshakeable Offer;
    Offer.SessionId = State.SessionId;
    Offer.GameId = Game;
    Offer.ViewerId = Viewer;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    const auto Units = Object(View, TEXT("unit_display_by_id"));
    TSet<FString> Targets;
    int32 OtherRecords = 0;
    FString Catalog;
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto& Item = State.Options[I];
        const auto Row = Options[I]->AsObject();
        const auto Choice = Object(Row, TEXT("payload"));
        if (!Item.bAvailable || Row->Values.Num() != 3 || !Choice) { return {}; }
        if (Exact(Item.Id, Decline))
        {
            if (!Exact(Item.Label, DeclineLabel) || !IsString(Choice, TEXT("submission_kind"), Decline) ||
                Choice->Values.Num() != 1) { return {}; }
            Offer.DeclineId = Item.Id;
            continue;
        }
        const auto Target = Object(Choice, TEXT("target_binding"));
        const auto Record = Object(Choice, TEXT("catalog_record"));
        if (Choice->Values.Num() != 5 || !IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) ||
            !Exact(OfferDigest(Object(Choice, TEXT("context"))), OfferDigest(Context))) { return {}; }
        if (bPhaseWindow && !IdentifiesChoice(Item))
        {
            // A phase poll can include unrelated catalog entries. Keep their
            // existing finite actions, without representing them as this offer.
            const auto Definition = Object(Record, TEXT("definition"));
            FString Id, Label;
            bool bDisabled = true;
            if (!CommandModes::TextField(Definition, TEXT("stratagem_id"), Id) || Exact(Id, Stratagem) ||
                !CommandModes::TextField(Definition, TEXT("name"), Label) || Label.Equals(Name, ESearchCase::IgnoreCase) ||
                IsString(Object(Definition, TEXT("effect_payload")), TEXT("activation_profile_id"), Activation) ||
                !Boolean(Record, TEXT("disabled"), bDisabled) || bDisabled || !Target || !Field(Choice, TEXT("effect_selection")) ||
                !Item.Id.StartsWith(TEXT("use-stratagem:") + Id + TEXT(":target:"), ESearchCase::CaseSensitive) ||
                (!Exact(Item.Label, Label) && !(Item.Label.StartsWith(Label + TEXT(" ("), ESearchCase::CaseSensitive) &&
                    Item.Label.EndsWith(TEXT(")"))))) { return {}; }
            ++OtherRecords;
            continue;
        }
        if (!Exact(Item.Label, Name) || !Null(Choice, TEXT("effect_selection")) || !ReadCost(Record, Offer.Cost) ||
            !IsString(Target, TEXT("target_kind"), TEXT("friendly_unit")) || Target->Values.Num() != 3 ||
            !IsString(Target, TEXT("target_player_id"), *Viewer) || !String(Target, TEXT("target_unit_instance_id"), Offer.TargetId) ||
            !EntityId(Offer.TargetId) || !Exact(Item.Id, FString(Prefix) + Offer.TargetId)) { return {}; }
        const auto Unit = Object(Units, *Offer.TargetId);
        TArray<FString> Members;
        if (!VisibleCardForUnit(Unit, Offer.TargetId) || !IsString(Unit, TEXT("owner_player_id"), *Viewer) ||
            !CommandModes::TextField(Unit, TEXT("unit_display_name"), Offer.TargetName) ||
            !StringIds(Unit, TEXT("model_instance_ids"), Members) || Members.IsEmpty()) { return {}; }
        if (Options.Num() > 2)
        {
            // A timing participant emits a single catalog record, repeated for each target.
            if (Targets.IsEmpty()) { Catalog = OfferDigest(Record); }
            else if (!Exact(Catalog, OfferDigest(Record))) { return {}; }
        }
        Targets.Add(Offer.TargetId);
        if (Options.Num() == 2 && Members.Num() == 1) { Offer.ModelId = Members[0]; }
        Offer.UseIndex = I;
        Offer.UseId = Item.Id;
    }
    if (Offer.DeclineId.IsEmpty() || Targets.IsEmpty() || Targets.Num() + OtherRecords != Options.Num() - 1) { return {}; }
    // Core enumerates physical army components for friendly_unit. Verify the
    // same physical links even when the effect will resolve on a rules unit.
    TMap<FString, FString> RulesByUnit;
    TSet<FString> Attached;
    bool bOrdinaryPlaced = true;
    const bool bConsistent = ConsistentUnitMembership(View, Models, Targets, [&](const auto& Model)
    {
        FString UnitId, Rules;
        if (!IsString(Model, TEXT("owner_player_id"), *Viewer) ||
            !String(Model, TEXT("unit_instance_id"), UnitId) || !String(Model, TEXT("rules_unit_instance_id"), Rules)) { return false; }
        if (const auto* Existing = RulesByUnit.Find(UnitId))
        {
            if (!Exact(*Existing, Rules)) { return false; }
        }
        else { RulesByUnit.Add(UnitId, Rules); }
        if (!Exact(UnitId, Rules))
        {
            if (!Rules.StartsWith(TEXT("attached-unit:"), ESearchCase::CaseSensitive) ||
                Exact(Rules, TEXT("attached-unit:")) || Object(Units, *Rules)) { return false; }
            Attached.Add(Rules);
            bOrdinaryPlaced = false;
        }
        if (Field(Model, TEXT("split_origin")))
        {
            if (!ScoutSplitMatches(View, Models, UnitId, Object(Model, TEXT("split_origin")))) { return false; }
            bOrdinaryPlaced = false;
        }
        if (MatchesUnitLocation(Model, ELiveCoreUnitLocation::Battlefield, FString())) { return true; }
        bOrdinaryPlaced = false;
        if (IsString(Model, TEXT("state"), TEXT("removed")) || IsString(Model, TEXT("state"), TEXT("destroyed")) ||
            MatchesUnitLocation(Model, ELiveCoreUnitLocation::Reserve, FString())) { return true; }
        const auto Location = Object(Model, TEXT("state_context"));
        if (!Location || Location->Values.Num() != 2 || !Null(Model, TEXT("pose"))) { return false; }
        if (IsString(Model, TEXT("state"), TEXT("undeployed")))
        {
            return !Exact(UnitId, Rules) && Null(Location, TEXT("reserve_kind")) &&
                Null(Location, TEXT("transport_unit_instance_id"));
        }
        FString Transport;
        return IsString(Model, TEXT("state"), TEXT("embarked")) &&
            String(Location, TEXT("transport_unit_instance_id"), Transport) && EntityId(Transport) &&
            !Exact(Transport, UnitId) && !Exact(Transport, Rules) &&
            (Null(Location, TEXT("reserve_kind")) || KnownReserveKind(Location));
    }, EntityId, EMembershipScope::PhysicalComponents);
    if (!bConsistent || RulesByUnit.Num() != Targets.Num()) { return {}; }
    if (!Attached.IsEmpty())
    {
        TMap<FString, TSet<FString>> Components;
        for (const auto& Pair : Models->Values)
        {
            const auto Member = Pair.Value->AsObject();
            FString Rules, Id;
            if (!String(Member, TEXT("rules_unit_instance_id"), Rules)) { return {}; }
            const auto* Key = Attached.Find(Rules);
            if (!Key) { continue; }
            if (!Exact(*Key, Rules) || !String(Member, TEXT("unit_instance_id"), Id) ||
                !IsString(Member, TEXT("owner_player_id"), *Viewer)) { return {}; }
            Components.FindOrAdd(Rules).Add(Id);
        }
        for (const auto& Id : Attached)
        {
            const auto* Parts = Components.Find(Id);
            if (!Parts || Parts->Num() < 2) { return {}; }
        }
    }

    // Other verified windows retain every issued finite ID, including decline.
    if (!bOrdinaryPlaced || Options.Num() != 2 || Offer.ModelId.IsEmpty() || Round != 1 ||
        !Exact(Viewer, TEXT("player-a")) || !Exact(Turn, Viewer))
    {
        for (const auto& Item : State.Options)
        {
            Offer.OtherOptionIds.Add(Item.Id);
            Offer.OtherOptionLabels.Add(Item.Label);
        }
        return MakeShared<FLiveCoreUnshakeable>(MoveTemp(Offer));
    }
    const auto* Token = State.Models.FindByPredicate([&](const auto& Row) { return Exact(Row.Id, Offer.ModelId); });
    if (!Token) { return {}; }
    Offer.PlacedUnitId = Token->PlacedUnitId;
    if (!MatchesUnit(State, Offer)) { return {}; }
    Offer.Summary = FString::Printf(TEXT("Your unit   /   %s\n%s   /   %s\n\nReview either choice before sending it to Core."),
        *Offer.TargetName, *Viewer, *Offer.TargetId);
    return MakeShared<FLiveCoreUnshakeable>(MoveTemp(Offer));
}
}

namespace Cleanse
{
constexpr TCHAR Actor[] = TEXT("player-a");
constexpr TCHAR Type[] = TEXT("start_mission_action");
constexpr TCHAR Unit[] = TEXT("army-alpha:scout-redeploy-unit");
constexpr TCHAR Target[] = TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");
constexpr TCHAR Action[] = TEXT("cleanse-objective");
constexpr TCHAR Skip[] = TEXT("continue_to_shooting");
constexpr TCHAR Start[] = TEXT("start:cleanse-objective:army-alpha:scout-redeploy-unit:")
    TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");
constexpr TCHAR StartLabel[] = TEXT("Cleanse \u2014 CORE Intercessor-like Infantry (army-alpha:scout-redeploy-unit) ")
    TEXT("\u2014 Expansion Objective 1 (take-and-hold-vs-purge-the-foe-layout-3-expansion-01)");

static bool Pair(const TArray<FLiveCoreOption>& Options)
{
    return Options.Num() == 2 && Options[0].bAvailable && Options[1].bAvailable &&
        Exact(Options[0].Id, Skip) && Exact(Options[0].Label, TEXT("Continue to shooting")) &&
        Exact(Options[1].Id, Start) && Exact(Options[1].Label, StartLabel);
}

// Identify the opportunity independently of any one request or option field.
// Direct actions, later rounds and coherent multi-action lists keep their issued labels.
static bool Mentions(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Request,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State)
{
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Limits = Object(Object(Request, TEXT("interaction")), TEXT("constraints"));
    bool bWindow = Field(Payload, TEXT("mission_action_opportunity")).IsValid();
    bool bTarget = ExactStrings(Payload, TEXT("legal_action_option_ids"), {Start}) ||
        ExactStrings(Payload, TEXT("legal_option_ids"), {Skip, Start}) ||
        ExactStrings(Limits, TEXT("candidate_option_ids"), {Skip, Start});
    int64 Round = 0;
    bool bLater = Revision(View, TEXT("battle_round"), Round) && Round > 1 && MatchesInteger(Payload, TEXT("battle_round"), Round);
    for (const auto& Value : Options)
    {
        const auto Row = Value->AsObject();
        const auto Data = Object(Row, TEXT("payload"));
        bWindow |= IsString(Row, TEXT("option_id"), Skip) || Field(Data, TEXT("mission_action_opportunity")).IsValid();
        bTarget |= IsString(Row, TEXT("option_id"), Start) || IsString(Row, TEXT("label"), StartLabel) ||
            ExactStrings(Data, TEXT("legal_action_option_ids"), {Start}) ||
            (IsString(Data, TEXT("mission_action_id"), Action) && IsString(Data, TEXT("unit_instance_id"), Unit) &&
                IsString(Data, TEXT("target_id"), Target));
        bLater &= MatchesInteger(Data, TEXT("battle_round"), Round);
    }
    if (!bWindow || !bTarget || bLater) { return false; }
    TArray<FString> Legal, Starts;
    if (Options.Num() > 2 && StringIds(Payload, TEXT("legal_option_ids"), Legal) &&
        StringIds(Payload, TEXT("legal_action_option_ids"), Starts) && Legal.Num() == Options.Num() &&
        Starts.Num() == Options.Num() - 1 && CommandInteraction(Request, State, true))
    {
        for (int32 I = 0; I < Legal.Num(); ++I)
        {
            if (!Exact(Legal[I], State.Options[I].Id) || !Exact(Legal[I], I ? Starts[I - 1] : Skip)) { return true; }
        }
        return false;
    }
    return true;
}

// Only A's own revealed cards identify the Fixed pair. Never inspect selection payloads.
enum class EHand { Pair, Other, Invalid };
static EHand Hand(const TSharedPtr<FJsonObject>& View)
{
    const TArray<TSharedPtr<FJsonValue>> *Choices = nullptr, *Cards = nullptr;
    if (!Array(View, TEXT("public_secondary_mission_choices"), Choices) ||
        !Array(View, TEXT("public_secondary_mission_card_states"), Cards)) { return EHand::Invalid; }
    TArray<FString> Fixed, Active;
    FString Mode;
    for (const auto& Value : *Choices)
    {
        const auto Row = Value->AsObject();
        if (!IsString(Row, TEXT("player_id"), Actor)) { continue; }
        bool bSelected = false, bHidden = true;
        if (!Mode.IsEmpty() || !String(Row, TEXT("mode"), Mode) || !Boolean(Row, TEXT("selected"), bSelected) ||
            !bSelected || !Boolean(Row, TEXT("hidden"), bHidden) || bHidden ||
            !StringIds(Row, TEXT("fixed_mission_ids"), Fixed)) { return EHand::Invalid; }
    }
    for (const auto& Value : *Cards)
    {
        const auto Row = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        if (!IsString(Row, TEXT("player_id"), Actor) || !IsString(Row, TEXT("status"), TEXT("active"))) { continue; }
        FString Id;
        bool bHidden = true;
        if (!IsString(Row, TEXT("mode"), *Mode) || !Boolean(Row, TEXT("hidden"), bHidden) || bHidden ||
            !MatchesInteger(Row, TEXT("battle_round"), 1) || !String(Row, TEXT("secondary_mission_id"), Id) ||
            TacticalTitle(Id).IsEmpty() || Active.Contains(Id)) { return EHand::Invalid; }
        Active.Add(Id);
    }
    const auto Has = [&](const FString& Key)
    { return Active.ContainsByPredicate([&](const FString& Id) { return Exact(Id, Key); }); };
    if (!Has(TEXT("cleanse"))) { return EHand::Invalid; }
    if (Exact(Mode, TEXT("tactical")) && Fixed.IsEmpty()) { return EHand::Other; }
    if (!Exact(Mode, TEXT("fixed")) || Fixed.Num() != 2 || Active.Num() != 2 ||
        !Has(Fixed[0].Replace(TEXT("_"), TEXT("-"))) ||
        !Has(Fixed[1].Replace(TEXT("_"), TEXT("-")))) { return EHand::Invalid; }
    return Has(TEXT("assassination")) ? EHand::Pair : EHand::Other;
}

enum class ELayout { July, December };

static FVector ExpansionPosition(ELayout Layout)
{
    return Layout == ELayout::July ? FVector(36.56, 37.92, 0) : FVector(30.75, 49.25, 0);
}

static bool Objective(const FLiveCoreState& State, ELayout Layout)
{
    const auto* Marker = State.Objectives.FindByPredicate([](const auto& Item) { return Exact(Item.Id, Target); });
    return Marker && Exact(Marker->Role, TEXT("expansion")) && Marker->PositionInches == ExpansionPosition(Layout) &&
        FMath::IsNearlyEqual(Marker->RadiusInches, 20.0 / 25.4, 1.e-6);
}

// The two packs reuse the same objective ID. Match each complete source
// and both marker copies before selecting a presentation for the offer.
static bool Source(const TSharedPtr<FJsonObject>& View, const FLiveCoreState& State, ELayout Layout)
{
    const auto Setup = Object(View, TEXT("mission_setup"));
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("authoritative"));
    const auto Entity = Object(Object(Board, TEXT("objectives_by_id")), Target);
    const bool bJuly = Layout == ELayout::July;
    const TCHAR* SourceId = bJuly
        ? TEXT("gw-11e-warhammer-event-companion-layouts-v1-3-2026-10:battlefield-layout:")
          TEXT("take-and-hold-vs-purge-the-foe-layout-3:objective:take-and-hold-vs-purge-the-foe-layout-3-expansion-01")
        : TEXT("gw-11e-event-companion-layouts-v14-a71bb5889d3b254ce8e76aaee99f0a4fca9b1fe651d5fe8798ad505de135114c:")
          TEXT("battlefield-layout:gw_event_companion_v1_take_and_hold_vs_purge_the_foe_layout_3:objective:expansion-01");
    const TArray<TSharedPtr<FJsonValue>>* Markers = nullptr;
    FString Attacker;
    if (!String(Setup, TEXT("attacker_player_id"), Attacker) || !KnownPlayer(Attacker) ||
        !IsString(Setup, TEXT("mission_pack_id"), bJuly ? TEXT("11e-warhammer-event-companion-2026-07") : TEXT("11e-warhammer-event-companion-2026-12")) ||
        !IsString(Setup, TEXT("source_id"), bJuly ? TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07") : TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) ||
        !IsString(Setup, TEXT("source_version"), bJuly ? TEXT("1.1") : TEXT("1.4")) ||
        !IsString(Setup, TEXT("battlefield_layout_id"), TEXT("take-and-hold-vs-purge-the-foe-layout-3")) ||
        !Array(Setup, TEXT("objective_markers"), Markers) || !Objective(State, Layout) ||
        !IsString(Entity, TEXT("source_id"), SourceId) || !IsString(Entity, TEXT("measurement_anchor"), TEXT("center")))
    { return false; }
    bool bFound = false;
    for (const auto& Value : *Markers)
    {
        const auto Row = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
        if (!IsString(Row, TEXT("objective_marker_id"), Target)) { continue; }
        FVector Point;
        double Diameter = 0;
        if (bFound || !IsString(Row, TEXT("source_id"), SourceId) || !IsString(Row, TEXT("objective_role"), TEXT("expansion")) ||
            !IsString(Row, TEXT("name"), TEXT("Expansion Objective 1")) || !IsString(Row, TEXT("measurement_anchor"), TEXT("center")) ||
            !Number(Row, TEXT("marker_diameter_mm"), Diameter) || Diameter != 40 ||
            !Position(Row, Point) || Point != ExpansionPosition(Layout)) { return false; }
        bFound = true;
    }
    return bFound;
}

// Core lists eligible units before it filters the actual unit/target pairs.
// Bind the issued squad through the public placed-unit join. A separate
// deployed unit need not be eligible or have a target at this objective.
static bool SquadAndEligibility(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Detail,
    const FLiveCoreState& State)
{
    TArray<FString> Eligible;
    if (!StringIds(Detail, TEXT("eligible_unit_instance_ids"), Eligible) ||
        !Eligible.ContainsByPredicate([](const auto& Id) { return Exact(Id, Unit); })) { return false; }
    const auto Cards = Object(View, TEXT("unit_display_by_id"));
    const auto Details = Object(View, TEXT("model_display_by_id"));
    constexpr TCHAR Infantry[] = TEXT("core-intercessor-like-infantry");
    if (!IsString(Object(Cards, Unit), TEXT("datasheet_id"), Infantry)) { return false; }
    TSet<FString> Friendly;
    for (const auto& Model : State.Models)
    {
        if (Exact(Model.PlacedUnitId, Unit) && (!Exact(Model.OwnerPlayerId, Actor) ||
            !IsString(Object(Details, *Model.Id), TEXT("datasheet_id"), Infantry))) { return false; }
        if (Exact(Model.OwnerPlayerId, Actor) && !Model.PlacedUnitId.IsEmpty()) { Friendly.Add(Model.PlacedUnitId); }
    }
    for (const auto& Id : Eligible)
    {
        const auto* Placed = Friendly.Find(Id);
        if (!Placed || !Exact(*Placed, Id)) { return false; }
    }
    return true;
}

static bool Payloads(const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game)
{
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Continue = Object(Options[0]->AsObject(), TEXT("payload"));
    const auto Detail = Object(Options[1]->AsObject(), TEXT("payload"));
    constexpr TCHAR ScopeKey[] = TEXT("objective_control_modifier_scope_id");
    FString ScopeId;
    if (!Null(Payload, ScopeKey) && !CommandModes::TextField(Payload, ScopeKey, ScopeId)) { return false; }
    for (const auto& Copy : {Payload, Continue, Detail})
    {
        bool bOpportunity = false;
        if (!IsString(Copy, TEXT("game_id"), *Game) || !IsString(Copy, TEXT("player_id"), Actor) ||
            !MatchesInteger(Copy, TEXT("battle_round"), 1) || !IsString(Copy, TEXT("phase"), TEXT("shooting")) ||
            !Boolean(Copy, TEXT("mission_action_opportunity"), bOpportunity) || !bOpportunity ||
            !ExactStrings(Copy, TEXT("legal_action_option_ids"), {Start}) ||
            !(ScopeId.IsEmpty() ? Null(Copy, ScopeKey) : IsString(Copy, ScopeKey, *ScopeId))) { return false; }
    }
    return Payload->Values.Num() == 9 && Continue->Values.Num() == 7 && Detail->Values.Num() == 21 &&
        ExactStrings(Payload, TEXT("legal_mission_action_ids"), {Action}) &&
        ExactStrings(Payload, TEXT("legal_option_ids"), {Skip, Start}) &&
        IsString(Detail, TEXT("mission_action_id"), Action) && IsString(Detail, TEXT("mission_id"), TEXT("cleanse")) &&
        IsString(Detail, TEXT("mission_kind"), TEXT("secondary")) && IsString(Detail, TEXT("unit_instance_id"), Unit) &&
        IsString(Detail, TEXT("target_id"), Target) && IsString(Detail, TEXT("condition_target_id"), Target) &&
        IsString(Detail, TEXT("target_policy"), TEXT("objective_marker")) && IsString(Detail, TEXT("target_kind"), TEXT("objective_marker")) &&
        IsString(Detail, TEXT("start_timing"), TEXT("shooting_phase_action_start")) &&
        IsString(Detail, TEXT("completion_timing"), TEXT("turn_end")) &&
        ExactStrings(Detail, TEXT("interruption_conditions"), {TEXT("unit_destroyed"), TEXT("unit_left_battlefield"), TEXT("unit_moved")}) &&
        IsString(Detail, TEXT("scoring_source_id"), TEXT("cleanse")) && MatchesInteger(Detail, TEXT("victory_points"), 0);
}

static TSharedPtr<const FLiveCoreCleanse> Read(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Request,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State, const FString& Game)
{
    const auto Board = Object(View, TEXT("battlefield_view"));
    const auto UI = Object(Board, TEXT("interaction"));
    const auto Squad = Object(Object(View, TEXT("unit_display_by_id")), Unit);
    if (!SafeId(Game) || !SafeId(State.SessionId) || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !State.BattleTurn || State.BattleTurn->Round != 1 || !Exact(State.BattleTurn->ActorId, Actor) ||
        !Exact(State.BattleTurn->TurnPlayerId, Actor) || !Exact(State.ViewerPlayerId, Actor) ||
        !Exact(State.RequestType, Type) || !Exact(State.Phase, TEXT("battle / shooting")) ||
        !Exact(State.MissionSummary, TEXT("fixed: assassination, cleanse")) ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) ||
        !ExactStrings(UI, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(UI, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(UI, TEXT("path_overlays"), {}) || !ExactStrings(UI, TEXT("measurement_overlays"), {}) || UI->Values.Num() != 5 ||
        Request->Values.Num() != 8 || !Pair(State.Options) || Options[0]->AsObject()->Values.Num() != 3 ||
        Options[1]->AsObject()->Values.Num() != 3 || !CommandInteraction(Request, State, true) ||
        !Payloads(Request, Options, Game) || !Source(View, State, ELayout::July) ||
        !IsString(Squad, TEXT("unit_display_name"), TEXT("CORE Intercessor-like Infantry")) ||
        !SquadAndEligibility(View, Object(Options[1]->AsObject(), TEXT("payload")), State)) { return {}; }
    auto Offer = MakeShared<FLiveCoreCleanse>();
    Offer->GameId = Game;
    Offer->Turn = State.BattleTurn;
    Offer->Unplaced = State.UnplacedModelCount;
    for (const auto& Model : State.Models)
    {
        Offer->Placed.Add(FLiveCoreCleanse::FMember{
            Model.Id, Model.OwnerPlayerId, Model.PlacedUnitId, Model.PositionInches, Model.FacingDegrees});
    }
    return Offer;
}

static bool Current(const FLiveCoreState& State)
{
    const auto& Turn = State.BattleTurn;
    if (!State.Cleanse || !Turn || State.Cleanse->Turn != Turn || !State.bHasSession || State.bBusy || State.bUnknown ||
        State.bCanReconcile || State.bHandoffPending || State.bDisplayDeclineSnapshot || State.FinalResult ||
        State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || !Exact(State.ViewerPlayerId, Actor) ||
        !Exact(State.RequestType, Type) || !Exact(State.Phase, Turn->Phase) || !Exact(State.SessionId, Turn->SessionId) ||
        !Exact(State.RequestId, Turn->RequestId) || State.SessionRevision != State.ProjectionRevision ||
        State.ProjectionRevision != Turn->Revision || State.ProjectionVersion != Turn->ProjectionVersion ||
        !Exact(State.MissionSummary, TEXT("fixed: assassination, cleanse")) || !Pair(State.Options) ||
        !State.Options[0].bRequiresCleanse || !State.Options[1].bRequiresCleanse || !Objective(State, ELayout::July) ||
        State.Models.Num() != State.Cleanse->Placed.Num() || State.UnplacedModelCount != State.Cleanse->Unplaced) { return false; }
    for (int32 Index = 0; Index < State.Models.Num(); ++Index)
    {
        const auto& Model = State.Models[Index];
        const auto& Bound = State.Cleanse->Placed[Index];
        if (!Exact(Model.Id, Bound.Id) || !Exact(Model.OwnerPlayerId, Bound.Owner) || !Exact(Model.PlacedUnitId, Bound.UnitId) ||
            Model.PositionInches != Bound.Position || Model.FacingDegrees != Bound.Facing) { return false; }
    }
    return true;
}
}

namespace Punishment
{
constexpr TCHAR Type[] = TEXT("select_primary_mission_choice");
constexpr TCHAR Mission[] = TEXT("primary-punishment");
constexpr TCHAR Choice[] = TEXT("punishment_condemnation");
constexpr TCHAR Descriptor[] = TEXT("punishment-condemn-enemy-units");
constexpr TCHAR Source[] = TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12");
constexpr TCHAR Enemy[] = TEXT("court-b:fulgrim");

// The July Companion and the registered pickup layout use the same July
// rule. Keep their existing finite path only when both rule copies agree.
static bool OtherPack(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Payload,
    const TArray<TSharedPtr<FJsonValue>>& Options)
{
    const auto Setup = Object(View, TEXT("mission_setup"));
    constexpr TCHAR July[] = TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07");
    constexpr TCHAR Pickup[] = TEXT("stage4-pickup-layout:fractured-fronts-2026-11-30-v2");
    const bool bJuly = IsString(Setup, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-07")) &&
        IsString(Setup, TEXT("source_id"), July) && IsString(Setup, TEXT("source_version"), TEXT("1.1"));
    const bool bPickup = IsString(Setup, TEXT("mission_pack_id"), Pickup) && IsString(Setup, TEXT("source_id"), Pickup) &&
        IsString(Setup, TEXT("source_version"), TEXT("fractured-fronts-2026-11-30-v2"));
    if ((!bJuly && !bPickup) || Options.IsEmpty()) { return false; }
    const FString Rule = FString(July) + TEXT(":primary-choice-rule:") + Descriptor;
    if (!IsString(Payload, TEXT("source_rule_id"), *Rule)) { return false; }
    for (const auto& Value : Options)
    {
        if (!IsString(Object(Value->AsObject(), TEXT("payload")), TEXT("source_rule_id"), *Rule)) { return false; }
    }
    return true;
}

// A does not have to deploy a friendly model to receive this mission.
// Confirm a different formation from the public model records rather than
// inferring reserves from the absence of a token or from the button label.
static bool DifferentFormation(const TSharedPtr<FJsonObject>& View, const FLiveCoreState& State)
{
    const auto Models = Object(Object(Object(View, TEXT("battlefield_view")), TEXT("authoritative")), TEXT("models_by_id"));
    if (!Models || !State.bHasPublicArmyRosters) { return false; }
    for (const auto& Roster : State.PublicArmyRosters)
    {
        if (Roster.UnitSelectionIds.Num() > 1 && Models->Values.Num() > 2) { return true; }
        if (Roster.UnitSelectionIds.Num() != 1) { continue; }
        const bool bA = Exact(Roster.PlayerId, TEXT("player-a"));
        const FString UnitId = Roster.ArmyId + TEXT(":") + Roster.UnitSelectionIds[0];
        const bool bOtherUnit = !Exact(UnitId, bA ? TEXT("court-a:fulgrim") : Enemy);
        for (const auto& Pair : Models->Values)
        {
            const auto Model = Pair.Value->AsObject();
            // The inspector's optional unit grouping can be unavailable for
            // opaque IDs. Compare the public identities directly here.
            if (!IsString(Model, TEXT("owner_player_id"), *Roster.PlayerId) ||
                !IsString(Model, TEXT("unit_instance_id"), *UnitId)) { continue; }
            if (bOtherUnit && (MatchesUnitLocation(Model, ELiveCoreUnitLocation::Battlefield, FString()) ||
                MatchesUnitLocation(Model, ELiveCoreUnitLocation::Reserve, FString()))) { return true; }
            if (!bA || State.UnplacedModelCount != 1 || State.Models.Num() != 1 ||
                !Exact(State.Models[0].OwnerPlayerId, TEXT("player-b")) ||
                !IsString(Model, TEXT("rules_unit_instance_id"), *UnitId) ||
                !MatchesUnitLocation(Model, ELiveCoreUnitLocation::Reserve, FString())) { continue; }
            const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *UnitId);
            const auto Card = Object(Object(View, TEXT("model_display_by_id")), *Pair.Key);
            if (IsString(Unit, TEXT("owner_player_id"), *Roster.PlayerId) &&
                IsString(Unit, TEXT("unit_instance_id"), *UnitId) && ExactStrings(Unit, TEXT("model_instance_ids"), {*Pair.Key}) &&
                IsString(Card, TEXT("model_instance_id"), *Pair.Key) && IsString(Card, TEXT("unit_instance_id"), *UnitId) &&
                Roster.Warlord && Exact(Roster.Warlord->UnitSelectionId, Roster.UnitSelectionIds[0]) &&
                IsString(Card, TEXT("model_profile_id"), *Roster.Warlord->ModelProfileId)) { return true; }
        }
    }
    return false;
}

// Inspect both copies before routing by decision type. Keep other primary choices generic.
static bool Mentions(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Payload,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State)
{
    const auto IsPunishment = [](const TSharedPtr<FJsonObject>& Row)
    {
        return IsString(Row, TEXT("choice_kind"), Choice) || IsString(Row, TEXT("source_descriptor_id"), Descriptor) ||
            (IsString(Row, TEXT("primary_mission_id"), Mission) && Field(Row, TEXT("used_fallback_candidates")).IsValid());
    };
    bool bMission = IsPunishment(Payload);
    bool bTarget = ExactStrings(Payload, TEXT("legal_target_ids"), {Enemy});
    // Only consistent, exact rounds can identify a later turn. Missing or
    // noninteger copies must still reach the strict reader for this offer.
    int64 Round = 0;
    bool bSameRound = Revision(View, TEXT("battle_round"), Round) && Round > 0 &&
        MatchesInteger(Payload, TEXT("battle_round"), Round);
    const auto Preferred = [](const TSharedPtr<FJsonObject>& Row)
    {
        bool bFallback = true;
        return IsString(Row, TEXT("choice_kind"), Choice) && IsString(Row, TEXT("primary_mission_id"), Mission) &&
            IsString(Row, TEXT("source_descriptor_id"), Descriptor) &&
            Boolean(Row, TEXT("used_fallback_candidates"), bFallback) && !bFallback;
    };
    bool bPreferred = Preferred(Payload);
    for (const auto& Value : Options)
    {
        const auto Row = Object(Value->AsObject(), TEXT("payload"));
        bMission |= IsPunishment(Row);
        bTarget |= ExactStrings(Row, TEXT("legal_target_ids"), {Enemy});
        bSameRound &= MatchesInteger(Row, TEXT("battle_round"), Round);
        bPreferred &= Preferred(Row);
    }
    if (bSameRound && (Round > 1 || bPreferred)) { return false; }

    // The assigned mission and issued label are independent of the two
    // target payloads. A null, empty or missing kind cannot hide the offer.
    FString Kind;
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    const bool bPrimary = Exact(State.RequestType, Type);
    const bool bAssigned = bPrimary && Exact(State.ViewerPlayerId, TEXT("player-a")) &&
        Array(Object(View, TEXT("mission_setup")), TEXT("primary_mission_assignments"), Rows) &&
        Rows->ContainsByPredicate([](const auto& Value)
        {
            return Value->Type == EJson::Object && IsString(Value->AsObject(), TEXT("player_id"), TEXT("player-a")) &&
                IsString(Value->AsObject(), TEXT("primary_mission_id"), Mission);
        });
    const bool bIssuedEnemy = bPrimary && (!String(Payload, TEXT("choice_kind"), Kind) || Kind.TrimStartAndEnd().IsEmpty()) &&
        State.Options.ContainsByPredicate([](const auto& Item) { return Exact(Item.Label, TEXT("Select court-b:fulgrim")); });
    if ((!bAssigned && !bMission && !bIssuedEnemy) || OtherPack(View, Payload, Options)) { return false; }

    if (DifferentFormation(View, State)) { return false; }
    // The mission belongs to A. On the scoped board, even a corrupted
    // label and two absent target payloads must go through the reader.
    return bIssuedEnemy || bTarget || (Exact(State.ViewerPlayerId, TEXT("player-a")) && State.Models.Num() == 2 &&
        State.Models.ContainsByPredicate([](const auto& Model) { return Exact(Model.PlacedUnitId, Enemy); }));
}

static bool MatchesBoard(const FLiveCoreState& State, const FLiveCorePunishment& Offer)
{
    const auto& Points = State.PublicPoints;
    // The choice is free. Bind the public ledgers to this delivery, but let
    // Core decide when to issue it regardless of balances or detachment.
    if (!Points ||
        !Exact(Points->SessionId, Offer.SessionId) || !Exact(Points->ViewerPlayerId, Offer.ViewerId) ||
        Points->Revision != Offer.Revision || Points->ProjectionVersion != Offer.ProjectionVersion ||
        State.Models.Num() != 2 || State.UnplacedModelCount || !State.bHasPublicArmyRosters ||
        State.PublicArmyRosters.Num() != 2 || !Exact(Offer.TargetId, Enemy)) { return false; }

    for (const TCHAR* Player : {TEXT("player-a"), TEXT("player-b")})
    {
        const bool bA = Exact(Player, TEXT("player-a"));
        const auto* Roster = State.PublicArmyRosters.FindByPredicate([Player](const auto& R) { return Exact(R.PlayerId, Player); });
        const auto* Model = State.Models.FindByPredicate([Player](const auto& M) { return Exact(M.OwnerPlayerId, Player); });
        if (!Roster || !Exact(Roster->FactionId, TEXT("emperors-children")) ||
            !Exact(Roster->ArmyId, bA ? TEXT("court-a") : TEXT("court-b")) ||
            !Roster->Warlord || Roster->Warlord->ModelIndex != 1 || !Exact(Roster->Warlord->ModelProfileId, Pledge::ProfileId) ||
            Roster->UnitSelectionIds.Num() != 1 || !Exact(Roster->UnitSelectionIds[0], TEXT("fulgrim")) ||
            !Exact(Roster->Warlord->UnitSelectionId, Roster->UnitSelectionIds[0]) ||
            !Model || !Model->Wounds || Model->Wounds->Starting != 16 || Model->Wounds->Remaining <= 0 ||
            !Exact(Model->PlacedUnitId, bA ? TEXT("court-a:fulgrim") : Enemy) ||
            Exact(Model->Id, Offer.ModelId) == bA) { return false; }
    }
    return true;
}

static bool Assigned(const TSharedPtr<FJsonObject>& Setup)
{
    const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!IsString(Setup, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-12")) ||
        !IsString(Setup, TEXT("source_id"), Source) || !IsString(Setup, TEXT("source_version"), TEXT("1.4")) ||
        !Array(Setup, TEXT("primary_mission_assignments"), Rows) || Rows->Num() != 2) { return false; }
    bool bA = false, bB = false;
    for (const auto& Value : *Rows)
    {
        if (Value->Type != EJson::Object) { return false; }
        const auto Row = Value->AsObject();
        bA |= IsString(Row, TEXT("player_id"), TEXT("player-a")) && IsString(Row, TEXT("primary_mission_id"), Mission) &&
            IsString(Row, TEXT("force_disposition_id"), TEXT("purge-the-foe"));
        bB |= IsString(Row, TEXT("player_id"), TEXT("player-b")) &&
            IsString(Row, TEXT("primary_mission_id"), TEXT("primary-delaying-action")) &&
            IsString(Row, TEXT("force_disposition_id"), TEXT("disruption"));
    }
    return bA && bB;
}

static TSharedPtr<const FLiveCorePunishment> Read(const TSharedPtr<FJsonObject>& View,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FLiveCoreState& State, const FString& Game)
{
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Payload = Object(Request, TEXT("payload"));
    TArray<FString> Targets;
    if (!SafeId(Game) || !SafeId(State.SessionId) || !Exact(State.RequestType, Type) ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) || !Exact(State.ViewerPlayerId, TEXT("player-a")) ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !IsString(View, TEXT("current_battle_phase"), TEXT("command")) || !MatchesInteger(View, TEXT("battle_round"), 1) ||
        (!ExactStrings(View, TEXT("player_ids"), {TEXT("player-a"), TEXT("player-b")}) &&
            !ExactStrings(View, TEXT("player_ids"), {TEXT("player-b"), TEXT("player-a")})) ||
        !IsString(View, TEXT("active_player_id"), *State.ViewerPlayerId) || !Null(View, TEXT("pending_proposal")) ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) || !Assigned(Object(View, TEXT("mission_setup"))) ||
        !IsString(Board, TEXT("request_id"), *State.RequestId) || Board->Values.Num() != 5 ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) || !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(Board, TEXT("path_overlays"), {}) || !ExactStrings(Board, TEXT("measurement_overlays"), {}) ||
        Request->Values.Num() != 8 || Options.Num() != 1 || State.Options.Num() != 1 || !State.Options[0].bAvailable ||
        !ScoringAlias(State.Options[0].Id, TEXT("primary-mission-choice:")) || !CommandInteraction(Request, State, false) ||
        !StringIds(Payload, TEXT("legal_target_ids"), Targets) || Targets.Num() != 1 || !Exact(Targets[0], Enemy) ||
        !Exact(State.Options[0].Label, TEXT("Select ") + Targets[0])) { return {}; }

    const auto Option = Options[0]->AsObject();
    const auto Selected = Object(Option, TEXT("payload"));
    if (Option->Values.Num() != 3 || !ExactStrings(Payload, TEXT("selected_target_ids"), {}) ||
        !ExactStrings(Selected, TEXT("selected_target_ids"), {*Targets[0]})) { return {}; }
    const FString Rule = FString(Source) + TEXT(":primary-choice-rule:") + Descriptor;
    const FString Snapshot = TEXT("primary-rules-unit-turn-start:") + Game + TEXT(":round-01:player-a");
    const FString Turn = TEXT("primary-turn-start:") + Game + TEXT(":round-01:player-a");
    for (const auto& Row : {Payload, Selected})
    {
        bool bFallback = false;
        if (Row->Values.Num() != 14 || !IsString(Row, TEXT("choice_kind"), Choice) ||
            !IsString(Row, TEXT("game_id"), *Game) || !IsString(Row, TEXT("player_id"), *State.ViewerPlayerId) ||
            !IsString(Row, TEXT("primary_mission_id"), Mission) || !IsString(Row, TEXT("source_descriptor_id"), Descriptor) ||
            !IsString(Row, TEXT("source_rule_id"), *Rule) || !MatchesInteger(Row, TEXT("battle_round"), 1) ||
            !IsString(Row, TEXT("phase"), TEXT("command")) || !Null(Row, TEXT("subject_id")) || !Null(Row, TEXT("source_action_id")) ||
            !ExactStrings(Row, TEXT("legal_target_ids"), {*Targets[0]}) || !Boolean(Row, TEXT("used_fallback_candidates"), bFallback) ||
            !bFallback || !ExactStrings(Row, TEXT("evidence_ids"),
                {TEXT("objective-control:round-01:player-a:command:turn_start"), *Snapshot, *Turn})) { return {}; }
    }

    FLiveCorePunishment Offer;
    Offer.SessionId = State.SessionId;
    Offer.GameId = Game;
    Offer.ViewerId = State.ViewerPlayerId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    Offer.ProjectionVersion = State.ProjectionVersion;
    Offer.OptionId = State.Options[0].Id;
    Offer.TargetId = Targets[0];
    const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *Offer.TargetId);
    TArray<FString> Members;
    FString Name;
    if (!StringIds(Unit, TEXT("model_instance_ids"), Members) || Members.Num() != 1 ||
        !String(Unit, TEXT("unit_display_name"), Name) || !Exact(Name, TEXT("Fulgrim")) ||
        !IsString(Unit, TEXT("datasheet_id"), TEXT("000004077"))) { return {}; }
    Offer.ModelId = Members[0];
    const auto Card = Object(Object(View, TEXT("model_display_by_id")), *Offer.ModelId);
    if (!MatchesBoard(State, Offer) || !IsString(Card, TEXT("model_profile_id"), Pledge::ProfileId) ||
        !IsString(Card, TEXT("datasheet_id"), TEXT("000004077"))) { return {}; }
    Offer.Summary = FString::Printf(TEXT("Enemy Warlord   /   %s\nFallback target   /   %s\n\n")
        TEXT("No preferred targets. Condemn one enemy unit for 0 CP. Submit now sends your choice immediately."),
        *Name, *Offer.TargetId);
    return MakeShared<FLiveCorePunishment>(MoveTemp(Offer));
}
}

// Look at the lists independently. Missing or shifted copies cannot
// silently turn an ambiguous Terror pair into generic buttons.
static bool NeedsFightPairCheck(const TSharedPtr<FJsonObject>& Pending,
    const TArray<TSharedPtr<FJsonValue>>& Options)
{
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Constraints = Object(Object(Pending, TEXT("interaction")), TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
    const auto Count = [&](const TSharedPtr<FJsonObject>& Source, const TCHAR* Key)
    { return Array(Source, Key, List) ? List->Num() : 0; };
    const int32 Candidates = Count(Constraints, TEXT("candidate_option_ids"));
    const int32 Targets = Count(Payload, TEXT("available_target_unit_instance_ids"));
    const int32 Mappings = Count(Payload, TEXT("available_catalog_selected_target_options"));
    const auto Terror = [](const TSharedPtr<FJsonObject>& Value)
    {
        return IsString(Value, TEXT("ability_name"), TEXT("Terror of Khorne")) ||
            IsString(Value, TEXT("selection_clause_id"), TEXT("terror-01-target"));
    };
    // A stripped descriptor cannot downgrade a recognizable pair to
    // ordinary finite buttons, even when every option payload is gone.
    const auto TerrorId = [](const FString& Id)
    {
        return Id.StartsWith(TEXT("catalog-ir:selected-target:gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule:"), ESearchCase::CaseSensitive) ||
            Exact(Id, TEXT("catalog-ir:selected-target-effect:gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule:decline"));
    };
    const bool bTerror = Terror(Payload) || Options.ContainsByPredicate([&](const auto& Option)
    {
        FString Id;
        return Terror(Object(Option->AsObject(), TEXT("payload"))) ||
            (String(Option->AsObject(), TEXT("option_id"), Id) && TerrorId(Id));
    }) || (Array(Constraints, TEXT("candidate_option_ids"), List) && List->ContainsByPredicate([&](const auto& Id)
    { return Id->Type == EJson::String && TerrorId(Id->AsString()); }));
    if (!bTerror) { return false; }
    if (Options.Num() == 3 || Candidates == 3 || Targets == 2 || Mappings == 2) { return true; }
    return Options.Num() == 2 && !Options.ContainsByPredicate([](const auto& Row)
    { return IsString(Row->AsObject(), TEXT("label"), TEXT("Do not use this ability")); });
}

// Identify the pair from the issued choices or their descriptor so a
// truncated copy cannot bring back ambiguous generic payment buttons.
static bool NeedsImpactPairCheck(const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FLiveCoreState& State)
{
    const auto Constraints = Object(Object(Pending, TEXT("interaction")), TEXT("constraints"));
    const TArray<TSharedPtr<FJsonValue>>* Candidates = nullptr;
    const bool bList = Array(Constraints, TEXT("candidate_option_ids"), Candidates);
    // A paid pair remains recognizable even if *both* lists lose the
    // required decline. Only larger offers are outside the pair route.
    if (Options.Num() > 3 && (!bList || Candidates->Num() > 3)) { return false; }
    const TCHAR* Prefix = TEXT("use-stratagem:crushing-impact:");
    int32 Hints = 0;
    TArray<FString> Sources;
    FString Charger;
    String(Object(Object(Object(Pending, TEXT("payload")), TEXT("stratagem_context")), TEXT("trigger_payload")),
        TEXT("triggering_unit_instance_id"), Charger);
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Choice = Object(Option, TEXT("payload"));
        const auto Rule = Object(Object(Choice, TEXT("catalog_record")), TEXT("definition"));
        FString Id;
        if (IsString(Rule, TEXT("stratagem_id"), TEXT("crushing-impact")) ||
            IsString(Option, TEXT("label"), TEXT("Crushing Impact")) ||
            (String(Option, TEXT("option_id"), Id) && Id.StartsWith(Prefix, ESearchCase::CaseSensitive)))
        {
            ++Hints;
            const auto Effect = Object(Choice, TEXT("effect_selection"));
            FString Source, Target;
            if (String(Effect, TEXT("model_instance_id"), Source) &&
                String(Effect, TEXT("enemy_target_unit_instance_id"), Target) &&
                IsString(Option, TEXT("option_id"), *ImpactOptionId(Charger, Target, Source)) &&
                State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
                { return Model.Wounds.IsSet() && Exact(Model.Id, Source) && Exact(Model.PlacedUnitId, Charger) &&
                    Exact(Model.OwnerPlayerId, State.ViewerPlayerId); })) { Sources.Add(Source); }
        }
    }
    int32 Listed = 0;
    if (bList)
    {
        for (const auto& Id : *Candidates)
        {
            if (Id->Type == EJson::String && Id->AsString().StartsWith(Prefix, ESearchCase::CaseSensitive)) { ++Listed; }
        }
    }
    // Two different friendly models can each offer the same stratagem.
    // Keep those genuinely different sources on the pre-existing list.
    if (Sources.Num() == 2 && !Exact(Sources[0], Sources[1])) { return false; }
    return Hints >= 2 || Listed >= 2;
}

static bool MatchesHand(const FLiveCoreState& State, const FLiveCoreMissionChoice& Offer,
    const TCHAR* Prefix, const TCHAR* Decline)
{
    const int32 Count = State.Options.Num();
    if (State.TacticalCards.IsEmpty() || Count != State.TacticalCards.Num() + 1 ||
        Offer.OptionIds.Num() != Count || Offer.Titles.Num() != Count) { return false; }
    auto Remaining = State.TacticalCards;
    bool bKeep = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const auto& Id = Offer.OptionIds[Index];
        const auto& Title = Offer.Titles[Index];
        if (!Exact(Id, State.Options[Index].Id)) { return false; }
        if (Exact(Id, Decline))
        {
            if (bKeep || !Title.IsEmpty()) { return false; }
            bKeep = true;
            continue;
        }
        const int32 Card = Remaining.IndexOfByPredicate([&](const FString& Name) { return Exact(Name, Title); });
        if (Card == INDEX_NONE || !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) ||
            !Exact(Title, TacticalTitle(Id.RightChop(FCString::Strlen(Prefix))))) { return false; }
        Remaining.RemoveAt(Card);
    }
    return bKeep && Remaining.IsEmpty();
}

namespace MissionReplacement
{
constexpr TCHAR Type[] = TEXT("replace_tactical_secondary_mission");
constexpr TCHAR Prefix[] = TEXT("replace:");
constexpr TCHAR Decline[] = TEXT("decline_tactical_secondary_replacement");

bool Mentions(const FLiveCoreState& State, const TSharedPtr<FJsonObject>& Payload)
{
    return Exact(State.RequestType, Type) || Field(Payload, TEXT("replacement_source_id")).IsValid() ||
        State.Options.ContainsByPredicate([](const FLiveCoreOption& Option) { return Exact(Option.Id, Decline); });
}

bool Common(const TSharedPtr<FJsonObject>& Row, const FString& Game, const FString& Viewer, int64 Round, const FString& Source)
{
    return IsString(Row, TEXT("game_id"), *Game) && IsString(Row, TEXT("player_id"), *Viewer) &&
        IsString(Row, TEXT("active_player_id"), *Viewer) && MatchesInteger(Row, TEXT("battle_round"), Round) &&
        IsString(Row, TEXT("phase"), TEXT("command")) && IsString(Row, TEXT("timing"), TEXT("end_of_command_phase")) &&
        IsString(Row, TEXT("replacement_source_id"), *Source) && MatchesInteger(Row, TEXT("replacement_cost_cp"), 1) &&
        MatchesInteger(Row, TEXT("replacement_discard_count"), 1) && MatchesInteger(Row, TEXT("replacement_draw_count"), 1);
}

TOptional<FLiveCoreMissionChoice> Read(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, const FLiveCoreState& State)
{
    const auto Mission = Object(Projection, TEXT("mission_setup"));
    FString Source;
    const bool bJuly = IsString(Mission, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-07"));
    const bool bDecember = IsString(Mission, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-12"));
    if ((!bJuly && !bDecember) || !String(Mission, TEXT("source_id"), Source) ||
        !Exact(Source, bJuly ? TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07")
                             : TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) ||
        !IsString(Mission, TEXT("source_version"), bJuly ? TEXT("1.1") : TEXT("1.4"))) { return {}; }
    Source += TEXT(":secondary:tactical-procedure");
    const auto& Viewer = State.ViewerPlayerId;
    const auto Payload = Object(Request, TEXT("payload"));
    int64 Round = 0;
    bool bUsed = true;
    const TArray<TSharedPtr<FJsonValue>>* Legal = nullptr;
    if (Game.IsEmpty() || !Exact(State.RequestType, Type) || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        State.TacticalCards.IsEmpty() || !IsString(Projection, TEXT("active_player_id"), *Viewer) ||
        !Null(Projection, TEXT("current_setup_step")) || !IsString(Projection, TEXT("current_battle_phase"), TEXT("command")) ||
        !Null(Projection, TEXT("pending_proposal")) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !Common(Payload, Game, Viewer, Round, Source) || Payload->Values.Num() != 12 ||
        !Boolean(Payload, TEXT("replacement_used"), bUsed) || bUsed ||
        !Array(Payload, TEXT("legal_secondary_mission_ids"), Legal) || Legal->Num() != State.TacticalCards.Num() ||
        !TacticalInteraction(Request, TEXT("confirmation"), State.Options)) { return {}; }

    FLiveCoreMissionChoice Offer;
    Offer.GameId = Game;
    Offer.Viewer = Viewer;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    TArray<FString> Targets;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto& Id = State.Options[Index].Id;
        const auto Row = Object(Options[Index]->AsObject(), TEXT("payload"));
        if (!Common(Row, Game, Viewer, Round, Source)) { return {}; }
        Offer.OptionIds.Add(Id);
        if (Exact(Id, Decline))
        {
            if (Row->Values.Num() != 10) { return {}; }
            Offer.Titles.Emplace();
            continue;
        }
        FString Card;
        if (!String(Row, TEXT("secondary_mission_id"), Card) || Row->Values.Num() != 11 ||
            !Exact(Id, FString(Prefix) + Card)) { return {}; }
        Targets.Add(Card);
        Offer.Titles.Add(TacticalTitle(Card));
    }
    if (!MatchesHand(State, Offer, Prefix, Decline) || Targets.Num() != Legal->Num()) { return {}; }
    // The legal list is sorted by mission ID, independently of button order.
    Targets.Sort();
    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        const auto& Id = (*Legal)[Index];
        if (Id->Type != EJson::String || !Exact(Id->AsString(), Targets[Index])) { return {}; }
    }
    return Offer;
}
}

namespace Orders
{
constexpr TCHAR Prefix[] = TEXT("use-stratagem:new-orders:target:");
constexpr TCHAR Decline[] = TEXT("decline_stratagem_window");

bool Mentions(const TArray<TSharedPtr<FJsonValue>>& Options, const FLiveCoreState& State)
{
    // The start of Command can also offer other stratagems. Only claim New Orders.
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto Payload = Object(Options[Index]->AsObject(), TEXT("payload"));
        const auto Def = Object(Object(Payload, TEXT("catalog_record")), TEXT("definition"));
        if (State.Options[Index].Id.StartsWith(TEXT("use-stratagem:new-orders:"), ESearchCase::CaseSensitive) ||
            IsString(Def, TEXT("stratagem_id"), TEXT("new-orders")) ||
            IsString(Def, TEXT("handler_id"), TEXT("core:new-orders"))) { return true; }
    }
    return false;
}

bool Catalog(const TSharedPtr<FJsonObject>& Record)
{
    const auto Def = Object(Record, TEXT("definition"));
    const auto Timing = Object(Def, TEXT("timing"));
    const auto Spec = Object(Def, TEXT("target_spec"));
    FString Id;
    bool bDisabled = true, bEnumerable = false, bOnce = false;
    return String(Record, TEXT("record_id"), Id) && ScoringAlias(Id, TEXT("view-record-")) &&
        Boolean(Record, TEXT("disabled"), bDisabled) && !bDisabled &&
        IsString(Record, TEXT("availability_kind"), TEXT("core")) && Null(Record, TEXT("detachment_id")) &&
        IsString(Def, TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:new-orders")) &&
        IsString(Def, TEXT("stratagem_id"), TEXT("new-orders")) && IsString(Def, TEXT("name"), TEXT("New Orders")) &&
        IsString(Def, TEXT("handler_id"), TEXT("core:new-orders")) && IsString(Def, TEXT("category"), TEXT("strategic_ploy")) &&
        MatchesInteger(Def, TEXT("command_point_cost"), 1) &&
        Boolean(Object(Def, TEXT("restriction_policy")), TEXT("once_per_battle"), bOnce) && bOnce &&
        IsString(Timing, TEXT("trigger_kind"), TEXT("start_phase")) && IsString(Timing, TEXT("phase"), TEXT("command")) &&
        Null(Timing, TEXT("timing_window_id")) && Boolean(Spec, TEXT("enumerable"), bEnumerable) && bEnumerable &&
        IsString(Spec, TEXT("target_kind"), TEXT("tactical_secondary_card")) &&
        IsString(Spec, TEXT("target_policy_id"), TEXT("active_tactical_secondary_card"));
}

bool MatchesHand(const FLiveCoreState& State, const FLiveCoreNewOrders& Offer)
{
    return ScoringAlias(Offer.WindowId, TEXT("view-window-")) &&
        LiveCoreProtocol::MatchesHand(State, Offer, Prefix, Decline);
}

TOptional<FLiveCoreNewOrders> Read(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, const FLiveCoreState& State)
{
    const auto Payload = Object(Request, TEXT("payload"));
    const auto Context = Object(Payload, TEXT("stratagem_context"));
    const auto& Viewer = State.ViewerPlayerId;
    FLiveCoreNewOrders Offer;
    bool bFinite = false;
    int64 Round = 0;
    if (Game.IsEmpty() || !Exact(State.RequestType, TEXT("use_stratagem")) ||
        !ScoringAlias(State.RequestId, TEXT("view-request-")) || State.TacticalCards.IsEmpty() ||
        !IsString(Projection, TEXT("active_player_id"), *Viewer) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("command")) ||
        !Null(Projection, TEXT("pending_proposal")) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !Boolean(Payload, TEXT("finite"), bFinite) || !bFinite || Payload->Values.Num() != 2 ||
        !String(Context, TEXT("timing_window_id"), Offer.WindowId) || Context->Values.Num() != 7 ||
        !IsString(Context, TEXT("game_id"), *Game) || !MatchesInteger(Context, TEXT("battle_round"), Round) ||
        !IsString(Context, TEXT("player_id"), *Viewer) || !IsString(Context, TEXT("active_player_id"), *Viewer) ||
        !IsString(Context, TEXT("phase"), TEXT("command")) || !IsString(Context, TEXT("trigger_kind"), TEXT("start_phase")) ||
        !TacticalInteraction(Request, TEXT("opportunity_window"), State.Options)) { return {}; }
    Offer.GameId = Game;
    Offer.Viewer = Viewer;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.ProjectionRevision;
    const FString ContextDigest = OfferDigest(Context);
    FString RecordDigest;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto& Id = State.Options[Index].Id;
        const auto Choice = Object(Options[Index]->AsObject(), TEXT("payload"));
        Offer.OptionIds.Add(Id);
        if (Exact(Id, Decline))
        {
            if (!IsString(Choice, TEXT("submission_kind"), Decline) || Choice->Values.Num() != 1) { return {}; }
            Offer.Titles.Emplace();
            continue;
        }
        const auto Record = Object(Choice, TEXT("catalog_record"));
        const auto Binding = Object(Choice, TEXT("target_binding"));
        FString Card;
        if (!IsString(Choice, TEXT("submission_kind"), TEXT("use_stratagem")) || Choice->Values.Num() != 5 ||
            !Null(Choice, TEXT("effect_selection")) || !Exact(OfferDigest(Object(Choice, TEXT("context"))), ContextDigest) ||
            !Catalog(Record) || !IsString(Binding, TEXT("target_kind"), TEXT("tactical_secondary_card")) ||
            !IsString(Binding, TEXT("target_player_id"), *Viewer) || !Null(Binding, TEXT("target_unit_instance_id")) ||
            !String(Binding, TEXT("target_secondary_mission_id"), Card) || Binding->Values.Num() != 4 ||
            !Exact(Id, FString(Prefix) + Card)) { return {}; }
        const FString Digest = OfferDigest(Record);
        if (!RecordDigest.IsEmpty() && !Exact(RecordDigest, Digest)) { return {}; }
        RecordDigest = Digest;
        Offer.Titles.Add(TacticalTitle(Card));
    }
    if (!MatchesHand(State, Offer)) { return {}; }
    return Offer;
}
}

// 49.3 keeps generic controls. Apply the same privacy guard before either
// profile presents them. Both the Slate button and direct submission check bAvailable.
static void GuardTacticalDiscards(FLiveCoreState& State, const TArray<TSharedPtr<FJsonValue>>& Options,
    const TSet<FString>& PublicDiscards)
{
    const bool bOrders = Exact(State.RequestType, TEXT("use_stratagem"));
    const bool bReplace = Exact(State.RequestType, MissionReplacement::Type);
    if (!bOrders && !bReplace && !Exact(State.RequestType, TEXT("discard_tactical_secondary_mission"))) { return; }
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        auto& Item = State.Options[Index];
        const auto Choice = Object(Options[Index]->AsObject(), TEXT("payload"));
        FString Card;
        if (bOrders)
        {
            const auto Target = Object(Choice, TEXT("target_binding"));
            if (!Item.Id.StartsWith(Orders::Prefix, ESearchCase::CaseSensitive) &&
                !IsString(Target, TEXT("target_kind"), TEXT("tactical_secondary_card"))) { continue; }
            Item.bAvailable = IsString(Target, TEXT("target_player_id"), *State.ViewerPlayerId) &&
                String(Target, TEXT("target_secondary_mission_id"), Card) && Exact(Item.Id, FString(Orders::Prefix) + Card) &&
                PublicDiscards.Contains(TacticalTitle(Card));
        }
        else if (bReplace)
        {
            Item.bAvailable = Exact(Item.Id, MissionReplacement::Decline) ||
                (IsString(Choice, TEXT("player_id"), *State.ViewerPlayerId) && String(Choice, TEXT("secondary_mission_id"), Card) &&
                    Exact(Item.Id, FString(MissionReplacement::Prefix) + Card) && PublicDiscards.Contains(TacticalTitle(Card)));
        }
        else { Item.bAvailable = PublicDiscardSet(Choice, Item.Id, State.ViewerPlayerId, PublicDiscards); }
    }
}

namespace Blessings
{
constexpr auto Type = TEXT("select_faction_rule_battle_round_option");
constexpr auto Effect = TEXT("world_eaters_blessings_of_khorne");
using FRow = TSharedPtr<FJsonObject>;

static bool Numbers(const FRow& Row, const TCHAR* Key, int32 Low, int32 High, TArray<int32>& Out)
{
    const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
    if (!Array(Row, Key, Items) || Items->IsEmpty()) { return false; }
    for (const auto& Item : *Items)
    {
        int64 Value;
        E01::FReadError Error;
        if (!E01::ReadExactRevision(Item, Value, Error) || Value < Low || Value > High) { return false; }
        Out.Add(static_cast<int32>(Value));
    }
    return true;
}

static int32 Total(const TArray<int32>& Dice)
{
    int32 Sum = 0;
    for (int32 Face : Dice) { Sum += Face; }
    return Sum;
}

static bool Roll(const FRow& Result, const FString& Actor, const TCHAR* Kind, TSet<FString>& RollIds, TArray<int32>& Faces)
{
    const auto Spec = Object(Result, TEXT("spec"));
    const auto Expression = Object(Spec, TEXT("expression"));
    FString Id;
    if (!String(Result, TEXT("roll_id"), Id) || !ScoringAlias(Id, TEXT("view-roll-")) || RollIds.Contains(Id)) { return false; }
    RollIds.Add(Id);
    return IsString(Result, TEXT("source"), TEXT("rng")) && IsString(Spec, TEXT("actor_id"), *Actor) &&
        IsString(Spec, TEXT("roll_type"), Kind) && Numbers(Result, TEXT("values"), 1, 6, Faces) &&
        MatchesInteger(Expression, TEXT("quantity"), Faces.Num()) && MatchesInteger(Expression, TEXT("sides"), 6) &&
        MatchesInteger(Expression, TEXT("modifier"), 0) && MatchesInteger(Result, TEXT("total"), Total(Faces));
}

// Display current_values only. The original roll and any recorded replacements
// corroborate those faces, never supply an alternative pool.
static bool CurrentDice(const FRow& State, const FString& Actor, TArray<int32>& Faces)
{
    const TArray<TSharedPtr<FJsonValue>>* Rerolls = nullptr;
    TSet<FString> RollIds;
    TArray<int32> Original;
    if (!Numbers(State, TEXT("current_values"), 1, 6, Faces) ||
        !MatchesInteger(State, TEXT("current_total"), Total(Faces)) || !Null(State, TEXT("result_override")) ||
        !Roll(Object(State, TEXT("original_result")), Actor, Effect, RollIds, Original) || Original.Num() != Faces.Num() ||
        !Array(State, TEXT("rerolls"), Rerolls)) { return false; }
    TSet<int32> Replaced;
    for (const auto& Entry : *Rerolls)
    {
        const auto Record = Entry->Type == EJson::Object ? Entry->AsObject() : nullptr;
        TArray<int32> Indices, Replacement;
        if (!Numbers(Record, TEXT("selected_indices"), 0, Faces.Num() - 1, Indices) ||
            !Roll(Object(Record, TEXT("replacement_result")), Actor,
                TEXT("world_eaters_blessings_of_khorne.reroll"), RollIds, Replacement) ||
            Indices.Num() != Replacement.Num()) { return false; }
        for (int32 I = 0; I < Indices.Num(); ++I)
        {
            if (Replaced.Contains(Indices[I]) || Faces[Indices[I]] != Replacement[I]) { return false; }
            Replaced.Add(Indices[I]);
        }
    }
    for (int32 I = 0; I < Faces.Num(); ++I)
    {
        if (!Replaced.Contains(I) && Faces[I] != Original[I]) { return false; }
    }
    return true;
}

static bool MatchesPool(const FRow& Data, const TArray<int32>& Faces, int64 Bloodshed)
{
    constexpr auto Bloodlust = TEXT("warhammer_40000_11th:world_eaters:faction_pack:rules_updates:unbridled_bloodlust");
    constexpr auto Icon = TEXT("warhammer_40000_11th:world_eaters:faction_pack:rules_updates:icon_of_khorne");
    TArray<int32> Copy;
    return MatchesInteger(Data, TEXT("battle_round"), 2) && IsString(Data, TEXT("faction_id"), TEXT("world-eaters")) &&
        IsString(Data, TEXT("source_rule_id"), TEXT("phase17f:phase17e:world-eaters:army-rule")) &&
        IsString(Data, TEXT("hook_id"), TEXT("warhammer_40000_11th:world_eaters:army_rule:blessings_of_khorne")) &&
        IsString(Data, TEXT("effect_kind"), Effect) && MatchesInteger(Data, TEXT("bloodshed_points_spent"), Bloodshed) &&
        Numbers(Data, TEXT("dice_values"), 1, 6, Copy) && Copy == Faces &&
        (Bloodshed ? ExactStrings(Data, TEXT("rules_update_sources"), {Bloodlust, Icon})
                   : ExactStrings(Data, TEXT("rules_update_sources"), {Bloodlust}));
}

// The option names and index sets come from Core. Never search the dice for a recipe.
static bool Annotate(const FRow& Data, const TArray<int32>& Faces, FLiveCoreBlessings::FChoice& Choice)
{
    const auto Used = Object(Data, TEXT("consumed_dice_by_blessing_id"));
    TArray<FString> Ids, Labels, Lines;
    if (!StringIds(Data, TEXT("selected_blessing_ids"), Ids) || Ids.Num() > 2 ||
        !StringIds(Data, TEXT("selected_blessing_labels"), Labels) || Labels.Num() != Ids.Num() ||
        !Used || Used->Values.Num() != Ids.Num()) { return false; }
    if (Ids.IsEmpty())
    {
        Choice.WithDice = Choice.Label;
        return Exact(Choice.Id, TEXT("world_eaters:blessings:none")) && Exact(Choice.Label, TEXT("No Blessing"));
    }
    if (!Exact(Choice.Id, TEXT("world_eaters:blessings:") + FString::Join(Ids, TEXT("+"))) ||
        !Exact(Choice.Label, FString::Join(Labels, TEXT(", ")))) { return false; }
    TSet<int32> Consumed;
    for (int32 I = 0; I < Ids.Num(); ++I)
    {
        TArray<int32> Indices;
        if (!SafeId(Ids[I]) || Exact(Ids[I], TEXT("none")) || Labels[I].TrimStartAndEnd().IsEmpty() ||
            !Numbers(Used, *Ids[I], 0, Faces.Num() - 1, Indices)) { return false; }
        TArray<FString> Values;
        for (int32 Index : Indices)
        {
            if (Consumed.Contains(Index)) { return false; }
            Consumed.Add(Index);
            Values.Add(FString::FromInt(Faces[Index]));
        }
        Lines.Add(Labels[I] + TEXT("   /   ") + FString::Join(Values, TEXT(" ")));
    }
    Choice.WithDice = FString::Join(Lines, TEXT("\n"));
    return true;
}

static TSharedPtr<const FLiveCoreBlessings> Read(const FRow& View, const FRow& Request,
    const TArray<TSharedPtr<FJsonValue>>& Options, const FString& Game, const FLiveCoreState& State)
{
    const auto Board = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Data = Object(Request, TEXT("payload"));
    const auto& Actor = State.ViewerPlayerId;
    // Core keeps A's turn while issuing a separate round-start request to B.
    const bool bSecondViewer = Exact(Actor, TEXT("player-b")) && IsString(View, TEXT("active_player_id"), TEXT("player-a"));
    TArray<int32> Faces;
    TArray<FString> Targets, Idols;
    const bool bHasIdols = Field(Data, TEXT("idol_source_model_ids")).IsValid();
    int64 Base = 0, Bloodshed = 0;
    if (Game.IsEmpty() || Request->Values.Num() != 8 || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !IsString(View, TEXT("stage"), TEXT("battle")) || !Null(View, TEXT("current_setup_step")) ||
        !MatchesInteger(View, TEXT("battle_round"), 2) || !IsString(View, TEXT("current_battle_phase"), TEXT("command")) ||
        !IsString(Request, TEXT("actor_id"), *Actor) || (!bSecondViewer && !IsString(View, TEXT("active_player_id"), *Actor)) ||
        !Null(View, TEXT("pending_proposal")) ||
        !ExactStrings(View, TEXT("nested_interaction_requests"), {}) ||
        !IsString(Board, TEXT("request_id"), *State.RequestId) || !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {}) ||
        !TacticalInteraction(Request, TEXT("opportunity_window"), State.Options) ||
        !IsString(Data, TEXT("game_id"), *Game) || !IsString(Data, TEXT("phase"), TEXT("command")) ||
        Data->Values.Num() != (bHasIdols ? 14 : 13) || !Revision(Data, TEXT("base_dice_count"), Base) || Base != 8 ||
        !Revision(Data, TEXT("bloodshed_points_spent"), Bloodshed) ||
        !StringIds(Data, TEXT("target_unit_instance_ids"), Targets) || Targets.IsEmpty() ||
        (bHasIdols && (!StringIds(Data, TEXT("idol_source_model_ids"), Idols) || Idols.IsEmpty())) ||
        !CurrentDice(Object(Data, TEXT("roll_state")), Actor, Faces) || Faces.Num() != Base + Bloodshed + Idols.Num() ||
        !MatchesPool(Data, Faces, Bloodshed)) { return {}; }

    for (const auto& Id : Targets)
    {
        const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *Id);
        bool bHidden = true;
        if (!IsString(Unit, TEXT("unit_instance_id"), *Id) || !IsString(Unit, TEXT("owner_player_id"), *Actor) ||
            !IsString(Unit, TEXT("visible_status"), TEXT("visible")) ||
            !Boolean(Object(Unit, TEXT("redaction")), TEXT("hidden"), bHidden) || bHidden)
        { return {}; }
    }
    if (bSecondViewer)
    {
        // This pool covers one Lord of Skulls. The sole Idol must be that unit's placed model.
        if (Targets.Num() != 1 || Idols.Num() != 1 || Bloodshed != 0) { return {}; }
        const auto Unit = Object(Object(View, TEXT("unit_display_by_id")), *Targets[0]);
        const auto Card = Object(Object(View, TEXT("model_display_by_id")), *Idols[0]);
        if (!ExactStrings(Unit, TEXT("model_instance_ids"), {*Idols[0]}) ||
            !IsString(Unit, TEXT("datasheet_id"), TEXT("000002642")) ||
            !IsString(Card, TEXT("datasheet_id"), TEXT("000002642"))) { return {}; }
    }
    for (const auto& Id : Idols)
    {
        if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            {
                return Exact(Model.Id, Id) && Exact(Model.OwnerPlayerId, Actor) && !Model.PlacedUnitId.IsEmpty() &&
                    (!bSecondViewer || Exact(Model.PlacedUnitId, Targets[0]));
            })) { return {}; }
    }

    auto Offer = MakeShared<FLiveCoreBlessings>();
    bool bHasNone = false;
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto& Item = State.Options[I];
        const auto Row = Object(Options[I]->AsObject(), TEXT("payload"));
        auto& Choice = Offer->Choices.AddDefaulted_GetRef();
        Choice.Id = Item.Id;
        Choice.Label = Item.Label;
        if (!Item.bAvailable || !IsString(Row, TEXT("player_id"), *Actor) ||
            !IsString(Row, TEXT("submission_kind"), TEXT("select_world_eaters_blessings")) ||
            Row->Values.Num() != 13 || !MatchesPool(Row, Faces, Bloodshed) || !Annotate(Row, Faces, Choice)) { return {}; }
        bHasNone |= Exact(Item.Id, TEXT("world_eaters:blessings:none"));
    }
    if (!bHasNone) { return {}; }
    Offer->SessionId = State.SessionId;
    Offer->RequestId = State.RequestId;
    Offer->ViewerId = Actor;
    Offer->Revision = State.ProjectionRevision;
    Offer->ProjectionVersion = State.ProjectionVersion;
    TArray<FString> Values;
    for (int32 Face : Faces) { Values.Add(FString::FromInt(Face)); }
    Offer->Summary = FString::Printf(
        TEXT("Round 2   /   %d affected unit%s\nDice   %s\nBase %d   /   Bloodshed %d   /   Idol %d\n")
        TEXT("Each Blessing shows the dice it uses. Submit now sends your choice immediately."),
        Targets.Num(), Targets.Num() == 1 ? TEXT("") : TEXT("s"), *FString::Join(Values, TEXT("  ")),
        static_cast<int32>(Base), static_cast<int32>(Bloodshed), Idols.Num());
    if (bSecondViewer) { Offer->Summary = TEXT("Player A's turn   /   Player B chooses\n") + Offer->Summary; }
    return Offer;
}
}

static TOptional<FLiveCoreTacticalDraw> TacticalDrawOffer(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Request, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, const FLiveCoreState& State)
{
    const auto Payload = Object(Request, TEXT("payload"));
    int64 Round = 0, Count = 0;
    if (Game.IsEmpty() || !SafeId(State.RequestId) || Options.Num() != 1 ||
        !IsString(Projection, TEXT("stage"), TEXT("battle")) || !Null(Projection, TEXT("current_setup_step")) ||
        !IsString(Projection, TEXT("current_battle_phase"), TEXT("command")) ||
        !IsString(Projection, TEXT("active_player_id"), *State.ViewerPlayerId) ||
        !Null(Projection, TEXT("pending_proposal")) || !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !RevealedTactical(Projection, State.ViewerPlayerId) ||
        !Revision(Projection, TEXT("battle_round"), Round) || Round < 1 ||
        !IsString(Payload, TEXT("game_id"), *Game) || !MatchesInteger(Payload, TEXT("battle_round"), Round) ||
        !IsString(Payload, TEXT("phase"), TEXT("command")) || Payload->Values.Num() != 4 ||
        !Revision(Payload, TEXT("draw_count"), Count) || Count < 1 || Count > MAX_int32 ||
        !TacticalInteraction(Request, TEXT("confirmation"), State.Options)) { return {}; }
    const auto Option = Options[0]->AsObject();
    const auto Choice = Object(Option, TEXT("payload"));
    if (!IsString(Option, TEXT("option_id"), TEXT("draw")) || !MatchesInteger(Choice, TEXT("battle_round"), Round) ||
        !MatchesInteger(Choice, TEXT("draw_count"), Count) || Choice->Values.Num() != 2) { return {}; }
    return FLiveCoreTacticalDraw{static_cast<int32>(Count), Game, State.RequestId, State.ViewerPlayerId,
        State.ProjectionRevision};
}

// The authenticated actor and the finite option inventory are already established.
// Publish figures only for a complete, consistent set. A mismatch leaves all
// issued buttons untouched. Core owns eligibility, costs and the reserve limit.
static void BindReserveFigures(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Payload,
    const TSharedPtr<FJsonObject>& Models, const TArray<TSharedPtr<FJsonValue>>& Options,
    const FString& Game, FLiveCoreState& State)
{
    constexpr auto Step = TEXT("declare_battle_formations");
    const auto Request = Object(Payload, TEXT("reserve_declaration_request"));
    const FString& Player = State.ViewerPlayerId;
    bool bSecret = false;
    FString Hash;
    int64 Count, Current, Limit;
    if (Game.IsEmpty() || !ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !IsString(Projection, TEXT("stage"), TEXT("setup")) || !IsString(Projection, TEXT("current_setup_step"), Step) ||
        !Null(Projection, TEXT("current_battle_phase")) || !Null(Projection, TEXT("pending_proposal")) ||
        !Boolean(Payload, TEXT("secret"), bSecret) || !bSecret ||
        !IsString(Request, TEXT("decision_type"), *State.RequestType) || !IsString(Request, TEXT("request_id"), *State.RequestId) ||
        !IsString(Request, TEXT("actor_id"), *Player) || !IsString(Request, TEXT("player_id"), *Player) ||
        !IsString(Request, TEXT("setup_step"), Step) || !IsString(Request, TEXT("game_id"), *Game) ||
        !String(Request, TEXT("ruleset_descriptor_hash"), Hash) || !FightHexId(Hash) ||
        !Revision(Request, TEXT("available_declaration_count"), Count) || Count != Options.Num() - 1 ||
        !Revision(Request, TEXT("current_strategic_reserves_points"), Current) ||
        !Revision(Request, TEXT("strategic_reserves_points_limit"), Limit)) { return; }

    TSet<FString> OwnUnits, OtherUnits;
    for (const auto& Pair : Models->Values)
    {
        const auto Model = Pair.Value->AsObject();
        FString Unit;
        if (!IsString(Model, TEXT("owner_player_id"), *Player))
        {
            // Setup can redact the opponent's formation. Still reject any visible identity collision.
            if (!IsString(Model, TEXT("owner_player_id"), Exact(Player, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a")) ||
                !String(Model, TEXT("unit_instance_id"), Unit)) { return; }
            OtherUnits.Add(Unit);
            if (Null(Model, TEXT("rules_unit_instance_id"))) { continue; }
        }
        if (!String(Model, TEXT("rules_unit_instance_id"), Unit)) { return; }
        if (IsString(Model, TEXT("owner_player_id"), *Player)) { OwnUnits.Add(Unit); }
        else { OtherUnits.Add(Unit); }
    }

    const auto IsOwnUnit = [&](const FString& Id)
    {
        const FString* Found = OwnUnits.Find(Id);
        return Found && Exact(*Found, Id) && !OtherUnits.Contains(Id);
    };

    TArray<TOptional<FLiveCoreReserveFigures>> Figures;
    Figures.SetNum(Options.Num());
    bool bComplete = false;
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const auto& Item = State.Options[Index];
        const auto Choice = Object(Options[Index]->AsObject(), TEXT("payload"));
        int64 Before, Cap, After, Contribution, UnitPoints, EmbarkedPoints;
        TArray<FString> Sources, Cargo;
        if (!IsString(Choice, TEXT("submission_kind"), *State.RequestType) ||
            !IsString(Choice, TEXT("game_id"), *Game) || !IsString(Choice, TEXT("player_id"), *Player) ||
            !IsString(Choice, TEXT("setup_step"), Step) || !IsString(Choice, TEXT("ruleset_descriptor_hash"), *Hash) ||
            !Revision(Choice, TEXT("current_strategic_reserves_points"), Before) || Before != Current ||
            !Revision(Choice, TEXT("strategic_reserves_points_limit"), Cap) || Cap != Limit ||
            !Revision(Choice, TEXT("points_after_declaration"), After) || After > Cap ||
            !Revision(Choice, TEXT("points_contribution"), Contribution) || After - Before != Contribution ||
            !Revision(Choice, TEXT("unit_points"), UnitPoints) || !Revision(Choice, TEXT("embarked_unit_points"), EmbarkedPoints) ||
            !StringIds(Choice, TEXT("source_ids"), Sources) || !StringIds(Choice, TEXT("embarked_unit_instance_ids"), Cargo))
        { return; }

        if (Exact(Item.Id, TEXT("complete_reserve_declarations")))
        {
            if (!IsString(Choice, TEXT("action_kind"), *Item.Id) || !Null(Choice, TEXT("unit_instance_id")) ||
                !Null(Choice, TEXT("source_rule_id")) || !Null(Choice, TEXT("reserve_origin")) || !Null(Choice, TEXT("reserve_kind")) ||
                Contribution || UnitPoints || EmbarkedPoints || !Sources.IsEmpty() || !Cargo.IsEmpty()) { return; }
            bComplete = true;
            continue;
        }

        FString Unit, Kind;
        if (!IsString(Choice, TEXT("action_kind"), TEXT("declare_reserve")) ||
            !IsString(Choice, TEXT("reserve_origin"), Step) || !String(Choice, TEXT("reserve_kind"), Kind) ||
            !(Exact(Kind, TEXT("strategic_reserves")) || Exact(Kind, TEXT("deep_strike"))) ||
            !IsString(Choice, TEXT("source_rule_id"), *Kind) || !String(Choice, TEXT("unit_instance_id"), Unit) ||
            !IsOwnUnit(Unit) || Cargo.ContainsByPredicate([&](const FString& Id) { return Exact(Id, Unit) || !IsOwnUnit(Id); }) ||
            !Exact(Item.Id, TEXT("declare_") + Kind + TEXT(":") + Unit) ||
            !Exact(Item.Label, FString(Exact(Kind, TEXT("deep_strike")) ? TEXT("Declare Deep Strike ") :
                TEXT("Declare Strategic Reserves ")) + Unit)) { return; }
        // Cross-check only the supplied values. Never price a unit or filter a Core choice here.
        if ((Exact(Kind, TEXT("strategic_reserves")) && Sources.IsEmpty()) ||
            Sources.ContainsByPredicate([](const FString& Id) { return Id.TrimStartAndEnd().IsEmpty(); }) ||
            Contribution - UnitPoints != EmbarkedPoints || (Cargo.IsEmpty() && EmbarkedPoints != 0) ||
            (Exact(Kind, TEXT("deep_strike")) && (Contribution != 0 || !Cargo.IsEmpty()))) { return; }
        Figures[Index] = FLiveCoreReserveFigures{Player, State.RequestId, Item.Id, Contribution, Current, After, Limit};
    }
    if (!bComplete) { return; }
    for (int32 Index = 0; Index < Options.Num(); ++Index) { State.Options[Index].ReserveFigures = MoveTemp(Figures[Index]); }
}

// Recognize Remain Stationary alone or paired with a matching round-one Ingress option.
// Omit it on any disagreement. Core's buttons and submission path remain independent.
static TSharedPtr<const FLiveCoreReserveMovement> ReserveMovementContext(const TSharedPtr<FJsonObject>& Projection,
    const TSharedPtr<FJsonObject>& Pending, const TArray<TSharedPtr<FJsonValue>>& Options,
    int32 StationaryIndex, const TSharedPtr<FJsonObject>& Models, const FString& GameId,
    const FString& SessionId, const FLiveCoreState& State)
{
    FLiveCoreReserveMovement Result;
    const auto Option = Options[StationaryIndex]->AsObject();
    const auto Board = Object(Object(Projection, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Choice = Object(Option, TEXT("payload"));
    if (!ScoringAlias(State.RequestId, TEXT("view-request-")) ||
        !MovementActionContext(Projection, Pending, GameId, State, 1, Result.UnitId) ||
        !ExactStrings(Projection, TEXT("nested_interaction_requests"), {}) ||
        !IsString(Board, TEXT("request_id"), *State.RequestId) || Board->Values.Num() != 5 ||
        !ExactStrings(Board, TEXT("selected_or_acting_entity_ids"), {*Result.UnitId}) ||
        !ExactStrings(Board, TEXT("legal_candidate_refs"), {}) || !ExactStrings(Board, TEXT("measurement_overlays"), {}) ||
        !ExactStrings(Board, TEXT("path_overlays"), {}) || Option->Values.Num() != 3 ||
        !IsString(Option, TEXT("option_id"), TEXT("remain_stationary")) || !IsString(Option, TEXT("label"), TEXT("Remain Stationary")) ||
        !IsString(Choice, TEXT("movement_phase_action"), TEXT("remain_stationary")) || Choice->Values.Num() != 6 ||
        !IsString(Choice, TEXT("unit_instance_id"), *Result.UnitId) ||
        !IsString(Choice, TEXT("unit_location"), TEXT("strategic_reserves")) ||
        !MatchesInteger(Choice, TEXT("movement_inches"), 0) || !ExactStrings(Choice, TEXT("model_movements"), {}) ||
        !Null(Choice, TEXT("witness"))) { return {}; }

    const auto Card = Object(Object(Projection, TEXT("unit_display_by_id")), *Result.UnitId);
    const auto Details = Object(Projection, TEXT("model_display_by_id"));
    FString Sheet;
    if (!IsString(Card, TEXT("owner_player_id"), *State.ViewerPlayerId) ||
        !String(Card, TEXT("datasheet_id"), Sheet) || !SafeId(Sheet) ||
        !String(Card, TEXT("unit_display_name"), Result.UnitName) || Result.UnitName.TrimStartAndEnd().IsEmpty() ||
        Result.UnitName.Len() > 128) { return {}; }
    for (const TCHAR C : Result.UnitName) { if (C < TEXT(' ') || C == 127) { return {}; } }

    // Both declaration types use the same strategic_reserves location on this option.
    // Only each model's current state_context distinguishes the reserve type.
    const bool bVerified = ConsistentUnitMembership(Projection, Models, TSet<FString>{Result.UnitId}, [&](const auto& Member)
    {
        FString Id, Kind;
        if (!MatchesUnitLocation(Member, ELiveCoreUnitLocation::Reserve, FString()) ||
            !String(Member, TEXT("model_instance_id"), Id) || !IsString(Object(Details, *Id), TEXT("datasheet_id"), *Sheet) ||
            !String(Object(Member, TEXT("state_context")), TEXT("reserve_kind"), Kind) ||
            !(Exact(Kind, TEXT("strategic_reserves")) || Exact(Kind, TEXT("deep_strike"))) ||
            (Result.ModelCount && !Exact(Kind, Result.ReserveKind))) { return false; }
        Result.ReserveKind = MoveTemp(Kind);
        ++Result.ModelCount;
        return true;
    });
    if (!bVerified || !Result.ModelCount) { return {}; }

    if (Options.Num() == 2)
    {
        Result.IngressIndex = 1 - StationaryIndex;
        const auto Other = Options[Result.IngressIndex]->AsObject();
        const auto Ingress = Object(Other, TEXT("payload"));
        if (!IsString(Other, TEXT("option_id"), TEXT("ingress")) || !IsString(Other, TEXT("label"), TEXT("Ingress")) ||
            Other->Values.Num() != 3 || !IsString(Ingress, TEXT("movement_phase_action"), TEXT("ingress")) ||
            !IsString(Ingress, TEXT("unit_instance_id"), *Result.UnitId) ||
            !IsString(Ingress, TEXT("unit_location"), TEXT("strategic_reserves")) ||
            !IsString(Ingress, TEXT("reserve_kind"), *Result.ReserveKind) ||
            !IsString(Ingress, TEXT("reserve_origin"), TEXT("declare_battle_formations")) ||
            Ingress->Values.Num() != 5) { return {}; }
    }

    Result.SessionId = SessionId;
    Result.RequestId = State.RequestId;
    Result.Revision = State.ProjectionRevision;
    Result.ProjectionVersion = State.ProjectionVersion;
    return MakeShared<FLiveCoreReserveMovement>(MoveTemp(Result));
}

// The active player owns the turn. Only the visible pending decision names the actor.
// Missing or inconsistent display metadata must never change the available actions.
static TSharedPtr<const FLiveCoreBattleTurn> ReadBattleTurn(const TSharedPtr<FJsonObject>& View,
    const FLiveCoreState& State, const FString& Actor, bool bParameterized, ECoreProfile Profile)
{
    TArray<FString> Players;
    FString Owner, Phase, Game;
    int64 Round = 0;
    const auto Interaction = Object(Object(View, TEXT("battlefield_view")), TEXT("interaction"));
    if (!String(View, TEXT("game_id"), Game) || Game.IsEmpty() || !KnownPlayer(Actor) || Exact(State.RequestId, TEXT("hidden-request")) ||
        !IsString(Interaction, TEXT("request_id"), *State.RequestId) ||
        !StringIds(View, TEXT("player_ids"), Players) || Players.Num() != 2 ||
        !KnownPlayer(Players[0]) || !KnownPlayer(Players[1]) ||
        !String(View, TEXT("active_player_id"), Owner) || !KnownPlayer(Owner) ||
        !Null(View, TEXT("current_setup_step")) || !String(View, TEXT("current_battle_phase"), Phase) ||
        !(Exact(Phase, TEXT("command")) || Exact(Phase, TEXT("movement")) || Exact(Phase, TEXT("shooting")) ||
          Exact(Phase, TEXT("charge")) || Exact(Phase, TEXT("fight"))) ||
        // Reserve at most two digits in the compact header, independent of game length.
        !Revision(View, TEXT("battle_round"), Round) || Round < 1 || Round > 99)
    { return {}; }
    // Both viewers can read the current request. A waiting viewer never runs the
    // actor's command validators, so check any duplicate turn fields here too.
    const auto Pending = Object(View, TEXT("pending_decision"));
    const auto Payload = Object(Pending, TEXT("payload"));
    const auto Consistent = [&](const TSharedPtr<FJsonObject>& Copy)
    {
        return Copy && (!Field(Copy, TEXT("game_id")) || IsString(Copy, TEXT("game_id"), *Game)) &&
            (!Field(Copy, TEXT("battle_round")) || MatchesInteger(Copy, TEXT("battle_round"), Round)) &&
            (!Field(Copy, TEXT("phase")) || IsString(Copy, TEXT("phase"), *Phase)) &&
            (!Field(Copy, TEXT("active_player_id")) || IsString(Copy, TEXT("active_player_id"), *Owner));
    };
    if (!Consistent(Payload))
    {
        // The interrupted Charge has a local active player. Both viewers still
        // see B as turn owner. Require the same public debit and issued unit.
        const auto Option = LiveCoreAttackOutcome::OnlyObject(Pending, TEXT("options"));
        const auto Data = Object(Option, TEXT("payload"));
        FString Unit;
        if (Profile != ECoreProfile::Core494 || bParameterized || !Exact(State.RequestType, HeroicCharge::Decision) ||
            Round != 1 || !Exact(Phase, TEXT("charge")) || !Exact(Owner, HeroicCharge::B) || !Exact(Actor, HeroicCharge::A) ||
            !State.PublicPoints || !IsString(Payload, TEXT("game_id"), *Game) || !MatchesInteger(Payload, TEXT("battle_round"), Round) ||
            !IsString(Payload, TEXT("phase"), *Phase) || !IsString(Payload, TEXT("active_player_id"), *Actor) ||
            !String(Option, TEXT("option_id"), Unit) || !SafeId(Unit) ||
            !IsString(Data, TEXT("unit_instance_id"), *Unit) || !IsString(Data, TEXT("active_player_id"), *Actor) ||
            !IsString(Data, TEXT("game_id"), *Game) || !MatchesInteger(Data, TEXT("battle_round"), Round) ||
            !IsString(Data, TEXT("phase"), *Phase) || !IsString(Data, TEXT("submission_kind"), HeroicCharge::Decision) ||
            !HeroicCharge::Paid(View, Unit, State.RequestId)) { return {}; }
    }
    const auto Eligible = [&](const TSharedPtr<FJsonObject>& Window)
    {
        TArray<FString> Ids;
        return StringIds(Window, TEXT("eligible_player_ids"), Ids) &&
            Ids.ContainsByPredicate([&](const FString& Id) { return Exact(Id, Actor); }) &&
            !Ids.ContainsByPredicate([](const FString& Id) { return !KnownPlayer(Id); });
    };
    if (bParameterized)
    {
        const auto Proposal = Object(View, TEXT("pending_proposal"));
        const auto MatchesRequest = [&](const TSharedPtr<FJsonObject>& Copy)
        {
            return IsString(Copy, TEXT("request_id"), *State.RequestId) &&
                IsString(Copy, TEXT("decision_type"), *State.RequestType) && IsString(Copy, TEXT("actor_id"), *Actor);
        };
        if (!MatchesRequest(Proposal)) { return {}; }
        const auto RequestContext = Object(Payload, TEXT("request_context"));
        if (Exact(State.RequestType, TEXT("submit_shooting_declaration")) &&
            IsString(RequestContext, TEXT("request_kind"), TEXT("out_of_phase_shooting")))
        {
            // Fire Overwatch names the shooter as active on the declaration only.
            // Keep the actual turn owner from the projection and the original use.
            const auto Source = Object(RequestContext, TEXT("source_context"));
            const auto Use = Object(Source, TEXT("stratagem_use"));
            FString Origin, Result;
            if (!IsString(RequestContext, TEXT("source_rule_id"), TEXT("core:fire-overwatch")) ||
                !IsString(Source, TEXT("source_kind"), TEXT("fire_overwatch")) ||
                !Exact(Phase, TEXT("movement")) || Exact(Actor, Owner) ||
                !String(Use, TEXT("request_id"), Origin) || Origin.IsEmpty() ||
                !String(Use, TEXT("result_id"), Result) || Result.IsEmpty()) { return {}; }
            const auto MatchesUse = [&](const TSharedPtr<FJsonObject>& Record)
            {
                return Consistent(Record) && IsString(Record, TEXT("handler_id"), TEXT("core:fire-overwatch")) &&
                    IsString(Record, TEXT("active_player_id"), *Owner) && IsString(Record, TEXT("player_id"), *Actor) &&
                    MatchesInteger(Record, TEXT("battle_round"), Round) && IsString(Record, TEXT("phase"), *Phase);
            };
            const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
            bool bMatched = false;
            if (!MatchesUse(Use) || !Array(View, TEXT("public_stratagem_use_records"), Records)) { return {}; }
            for (const auto& Value : *Records)
            {
                if (!Value || Value->Type != EJson::Object) { return {}; }
                const auto Record = Value->AsObject();
                if (!IsString(Record, TEXT("request_id"), *Origin)) { continue; }
                if (bMatched || !IsString(Record, TEXT("result_id"), *Result) || !MatchesUse(Record)) { return {}; }
                bMatched = true;
            }
            if (!bMatched) { return {}; }
            for (const auto& Copy : {Proposal, Object(Payload, TEXT("proposal_request"))})
            {
                if (!MatchesRequest(Copy) || !IsString(Copy, TEXT("active_player_id"), *Actor) ||
                    !IsString(Copy, TEXT("phase"), *Phase) || !IsString(Copy, TEXT("game_id"), *Game) ||
                    !MatchesInteger(Copy, TEXT("battle_round"), Round) ||
                    !IsString(Copy, TEXT("source_decision_request_id"), *Origin) ||
                    !IsString(Copy, TEXT("source_decision_result_id"), *Result)) { return {}; }
            }
        }
        else if (!Consistent(Proposal)) { return {}; }
        bool bInterrupt = false;
        Boolean(Payload, TEXT("interrupts_parent"), bInterrupt);
        if (bInterrupt || (Field(Payload, TEXT("reaction_window")) && !Null(Payload, TEXT("reaction_window"))))
        {
            const auto Reaction = Object(Payload, TEXT("reaction_window"));
            const auto Timing = Object(Reaction, TEXT("timing_window"));
            FString WindowId;
            if (!Eligible(Reaction) || !String(Timing, TEXT("window_id"), WindowId) || WindowId.IsEmpty())
            { return {}; }
            const auto Descriptor = Object(Timing, TEXT("descriptor"));
            const auto SameTurn = [&](const TSharedPtr<FJsonObject>& Copy)
            {
                return IsString(Copy, TEXT("game_id"), *Game) && MatchesInteger(Copy, TEXT("battle_round"), Round) &&
                    IsString(Copy, TEXT("phase"), *Phase) && IsString(Copy, TEXT("active_player_id"), *Owner);
            };
            const auto SameTrigger = [&](const TSharedPtr<FJsonObject>& Trigger)
            {
                return Consistent(Trigger) &&
                    (!Field(Trigger, TEXT("timing_window_id")) || IsString(Trigger, TEXT("timing_window_id"), *WindowId)) &&
                    (!Field(Trigger, TEXT("reacting_player_id")) ||
                    IsString(Trigger, TEXT("reacting_player_id"), *Actor));
            };
            if (!SameTurn(Timing) || !Consistent(Descriptor) || !IsString(Descriptor, TEXT("phase"), *Phase) ||
                !IsString(Object(Payload, TEXT("parent")), TEXT("phase"), *Phase) ||
                !SameTrigger(Object(Descriptor, TEXT("metadata")))) { return {}; }
            for (const auto& Copy : {Proposal, Object(Payload, TEXT("proposal_request")),
                     Object(Object(Payload, TEXT("handler_payload")), TEXT("proposal_request"))})
            {
                const auto Context = Object(Copy, TEXT("context"));
                if (!MatchesRequest(Copy) || !Consistent(Copy) || !SameTurn(Context) || !IsString(Context, TEXT("player_id"), *Actor) ||
                    !IsString(Context, TEXT("timing_window_id"), *WindowId) ||
                    !SameTrigger(Object(Context, TEXT("trigger_payload")))) { return {}; }
            }
        }
        else if (Field(Proposal, TEXT("context")) && !Consistent(Object(Proposal, TEXT("context")))) { return {}; }
    }
    else
    {
        if (!Null(View, TEXT("pending_proposal"))) { return {}; }
        // The opportunity window names the turn owner separately from the
        // player offered the action. A nested roll can have its own phase.
        if (Exact(State.RequestType, TEXT("use_stratagem")) || Field(Payload, TEXT("stratagem_context")) ||
            Field(Payload, TEXT("opportunity_window")))
        {
            const auto Context = Object(Payload, TEXT("stratagem_context"));
            const auto Window = Object(Payload, TEXT("opportunity_window"));
            const auto Timing = Object(Window, TEXT("timing_window"));
            FString WindowId;
            if (!Consistent(Context) || !IsString(Context, TEXT("player_id"), *Actor) ||
                !IsString(Context, TEXT("active_player_id"), *Owner) || !MatchesInteger(Context, TEXT("battle_round"), Round) ||
                !IsString(Context, TEXT("game_id"), *Game) || !IsString(Context, TEXT("phase"), *Phase) ||
                !String(Context, TEXT("timing_window_id"), WindowId) || WindowId.IsEmpty()) { return {}; }
            if (Field(Payload, TEXT("opportunity_window")) || Field(Payload, TEXT("opportunity_window_id")))
            {
                if (!Eligible(Window) || !IsString(Window, TEXT("acting_player_id"), *Owner) ||
                    !IsString(Window, TEXT("window_id"), *WindowId) || !IsString(Timing, TEXT("window_id"), *WindowId) ||
                    !IsString(Payload, TEXT("opportunity_window_id"), *WindowId) ||
                    !IsString(Timing, TEXT("game_id"), *Game) || !MatchesInteger(Timing, TEXT("battle_round"), Round) ||
                    !IsString(Timing, TEXT("active_player_id"), *Owner)) { return {}; }
            }
        }
        if (Exact(State.RequestType, TEXT("select_faction_rule_battle_round_option")))
        {
            const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
            if (!MatchesInteger(Payload, TEXT("battle_round"), Round) || !IsString(Payload, TEXT("phase"), *Phase) ||
                !IsString(Payload, TEXT("game_id"), *Game) || !Array(Pending, TEXT("options"), Options)) { return {}; }
            const auto Roll = Object(Object(Payload, TEXT("roll_state")), TEXT("original_result"));
            const auto Spec = Object(Roll, TEXT("spec"));
            if (Field(Spec, TEXT("actor_id")) && !IsString(Spec, TEXT("actor_id"), *Actor)) { return {}; }
            for (const auto& Option : *Options)
            {
                if (!Option || Option->Type != EJson::Object) { return {}; }
                const auto Data = Object(Option->AsObject(), TEXT("payload"));
                if (!Consistent(Data) || (Field(Data, TEXT("player_id")) &&
                    !IsString(Data, TEXT("player_id"), *Actor))) { return {}; }
            }
        }
    }
    return MakeShared<FLiveCoreBattleTurn>(FLiveCoreBattleTurn{
        State.SessionId, State.ViewerPlayerId, State.RequestId, State.RequestType, State.Phase,
        State.ProjectionRevision, State.ProjectionVersion, State.DecisionPresentation,
        static_cast<int32>(Round), Owner, Actor});
}

bool ReadProjection(const FString& Text, const FString& SessionId, FLiveCoreState& OutState, FString& OutError,
    const FString& ExpectedViewerPlayerId, const FString& ExpectedGameId, LiveCoreAttackOutcome::FRead* History,
    TOptional<FCompletedView>* OutCompletedView, ECoreProfile Profile)
{
    if (!KnownPlayer(ExpectedViewerPlayerId)) { OutError = TEXT("Unsupported expected player identity."); return false; }
    TSharedPtr<FJsonObject> O;
    if (!Parse(Text, O, OutError)) { return false; }
    FString ReturnedSession;
    int64 NewRevision;
    const auto P = Object(O, TEXT("projection"));
    if (!IsString(O, TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities")) ||
        !String(O, TEXT("session_id"), ReturnedSession) || !Exact(ReturnedSession, SessionId) ||
        !IsString(O, TEXT("visibility_role"), TEXT("player")) || !Revision(O, TEXT("session_revision"), NewRevision) ||
        NewRevision < OutState.SessionRevision || OutState.ProjectionVersion == MAX_uint64 || !IsString(P, TEXT("viewer_player_id"), *ExpectedViewerPlayerId) ||
        !IsString(P, TEXT("viewer_role"), TEXT("player")) || !IsString(P, TEXT("projection_schema"), TEXT("game-view-v14-viewer-identities")))
    {
        OutError = TEXT("Projection session, revision or expected authenticated player scope mismatch."); return false;
    }
    if (!ExpectedGameId.IsEmpty() && !IsString(P, TEXT("game_id"), *ExpectedGameId))
    { OutError = TEXT("Projection game differs from authenticated session metadata."); return false; }
    FString OuterHash, InnerHash;
    if (!String(O, TEXT("projection_state_hash"), OuterHash) || !String(P, TEXT("projection_state_hash"), InnerHash) || !Exact(OuterHash, InnerHash))
    { OutError = TEXT("Projection checkpoint hash mismatch."); return false; }
    FLiveCoreState Candidate = OutState;
    Candidate.ViewerPlayerId = ExpectedViewerPlayerId;
    Candidate.bDisplayDeclineSnapshot = false;
    Candidate.SessionRevision = NewRevision; Candidate.ProjectionRevision = NewRevision;
    Candidate.ProjectionVersion = OutState.ProjectionVersion + 1;
    Candidate.Terrain.Reset(); Candidate.Objectives.Reset(); Candidate.Models.Reset();
    Candidate.UnplacedModelCount = 0;
    Candidate.BattleFocus.Reset();
    Candidate.FuryReaction.Reset();
    Candidate.RangerReaction.Reset();
    Candidate.ScoutAllocation.Reset();
    Candidate.OverwatchArmour.Reset();
    Candidate.ScoutArmour.Reset();
    Candidate.ScoutAttackRoll.Reset();
    Candidate.Blessings.Reset();
    Candidate.TacticalDraw.Reset();
    Candidate.NewOrders.Reset();
    Candidate.MissionReplacement.Reset();
    Candidate.TacticalCards.Reset();
    Candidate.bEndTurnScoring = false;
    Candidate.CoteriePledge.Reset();
    Candidate.Punishment.Reset();
    Candidate.Cleanse.Reset();
    Candidate.AbilityModes.Reset();
    Candidate.Unshakeable.Reset();
    Candidate.OtherUnshakeable.Reset();
    Candidate.HeroicIntervention.Reset();
    Candidate.HeroicCharge.Reset();
    Candidate.HeroicChargeRoll.Reset();
    Candidate.Options.Reset(); Candidate.Deployment.Reset(); Candidate.Overwatch.Reset(); Candidate.Counteroffensive.Reset(); Candidate.Shooting.Reset(); Candidate.Melee.Reset(); Candidate.AttackCount.Reset(); Candidate.ChargeRoll.Reset(); Candidate.HitRoll.Reset(); Candidate.WoundRoll.Reset(); Candidate.SaveRoll.Reset(); Candidate.ChargeTarget.Reset(); Candidate.Impact.Reset(); Candidate.FightStart.Reset(); Candidate.FightStratagem.Reset(); Candidate.AttackDice.Reset(); Candidate.AttackOutcome.Reset(); Candidate.ChargeOutcome.Reset(); Candidate.ShockOutcome.Reset(); Candidate.HitOutcome.Reset(); Candidate.WoundOutcome.Reset(); Candidate.SaveOutcome.Reset(); Candidate.WeaponGroups.Reset(); Candidate.RequestId.Reset(); Candidate.RequestType.Reset(); Candidate.MissionSummary.Reset();
    Candidate.BattleTurn.Reset();
    Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::NoPending;
    FString Stage;
    if (!String(P, TEXT("stage"), Stage)) { OutError = TEXT("Projection stage is missing."); return false; }
    Candidate.FinalResult.Reset();
    TOptional<FCompletedView> Completed;
    if (Exact(Stage, TEXT("complete")))
    {
        FCompletedView View;
        const auto Interaction = Object(Object(P, TEXT("battlefield_view")), TEXT("interaction"));
        TArray<FString> Players;
        if (!OutCompletedView || !String(P, TEXT("game_id"), View.GameId) || !IsString(O, TEXT("game_id"), *View.GameId) ||
            (!Candidate.SessionId.IsEmpty() && !Exact(Candidate.SessionId, SessionId)) || !FightHexId(OuterHash) ||
            !Revision(P, TEXT("battle_round"), View.BattleRound) || View.BattleRound <= 0 ||
            !StringIds(P, TEXT("player_ids"), Players) || Players.Num() != 2 || !KnownPlayer(Players[0]) || !KnownPlayer(Players[1]) ||
            !Null(P, TEXT("active_player_id")) || !Null(P, TEXT("current_setup_step")) || !Null(P, TEXT("current_battle_phase")) ||
            !Null(P, TEXT("pending_decision")) || !Null(P, TEXT("pending_proposal")) ||
            !ExactStrings(P, TEXT("nested_interaction_requests"), {}) || !Null(Interaction, TEXT("request_id")) ||
            !ExactStrings(Interaction, TEXT("legal_candidate_refs"), {}) ||
            !ExactStrings(Interaction, TEXT("selected_or_acting_entity_ids"), {}) ||
            !ExactStrings(Interaction, TEXT("measurement_overlays"), {}) || !ExactStrings(Interaction, TEXT("path_overlays"), {}))
        { OutError = TEXT("A completed projection requires a matching final result and no active interactions."); return false; }
        View.SessionId = SessionId;
        View.ViewerPlayerId = ExpectedViewerPlayerId;
        View.ProjectionHash = OuterHash;
        View.Revision = NewRevision;
        View.ProjectionVersion = Candidate.ProjectionVersion;
        Completed = MoveTemp(View);
        Candidate.SessionId = SessionId;
        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
    }
    else if (!Exact(Stage, TEXT("setup")) && !Exact(Stage, TEXT("battle")))
    { OutError = TEXT("Unsupported projection stage."); return false; }
    Candidate.Phase = Stage;
    FString Step;
    if (String(P, TEXT("current_setup_step"), Step) || String(P, TEXT("current_battle_phase"), Step)) { Candidate.Phase += TEXT(" / ") + Step; }
    const auto Board = Object(P, TEXT("battlefield_view"));
    const auto Bounds = Object(Board, TEXT("bounds"));
    double MinX, MinY, MaxX, MaxY;
    if (!IsString(Board, TEXT("coordinate_space"), TEXT("battlefield_inches_right_handed_z_up")) ||
        !Number(Bounds, TEXT("min_x_inches"), MinX) || !Number(Bounds, TEXT("min_y_inches"), MinY) ||
        !Number(Bounds, TEXT("max_x_inches"), MaxX) || !Number(Bounds, TEXT("max_y_inches"), MaxY) || MaxX <= MinX || MaxY <= MinY)
    { OutError = TEXT("Core battlefield bounds/coordinate space are unsupported or invalid."); return false; }
    Candidate.BoardBoundsInches = FBox2D(FVector2D(MinX, MinY), FVector2D(MaxX, MaxY));
    const auto Authoritative = Object(Board, TEXT("authoritative"));
    const auto Terrain = Object(Authoritative, TEXT("terrain_features_by_id"));
    const auto Objectives = Object(Authoritative, TEXT("objectives_by_id"));
    const auto Models = Object(Authoritative, TEXT("models_by_id"));
    if (!Terrain.IsValid() || !Objectives.IsValid() || !Models.IsValid() || Terrain->Values.Num() > MaximumEntities ||
        Objectives->Values.Num() > MaximumEntities || Models->Values.Num() > MaximumEntities)
    { OutError = TEXT("Core battlefield entity maps are missing or exceed this slice's limits."); return false; }
    for (const auto& Pair : Terrain->Values)
    {
        const auto T = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        FLiveCoreTerrain Item; const auto Footprint = Object(T, TEXT("footprint"));
        const TArray<TSharedPtr<FJsonValue>>* Vertices = nullptr;
        if (!String(T, TEXT("terrain_feature_id"), Item.Id) || !FStringView(*Pair.Key, Pair.Key.Len()).Equals(Item.Id, ESearchCase::CaseSensitive) || !IsString(Footprint, TEXT("kind"), TEXT("polygon")) ||
            !Array(Footprint, TEXT("vertices"), Vertices) || Vertices->Num() < 3)
        { OutError = TEXT("Unsupported Core terrain footprint; no replacement geometry was invented."); return false; }
        for (const auto& V : *Vertices)
        {
            double X, Y; const auto Point = V->Type == EJson::Object ? V->AsObject() : nullptr;
            if (!Number(Point, TEXT("x_inches"), X) || !Number(Point, TEXT("y_inches"), Y)) { OutError = TEXT("Invalid terrain vertex."); return false; }
            Item.PolygonInches.Emplace(X, Y);
        }
        const TArray<TSharedPtr<FJsonValue>>* Volumes = nullptr;
        if (!Array(T, TEXT("volumes"), Volumes)) { OutError = TEXT("Missing terrain volumes."); return false; }
        for (const auto& V : *Volumes)
        {
            double Height; const auto Volume = V->Type == EJson::Object ? V->AsObject() : nullptr;
            if (!Number(Volume, TEXT("height_inches"), Height) || Height < 0) { OutError = TEXT("Invalid terrain volume height."); return false; }
            Item.HeightInches = FMath::Max(Item.HeightInches, Height);
        }
        Candidate.Terrain.Add(MoveTemp(Item));
    }
    for (const auto& Pair : Objectives->Values)
    {
        const auto Objective = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        FLiveCoreObjective Item;
        double Diameter = 0.0;
        // Strict JSON rejects duplicate map keys. Each issued ID must match its own key exactly.
        if (!IsString(Objective, TEXT("entity_kind"), TEXT("objective")) ||
            !String(Objective, TEXT("objective_id"), Item.Id) ||
            !FStringView(*Pair.Key, Pair.Key.Len()).Equals(Item.Id, ESearchCase::CaseSensitive) ||
            !String(Objective, TEXT("objective_role"), Item.Role) ||
            !Position(Object(Objective, TEXT("position")), Item.PositionInches) ||
            !Number(Objective, TEXT("marker_diameter_inches"), Diameter))
        { OutError = TEXT("Invalid Core objective marker."); return false; }
        Item.RadiusInches = Diameter * 0.5;
        if (!Item.HasDisplayData())
        { OutError = TEXT("Unsupported Core objective identity, role or dimensions."); return false; }
        Candidate.Objectives.Add(MoveTemp(Item));
    }
    for (const auto& Pair : Models->Values)
    {
        const auto Model = Pair.Value->Type == EJson::Object ? Pair.Value->AsObject() : nullptr;
        FString ModelState;
        FLiveCoreModel Item;
        if (!IsString(Model, TEXT("entity_kind"), TEXT("model")) ||
            !String(Model, TEXT("model_instance_id"), Item.Id) || !FStringView(*Pair.Key, Pair.Key.Len()).Equals(Item.Id, ESearchCase::CaseSensitive) ||
            !String(Model, TEXT("owner_player_id"), Item.OwnerPlayerId) || !String(Model, TEXT("state"), ModelState))
        { OutError = TEXT("Invalid Core model identity or missing placement state."); return false; }
        const auto Pose = Object(Model, TEXT("pose"));
        if (!Null(Model, TEXT("pose")) && (!Position(Object(Pose, TEXT("position")), Item.PositionInches) ||
            !Number(Pose, TEXT("facing_degrees"), Item.FacingDegrees) || Item.FacingDegrees < 0.0 || Item.FacingDegrees >= 360.0))
        { OutError = TEXT("Invalid Core model pose."); return false; }

        // Core can retain a pose after destruction or mask a formation as undeployed.
        // Only the explicit placed state permits a display token.
        if (Exact(ModelState, TEXT("undeployed")) || Exact(ModelState, TEXT("reserves")) || Exact(ModelState, TEXT("embarked")) ||
            Exact(ModelState, TEXT("destroyed")) || Exact(ModelState, TEXT("removed")))
        {
            ++Candidate.UnplacedModelCount;
            continue;
        }
        if (!Exact(ModelState, TEXT("placed"))) { OutError = TEXT("Unsupported Core model placement state."); return false; }
        if (!Pose.IsValid() || !DisplaySupport(Model, Item))
        { OutError = TEXT("Placed model lacks supported actual pose/support geometry."); return false; }
        FString CurrentUnit;
        // A completed candidate remains non-inspectable until BindFinalResult
        // pairs it with the same player's terminal metadata.
        const auto Detail = InspectorDetail(P, Model, Item, CurrentUnit, Completed.IsSet());
        Item.Wounds = InspectorWounds(Detail);
        if (Detail && IsString(Model, TEXT("rules_unit_instance_id"), *CurrentUnit) && !Field(Model, TEXT("split_origin")) &&
            MatchesUnitLocation(Model, ELiveCoreUnitLocation::Battlefield, FString()))
        { Item.PlacedUnitId = MoveTemp(CurrentUnit); }
        Candidate.Models.Add(MoveTemp(Item));
    }
    if (ConsistentPlacedMembership(P, Models, Candidate.Models))
    {
        // InspectorDetail checked visibility, redaction and owner. The reverse join
        // must also agree before any member can display the physical unit's name.
        const auto Units = Object(P, TEXT("unit_display_by_id"));
        for (auto& Item : Candidate.Models)
        { Item.PlacedUnitName = PlacedUnitName(Object(Units, *Item.PlacedUnitId), Item.PlacedUnitId); }
    }
    else
    {
        for (auto& Item : Candidate.Models) { Item.PlacedUnitId.Reset(); }
    }
    if (!PublicRosters(P, Candidate, OutError)) { return false; }
    Candidate.DeploymentZones = ReadDeploymentZones(Board, SessionId, Candidate);
    Candidate.PublicPoints = ReadPublicPoints(P, SessionId, Candidate);
    const TArray<TSharedPtr<FJsonValue>>* Choices = nullptr;
    if (!Array(P, TEXT("public_secondary_mission_choices"), Choices)) { OutError = TEXT("Missing scoped mission choices."); return false; }
    for (const auto& V : *Choices)
    {
        const auto Choice = V->Type == EJson::Object ? V->AsObject() : nullptr;
        FString Player;
        if (!String(Choice, TEXT("player_id"), Player)) { OutError = TEXT("Invalid scoped mission choice."); return false; }
        if (!Exact(Player, ExpectedViewerPlayerId)) { continue; }
        bool Hidden = true; FString Mode;
        const TArray<TSharedPtr<FJsonValue>>* Missions = nullptr;
        if (!Boolean(Choice, TEXT("hidden"), Hidden) || Hidden || !String(Choice, TEXT("mode"), Mode) || !Array(Choice, TEXT("fixed_mission_ids"), Missions))
        { OutError = TEXT("Own mission choice is missing its explicit public values."); return false; }
        TArray<FString> Names;
        for (const auto& M : *Missions) { FString S; if (M->Type != EJson::String || !M->TryGetString(S)) { OutError = TEXT("Invalid mission ID."); return false; } Names.Add(S); }
        Candidate.MissionSummary = Mode + (Names.IsEmpty() ? FString() : TEXT(": ") + FString::Join(Names, TEXT(", ")));
    }
    TSet<FString> PublicDiscards;
    if (!ExpectedGameId.IsEmpty() && IsString(O, TEXT("game_id"), *ExpectedGameId))
    {
        auto Active = ActiveTacticalCards(P, ExpectedViewerPlayerId, PublicDiscards);
        if (Active.IsEmpty()) { PublicDiscards.Reset(); }
        if (Profile == ECoreProfile::Core494) { Candidate.TacticalCards = MoveTemp(Active); }
    }
    const auto PendingValue = Field(P, TEXT("pending_decision"));
    if (!PendingValue.IsValid()) { OutError = TEXT("Missing pending decision field."); return false; }
    if (PendingValue->Type != EJson::Null)
    {
        const auto Pending = PendingValue->Type == EJson::Object ? PendingValue->AsObject() : nullptr;
        if (!IsString(Pending, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) || !String(Pending, TEXT("decision_type"), Candidate.RequestType))
        { OutError = TEXT("Invalid current DecisionRequest schema/type."); return false; }
        if (Exact(Candidate.RequestType, TEXT("hidden_decision")))
        {
            // The placeholder does not expose an actor, request identity or legal options.
            Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden;
        }
        else
        {
            FString Actor; bool Parameterized = true;
            const bool bHasActor = String(Pending, TEXT("actor_id"), Actor);
            if (!String(Pending, TEXT("request_id"), Candidate.RequestId) || (!bHasActor && !Null(Pending, TEXT("actor_id"))) || !Boolean(Pending, TEXT("is_parameterized"), Parameterized))
            { OutError = TEXT("Incomplete offered DecisionRequest."); return false; }
            if (!bHasActor) { Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedActor; }
            else if (!Exact(Actor, ExpectedViewerPlayerId)) { Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::OtherActor; }
            else if (Exact(Candidate.RequestType, TEXT("submit_deployment_placement")) ||
                Exact(Candidate.RequestType, TEXT("submit_redeploy_placement")) ||
                Exact(Candidate.RequestType, TEXT("submit_scout_move")) ||
                Exact(Candidate.RequestType, TEXT("submit_scout_reserve_setup")) ||
                Exact(Candidate.RequestType, TEXT("submit_placement_proposal")) ||
                Exact(Candidate.RequestType, TEXT("submit_movement_proposal")))
            {
                if (Parameterized && (!Exact(Candidate.RequestType, TEXT("submit_placement_proposal")) || !ExpectedGameId.IsEmpty()))
                {
                    if (Exact(Candidate.RequestType, TEXT("submit_movement_proposal")))
                    {
                        Candidate.RangerReaction = RangerPath(P, Pending, ExpectedGameId, Candidate);
                        if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                        { Candidate.BattleFocus = BattleFocusPath(P, Pending, ExpectedGameId, Candidate); }
                    }
                    const bool bAllow494 = Profile == ECoreProfile::Core494 &&
                        !ExpectedGameId.IsEmpty() && IsString(O, TEXT("game_id"), *ExpectedGameId);
                    Candidate.Deployment = DeploymentOffer(P, Pending, Models, SessionId, Candidate, bAllow494);
                    if (Candidate.Deployment.IsSet() &&
                        ((Candidate.Deployment->RequiresSingleMover() && ExpectedGameId.IsEmpty()) ||
                         ((Candidate.Deployment->RequiresOrdinaryBoard() || Candidate.Deployment->IsFurySurge()) &&
                          (ExpectedGameId.IsEmpty() || !IsString(O, TEXT("game_id"), *ExpectedGameId)))))
                    { Candidate.Deployment.Reset(); }
                    // ChargeMoveContext already checked the pair's empty required-target list,
                    // roll, commitments and delivery. The original vehicle route has separate checks.
                    if (bAllow494 && Candidate.Deployment && Candidate.Deployment->IsChargeMove() &&
                        (Candidate.Deployment->bTwoReachable
                            ? Candidate.Deployment->ChargeDelivery &&
                                Candidate.Deployment->ChargeDelivery->ProjectionVersion == Candidate.ProjectionVersion
                            : OptionalVehicleCharge(P, Pending, Models, Candidate, *Candidate.Deployment)))
                    {
                        Candidate.Deployment->ChargeDecline = MakeShared<FLiveCoreChargeDecline>(
                            FLiveCoreChargeDecline{Candidate.ProjectionVersion});
                    }
                }
                Candidate.DecisionPresentation = Candidate.Deployment.IsSet() ? ELiveCoreDecisionPresentation::Deployment :
                    ELiveCoreDecisionPresentation::ParameterizedUnsupported;
            }
            else if (Exact(Candidate.RequestType, TEXT("submit_shooting_declaration")))
            {
                if (Parameterized && !ExpectedGameId.IsEmpty())
                {
                    const bool bAllowScoutRifles = Profile == ECoreProfile::Core494 && IsString(O, TEXT("game_id"), *ExpectedGameId);
                    Candidate.Shooting = ShootingOffer(P, Pending, Models, ExpectedGameId, SessionId, Candidate, bAllowScoutRifles);
                }
                Candidate.DecisionPresentation = Candidate.Shooting.IsValid() ? ELiveCoreDecisionPresentation::Shooting :
                    ELiveCoreDecisionPresentation::ParameterizedUnsupported;
            }
            else if (Exact(Candidate.RequestType, Pledge::Type))
            {
                if (Parameterized && Profile == ECoreProfile::Core494 && Exact(Candidate.SessionId, SessionId) &&
                    IsString(O, TEXT("game_id"), *ExpectedGameId) && FightHexId(OuterHash))
                { Candidate.CoteriePledge = Pledge::Read(P, Pending, Candidate, ExpectedGameId); }
                Candidate.DecisionPresentation = Candidate.CoteriePledge ?
                    ELiveCoreDecisionPresentation::CoteriePledge : ELiveCoreDecisionPresentation::ParameterizedUnsupported;
            }
            else if (Exact(Candidate.RequestType, TEXT("submit_melee_declaration")))
            {
                if (Parameterized && !ExpectedGameId.IsEmpty())
                { Candidate.Melee = MeleeOffer(P, Pending, Models, ExpectedGameId, SessionId, Candidate); }
                Candidate.DecisionPresentation = Candidate.Melee.IsValid() ? ELiveCoreDecisionPresentation::Melee :
                    ELiveCoreDecisionPresentation::ParameterizedUnsupported;
            }
            else if (Exact(Candidate.RequestType, TEXT("submit_stratagem_target_proposal")))
            {
                Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::ParameterizedUnsupported;
                const bool bFight = IsString(P, TEXT("current_battle_phase"), TEXT("fight"));
                const bool bCharge = IsString(P, TEXT("current_battle_phase"), TEXT("charge"));
                const auto& Pattern = bCharge ? HeroicWindow : bFight ? CounterWindow : OverwatchWindow;
                const bool bDiagnostic = Profile == ECoreProfile::Core493;
                const bool bDecline494 = Profile == ECoreProfile::Core494 &&
                    IsString(O, TEXT("game_id"), *ExpectedGameId);
                bool bComplete = false;
                if ((bDecline494 || (bDiagnostic && !bCharge)) && Parameterized && !ExpectedGameId.IsEmpty() &&
                    IsDeclineWindow(P, Pending, Candidate, Pattern, Profile, bComplete))
                {
                    if (bCharge)
                    {
                        Candidate.HeroicIntervention = HeroicOffer(P, Pending, Models, SessionId, ExpectedGameId, Candidate);
                        if (Candidate.HeroicIntervention)
                        { Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::HeroicIntervention; }
                    }
                    else if (bFight)
                    {
                        Candidate.Counteroffensive = CounterOffer(P, Pending, Models, SessionId, Candidate, bDiagnostic);
                        if (Candidate.Counteroffensive) { Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Counteroffensive; }
                    }
                    else
                    {
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Overwatch;
                        FLiveCoreDeclineOffer Offer{
                            SessionId, Actor, Candidate.RequestId, NewRevision, Candidate.ProjectionVersion, bDiagnostic};
                        if (bDecline494 && bComplete)
                        { Offer.Binding = OverwatchBinding(P, Pending, Models, Candidate); }
                        Candidate.Overwatch = MakeShared<FLiveCoreDeclineOffer>(MoveTemp(Offer));
                    }
                }
            }
            else if (Parameterized) { Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::ParameterizedUnsupported; }
            else
            {
                Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
                const TArray<TSharedPtr<FJsonValue>>* Options = nullptr;
                if (!Array(Pending, TEXT("options"), Options)) { OutError = TEXT("Missing offered finite options."); return false; }
                const bool bShootingSelection = Exact(Candidate.RequestType, TEXT("select_shooting_unit"));
                bool bMisplacedShootingCompletion = false;
                int32 ShootingCompletion = INDEX_NONE;
                TSet<FString> Ids;
                for (const auto& V : *Options)
                {
                    const auto Option = V->Type == EJson::Object ? V->AsObject() : nullptr; FLiveCoreOption Item;
                    if (!String(Option, TEXT("option_id"), Item.Id) || Exact(Item.Id, TEXT("submit_parameterized_payload")) ||
                        !String(Option, TEXT("label"), Item.Label) || Ids.Contains(Item.Id))
                    { OutError = TEXT("Invalid or duplicate offered option ID."); return false; }
                    if (Profile == ECoreProfile::Core494)
                    {
                        // Classify before routing by decision type. Even a generic finite command
                        // would send the same request and option IDs to Core.
                        const auto Data = Object(Option, TEXT("payload"));
                        const bool bCompletion = Item.Id.Equals(TEXT("complete_shooting_phase"), ESearchCase::IgnoreCase) ||
                            IsString(Data, TEXT("submission_kind"), TEXT("complete_shooting_phase")) ||
                            IsString(Data, TEXT("phase_body_status"), TEXT("shooting_phase_complete")) ||
                            ((bShootingSelection || IsString(Data, TEXT("phase"), TEXT("shooting"))) &&
                                Field(Data, TEXT("skipped_unit_ids")).IsValid());
                        if (bCompletion)
                        {
                            Item.bAvailable = false;
                            if (!bShootingSelection) { bMisplacedShootingCompletion = true; }
                            else if (Exact(Item.Id, TEXT("complete_shooting_phase")) && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                                ExactStrings(P, TEXT("nested_interaction_requests"), {}) && Pending->Values.Num() == 8 &&
                                FiniteEntityInteraction(Object(Pending, TEXT("interaction")), TEXT("unit")))
                            { ShootingCompletion = Candidate.Options.Num(); }
                        }
                    }
                    Ids.Add(Item.Id); Candidate.Options.Add(MoveTemp(Item));
                }
                GuardTacticalDiscards(Candidate, *Options, PublicDiscards);
                const auto FinitePayload = Object(Pending, TEXT("payload"));
                const bool bSnapGroups = IsSnapGroupOffer(P, FinitePayload, Candidate.RequestType);
                bool bInPhaseAllocation = false;
                FString TriggerSource;
                const bool bTriggered = Exact(Candidate.RequestType, TEXT("select_triggered_movement"));
                const bool bMissingSource = bTriggered && (!String(FinitePayload, TEXT("source_rule_id"), TriggerSource) ||
                    TriggerSource.TrimStartAndEnd().IsEmpty());
                const bool bDraw = Exact(Candidate.RequestType, TEXT("draw_tactical_secondary_missions"));
                const bool bChargeTargets = Exact(Candidate.RequestType, TEXT("select_charge_targets"));
                const bool bChargePair = Profile == ECoreProfile::Core494 &&
                    (bChargeTargets || Ids.Contains(TEXT("charge-targets:0002"))) &&
                    NeedsChargePairCheck(Pending, *Options, Ids);
                if (bMisplacedShootingCompletion)
                {
                    Candidate.Options.Reset();
                    Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
                }
                else if (Profile == ECoreProfile::Core494 && Cleanse::Mentions(P, Pending, *Options, Candidate) &&
                    !Cleanse::Source(P, Candidate, Cleanse::ELayout::December))
                {
                    const auto Hand = Cleanse::Hand(P);
                    if (Hand == Cleanse::EHand::Pair && Exact(Candidate.SessionId, SessionId) &&
                        IsString(O, TEXT("game_id"), *ExpectedGameId) && FightHexId(OuterHash))
                    {
                        Candidate.BattleTurn = ReadBattleTurn(P, Candidate, Actor, Parameterized, Profile);
                        Candidate.Cleanse = Cleanse::Read(P, Pending, *Options, Candidate, ExpectedGameId);
                    }
                    if (Candidate.Cleanse)
                    {
                        for (auto& Item : Candidate.Options) { Item.bRequiresCleanse = true; }
                    }
                    else if (Hand != Cleanse::EHand::Other)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && HeroicCharge::Mentions(P, Pending, *Options, Candidate))
                {
                    if (Exact(Candidate.SessionId, SessionId) && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        FightHexId(OuterHash) && ReadBattleTurn(P, Candidate, Actor, Parameterized, Profile))
                    { Candidate.HeroicCharge = HeroicCharge::Read(P, Pending, Models, *Options, Candidate, ExpectedGameId); }
                    if (Candidate.HeroicCharge)
                    {
                        auto& Item = Candidate.Options[0];
                        Item.bRequiresHeroicCharge = true;
                        Item.OfferedUnit.Emplace().ModelIds.Add(Candidate.HeroicCharge->ModelId);
                    }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedHeroicCharge;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && Unshakeable::Mentions(Pending, *Options, Candidate))
                {
                    if (Exact(Candidate.SessionId, SessionId) && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        FightHexId(OuterHash))
                    { Candidate.Unshakeable = Unshakeable::Read(P, Pending, *Options, Models, Candidate, ExpectedGameId); }
                    if (Candidate.Unshakeable && !Candidate.Unshakeable->OtherOptionIds.IsEmpty())
                    { Candidate.OtherUnshakeable = MoveTemp(Candidate.Unshakeable); }
                    else if (Candidate.Unshakeable)
                    {
                        for (auto& Item : Candidate.Options) { Item.bRequiresUnshakeable = true; }
                    }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedUnshakeable;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && CommandModes::Mentions(Pending, *Options))
                {
                    if (Exact(Candidate.SessionId, SessionId) && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        FightHexId(OuterHash))
                    { Candidate.AbilityModes = CommandModes::Read(P, Pending, *Options, Models, Candidate, ExpectedGameId); }
                    if (Candidate.AbilityModes)
                    {
                        for (auto& Item : Candidate.Options) { Item.bRequiresAbilityModes = true; }
                    }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedAbilityModes;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && Punishment::Mentions(P, FinitePayload, *Options, Candidate))
                {
                    if (Exact(Candidate.SessionId, SessionId) && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        FightHexId(OuterHash))
                    { Candidate.Punishment = Punishment::Read(P, Pending, *Options, Candidate, ExpectedGameId); }
                    if (Candidate.Punishment) { Candidate.Options[0].bRequiresPunishment = true; }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedPunishment;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && NeedsFightPairCheck(Pending, *Options))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        TacticalInteraction(Pending, TEXT("opportunity_window"), Candidate.Options))
                    { Candidate.FightStart = FightStartOffer(P, Pending, *Options, Models, ExpectedGameId, Actor, &Candidate); }
                    if (Candidate.FightStart)
                    {
                        for (auto& Option : Candidate.Options) { Option.bRequiresFightPair = true; }
                    }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedFightTargets;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && NeedsImpactPairCheck(Pending, *Options, Candidate))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                        TacticalInteraction(Pending, TEXT("opportunity_window"), Candidate.Options))
                    { Candidate.Impact = ImpactOffer(P, Pending, *Options, Models, ExpectedGameId, Actor, &Candidate); }
                    if (Candidate.Impact)
                    {
                        for (auto& Option : Candidate.Options) { Option.bRequiresImpactPair = true; }
                    }
                    else
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedImpactTargets;
                    }
                }
                else if (bChargePair)
                {
                    if (bChargeTargets && IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.ChargeTarget = ChargeTargetOffer(P, Pending, *Options, Models, ExpectedGameId, Actor, &Candidate); }
                    if (!Candidate.ChargeTarget)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedChargeTargets;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && (bDraw ||
                    (Field(FinitePayload, TEXT("draw_count")) && Options->Num() == 1 &&
                        IsString((*Options)[0]->AsObject(), TEXT("option_id"), TEXT("draw")))))
                {
                    if (bDraw && IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.TacticalDraw = TacticalDrawOffer(P, Pending, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.TacticalDraw)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedTacticalDraw;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && Orders::Mentions(*Options, Candidate))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.NewOrders = Orders::Read(P, Pending, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.NewOrders)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedNewOrders;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && MissionReplacement::Mentions(Candidate, FinitePayload))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.MissionReplacement = MissionReplacement::Read(P, Pending, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.MissionReplacement)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedMissionReplacement;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && IsScoutAllocation(P, FinitePayload, Models, *Options,
                    Candidate, bInPhaseAllocation))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    {
                        Candidate.ScoutAllocation = ScoutAllocationOffer(bInPhaseAllocation, P, Pending, Models, *Options,
                            ExpectedGameId, Candidate);
                    }
                    if (!Candidate.ScoutAllocation)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedScoutAllocation;
                    }
                    else if (bInPhaseAllocation)
                    {
                        for (auto& Option : Candidate.Options) { Option.bRequiresScoutDefence = true; }
                    }
                }
                else if (Profile == ECoreProfile::Core494 && IsScoutAttackRoll(P, FinitePayload, Models, *Options, Candidate, true))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.ScoutArmour = ScoutRollOffer(EScoutDie::Armour, P, Pending, Models, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.ScoutArmour)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedScoutArmour;
                    }
                    else
                    {
                        for (auto& Option : Candidate.Options) { Option.bRequiresScoutDefence = true; }
                    }
                }
                else if (Profile == ECoreProfile::Core494 && IsScoutAttackRoll(P, FinitePayload, Models, *Options, Candidate, false))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.ScoutAttackRoll = ScoutRollOffer(EScoutDie::Attack, P, Pending, Models, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.ScoutAttackRoll)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedScoutAttackRoll;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && IsOverwatchArmour(P, FinitePayload, *Options, Candidate))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.OverwatchArmour = ScoutRollOffer(EScoutDie::Overwatch, P, Pending, Models, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.OverwatchArmour)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedOverwatchArmour;
                    }
                }
                else if (bSnapGroups ||
                    (Profile == ECoreProfile::Core494 && IsInPhaseScoutGroupOffer(P, FinitePayload, Models, Candidate, *Options)))
                {
                    const bool bInPhase = !bSnapGroups;
                    if (Profile != ECoreProfile::Core494 || !IsString(O, TEXT("game_id"), *ExpectedGameId) ||
                        !Exact(Candidate.RequestType, TEXT("select_attack_weapon_group")) ||
                        !BindScoutGroups(bInPhase, P, Pending, Models, *Options, ExpectedGameId, Candidate))
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = bInPhase ? ELiveCoreDecisionPresentation::UnsupportedNormalGroups
                                                                 : ELiveCoreDecisionPresentation::UnsupportedSnapGroups;
                    }
                }
                else if (IsBattleFocusWindow(P, FinitePayload, Candidate))
                {
                    bool bGeneric = false;
                    if (Exact(Candidate.RequestType, TEXT("select_movement_action_grant")) &&
                        IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.BattleFocus = BattleFocusOffer(P, Pending, *Options, ExpectedGameId, Candidate, bGeneric); }
                    if (!Candidate.BattleFocus.IsSet())
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedBattleFocus;
                    }
                    else if (bGeneric) { Candidate.BattleFocus.Reset(); }
                }
                else if (Fury::Mentions(Pending, *Options) && Fury::NeedsValidation(P))
                {
                    if (IsString(O, TEXT("game_id"), *ExpectedGameId))
                    { Candidate.FuryReaction = Fury::Read(P, Pending, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.FuryReaction)
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedFuryReaction;
                    }
                }
                else if (bMissingSource || TriggerSource.TrimStartAndEnd().Equals(RangerSource, ESearchCase::IgnoreCase) ||
                    MentionsRangers(FinitePayload, *Options))
                {
                    if (bTriggered)
                    { Candidate.RangerReaction = RangerOffer(P, Pending, *Options, ExpectedGameId, Candidate); }
                    if (!Candidate.RangerReaction.IsSet())
                    {
                        Candidate.Options.Reset();
                        Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::UnsupportedRangerReaction;
                    }
                }
                else if (Profile == ECoreProfile::Core494 && Exact(Candidate.RequestType, Blessings::Type) &&
                    IsString(O, TEXT("game_id"), *ExpectedGameId))
                { Candidate.Blessings = Blessings::Read(P, Pending, *Options, ExpectedGameId, Candidate); }
                else if (Exact(Candidate.RequestType, TEXT("select_reserve_declaration")) && IsString(O, TEXT("game_id"), *ExpectedGameId))
                { BindReserveFigures(P, FinitePayload, Models, *Options, ExpectedGameId, Candidate); }
                else if (Exact(Candidate.RequestType, TEXT("select_movement_action")))
                {
                    if (Profile == ECoreProfile::Core494 && Options->Num() <= 2 && IsString(O, TEXT("game_id"), *ExpectedGameId))
                    {
                        const int32 Stay = Candidate.Options.IndexOfByPredicate([](const FLiveCoreOption& Item)
                            { return Exact(Item.Id, TEXT("remain_stationary")); });
                        if (Stay != INDEX_NONE)
                        {
                            Candidate.Options[Stay].ReserveMovement = ReserveMovementContext(P, Pending, *Options, Stay,
                                Models, ExpectedGameId, SessionId, Candidate);
                        }
                    }
                    // Keep Core's order and labels. Do not commit a Fall Back variant without a supported editor.
                    for (int32 Index = 0; Index < Candidate.Options.Num(); ++Index)
                    {
                        auto& Item = Candidate.Options[Index];
                        const auto Option = (*Options)[Index]->AsObject();
                        const auto Payload = Object(Option, TEXT("payload"));
                        if (Item.Id.Equals(TEXT("fall_back"), ESearchCase::IgnoreCase) ||
                            Item.Id.StartsWith(TEXT("fall_back:"), ESearchCase::IgnoreCase) ||
                            Item.Label.StartsWith(TEXT("Fall Back"), ESearchCase::IgnoreCase) ||
                            IsString(Payload, TEXT("movement_phase_action"), TEXT("fall_back")) ||
                            IsString(Payload, TEXT("movement_mode"), TEXT("fall_back")) || Field(Payload, TEXT("fall_back_mode")).IsValid())
                        {
                            Item.bAvailable = FallBackSelection(P, Pending, Option, Models, ExpectedGameId, Candidate);
                        }
                    }
                }
                else if (Exact(Candidate.RequestType, TEXT("select_movement_unit")) ||
                    Exact(Candidate.RequestType, TEXT("select_shooting_unit")) || Exact(Candidate.RequestType, TEXT("select_charging_unit")))
                {
                    BindUnitOptions(P, Pending, *Options, Models, ExpectedGameId, Candidate, ShootingCompletion);
                }
                else if (Exact(Candidate.RequestType, TEXT("select_fight_activation")))
                { BindFightActivation(P, Pending, *Options, Models, ExpectedGameId, Candidate); }
                else if (bChargeTargets)
                { Candidate.ChargeTarget = ChargeTargetOffer(P, Pending, *Options, Models, ExpectedGameId, Actor, nullptr); }
                else if (Exact(Candidate.RequestType, TEXT("use_stratagem")))
                {
                    if (IsString(P, TEXT("current_battle_phase"), TEXT("charge")))
                    {
                        Candidate.ChargeRoll = RerollOffer(ChargeRollKind, P, Pending, *Options, ExpectedGameId, Actor);
                        if (Candidate.ChargeRoll.IsSet())
                        {
                            Candidate.ChargeRoll->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending);
                        }
                        else
                        {
                            Candidate.Impact = ImpactOffer(P, Pending, *Options, Models, ExpectedGameId, Actor);
                        }
                    }
                    else if (IsString(P, TEXT("current_battle_phase"), TEXT("fight")))
                    {
                        Candidate.FightStratagem = FightStratagemOffer(P, Pending, *Options, Models, ExpectedGameId, Actor);
                        if (!Candidate.FightStratagem.IsSet())
                        { Candidate.FightStratagem = ClarityOffer(P, Pending, *Options, Models, ExpectedGameId, Actor); }
                        if (!Candidate.FightStratagem.IsSet())
                        {
                            Candidate.HitRoll = FightDieOffer(FightHitKind, P, Pending, *Options, Models, ExpectedGameId, Actor);
                            if (Candidate.HitRoll.IsSet())
                            { Candidate.HitRoll->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending); }
                            else
                            {
                                Candidate.WoundRoll = FightDieOffer(FightWoundKind, P, Pending, *Options, Models, ExpectedGameId, Actor);
                                if (Candidate.WoundRoll.IsSet())
                                { Candidate.WoundRoll->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending); }
                                else
                                {
                                    Candidate.SaveRoll = FightDieOffer(FightSaveKind, P, Pending, *Options, Models, ExpectedGameId, Actor);
                                    if (Candidate.SaveRoll.IsSet() && BothFightVehicles(Models))
                                    { Candidate.SaveRoll->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending); }
                                }
                            }
                        }
                    }
                    else if (IsString(P, TEXT("current_battle_phase"), TEXT("shooting")))
                    {
                        Candidate.AttackCount = RerollOffer(AttackRollKind, P, Pending, *Options, ExpectedGameId, Actor);
                        // A single D3 has no component choice. Bind it only to the current shooter's public offer.
                        if (!Candidate.AttackCount.IsSet() && IsString(O, TEXT("game_id"), *ExpectedGameId) &&
                            PairOpportunity(Pending, *Options) &&
                            ExactStrings(P, TEXT("nested_interaction_requests"), {}))
                        {
                            auto Roll = RerollOffer(D3AttackRollKind, P, Pending, *Options, ExpectedGameId, Actor);
                            FString Shooter;
                            if (Roll.IsSet() && SafeId(Roll->UnitId) && SinglePlacedModel(Models, Roll->UnitId, Actor, Shooter))
                            { Candidate.AttackCount = MoveTemp(Roll); }
                        }
                    }
                }
                else if (Exact(Candidate.RequestType, TEXT("select_faction_rule_fight_phase_start_option")))
                { Candidate.FightStart = FightStartOffer(P, Pending, *Options, Models, ExpectedGameId, Actor); }
                else if (Exact(Candidate.RequestType, TEXT("resolve_sequencing_order")))
                { BindScoringOrder(P, Pending, *Options, ExpectedGameId, Candidate); }
                else if (Exact(Candidate.RequestType, TEXT("select_attack_weapon_group")))
                {
                    BindWeaponGroups(P, Pending, Models, *Options, ExpectedGameId, Actor, Candidate);
                }
                else if (Exact(Candidate.RequestType, TEXT("select_dice_reroll")))
                {
                    Candidate.AttackDice = AttackDieOffer(P, Pending, *Options, ExpectedGameId, Actor);
                    if (Candidate.AttackDice.IsSet())
                    {
                        Candidate.AttackDice->RequestDigest = LiveCoreAttackOutcome::DecisionDigest(Pending);
                        const auto& Dice = Candidate.AttackDice.GetValue();
                        for (FLiveCoreOption& Item : Candidate.Options)
                        {
                            const int32 Position = Exact(Item.Id, Dice.OptionIds[0]) ? 0 : 1;
                            Item.Label = FString::Printf(TEXT("Die %d   /   showing %d"), Position + 1, Dice.Faces[Position]);
                        }
                    }
                }
            }
            if (!Candidate.Cleanse && bHasActor && Exact(Stage, TEXT("battle")) && Exact(Candidate.SessionId, SessionId) &&
                !ExpectedGameId.IsEmpty() && IsString(O, TEXT("game_id"), *ExpectedGameId) && FightHexId(OuterHash))
            { Candidate.BattleTurn = ReadBattleTurn(P, Candidate, Actor, Parameterized, Profile); }
        }
    }
    if (Candidate.PublicPoints && Candidate.BattleTurn &&
        (Profile == ECoreProfile::Core493 || Profile == ECoreProfile::Core494))
    {
        Candidate.PublicPoints->TurnEndAwards = ReadTurnEndAwards(P, *Candidate.PublicPoints, Candidate.BattleTurn->Round);
    }
    // A fresh valid snapshot recovers a GET/parser error, while a known recorded
    // command rejection remains visible until a subsequent command resolves it.
    if (History)
    {
        // A successful Charge with reachable targets already has a current-action
        // panel. Only fetch the miss annotation on the expected turn transition.
        const auto Pending = Object(P, TEXT("pending_decision"));
        FString NextPlayer;
        const bool bNextMovement = Candidate.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            IsString(P, TEXT("stage"), TEXT("battle")) && Null(P, TEXT("current_setup_step")) &&
            IsString(P, TEXT("current_battle_phase"), TEXT("movement")) && Null(P, TEXT("pending_proposal")) &&
            IsString(Pending, TEXT("decision_type"), TEXT("select_movement_unit")) &&
            String(P, TEXT("active_player_id"), NextPlayer) && KnownPlayer(NextPlayer) &&
            IsString(Pending, TEXT("actor_id"), *NextPlayer);
        bool bNextParameterized = true;
        const bool bNextFight = Candidate.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            (Profile != ECoreProfile::Core494 || IsString(O, TEXT("game_id"), *History->Range.Game)) &&
            IsString(P, TEXT("stage"), TEXT("battle")) && Null(P, TEXT("current_setup_step")) &&
            IsString(P, TEXT("current_battle_phase"), TEXT("fight")) && Null(P, TEXT("pending_proposal")) &&
            MatchesInteger(P, TEXT("battle_round"), 1) && IsString(P, TEXT("active_player_id"), TEXT("player-b")) &&
            IsString(P, TEXT("viewer_player_id"), TEXT("player-b")) && IsString(Pending, TEXT("actor_id"), TEXT("player-a")) &&
            IsString(Pending, TEXT("decision_type"), TEXT("select_faction_rule_fight_phase_start_option")) &&
            Boolean(Pending, TEXT("is_parameterized"), bNextParameterized) && !bNextParameterized;
        const bool bDefender = Candidate.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            IsString(P, TEXT("stage"), TEXT("battle")) && IsString(P, TEXT("current_battle_phase"), TEXT("fight")) &&
            MatchesInteger(P, TEXT("battle_round"), 1) && IsString(P, TEXT("active_player_id"), TEXT("player-b")) &&
            IsString(P, TEXT("viewer_player_id"), TEXT("player-b")) && IsString(Pending, TEXT("actor_id"), TEXT("player-a")) &&
            IsString(Pending, TEXT("decision_type"), TEXT("use_stratagem")) &&
            Boolean(Pending, TEXT("is_parameterized"), bNextParameterized) && !bNextParameterized;
        const bool bInterrupted = !History->Choice.HeroicTargetId.IsEmpty();
        const bool bExpectedInterruption = bInterrupted && Profile == ECoreProfile::Core494 &&
            IsString(O, TEXT("game_id"), *History->Range.Game) && Exact(History->Range.Viewer, TEXT("player-a")) &&
            IsString(Pending, TEXT("actor_id"), TEXT("player-a")) && Null(P, TEXT("pending_proposal")) &&
            Candidate.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && Candidate.BattleTurn &&
            ((Exact(Candidate.RequestType, TEXT("select_charge_targets")) && Exact(Candidate.Phase, TEXT("battle / charge")) &&
                Candidate.BattleTurn->Round == 1 && Exact(Candidate.BattleTurn->TurnPlayerId, TEXT("player-b"))) ||
            (Exact(Candidate.RequestType, TEXT("select_faction_rule_battle_round_option")) &&
                Exact(Candidate.Phase, TEXT("battle / command")) && Candidate.BattleTurn->Round == 2 &&
                Exact(Candidate.BattleTurn->TurnPlayerId, TEXT("player-a"))));
        History->NextDigest = (!bInterrupted || bExpectedInterruption) && (!History->Choice.bSaveUse ||
                LiveCoreAttackOutcome::SaveEndpoint(P, Models, Pending, Candidate, History->SaveView)) &&
            (!History->Choice.bWoundUse || bDefender) &&
            (!History->Choice.bHitDecline || Candidate.HitRoll.IsSet() || Candidate.WoundRoll.IsSet()) &&
            (!History->Choice.bChargeDecline || bNextMovement) && (!History->Choice.bFightUse || bNextFight)
            ? LiveCoreAttackOutcome::NextDecisionDigest(O, History->Range) : FString();
    }
    if (OutCompletedView) { *OutCompletedView = MoveTemp(Completed); }
    Candidate.Error = Candidate.RecordedCommandError;
    OutState = MoveTemp(Candidate); OutError.Reset(); return true;
}

bool BindFinalResult(FLiveCoreState& Candidate, const FCompletedView& View,
    const FLiveCoreFinalResult& Result, FString& OutError)
{
    if (!Result.HasPublicOutcome() || !Candidate.PublicPoints ||
        Candidate.PublicPoints->VictoryA != Result.RawVictoryA || Candidate.PublicPoints->VictoryB != Result.RawVictoryB ||
        Candidate.DecisionPresentation != ELiveCoreDecisionPresentation::Unavailable ||
        !Exact(Candidate.Phase, TEXT("complete")) || Candidate.bUnknown || Candidate.bCanReconcile ||
        !Exact(Candidate.SessionId, View.SessionId) || !Exact(Candidate.ViewerPlayerId, View.ViewerPlayerId) ||
        Candidate.ProjectionVersion != View.ProjectionVersion || Candidate.ProjectionRevision != View.Revision ||
        Candidate.SessionRevision != View.Revision || !Exact(Result.SessionId, View.SessionId) ||
        !Exact(Result.ViewerPlayerId, View.ViewerPlayerId) || !Exact(Result.GameId, View.GameId) ||
        !Exact(Result.ProjectionHash, View.ProjectionHash) || Result.Revision != View.Revision ||
        Result.BattleRound != View.BattleRound || Result.ProjectionVersion != 0)
    { OutError = TEXT("The final result does not match this player's completed projection."); return false; }
    Candidate.FinalResult = Result;
    Candidate.FinalResult->ProjectionVersion = View.ProjectionVersion;
    Candidate.DecisionPresentation = ELiveCoreDecisionPresentation::GameComplete;
    OutError.Reset();
    return true;
}

void InvalidateDecisionPresentation(FLiveCoreState& State)
{
    State.BattleTurn.Reset();
    if (State.FinalResult.IsSet())
    {
        State.FinalResult.Reset();
        State.Phase.Reset();
        State.MissionSummary.Reset();
    }
    State.BattleFocus.Reset();
    State.FuryReaction.Reset();
    State.RangerReaction.Reset();
    State.ScoutAllocation.Reset();
    State.OverwatchArmour.Reset();
    State.ScoutArmour.Reset();
    State.ScoutAttackRoll.Reset();
    State.Blessings.Reset();
    State.TacticalDraw.Reset();
    State.NewOrders.Reset();
    State.MissionReplacement.Reset();
    State.TacticalCards.Reset();
    State.bEndTurnScoring = false;
    State.CoteriePledge.Reset();
    State.Punishment.Reset();
    State.Cleanse.Reset();
    State.AbilityModes.Reset();
    State.Unshakeable.Reset();
    State.OtherUnshakeable.Reset();
    State.HeroicIntervention.Reset();
    State.HeroicCharge.Reset();
    State.HeroicChargeRoll.Reset();
    State.Options.Reset(); State.Deployment.Reset(); State.Overwatch.Reset(); State.Counteroffensive.Reset(); State.Shooting.Reset(); State.Melee.Reset(); State.AttackCount.Reset(); State.ChargeRoll.Reset(); State.HitRoll.Reset(); State.WoundRoll.Reset(); State.SaveRoll.Reset(); State.ChargeTarget.Reset(); State.Impact.Reset(); State.FightStart.Reset(); State.FightStratagem.Reset(); State.AttackDice.Reset(); State.AttackOutcome.Reset(); State.ChargeOutcome.Reset(); State.ShockOutcome.Reset(); State.HitOutcome.Reset(); State.WoundOutcome.Reset(); State.SaveOutcome.Reset(); State.WeaponGroups.Reset(); State.RequestId.Reset(); State.RequestType.Reset();
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
}

void InvalidateProjectionPresentation(FLiveCoreState& State)
{
    InvalidateDecisionPresentation(State);
    State.bDisplayDeclineSnapshot = false;
    for (auto& Model : State.Models) { Model.PlacedUnitId.Reset(); Model.PlacedUnitName.Reset(); }
    State.DeploymentZones.Reset();
    State.PublicPoints.Reset();
    State.UnplacedModelCount = 0;
    State.bHasPublicArmyRosters = false;
    State.PublicArmyRosters.Reset();
}

bool ReadOutcome(const FString& Text, int32 HttpStatus, const FString& CommandId, const FString& SessionId,
    int64 ExpectedRevision, bool bAdministrator, const FString& Operation, FOutcome& OutOutcome, FString& OutError,
    const FString& ExpectedViewerPlayerId, bool bHitDecline, ECoreProfile Profile)
{
    if (!KnownPlayer(ExpectedViewerPlayerId)) { OutError = TEXT("Unsupported expected player identity."); return false; }
    E01::FOutcome Parsed; E01::FReadError Error;
    if (!E01::ReadOutcome(HttpStatus, Text, Parsed, Error, E01::EWireProfile::Contract49))
    { OutError = TEXT("Unusable command receipt: ") + Error.Code; return false; }
    FOutcome Candidate; Candidate.bError = !Parsed.bCommandOutcome; Candidate.bRequiresReconciliation = Candidate.bError;
    Candidate.Code = Parsed.Code; Candidate.Message = Parsed.Message;
    if (!Parsed.FidelityGap.IsEmpty()) { Candidate.Message += TEXT(" ") + Parsed.FidelityGap; }
    if (Candidate.bError)
    {
        // Typed diagnostics are supplied by Core, never inferred from local rules.
        const auto Diagnostics = Object(Object(Parsed.Json, TEXT("error")), TEXT("diagnostics"));
        if (Diagnostics.IsValid())
        {
            FString Kind;
            if (!String(Diagnostics, TEXT("kind"), Kind)) { OutError = TEXT("Invalid returned diagnostic kind."); return false; }
            if (Exact(Kind, TEXT("unsupported_reason")))
            {
                FString Reason;
                if (!String(Diagnostics, TEXT("reason_code"), Reason)) { OutError = TEXT("Invalid returned reason code."); return false; }
                Candidate.Message += TEXT("\nReturned reason code: ") + Reason;
            }
            else
            {
                const TArray<TSharedPtr<FJsonValue>>* Violations = nullptr;
                if (!Array(Diagnostics, TEXT("violations"), Violations)) { OutError = TEXT("Invalid returned violations."); return false; }
                for (const auto& Value : *Violations)
                {
                    const auto Violation = Value->AsObject(); FString Code, DiagnosticField;
                    if (!String(Violation, TEXT("violation_code"), Code) ||
                        (!Null(Violation, TEXT("field")) && !String(Violation, TEXT("field"), DiagnosticField)))
                    { OutError = TEXT("Invalid returned violation fields."); return false; }
                    Candidate.Message += TEXT("\nReturned violation: ") + Code +
                        (DiagnosticField.IsEmpty() ? FString() : TEXT(" [") + DiagnosticField + TEXT("]"));
                }
            }
        }
    }
    if (Parsed.bCommandOutcome)
    {
        const auto Metadata = Object(Parsed.Json, TEXT("session"));
        FString ActualSession, ActualOperation;
        String(Metadata, TEXT("game_id"), Candidate.GameId);
        if (!Exact(Parsed.CommandId, CommandId) || !String(Metadata, TEXT("session_id"), ActualSession) || !Exact(ActualSession, SessionId) ||
            !String(Parsed.Json, TEXT("operation"), ActualOperation) || !Exact(ActualOperation, Operation) || !Identity(Metadata, Profile) ||
            !Scope(Object(Metadata, TEXT("visibility")), bAdministrator, ExpectedViewerPlayerId) || !Parsed.SessionRevision.IsSet() ||
            (!bAdministrator && !Null(Metadata, TEXT("last_activity_at"))) ||
            ExpectedRevision < 0 || ExpectedRevision >= E01::MaximumExactRevision ||
            (bAdministrator ? Parsed.SessionRevision.GetValue() != ExpectedRevision + (Parsed.bCommitted ? 1 : 0) :
                (Parsed.bCommitted ? Parsed.SessionRevision.GetValue() < ExpectedRevision : Parsed.SessionRevision.GetValue() != ExpectedRevision)))
        { OutError = TEXT("Command receipt identity, viewer, Core build or revision does not match the retained command."); return false; }
        Candidate.bAccepted = Parsed.bAccepted; Candidate.bCommitted = Parsed.bCommitted; Candidate.Revision = Parsed.SessionRevision.GetValue();
        if (!bAdministrator && HttpStatus == 200 && Candidate.bAccepted && Candidate.bCommitted)
        {
            Candidate.EventRange = LiveCoreAttackOutcome::ReadRange(Parsed.Json, ExpectedRevision, bHitDecline);
        }
        // Only inspect supplied diagnostics after all receipt identity/scope gates.
        // This is returned lifecycle status; an uncommitted result can retain older status.
        const auto Lifecycle = Object(Metadata, TEXT("lifecycle_status"));
        const auto LifecycleMessage = Field(Lifecycle, TEXT("message"));
        if (!Null(Lifecycle, TEXT("message")) && (!LifecycleMessage.IsValid() || LifecycleMessage->Type != EJson::String ||
            !LifecycleMessage->TryGetString(Candidate.ReturnedLifecycleMessage) || Candidate.ReturnedLifecycleMessage.Len() > 4096))
        { OutError = TEXT("Returned lifecycle message is invalid or exceeds the display bound."); return false; }
        const auto Payload = Object(Lifecycle, TEXT("payload"));
        const auto ViolationCode = Field(Payload, TEXT("violation_code"));
        if (ViolationCode.IsValid() && ViolationCode->Type != EJson::Null && !String(Payload, TEXT("violation_code"), Candidate.ReturnedViolationCode))
        { OutError = TEXT("Returned lifecycle violation code is invalid."); return false; }
        // A recorded Movement placement failure reports rows directly on the lifecycle payload.
        // Only the code and message are for display. Do not expose the optional blocker IDs.
        const bool bArrivalFailure = HttpStatus == 422 && Parsed.bCommitted && !Parsed.bAccepted &&
            !bAdministrator && Exact(Operation, TEXT("submit_parameterized_decision")) &&
            Exact(Candidate.Code, TEXT("proposal_invalid")) &&
            (IsString(Payload, TEXT("phase_body_status"), TEXT("disembark_placement_invalid")) ||
                (IsString(Payload, TEXT("phase_body_status"), TEXT("reinforcement_placement_invalid")) &&
                    (IsString(Payload, TEXT("placement_kind"), TEXT("deep_strike")) ||
                        IsString(Payload, TEXT("placement_kind"), TEXT("strategic_reserves"))))) &&
            IsString(Payload, TEXT("active_player_id"), *ExpectedViewerPlayerId);
        const auto ValidationValue = Field(Payload, bArrivalFailure ? TEXT("violations") : TEXT("proposal_validation"));
        if (ValidationValue.IsValid() && ValidationValue->Type != EJson::Null)
        {
            const auto Validation = bArrivalFailure ? Payload : Object(Payload, TEXT("proposal_validation"));
            const TArray<TSharedPtr<FJsonValue>>* Violations = nullptr;
            if (!Array(Validation, TEXT("violations"), Violations))
            { OutError = TEXT("Returned lifecycle violations are invalid or exceed the display bound."); return false; }
            for (const auto& Value : *Violations)
            {
                const auto Violation = Value->Type == EJson::Object ? Value->AsObject() : nullptr;
                FReturnedViolation Item; FString FieldName;
                if (!String(Violation, TEXT("violation_code"), Item.Code) || !String(Violation, TEXT("message"), Item.Message) ||
                    (!bArrivalFailure && !Null(Violation, TEXT("field")) && !String(Violation, TEXT("field"), FieldName)))
                { OutError = TEXT("Returned lifecycle violation has invalid fields."); return false; }
                if (!bArrivalFailure && !Null(Violation, TEXT("field"))) { Item.Field = MoveTemp(FieldName); }
                Candidate.ReturnedViolations.Add(MoveTemp(Item));
            }
        }
    }
    OutOutcome = MoveTemp(Candidate); OutError.Reset(); return true;
}
bool MatchesMovementReceipt(const FOutcome& Outcome, int32 HttpStatus, const FString& GameId, int64 ExpectedRevision)
{
    return !Outcome.bError && !GameId.IsEmpty() && Exact(Outcome.GameId, GameId) &&
        (!Outcome.bAccepted || (Outcome.bCommitted && HttpStatus == 200 && Outcome.Revision > ExpectedRevision));
}

bool ApplyKnownCommandOutcome(const FOutcome& Outcome, int32 HttpStatus, bool bPlayerAction, FLiveCoreState& State)
{
    if (Outcome.bError || Outcome.Revision < State.SessionRevision || Outcome.Revision < 0) { return false; }
    State.bLastCommandHasOutcome = true; State.bLastCommandAccepted = Outcome.bAccepted; State.bLastCommandCommitted = Outcome.bCommitted;
    State.LastOutcomeCode = Outcome.Code; State.SessionRevision = Outcome.Revision;
    // Receipt revision is not evidence that matching board/model DTOs have arrived.
    if (Outcome.bAccepted)
    {
        State.RecordedCommandError.Reset(); State.Error.Reset();
        if (bPlayerAction) { ++State.AcceptedActionCount; }
    }
    else
    {
        TArray<FString> Details;
        if (!Outcome.ReturnedLifecycleMessage.IsEmpty())
        { Details.Add(TEXT("Returned lifecycle status: ") + Outcome.ReturnedLifecycleMessage); }
        for (const auto& Violation : Outcome.ReturnedViolations)
        {
            const FString FieldName = Violation.Field.IsSet() ? TEXT(" [") + Violation.Field.GetValue() + TEXT("]") : FString();
            Details.Add(TEXT("Returned lifecycle violation: ") + Violation.Code + FieldName + TEXT(": ") + Violation.Message);
        }
        if (Outcome.ReturnedViolations.IsEmpty() && !Outcome.ReturnedViolationCode.IsEmpty())
        { Details.Add(TEXT("Returned lifecycle violation code: ") + Outcome.ReturnedViolationCode); }
        if (Details.IsEmpty())
        { Details.Add(TEXT("Core recorded a rejected command. Detailed engine reasons were not supplied by this HTTP response.")); }
        State.RecordedCommandError = ErrorText(HttpStatus, Outcome.Code, FString::Join(Details, TEXT("\n")));
        State.Error = State.RecordedCommandError;
    }
    return true;
}
FString MakeStartCommand(const FString& SessionId, const FString& CommandId)
{
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("start_session"));
    return Command(SessionId, CommandId, 0, nullptr, Submission);
}
FString MakeFiniteCommand(const FString& SessionId, const FString& CommandId, int64 RevisionValue, const FString& RequestId, const FString& OptionId)
{
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("finite_option"));
    Submission->SetStringField(TEXT("option_id"), OptionId);
    return Command(SessionId, CommandId, RevisionValue, &RequestId, Submission);
}
FString MakeMeleeCommand(const FLiveCoreState& State, const FLiveCoreMeleeOffer& Offer, const FString& CommandId, int32 Index)
{
    if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Melee || State.Melee.Get() != &Offer ||
        !State.bHasSession || State.bBusy || State.bUnknown || State.bHandoffPending || State.bCanReconcile ||
        !SafeId(CommandId) || !SafeId(State.SessionId) || !KnownPlayer(State.ViewerPlayerId) ||
        !Exact(State.RequestType, TEXT("submit_melee_declaration")) || !Exact(State.SessionId, Offer.SessionId) ||
        !Exact(State.ViewerPlayerId, Offer.ViewerId) || !Exact(State.RequestId, Offer.RequestId) ||
        State.SessionRevision < 0 || State.SessionRevision >= E01::MaximumExactRevision ||
        State.SessionRevision != State.ProjectionRevision || State.ProjectionRevision != Offer.Revision ||
        State.ProjectionVersion != Offer.ProjectionVersion || Offer.Profiles.Num() != 2 ||
        !Offer.Profiles.IsValidIndex(Index) || Offer.Profiles[Index].Attacks <= 0) { return {}; }

    const auto& Profile = Offer.Profiles[Index];
    auto Allocation = MakeShared<FJsonObject>();
    Allocation->SetStringField(TEXT("target_unit_instance_id"), Offer.TargetUnitId);
    Allocation->SetNumberField(TEXT("attacks"), Profile.Attacks);

    auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("attacker_model_instance_id"), Offer.AttackerModelId);
    Row->SetStringField(TEXT("weapon_instance_id"), Offer.WeaponId);
    Row->SetStringField(TEXT("wargear_id"), Offer.WargearId);
    Row->SetStringField(TEXT("weapon_profile_id"), Profile.ProfileId);
    Row->SetArrayField(TEXT("selected_weapon_ability_ids"), TArray<TSharedPtr<FJsonValue>>{});
    Row->SetArrayField(TEXT("target_allocations"), TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Allocation)});

    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("proposal_kind"), TEXT("melee_declaration"));
    Payload->SetStringField(TEXT("proposal_request_id"), Offer.RequestId);
    Payload->SetStringField(TEXT("player_id"), Offer.ViewerId);
    Payload->SetNumberField(TEXT("battle_round"), static_cast<double>(Offer.Round));
    Payload->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
    Payload->SetStringField(TEXT("source_decision_request_id"), Offer.SourceRequestId);
    Payload->SetStringField(TEXT("source_decision_result_id"), Offer.SourceResultId);
    Payload->SetArrayField(TEXT("declarations"), TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Row)});
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    return Command(State.SessionId, CommandId, State.SessionRevision, &State.RequestId, Submission);
}

FString MakeShootingCommand(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FString& CommandId)
{
    if (Offer.EligibleCount != 1 || Offer.UsesExplicitSelection()) { return {}; }
    return MakeShootingCommand(State, Offer, CommandId, {Offer.EligibleIndex});
}

FString MakeShootingCommand(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FString& CommandId,
    const TArray<int32>& Selected, ELiveCoreShootingChoice Choice)
{
    if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Shooting || State.Shooting.Get() != &Offer ||
        !State.bHasSession || State.bBusy || State.bUnknown || State.bHandoffPending || State.bCanReconcile ||
        !SafeId(CommandId) || !SafeId(State.SessionId) || !KnownPlayer(State.ViewerPlayerId) ||
        !Exact(State.RequestType, TEXT("submit_shooting_declaration")) || !Exact(State.SessionId, Offer.SessionId) ||
        !Exact(State.ViewerPlayerId, Offer.ViewerId) || !Exact(State.RequestId, Offer.RequestId) ||
        State.SessionRevision < 0 || State.SessionRevision >= E01::MaximumExactRevision ||
        State.SessionRevision != State.ProjectionRevision || State.ProjectionRevision != Offer.Revision ||
        State.ProjectionVersion != Offer.ProjectionVersion || !Offer.AllowsSelection(Choice, Selected.Num()) ||
        (Offer.UsesScoutRifles() && !ScoutShootingSnapshot(State, Offer))) { return {}; }

    // Walk the projection, not the click order. Missing, repeated and invalid
    // indices must fail the whole submission, never silently drop a choice.
    TArray<TSharedPtr<FJsonValue>> Rows;
    for (int32 Index = 0; Index < Offer.Weapons.Num(); ++Index)
    {
        if (!Selected.Contains(Index)) { continue; }
        const auto& Shot = Offer.Weapons[Index];
        if (!Shot.UnavailableReason.IsEmpty()) { return {}; }
        if (Offer.UsesScoutRifles())
        {
            if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
                { return Exact(Model.Id, Shot.AttackerModelId) && Exact(Model.PlacedUnitId, Offer.UnitId); })) { return {}; }
        }
        else if (!Exact(Shot.AttackerModelId, Offer.AttackerModelId)) { return {}; }

        auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("attacker_model_instance_id"), Shot.AttackerModelId);
        Row->SetStringField(TEXT("weapon_instance_id"), Shot.WeaponId);
        Row->SetStringField(TEXT("wargear_id"), Shot.WargearId);
        Row->SetStringField(TEXT("weapon_profile_id"), Shot.ProfileId);
        Row->SetStringField(TEXT("target_unit_instance_id"), Offer.TargetUnitId);
        Row->SetStringField(TEXT("shooting_type"), Offer.ShootingType());
        Row->SetArrayField(TEXT("selected_weapon_ability_ids"), TArray<TSharedPtr<FJsonValue>>{});
        Row->SetField(TEXT("firing_deck_source_unit_instance_id"), MakeShared<FJsonValueNull>());
        Row->SetField(TEXT("firing_deck_source_model_instance_id"), MakeShared<FJsonValueNull>());
        Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    if (Rows.Num() != Selected.Num()) { return {}; }

    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("proposal_kind"), TEXT("shooting_declaration"));
    Payload->SetStringField(TEXT("proposal_request_id"), Offer.RequestId);
    Payload->SetStringField(TEXT("player_id"), Offer.ViewerId);
    Payload->SetNumberField(TEXT("battle_round"), static_cast<double>(Offer.Round));
    Payload->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
    Payload->SetStringField(TEXT("source_decision_request_id"), Offer.SourceRequestId);
    Payload->SetStringField(TEXT("source_decision_result_id"), Offer.SourceResultId);
    Payload->SetStringField(TEXT("visibility_cache_key"), Offer.VisibilityKey);
    Payload->SetField(TEXT("firing_deck_selection"), MakeShared<FJsonValueNull>());
    Payload->SetArrayField(TEXT("declarations"), MoveTemp(Rows));
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    return Command(State.SessionId, CommandId, State.SessionRevision, &State.RequestId, Submission);
}

static bool CurrentStratagem(const FLiveCoreState& State, const FLiveCoreDeclineOffer& Offer)
{
    return State.CurrentDecline().Get() == &Offer && State.bHasSession && !State.bBusy && !State.bHandoffPending &&
        !State.bUnknown && !State.bCanReconcile && SafeId(State.SessionId) && KnownPlayer(State.ViewerPlayerId) &&
        Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")) && !State.RequestId.TrimStartAndEnd().IsEmpty() &&
        State.SessionRevision >= 0 && State.SessionRevision < E01::MaximumExactRevision &&
        State.ProjectionRevision == State.SessionRevision && State.ProjectionRevision == Offer.Revision &&
        State.ProjectionVersion == Offer.ProjectionVersion && Exact(State.RequestId, Offer.RequestId) &&
        Exact(State.SessionId, Offer.SessionId) && Exact(State.ViewerPlayerId, Offer.ViewerId);
}

bool CanDeclineHeroic(const FLiveCoreState& State)
{
    const auto& Offer = State.HeroicIntervention;
    return Offer && CurrentStratagem(State, *Offer) && !Offer->bDiagnostic && !Offer->Binding &&
        SafeId(Offer->GameId) && Offer->BaseCost == 1 && Exact(State.Phase, TEXT("battle / charge")) &&
        State.Options.IsEmpty() && !State.Deployment && !State.Melee && !State.Shooting;
}

const FLiveCoreStratagemTarget* ReviewableIntoTheFray(const FLiveCoreState& State)
{
    const auto& Offer = State.HeroicIntervention;
    const auto& Points = State.PublicPoints;
    if (!CanDeclineHeroic(State) || !Offer->IntoTheFray || !Exact(Offer->ViewerId, TEXT("player-a")) ||
        !Points || Points->CommandA != 2 || Points->CommandB != 2 || Points->Revision != Offer->Revision ||
        Points->ProjectionVersion != Offer->ProjectionVersion || !Exact(Points->SessionId, Offer->SessionId) ||
        !Exact(Points->ViewerPlayerId, Offer->ViewerId) || State.Models.Num() != 3 || State.UnplacedModelCount) { return nullptr; }
    const auto& Binding = *Offer->IntoTheFray;
    const auto& Target = Binding.Proposal.Target;
    if (Target.Cost != 2 || !SafeId(Target.UnitId) || !IsString(Binding.Proposal.Context, TEXT("game_id"), *Offer->GameId))
    { return nullptr; }
    for (const auto& Member : Binding.Members)
    {
        const auto* Item = State.Models.FindByPredicate([&](const FLiveCoreModel& M) { return Exact(M.Id, Member.ModelId); });
        if (!Item || !Exact(Item->PlacedUnitId, Member.UnitId) || !Exact(Item->OwnerPlayerId, Member.Owner) ||
            !Item->Wounds || Item->Wounds->Starting != Member.Wounds || Item->Wounds->Remaining != Member.Wounds)
        { return nullptr; }
    }
    return &Target;
}

static FString StratagemCommand(const FLiveCoreState& State, const FString& CommandId, const TSharedRef<FJsonObject>& Payload)
{
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    return Command(State.SessionId, CommandId, State.SessionRevision, &State.RequestId, Submission);
}

FString MakeStratagemDecline(const FLiveCoreState& State, const FLiveCoreDeclineOffer& Offer, const FString& CommandId)
{
    if (!SafeId(CommandId) || !CurrentStratagem(State, Offer) ||
        (State.HeroicIntervention && !CanDeclineHeroic(State))) { return {}; }
    // Both versions use this one-key decline. The 49.3 HTTP schema rejects it.
    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("submission_kind"), TEXT("decline_stratagem_window"));
    return StratagemCommand(State, CommandId, Payload);
}

const FLiveCoreStratagemTarget* ReviewableStratagem(const FLiveCoreState& State)
{
    const auto Offer = State.CurrentDecline();
    const auto& Points = State.PublicPoints;
    if (!Offer || !Offer->Binding || Offer->bDiagnostic || !CurrentStratagem(State, *Offer) ||
        !Points || Points->Revision != Offer->Revision || Points->ProjectionVersion != Offer->ProjectionVersion ||
        !Exact(Points->SessionId, Offer->SessionId) || !Exact(Points->ViewerPlayerId, Offer->ViewerId)) { return nullptr; }
    const auto& Target = Offer->Binding->Target;
    if (State.Overwatch)
    {
        return Exact(Offer->ViewerId, TEXT("player-b")) && Exact(State.Phase, TEXT("battle / movement")) &&
            Points->CommandB == 1 && Target.Cost == 1 && ScoutSquads(State, Target.UnitId) ? &Target : nullptr;
    }
    const auto& Counter = State.Counteroffensive;
    return Counter && Exact(Offer->ViewerId, TEXT("player-a")) && Exact(State.Phase, TEXT("battle / fight")) &&
        Points->CommandA == 2 && Target.Cost == 2 && Counter->Cost == Target.Cost && SafeId(Target.UnitId) &&
        Exact(Target.UnitId, Counter->EligibleUnitId) &&
        ExactStrings(Object(Offer->Binding->Context, TEXT("trigger_payload")), TEXT("eligible_unit_instance_ids"),
            {*Target.UnitId}) ? &Target : nullptr;
}

static FString BoundStratagemCommand(const FLiveCoreState& State, const FLiveCoreStratagemBinding& Binding,
    const FString& CommandId, const TSharedPtr<FJsonValue>& Selection)
{
    auto Target = MakeShared<FJsonObject>();
    Target->SetStringField(TEXT("target_kind"), TEXT("friendly_unit"));
    Target->SetStringField(TEXT("target_player_id"), State.ViewerPlayerId);
    Target->SetStringField(TEXT("target_unit_instance_id"), Binding.Target.UnitId);

    // Only the five submission fields. Request identity belongs to the command envelope.
    auto Proposal = MakeShared<FJsonObject>();
    Proposal->SetStringField(TEXT("proposal_kind"), TEXT("stratagem_target_binding"));
    Proposal->SetObjectField(TEXT("context"), Binding.Context);
    Proposal->SetObjectField(TEXT("catalog_record"), Binding.Catalog);
    Proposal->SetObjectField(TEXT("target_binding"), Target);
    Proposal->SetField(TEXT("effect_selection"), Selection);
    auto Payload = MakeShared<FJsonObject>();
    Payload->SetObjectField(TEXT("proposal"), Proposal);
    return StratagemCommand(State, CommandId, Payload);
}

FString MakeStratagemUse(const FLiveCoreState& State, const FLiveCoreDeclineOffer& Offer, const FString& CommandId)
{
    if (!ReviewableStratagem(State) || State.CurrentDecline().Get() != &Offer || !SafeId(CommandId)) { return {}; }
    return BoundStratagemCommand(State, *Offer.Binding, CommandId, MakeShared<FJsonValueNull>());
}

FString MakeIntoTheFray(const FLiveCoreState& State, const FLiveCoreHeroicOffer& Offer, const FString& CommandId)
{
    if (!ReviewableIntoTheFray(State) || State.HeroicIntervention.Get() != &Offer || !SafeId(CommandId)) { return {}; }
    auto Mode = MakeShared<FJsonObject>();
    Mode->SetStringField(TEXT("mode"), TEXT("into_the_fray"));
    return BoundStratagemCommand(State, Offer.IntoTheFray->Proposal, CommandId, MakeShared<FJsonValueObject>(Mode));
}

static TSharedRef<FJsonObject> GroundPose(const FVector2D& PositionInches, double FacingDegrees)
{
    auto Point = MakeShared<FJsonObject>();
    Point->SetNumberField(TEXT("x"), PositionInches.X);
    Point->SetNumberField(TEXT("y"), PositionInches.Y);
    Point->SetNumberField(TEXT("z"), 0.0);
    auto Facing = MakeShared<FJsonObject>();
    Facing->SetNumberField(TEXT("degrees"), FacingDegrees);
    auto Pose = MakeShared<FJsonObject>();
    Pose->SetObjectField(TEXT("position"), Point);
    Pose->SetObjectField(TEXT("facing"), Facing);
    return Pose;
}

bool CanDeclineChargeMove(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer)
{
    if (Offer.bTwoReachable)
    {
        // The same delivery may carry either a path or a separate no-move choice.
        // A fresh projection at the same revision must retire both.
        if (!State.Deployment || !KnownPlayer(Offer.PlayerId) || !Offer.ChargeDelivery ||
            Offer.ChargeDelivery != State.Deployment->ChargeDelivery ||
            Offer.ChargeDelivery->ProjectionVersion != State.ProjectionVersion) { return false; }
    }
    else
    {
        const auto& Points = State.PublicPoints;
        if (!Exact(Offer.PlayerId, TEXT("player-b")) || !Points || Points->CommandA != 2 || Points->CommandB != 2 ||
            Points->Revision != Offer.Revision || Points->ProjectionVersion != State.ProjectionVersion ||
            !Exact(Points->SessionId, Offer.SessionId) || !Exact(Points->ViewerPlayerId, Offer.PlayerId)) { return false; }
    }
    return State.bHasSession && !State.bBusy && !State.bUnknown && !State.bCanReconcile && !State.bHandoffPending &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Deployment &&
        Offer.IsChargeMove() && Offer.ChargeDecline && Offer.ChargeDecline == State.Deployment->ChargeDecline &&
        Offer.ChargeDecline->ProjectionVersion == State.ProjectionVersion && State.Deployment->Matches(Offer) &&
        State.ProjectionVersion != 0 && Exact(State.Phase, TEXT("battle / charge")) &&
        Exact(State.ViewerPlayerId, Offer.PlayerId) &&
        Exact(State.RequestId, Offer.RequestId) && Exact(State.RequestType, Offer.DecisionType()) &&
        Exact(State.SessionId, Offer.SessionId) && State.SessionRevision == Offer.Revision &&
        State.ProjectionRevision == Offer.Revision && Offer.Revision >= 0 && Offer.Revision < E01::MaximumExactRevision &&
        SafeId(Offer.SessionId) && SafeId(Offer.RequestId) &&
        SafeId(Offer.UnitId) && SafeId(Offer.ChargeTargetId) && SafeId(Offer.GameId) &&
        !Offer.ProposalDigest.IsEmpty() && Offer.HasPlacementContext() && Offer.Members[0].Rectangle.IsSet();
}

FString MakeChargeMoveDecline(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer, const FString& CommandId)
{
    if (!SafeId(CommandId) || !CanDeclineChargeMove(State, Offer)) { return {}; }
    // An optional Charge Move has a no-move answer on this same proposal.
    // No path, witness, null placeholder or finite target-selection option.
    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("proposal_request_id"), Offer.RequestId);
    Payload->SetStringField(TEXT("proposal_kind"), Offer.ProposalKind());
    Payload->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
    Payload->SetStringField(TEXT("movement_phase_action"), Offer.ProposalKind());
    Payload->SetStringField(TEXT("movement_mode"), Offer.MovementMode());
    Payload->SetArrayField(TEXT("charge_target_unit_instance_ids"), TArray<TSharedPtr<FJsonValue>>{});
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    return Command(State.SessionId, CommandId, State.SessionRevision, &State.RequestId, Submission);
}

FString MakeDeploymentCommand(const FLiveCoreDeploymentRequest& Offer, const FString& CommandId,
    const TArray<FLiveCoreDeploymentPose>& Poses, ELiveCorePlacementChoice Choice)
{
    const bool bCombat = Choice == ELiveCorePlacementChoice::Combat && Offer.AllowsCombatDisembark();
    const bool bStay = Choice == ELiveCorePlacementChoice::Stay && Offer.AllowsStay();
    if (Offer.IsConsolidate() && !bStay) { return FString(); }
    if (Offer.ArrivalMethods ? !Offer.AcceptsArrivalChoice(Choice) :
        (Choice != ELiveCorePlacementChoice::Offered && !bCombat && !bStay)) { return FString(); }
    if (!SafeId(Offer.SessionId) || CommandId.IsEmpty() || Offer.Revision < 0 || Offer.Revision >= E01::MaximumExactRevision ||
        !KnownPlayer(Offer.PlayerId) || Offer.ArmyId.IsEmpty() || Offer.UnitId.IsEmpty() ||
        Offer.RequestId.IsEmpty() || Offer.GameId.IsEmpty() || Offer.ProposalDigest.IsEmpty() ||
        !Offer.HasPlacementContext() || Poses.Num() > FLiveCoreDeploymentRequest::MaxMembers ||
        (bStay ? !Poses.IsEmpty() : (Poses.IsEmpty() || Poses.Num() != Offer.Members.Num())))
    { return FString(); }

    TArray<TSharedPtr<FJsonValue>> Entries;
    TSet<FString> Seen;
    for (int32 Index = 0; Index < Poses.Num(); ++Index)
    {
        const auto& Row = Poses[Index];
        if (Row.ModelId.IsEmpty() || !Exact(Row.ModelId, Offer.Members[Index].ModelId) || Seen.Contains(Row.ModelId) ||
            !IsEncodableGroundPose(Row.PositionInches, Row.FacingDegrees) ||
            Row.Waypoints.Num() > FLiveCoreDeploymentPose::MaxWaypoints ||
            (!Offer.SupportsWaypoints() && !Row.Waypoints.IsEmpty()))
        { return FString(); }
        Seen.Add(Row.ModelId);

        const auto Pose = GroundPose(Row.PositionInches, Row.FacingDegrees);
        if (Offer.IsPathMove())
        {
            // Preserve the projected start and reviewed poses, including stationary paths.
            const auto& Member = Offer.Members[Index];
            TArray<TSharedPtr<FJsonValue>> PathPoses;
            PathPoses.Reserve(Row.Waypoints.Num() + 2);
            PathPoses.Add(MakeShared<FJsonValueObject>(GroundPose(Member.StartInches, Member.StartFacingDegrees)));
            for (const auto& Waypoint : Row.Waypoints)
            {
                if (!IsEncodableGroundPose(Waypoint.PositionInches, Waypoint.FacingDegrees)) { return FString(); }
                PathPoses.Add(MakeShared<FJsonValueObject>(GroundPose(Waypoint.PositionInches, Waypoint.FacingDegrees)));
            }
            PathPoses.Add(MakeShared<FJsonValueObject>(Pose));
            auto Path = MakeShared<FJsonObject>();
            Path->SetStringField(TEXT("model_id"), Row.ModelId);
            Path->SetArrayField(TEXT("poses"), MoveTemp(PathPoses));
            Entries.Add(MakeShared<FJsonValueObject>(Path));
            continue;
        }
        auto Placement = MakeShared<FJsonObject>();
        Placement->SetStringField(TEXT("army_id"), Offer.ArmyId);
        Placement->SetStringField(TEXT("player_id"), Offer.PlayerId);
        Placement->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
        Placement->SetStringField(TEXT("model_instance_id"), Row.ModelId);
        Placement->SetObjectField(TEXT("pose"), Pose);
        Entries.Add(MakeShared<FJsonValueObject>(Placement));
    }

    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("proposal_request_id"), Offer.RequestId);
    Payload->SetStringField(TEXT("proposal_kind"), Offer.ProposalKind());
    Payload->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
    if (Offer.IsBattleMove())
    {
        Payload->SetStringField(TEXT("movement_phase_action"), Offer.ProposalKind());
        // The triggered descriptor supplies this mode. Repeating it changes the payload contract.
        if (!Offer.IsTriggeredPath()) { Payload->SetStringField(TEXT("movement_mode"), Offer.MovementMode()); }
        if (Offer.IsFallBack()) { Payload->SetStringField(TEXT("fall_back_mode"), Offer.FallBackMode); }
        if (Offer.IsChargeMove())
        {
            TArray<TSharedPtr<FJsonValue>> Targets{MakeShared<FJsonValueString>(Offer.ChargeTargetId)};
            if (!Offer.SecondChargeTargetId.IsEmpty()) { Targets.Add(MakeShared<FJsonValueString>(Offer.SecondChargeTargetId)); }
            Payload->SetArrayField(TEXT("charge_target_unit_instance_ids"), MoveTemp(Targets));
        }
        else if (Offer.IsPileIn() && !bStay)
        {
            Payload->SetArrayField(TEXT("pile_in_target_unit_instance_ids"), {MakeShared<FJsonValueString>(Offer.PileInTargetId)});
        }
    }
    else if (!Offer.IsMovementPlacement())
    {
        auto Context = MakeShared<FJsonObject>();
        Context->SetBoolField(TEXT("is_attached_rules_unit"), false);
        Context->SetStringField(TEXT("source_rule_id"), Offer.SourceRuleId);
        if (Offer.IsPrebattle())
        {
            const TCHAR* ActionKind = Offer.PrebattleActionKind();
            Context->SetStringField(TEXT("action_kind"), ActionKind);
            Payload->SetStringField(TEXT("action_kind"), ActionKind);
            Payload->SetStringField(TEXT("source_rule_id"), Offer.SourceRuleId);
        }
        Payload->SetStringField(TEXT("game_id"), Offer.GameId);
        Payload->SetStringField(TEXT("ruleset_descriptor_hash"), Offer.RulesetHash);
        Payload->SetStringField(TEXT("setup_step"), Offer.SetupStep());
        Payload->SetStringField(TEXT("player_id"), Offer.PlayerId);
        Payload->SetObjectField(TEXT("context"), Context);
    }
    if (Offer.IsPathMove() || bStay)
    {
        if (!bStay)
        {
            auto Witness = MakeShared<FJsonObject>();
            Witness->SetArrayField(TEXT("model_paths"), MoveTemp(Entries));
            Payload->SetObjectField(TEXT("witness"), Witness);
        }
        if (Offer.IsScoutMove()) { Payload->SetNumberField(TEXT("scout_distance_inches"), Offer.ScoutDistanceInches); }
    }
    else if (Offer.IsMovementPlacement())
    {
        auto Attempt = MakeShared<FJsonObject>();
        Attempt->SetStringField(TEXT("army_id"), Offer.ArmyId);
        Attempt->SetStringField(TEXT("player_id"), Offer.PlayerId);
        Attempt->SetStringField(TEXT("unit_instance_id"), Offer.UnitId);
        Attempt->SetArrayField(TEXT("model_placements"), MoveTemp(Entries));
        if (Offer.IsDisembark())
        {
            Payload->SetStringField(TEXT("transport_unit_instance_id"), Offer.TransportUnitId);
            Payload->SetStringField(TEXT("disembark_mode"), bCombat ? CombatDisembarkMode : Offer.DisembarkMode());
            Payload->SetStringField(TEXT("transport_movement_status"), Offer.TransportMovementStatus());
            Payload->SetArrayField(TEXT("restriction_overrides"), TArray<TSharedPtr<FJsonValue>>{});
        }
        // The chosen method never changes the issued proposal kind or the reserve record.
        Payload->SetStringField(TEXT("placement_kind"), Choice == ELiveCorePlacementChoice::DeepStrike
            ? TEXT("deep_strike") : Offer.MovementPlacementKind());
        Payload->SetObjectField(TEXT("attempted_placement"), Attempt);
    }
    else
    {
        Payload->SetStringField(TEXT("placement_kind"), Offer.SetupPlacementKind());
        Payload->SetArrayField(TEXT("model_placements"), MoveTemp(Entries));
    }
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    return Command(Offer.SessionId, CommandId, Offer.Revision, &Offer.RequestId, Submission);
}
}

TSharedRef<FLiveCoreSession> FLiveCoreSession::Create()
{
    return MakeShared<FLiveCoreSession>(FCommandLine::Get());
}
FLiveCoreSession::FLiveCoreSession(const TCHAR* CommandLine)
    : Profile(LiveCoreProtocol::ParseCoreProfile(CommandLine)),
      bPlayerMode(CommandLine && !FParse::Param(CommandLine, TEXT("DelayedSpectator")))
{
    if (Profile == LiveCoreProtocol::ECoreProfile::Invalid)
    {
        bStopped = true;
        State.Status = TEXT("Core connection disabled.");
        State.Error = TEXT("Relaunch with one -WarhammerCoreVersion=49.3.0 or -WarhammerCoreVersion=49.4.0 option.");
    }
}
FLiveCoreSession::~FLiveCoreSession() { Shutdown(); }
void FLiveCoreSession::Changed() { check(IsInGameThread()); OnChanged.ExecuteIfBound(); }
void FLiveCoreSession::Fail(const FString& Message)
{
    PendingFinalResult.Reset(); PendingFinalView.Reset();
    // A failed handoff read must not publish even partially validated next-viewer
    // metadata, or resurrect any previous viewer snapshot. Ready remains retryable.
    if (State.bHandoffPending)
    {
        const FString Target = State.HandoffTargetPlayerId;
        const int32 Status = State.LastHttpStatus;
        State = FLiveCoreState(); State.ViewerPlayerId.Reset();
        State.bHandoffPending = true; State.HandoffTargetPlayerId = Target; State.LastHttpStatus = Status;
        PlayerToken.Reset(); AdministratorToken.Reset();
    }
    else if (!State.bHasSession && !State.bUnknown && !PendingCommand.IsSet())
    {
        // A failed initial read leaves no authenticated viewer or credential for another attempt.
        State.ViewerPlayerId.Reset(); ExpectedViewerPlayerId.Reset();
        PlayerToken.Reset(); AdministratorToken.Reset();
    }
    State.bBusy = false; State.Error = Message; State.Status = TEXT("Core operation stopped."); Changed();
}
void FLiveCoreSession::MarkUnknown(const FString& Message, bool bCreation, bool bInvalidDeployment, bool bDeclineSchemaError)
{
    State.bBusy = false; State.bUnknown = true; State.bCanReconcile = !bCreation && PendingCommand.IsSet();
    if (PendingCommand.IsSet())
    { PendingCommand->InvalidDeploymentResponse = bInvalidDeployment ? Message : FString(); }
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    State.bDisplayDeclineSnapshot = bDeclineSchemaError && Profile == LiveCoreProtocol::ECoreProfile::Core493;
    State.Error = Message;
    State.Status = bCreation ? TEXT("Session creation UNKNOWN. No retry or recreation is safe in this client.") :
        TEXT("Command outcome UNKNOWN. No new action is allowed; explicitly reconcile the retained command.");
    if (bDeclineSchemaError)
    {
        State.bCanReconcile = false;
        State.Status = TEXT("Decline unresolved. Core returned a schema error without a command receipt. No acceptance recorded. Close this test game.");
    }
    Changed();
}
void FLiveCoreSession::InitializeEndpoint(const FString& Endpoint)
{
    check(IsInGameThread()); if (bStopped) { return; }
    FString Valid, Error;
    if (State.bBusy || State.bUnknown || State.bHandoffPending) { return; }
    if (State.bHasSession && !Exact(Endpoint, State.Endpoint))
    { Fail(TEXT("Finish or reconcile the current session before changing its endpoint.")); return; }
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error)) { Fail(Error); return; }
    State.Endpoint = Valid; State.Error.Reset(); Changed();
}
bool FLiveCoreWarlordReview::Begin(FLiveCoreSession& Session, const FString& Endpoint)
{
    if (IsOpen() || !Session.CanCreateWarlords()) { return false; }
    // Use the normal local validation and error display. Never preview arbitrary address text.
    Session.InitializeEndpoint(Endpoint);
    if (!Session.CanCreateWarlords() || !Session.GetState().Error.IsEmpty()) { return false; }
    ReviewedEndpoint = Session.GetState().Endpoint;
    ReviewedGeneration = Session.Generation;
    Reviewed = Session.AsShared();
    return true;
}
void FLiveCoreWarlordReview::Confirm()
{
    const auto Session = Reviewed.Pin();
    const FString Endpoint = MoveTemp(ReviewedEndpoint);
    Cancel();
    if (Session && Session->Generation == ReviewedGeneration &&
        Session->GetState().Endpoint.Equals(Endpoint, ESearchCase::CaseSensitive))
    { Session->CreateWarlordsAndStart(Endpoint); }
}
bool FLiveCoreSession::CanCreateSession() const
{
    check(IsInGameThread());
    return !bStopped && !State.bBusy && !State.bUnknown && !State.bHasSession && !State.bHandoffPending &&
        !PendingCommand.IsSet() && !ActiveRequest.IsValid();
}
bool FLiveCoreSession::CanCreateWarlords() const
{
    return bPlayerMode && Profile == LiveCoreProtocol::ECoreProfile::Core494 && CanCreateSession();
}
void FLiveCoreSession::CreateWarlordsAndStart(const FString& Endpoint)
{
    if (CanCreateWarlords()) { BeginCreation(Endpoint, ECreatePreset::TwoWarlords); }
}
void FLiveCoreSession::CreateAndStart(const FString& Endpoint)
{
    if (CanCreateSession()) { BeginCreation(Endpoint, ECreatePreset::Canonical); }
}
void FLiveCoreSession::OpenExistingSession(const FString& Endpoint, const FString& SessionId,
    const FString& ViewerPlayerId)
{
    check(IsInGameThread());
    if (bStopped || State.bBusy || State.bUnknown || State.bHasSession || State.bHandoffPending ||
        PendingCommand.IsSet() || ActiveRequest.IsValid()) { return; }
    State.LastHttpStatus = 0;
    FString Valid, Error;
    // Validate both inputs before reading credentials or touching the prior endpoint.
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || !LiveCoreProtocol::ValidateSessionId(SessionId, Error))
    { Fail(Error); return; }
    OpenPlayerSession(Valid, SessionId, ViewerPlayerId);
}
TOptional<uint64> FLiveCoreSession::ReturnToStartBinding() const
{
    // Handoff already excludes outstanding HTTP, retained commands (including known
    // refusals), uncertain outcomes, shutdown and unattached or unverified viewers.
    if (!bPlayerMode || !CanBeginPlayerHandoff() || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        PendingFinalView || PendingFinalResult || !HandoffSessionId.IsEmpty() || !HandoffEndpoint.IsEmpty() ||
        State.Endpoint.IsEmpty() || State.SessionId.IsEmpty() || VerifiedGameId.IsEmpty() ||
        !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId) || State.SessionRevision != State.ProjectionRevision ||
        !State.BoardBoundsInches.bIsValid || State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable ||
        bCompletedSession != State.FinalResult.IsSet() ||
        bCompletedSession != (State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete))
    { return {}; }
    if (State.FinalResult)
    {
        const auto& Final = *State.FinalResult;
        if (!Exact(Final.GameId, VerifiedGameId) || !Exact(Final.SessionId, State.SessionId) ||
            !Exact(Final.ViewerPlayerId, ExpectedViewerPlayerId) || Final.Revision != State.ProjectionRevision ||
            Final.ProjectionVersion != State.ProjectionVersion || !Final.HasPublicOutcome())
        { return {}; }
    }
    // Every real request, viewer transition and return advances this counter.
    return Generation;
}
bool FLiveCoreSession::ReturnToStart(uint64 Binding)
{
    check(IsInGameThread());
    const auto Current = ReturnToStartBinding();
    if (!Current || *Current != Binding) { return false; }
    ++Generation;
    FString Endpoint = MoveTemp(State.Endpoint);
    State = FLiveCoreState();
    State.Endpoint = MoveTemp(Endpoint);
    State.ViewerPlayerId.Reset();
    State.Status = TEXT("Ready to create a game or reopen a session on this server.");
    AdministratorToken.Reset(); PlayerToken.Reset();
    CreatingGameId.Reset(); VerifiedGameId.Reset(); ExpectedViewerPlayerId.Reset();
    bCompletedSession = false;
    HandoffMinimumRevision = -1;
    Changed();
    return true;
}
bool FLiveCoreSession::CanBeginPlayerHandoff() const
{
    check(IsInGameThread());
    return !bStopped && !State.bBusy && !State.bUnknown && !State.bHandoffPending && State.bHasSession &&
        State.ProjectionVersion > 0 && State.ProjectionRevision >= 0 && KnownPlayer(State.ViewerPlayerId) &&
        State.ViewerPlayerId == ExpectedViewerPlayerId && !PendingCommand.IsSet() && !ActiveRequest.IsValid();
}
bool FLiveCoreSession::BeginPlayerHandoff()
{
    check(IsInGameThread());
    if (!CanBeginPlayerHandoff()) { return false; }
    PendingFinalResult.Reset(); PendingFinalView.Reset();
    HandoffEndpoint = State.Endpoint; HandoffSessionId = State.SessionId;
    // Each player's visible-event counter is a separate namespace. The next
    // viewer's metadata establishes its own minimum; never carry this counter.
    HandoffMinimumRevision = -1;
    const FString Target = Exact(State.ViewerPlayerId, TEXT("player-a")) ? TEXT("player-b") : TEXT("player-a");
    ++Generation;
    State = FLiveCoreState(); State.ViewerPlayerId.Reset();
    State.bHandoffPending = true; State.HandoffTargetPlayerId = Target;
    State.Status = TEXT("Private display cleared. Pass the computer to ") + Target + TEXT("; select Ready to show that player's state.");
    AdministratorToken.Reset(); PlayerToken.Reset(); CreatingGameId.Reset();
    ExpectedViewerPlayerId = Target;
    Changed(); return true;
}
void FLiveCoreSession::ContinuePlayerHandoff()
{
    check(IsInGameThread());
    if (bStopped || !State.bHandoffPending || State.bBusy || State.bUnknown || PendingCommand.IsSet() || ActiveRequest.IsValid()) { return; }
    // A local validation failure on Retry has no HTTP response of its own.
    State.LastHttpStatus = 0;
    OpenPlayerSession(HandoffEndpoint, HandoffSessionId, State.HandoffTargetPlayerId);
}
void FLiveCoreSession::OpenPlayerSession(const FString& Endpoint, const FString& SessionId, const FString& ViewerPlayerId)
{
    if (!KnownPlayer(ViewerPlayerId)) { Fail(TEXT("Unsupported player identity for a session read.")); return; }
    const TCHAR* Variable = Exact(ViewerPlayerId, TEXT("player-a")) ? TEXT("WH_CORE_PLAYER_TOKEN") : TEXT("WH_CORE_PLAYER_B_TOKEN");
    const FString Player = FPlatformMisc::GetEnvironmentVariable(Variable);
    if (!CredentialValid(Player))
    { Fail(FString(TEXT("Set ")) + Variable + TEXT(" for the approved development registry before opening a session. Its value is never logged.")); return; }
    // No administrator credential or catalog/start operation is needed for these reads.
    const bool bHandoff = State.bHandoffPending;
    PlayerToken = Player; AdministratorToken.Reset(); ExpectedViewerPlayerId = ViewerPlayerId;
    if (!bHandoff)
    {
        // FLiveCoreState defaults to A for creation. Reopen identifies the viewer only after metadata checks.
        State = FLiveCoreState(); State.ViewerPlayerId.Reset(); State.Endpoint = Endpoint;
        HandoffMinimumRevision = -1; VerifiedGameId.Reset();
    }
    PendingCommand.Reset(); CreatingGameId.Reset();
    State.Status = TEXT("Reading the existing session as ") + ExpectedViewerPlayerId + TEXT("…");
    FetchPlayerMetadata(SessionId);
}
void FLiveCoreSession::FetchPlayerMetadata(const FString& SessionId)
{
    State.LastHttpStatus = 0;
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    Request(TEXT("GET"), TEXT("/sessions/") + SessionId, ECredential::Player, FString(), false,
        [Weak, SessionId](int32 Status, const FString& Text)
        {
            if (const auto Self = Weak.Pin()) { Self->HandleExistingReply(Status, Text, SessionId); }
        });
}
void FLiveCoreSession::HandleExistingReply(int32 Status, const FString& Response, const FString& ExpectedSessionId)
{
    check(IsInGameThread()); State.LastHttpStatus = Status;
    if (Status != 200)
    {
        LiveCoreProtocol::FOutcome Received; FString Error;
        if (LiveCoreProtocol::ReadOutcome(Response, Status, FString(), FString(), 0, false, FString(), Received, Error,
            ExpectedViewerPlayerId, false, Profile) && Received.bError)
        { Fail(ErrorText(Status, Received.Code, Received.Message)); }
        else { Fail(ErrorText(Status, TEXT("session_read_failed"), TEXT("No usable authenticated session metadata was supplied."))); }
        return;
    }
    LiveCoreProtocol::FMetadata Metadata; FString Error;
    if (!LiveCoreProtocol::ReadExistingSession(Response, ExpectedSessionId, Metadata, Error, ExpectedViewerPlayerId, Profile)) { Fail(Error); return; }
    if (!VerifiedGameId.IsEmpty() && !Exact(VerifiedGameId, Metadata.GameId))
    { Fail(TEXT("Player metadata changed the verified game identity.")); return; }
    if ((bCompletedSession || PendingFinalView) && !Metadata.FinalResult.IsSet())
    { Fail(TEXT("Core did not confirm the completed game.")); return; }
    if (PendingFinalView)
    {
        auto Waiting = MoveTemp(PendingFinalView);
        if (!LiveCoreProtocol::BindFinalResult(Waiting->Candidate, Waiting->View, Metadata.FinalResult.GetValue(), Error))
        { Fail(Error); return; }
        bCompletedSession = true;
        PublishProjection(MoveTemp(Waiting->Candidate));
        return;
    }
    if (State.bHandoffPending)
    {
        if (Metadata.Revision < HandoffMinimumRevision) { Fail(TEXT("Handoff metadata regressed this target viewer's verified revision.")); return; }
        HandoffMinimumRevision = Metadata.Revision;
    }
    else
    {
        if (State.bHasSession && (!Exact(State.SessionId, Metadata.SessionId) || Metadata.Revision < State.SessionRevision))
        { Fail(TEXT("Player metadata changed the session or regressed this viewer's revision.")); return; }
        State.SessionId = Metadata.SessionId; State.SessionRevision = Metadata.Revision; State.bHasSession = true;
        State.ViewerPlayerId = ExpectedViewerPlayerId;
    }
    PendingFinalResult = MoveTemp(Metadata.FinalResult);
    bCompletedSession = PendingFinalResult.IsSet();
    VerifiedGameId = Metadata.GameId;
    State.Status = TEXT("Existing session verified. Reading the expected player's current projection…");
    // The projection attempt has no HTTP status of its own yet.
    State.LastHttpStatus = 0;
    // An active view can advance. A final view must match its exact checkpoint.
    FetchProjection();
}

void FLiveCoreSession::NewSession()
{
    check(IsInGameThread()); if (bStopped) { return; }
    if (State.bBusy || State.bUnknown || State.bHandoffPending) { return; }
    if (State.bHasSession) { Fail(TEXT("This client already owns an attached session. It will not silently replace or recreate it.")); return; }
    CreateAndStart(State.Endpoint);
}
void FLiveCoreSession::BeginCreation(const FString& Endpoint, ECreatePreset Preset)
{
    FString Valid, Error;
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error)) { Fail(Error); return; }
    // Publish the first change only once busy or stopped, so a callback cannot start a second create.
    State.Endpoint = Valid;
    const FString Admin = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_ADMIN_TOKEN"));
    const FString Player = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_CORE_PLAYER_TOKEN"));
    if (!CredentialValid(Admin) || !CredentialValid(Player))
    { Fail(TEXT("Set WH_CORE_ADMIN_TOKEN and WH_CORE_PLAYER_TOKEN for the approved development registry before starting the client. Values are never logged.")); return; }
    // Preserve exact credentials in memory for this session and any same-command reconciliation.
    AdministratorToken = Admin; PlayerToken = Player; ExpectedViewerPlayerId = TEXT("player-a");
    State = FLiveCoreState(); State.Endpoint = Valid; PendingCommand.Reset(); CreatingGameId.Reset(); VerifiedGameId.Reset();
    State.Status = TEXT("Checking the existing loopback Core service…");
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    Request(TEXT("GET"), TEXT("/rules-catalog"), ECredential::Administrator, FString(), false,
        [Weak, Preset](int32 Status, const FString& Text)
        {
            if (const auto Self = Weak.Pin())
            {
                if (Status != 200)
                {
                    LiveCoreProtocol::FOutcome Received; FString ParseError;
                    if (LiveCoreProtocol::ReadOutcome(Text, Status, FString(), FString(), 0, true, FString(), Received, ParseError,
                        Self->ExpectedViewerPlayerId, false, Self->Profile) && Received.bError)
                    { Self->Fail(ErrorText(Status, Received.Code, Received.Message)); }
                    else { Self->Fail(ErrorText(Status, TEXT("readiness_failed"), TEXT("No usable authenticated Core catalog response was supplied."))); }
                    return;
                }
                TSharedPtr<FJsonObject> Catalog; FString Error;
                if (!Parse(Text, Catalog, Error)) { Self->Fail(Error); return; }
                Self->PostCreation(Preset);
            }
        });
}
void FLiveCoreSession::Request(const FString& Verb, const FString& Path, ECredential Credential,
    const FString& Body, bool bMutation, FReadReply&& OnReply, bool bOptionalHistory)
{
    check(IsInGameThread()); if (bStopped || ActiveRequest.IsValid()) { return; }
    // Metadata and projection are separate reads. A dispatch failure on the
    // second must not report the HTTP status from the first.
    if (State.bHandoffPending || PendingFinalResult.IsSet()) { State.LastHttpStatus = 0; }
#if WITH_DEV_AUTOMATION_TESTS
    if (RequestAttemptForTests)
    {
        if (BlockedReplyForTests.IsSet()) { State.bBusy = true; BlockedReplyForTests.GetValue() = MoveTemp(OnReply); }
        RequestAttemptForTests(Verb, Path, bMutation, Credential == ECredential::Administrator);
        return;
    }
#endif
    const FString& Token = Credential == ECredential::Administrator ? AdministratorToken : PlayerToken;
    // An optional history read has a validated projection to publish even
    // when transport fails. Treat only this read as recoverable here.
    check(!bOptionalHistory || (!bMutation && Credential == ECredential::Player && Exact(Verb, TEXT("GET"))));
    if (!CredentialValid(Token))
    {
        if (bOptionalHistory) { OnReply(0, FString()); }
        else { Fail(TEXT("The required development credential is unavailable.")); }
        return;
    }
    auto Http = FHttpModule::Get().CreateRequest();
    Http->SetURL((State.bHandoffPending ? HandoffEndpoint : State.Endpoint) + Path); Http->SetVerb(Verb); Http->SetHeader(TEXT("Accept"), TEXT("application/json"));
    Http->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
    if (!Body.IsEmpty()) { Http->SetHeader(TEXT("Content-Type"), TEXT("application/json")); Http->SetContentAsString(Body); }
    LiveCoreProtocol::ConfigureTimeouts(*Http, bMutation, bOptionalHistory);
    Http->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
    const uint64 ExpectedGeneration = ++Generation;
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    FReadReply OnDispatchFailure;
    if (bOptionalHistory) { OnDispatchFailure = OnReply; }
    Http->OnProcessRequestComplete().BindLambda([Weak, ExpectedGeneration, bMutation, bOptionalHistory, OnReply = MoveTemp(OnReply)]
        (FHttpRequestPtr CompletedRequest, FHttpResponsePtr Response, bool bSucceeded) mutable
        {
            const auto Self = Weak.Pin();
            if (!Self.IsValid() || !Self->IsCurrentReply(ExpectedGeneration, CompletedRequest)) { return; }
            check(IsInGameThread()); Self->ActiveRequest.Reset(); Self->State.bBusy = false;
            Self->State.LastHttpStatus = Response.IsValid() ? Response->GetResponseCode() : 0;
            FString Text;
            if (!bSucceeded || !Response.IsValid() || !DecodeUtf8(Response->GetContent(), Text))
            {
                if (bOptionalHistory) { OnReply(Self->State.LastHttpStatus, FString()); return; }
                const FString Message = FString::Printf(TEXT("HTTP %d: no complete bounded UTF-8 response was received. Completion is not a rejection."), Self->State.LastHttpStatus);
                if (bMutation) { Self->MarkUnknown(Message, !Self->PendingCommand.IsSet()); } else { Self->Fail(Message); }
                return;
            }
            OnReply(Self->State.LastHttpStatus, Text);
        });
    ActiveRequest = Http; State.bBusy = true; Changed();
    if (bStopped || Generation != ExpectedGeneration) { return; }
#if WITH_DEV_AUTOMATION_TESTS
    if (RequestObserverForTests) { RequestObserverForTests(Verb, Path, bMutation, Credential == ECredential::Administrator); }
#endif
    if (!Http->ProcessRequest() && ActiveRequest == Http)
    {
        Http->OnProcessRequestComplete().Unbind(); ActiveRequest.Reset();
        if (bOptionalHistory) { OnDispatchFailure(0, FString()); return; }
        if (bMutation) { MarkUnknown(TEXT("Core submission could not complete. Its outcome is UNKNOWN."), !PendingCommand.IsSet()); }
        else { Fail(TEXT("Could not send the Core HTTP request. Check the loopback service.")); }
    }
}
bool FLiveCoreSession::IsCurrentReply(uint64 ExpectedGeneration, const TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>& Request) const
{
    return !bStopped && Request.IsValid() && Generation == ExpectedGeneration && ActiveRequest == Request;
}
void FLiveCoreSession::PostCreation(ECreatePreset Preset)
{
    TSharedPtr<FJsonObject> Payload; FString Error;
    const bool bWarlords = Preset == ECreatePreset::TwoWarlords;
    const bool bLoaded = bWarlords
        ? LiveCoreRuntimeData::ReadWarlordSessionCreate(LiveCoreRuntimeData::WarlordSessionCreatePath(), Payload, Error)
        : LiveCoreRuntimeData::ReadCanonicalSessionCreate(LiveCoreRuntimeData::CanonicalSessionCreatePath(), Payload, Error);
    if (!bLoaded) { Fail(Error); return; }
    CreatingGameId = TEXT("unreal-live-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Object(Payload, TEXT("config"))->SetStringField(TEXT("game_id"), CreatingGameId);
    State.Status = bWarlords ? TEXT("Creating Two Warlords…") : TEXT("Creating one canonical development session…");
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    Request(TEXT("POST"), TEXT("/sessions"), ECredential::Administrator, Json(Payload.ToSharedRef()), true,
        [Weak](int32 Status, const FString& Response)
        {
            if (const auto Self = Weak.Pin())
            {
                Self->HandleCreateReply(Status, Response);
            }
        });
}
void FLiveCoreSession::HandleCreateReply(int32 Status, const FString& Response)
{
    check(IsInGameThread());
    State.LastHttpStatus = Status;
    LiveCoreProtocol::FMetadata Metadata; FString Error;
    if (Status != 201)
    {
        LiveCoreProtocol::FOutcome Received;
        if (LiveCoreProtocol::ReadOutcome(Response, Status, FString(), FString(), 0, true, FString(), Received, Error,
            ExpectedViewerPlayerId, false, Profile) && Received.bError)
        { MarkUnknown(ErrorText(Status, Received.Code, Received.Message), true); }
        else { MarkUnknown(ErrorText(Status, TEXT("creation_unknown"), TEXT("Session creation has no retry identity.")), true); }
        return;
    }
    if (!LiveCoreProtocol::ReadCreatedSession(Response, Metadata, Error, Profile) || !Exact(Metadata.GameId, CreatingGameId))
    { MarkUnknown(Error.IsEmpty() ? TEXT("Created game identity does not match the submitted configuration.") : Error, true); return; }
    VerifiedGameId = Metadata.GameId;
    State.SessionId = Metadata.SessionId; State.SessionRevision = Metadata.Revision; State.bHasSession = true;
    FPendingCommand Command; Command.Id = TEXT("unreal-start-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.Body = LiveCoreProtocol::MakeStartCommand(Metadata.SessionId, Command.Id); Command.Operation = TEXT("start_session");
    Command.ExpectedRevision = 0; Command.Credential = ECredential::Administrator;
    PendingCommand = MoveTemp(Command); SendPendingCommand();
}
FString FLiveCoreState::PlayerHeader() const
{
    if (!bHasSession || bHandoffPending || !KnownPlayer(ViewerPlayerId)) { return TEXT("LOCAL PLAY"); }
    const TCHAR* Viewer = Exact(ViewerPlayerId, TEXT("player-a")) ? TEXT("PLAYER A") : TEXT("PLAYER B");
    if (!BattleTurn || bBusy || bUnknown || bCanReconcile || bDisplayDeclineSnapshot || FinalResult || !BoardBoundsInches.bIsValid ||
        SessionId.IsEmpty() || !Exact(SessionId, BattleTurn->SessionId) || !Exact(ViewerPlayerId, BattleTurn->ViewerId) ||
        ProjectionRevision < 0 || ProjectionRevision != SessionRevision || ProjectionRevision != BattleTurn->Revision ||
        ProjectionVersion != BattleTurn->ProjectionVersion || DecisionPresentation != BattleTurn->Presentation ||
        !Exact(RequestId, BattleTurn->RequestId) || !Exact(RequestType, BattleTurn->RequestType) ||
        !Exact(Phase, BattleTurn->Phase))
    { return Viewer; }
    return FString::Printf(TEXT("%s   /   R%d   /   TURN %s   /   ACT %s"), Viewer, BattleTurn->Round,
        Exact(BattleTurn->TurnPlayerId, TEXT("player-a")) ? TEXT("A") : TEXT("B"),
        Exact(BattleTurn->ActorId, TEXT("player-a")) ? TEXT("A") : TEXT("B"));
}

TOptional<FLiveCoreActionPrompt> FLiveCoreState::SetupPrompt(bool bCanHandOff, bool bSuggestZones) const
{
    if (!bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || !KnownPlayer(ViewerPlayerId) ||
        ProjectionRevision < 0 || ProjectionRevision != SessionRevision) { return {}; }
    if (DecisionPresentation == ELiveCoreDecisionPresentation::Hidden ||
        DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor)
    {
        if (!bCanHandOff) { return {}; }
        return FLiveCoreActionPrompt{TEXT("Waiting for a decision"),
            TEXT("Choose Hand off to hide this view. Pass the controls, then let the next player choose Ready.")};
    }
    if (DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && Deployment &&
        Deployment->Action == ELiveCoreGroundAction::Deployment && bSuggestZones)
    {
        return FLiveCoreActionPrompt{TEXT("Place models"),
            TEXT("Session > Show zones outlines deployment areas. Return to Action. Type inches or use Pick X/Y on the board (Z 0). Set facing in degrees, then review and confirm.")};
    }
    if (DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || RequestId.IsEmpty() ||
        Options.IsEmpty()) { return {}; }
    const auto Offers = [this](const TCHAR* Id)
    {
        return Options.ContainsByPredicate([Id](const FLiveCoreOption& Item) { return Item.bAvailable && Exact(Item.Id, Id); });
    };
    if (Exact(RequestType, TEXT("select_secondary_missions")) && Exact(Phase, TEXT("setup / select_secondary_missions")))
    {
        const bool bFixed = Options.ContainsByPredicate([](const FLiveCoreOption& Item)
        { return Item.bAvailable && Item.Id.StartsWith(TEXT("fixed:"), ESearchCase::CaseSensitive); });
        return FLiveCoreActionPrompt{TEXT("Choose secondary missions"), bFixed && Offers(TEXT("tactical"))
            ? TEXT("Choose a Fixed pair or Tactical missions. Submit now locks in your choice.")
            : TEXT("Submit now selects your missions immediately.")};
    }
    if (Exact(RequestType, TEXT("select_reserve_declaration")) && Exact(Phase, TEXT("setup / declare_battle_formations")))
    {
        return FLiveCoreActionPrompt{TEXT("Declare reserves"), Offers(TEXT("complete_reserve_declarations"))
            ? TEXT("Submit one declaration at a time. Choose Complete Reserve Declarations when finished.")
            : TEXT("Submit now sends the selected reserve declaration.")};
    }
    if (Exact(RequestType, TEXT("select_deployment_unit")) && Exact(Phase, TEXT("setup / deploy_armies")))
    {
        return FLiveCoreActionPrompt{TEXT("Choose a unit to deploy"), bSuggestZones
            ? TEXT("Use Session > Show zones, then return to Action. Submit now selects the unit before placement.")
            : TEXT("Submit now selects the unit. Review its positions before confirming placement.")};
    }
    if (Exact(RequestType, TEXT("select_redeploy_unit")) && Exact(Phase, TEXT("setup / redeploy_units")))
    {
        return FLiveCoreActionPrompt{TEXT("Redeploy units"), Offers(TEXT("complete_redeploys"))
            ? TEXT("Select a unit or choose Complete Redeploys to finish. Submit now sends your choice.")
            : TEXT("Submit now sends the chosen redeployment option.")};
    }
    if (Exact(RequestType, TEXT("select_prebattle_action")) && Exact(Phase, TEXT("setup / resolve_prebattle_actions")))
    {
        return FLiveCoreActionPrompt{TEXT("Choose a pre-battle action"), Offers(TEXT("complete_prebattle_actions"))
            ? TEXT("Select an action or choose Complete Pre-battle Actions to finish. Submit now sends your choice.")
            : TEXT("Submit now sends the chosen pre-battle action.")};
    }
    return {};
}

FString FLiveCoreState::ReserveMovementSummary() const
{
    if (!bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || !Exact(ViewerPlayerId, TEXT("player-a")) ||
        !Exact(Phase, TEXT("battle / movement")) || !Exact(RequestType, TEXT("select_movement_action")) ||
        (Options.Num() != 1 && Options.Num() != 2)) { return {}; }
    const int32 Stay = Options.IndexOfByPredicate([](const FLiveCoreOption& Item)
        { return Exact(Item.Id, TEXT("remain_stationary")); });
    if (Stay == INDEX_NONE || !Options[Stay].bAvailable || !Options[Stay].ReserveMovement ||
        !Exact(Options[Stay].Label, TEXT("Remain Stationary"))) { return {}; }
    const auto& Reserve = *Options[Stay].ReserveMovement;
    if (Reserve.IngressIndex != (Options.Num() == 2 ? 1 - Stay : INDEX_NONE)) { return {}; }
    if (Reserve.IngressIndex != INDEX_NONE)
    {
        const auto& Other = Options[Reserve.IngressIndex];
        if (!Other.bAvailable || !Exact(Other.Id, TEXT("ingress")) || !Exact(Other.Label, TEXT("Ingress"))) { return {}; }
    }
    if (SessionId.IsEmpty() || !Exact(Reserve.SessionId, SessionId) || !Exact(Reserve.RequestId, RequestId) ||
        Reserve.Revision != ProjectionRevision || ProjectionRevision != SessionRevision ||
        Reserve.ProjectionVersion != ProjectionVersion || Reserve.ModelCount <= 0 ||
        !(Exact(Reserve.ReserveKind, TEXT("strategic_reserves")) || Exact(Reserve.ReserveKind, TEXT("deep_strike")))) { return {}; }

    return FString::Printf(TEXT("%s\n%s\n%s   /   %d model%s\nRemain Stationary leaves this unit off-board."),
        *Reserve.UnitName, *Reserve.UnitId, Exact(Reserve.ReserveKind, TEXT("deep_strike")) ? TEXT("Deep Strike") : TEXT("Strategic Reserves"),
        Reserve.ModelCount, Reserve.ModelCount == 1 ? TEXT("") : TEXT("s"));
}

const FLiveCoreBlessings* FLiveCoreState::CurrentBlessings() const
{
    if (!Blessings || !bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || !Exact(Phase, TEXT("battle / command")) ||
        !Exact(RequestType, LiveCoreProtocol::Blessings::Type) || !Exact(ViewerPlayerId, Blessings->ViewerId) ||
        !Exact(RequestId, Blessings->RequestId) || !Exact(SessionId, Blessings->SessionId) ||
        ProjectionRevision != SessionRevision || ProjectionRevision != Blessings->Revision ||
        ProjectionVersion != Blessings->ProjectionVersion || Options.Num() != Blessings->Choices.Num()) { return nullptr; }
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto& Choice = Blessings->Choices[I];
        if (!Options[I].bAvailable || !Exact(Options[I].Id, Choice.Id) || !Exact(Options[I].Label, Choice.Label)) { return nullptr; }
    }
    return Blessings.Get();
}

const FLiveCorePunishment* FLiveCoreState::CurrentPunishment() const
{
    if (!Punishment || !bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        CoteriePledge || FinalResult || DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !Exact(Phase, TEXT("battle / command")) || !Exact(RequestType, LiveCoreProtocol::Punishment::Type) ||
        !Exact(ViewerPlayerId, TEXT("player-a")) || !Exact(ViewerPlayerId, Punishment->ViewerId) ||
        !Exact(RequestId, Punishment->RequestId) || !Exact(SessionId, Punishment->SessionId) ||
        SessionRevision < 0 || SessionRevision >= E01::MaximumExactRevision || SessionRevision != ProjectionRevision ||
        ProjectionRevision != Punishment->Revision || !ProjectionVersion || ProjectionVersion != Punishment->ProjectionVersion ||
        Options.Num() != 1 || !Options[0].bAvailable || !Options[0].bRequiresPunishment ||
        !Exact(Options[0].Id, Punishment->OptionId) || !Exact(Options[0].Label, TEXT("Select ") + Punishment->TargetId) ||
        !LiveCoreProtocol::Punishment::MatchesBoard(*this, *Punishment)) { return nullptr; }
    return Punishment.Get();
}

const FLiveCoreAbilityModes* FLiveCoreState::CurrentAbilityModes() const
{
    if (!AbilityModes || !bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        Punishment || CoteriePledge || FinalResult || DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !Exact(Phase, TEXT("battle / command")) || !Exact(RequestType, LiveCoreProtocol::CommandModes::Type) ||
        !Exact(ViewerPlayerId, AbilityModes->ViewerId) || !Exact(SessionId, AbilityModes->SessionId) ||
        !Exact(RequestId, AbilityModes->RequestId) || SessionRevision < 0 || SessionRevision >= E01::MaximumExactRevision ||
        SessionRevision != ProjectionRevision || ProjectionRevision != AbilityModes->Revision ||
        !ProjectionVersion || ProjectionVersion != AbilityModes->ProjectionVersion ||
        Options.Num() < 2 || Options.Num() != AbilityModes->Choices.Num()) { return nullptr; }
    if (AbilityModes->bPlaced && !Models.ContainsByPredicate([&](const auto& Model)
    {
        return Exact(Model.Id, AbilityModes->ModelId) && Exact(Model.OwnerPlayerId, ViewerPlayerId) &&
            Exact(Model.PlacedUnitId, AbilityModes->PlacedUnitId);
    })) { return nullptr; }
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto& Row = AbilityModes->Choices[I];
        if (!Options[I].bAvailable || !Options[I].bRequiresAbilityModes || !Exact(Options[I].Id, Row.Id) ||
            !Exact(Options[I].Label, Row.Label)) { return nullptr; }
    }
    return AbilityModes.Get();
}

const FLiveCoreUnshakeable* FLiveCoreState::CurrentUnshakeable() const
{
    namespace Window = LiveCoreProtocol::Unshakeable;
    if (!Unshakeable || OtherUnshakeable || !Unshakeable->OtherOptionIds.IsEmpty() ||
        !BattleTurn || BattleTurn->Round != 1 || !Exact(ViewerPlayerId, TEXT("player-a")) ||
        !Exact(BattleTurn->TurnPlayerId, ViewerPlayerId) || !Exact(BattleTurn->ActorId, ViewerPlayerId) ||
        BattleTurn->ProjectionVersion != ProjectionVersion || BattleTurn->Revision != ProjectionRevision ||
        !Exact(BattleTurn->SessionId, SessionId) || !Exact(BattleTurn->RequestId, RequestId) ||
        !bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        Punishment || AbilityModes || CoteriePledge || FinalResult || DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !Exact(Phase, TEXT("battle / command")) || !Exact(RequestType, TEXT("use_stratagem")) ||
        !Exact(ViewerPlayerId, Unshakeable->ViewerId) || !Exact(SessionId, Unshakeable->SessionId) ||
        !Exact(RequestId, Unshakeable->RequestId) || SessionRevision < 0 || SessionRevision >= E01::MaximumExactRevision ||
        SessionRevision != ProjectionRevision || ProjectionRevision != Unshakeable->Revision ||
        !ProjectionVersion || ProjectionVersion != Unshakeable->ProjectionVersion ||
        Options.Num() != 2 || !Options.IsValidIndex(Unshakeable->UseIndex) || Unshakeable->Cost != 1 ||
        !Window::MatchesUnit(*this, *Unshakeable)) { return nullptr; }
    const auto& Use = Options[Unshakeable->UseIndex];
    const auto& Decline = Options[1 - Unshakeable->UseIndex];
    if (!Use.bRequiresUnshakeable || !Decline.bRequiresUnshakeable || !Use.bAvailable || !Decline.bAvailable ||
        !Exact(Use.Id, Unshakeable->UseId) || !Exact(Use.Id, FString(Window::Prefix) + Unshakeable->TargetId) ||
        !Exact(Use.Label, Window::Name) || !Exact(Decline.Id, Unshakeable->DeclineId) ||
        !Exact(Decline.Id, Window::Decline) || !Exact(Decline.Label, Window::DeclineLabel)) { return nullptr; }
    return Unshakeable.Get();
}

const FLiveCoreHeroicCharge* FLiveCoreState::CurrentHeroicCharge() const
{
    if (!HeroicCharge || !bHasSession || bBusy || bUnknown || bCanReconcile || bHandoffPending || bDisplayDeclineSnapshot ||
        HeroicIntervention || FinalResult || DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !Exact(Phase, TEXT("battle / charge")) || !Exact(RequestType, TEXT("select_charging_unit")) ||
        !Exact(ViewerPlayerId, TEXT("player-a")) || !Exact(HeroicCharge->ViewerId, ViewerPlayerId) ||
        !Exact(SessionId, HeroicCharge->SessionId) || !Exact(RequestId, HeroicCharge->RequestId) ||
        SessionRevision < 0 || SessionRevision >= E01::MaximumExactRevision || SessionRevision != ProjectionRevision ||
        ProjectionRevision != HeroicCharge->Revision || !ProjectionVersion || ProjectionVersion != HeroicCharge->ProjectionVersion ||
        !BattleTurn || !Exact(BattleTurn->TurnPlayerId, TEXT("player-b")) || !Exact(BattleTurn->ActorId, ViewerPlayerId) ||
        !Exact(BattleTurn->ViewerId, ViewerPlayerId) || BattleTurn->Presentation != DecisionPresentation ||
        !Exact(BattleTurn->RequestType, RequestType) || !Exact(BattleTurn->Phase, Phase) ||
        BattleTurn->Round != 1 || BattleTurn->ProjectionVersion != ProjectionVersion || BattleTurn->Revision != ProjectionRevision ||
        !Exact(BattleTurn->RequestId, RequestId) || !Exact(BattleTurn->SessionId, SessionId) ||
        !PublicPoints || PublicPoints->CommandA != 0 || PublicPoints->CommandB != 2 ||
        PublicPoints->Revision != ProjectionRevision || PublicPoints->ProjectionVersion != ProjectionVersion ||
        !Exact(PublicPoints->SessionId, SessionId) || !Exact(PublicPoints->ViewerPlayerId, ViewerPlayerId) ||
        Options.Num() != 1 || Models.Num() != 3 || UnplacedModelCount) { return nullptr; }
    const auto& Item = Options[0];
    if (!Item.bAvailable || !Item.bRequiresHeroicCharge || !Exact(Item.Id, HeroicCharge->UnitId) ||
        !Exact(Item.Label, HeroicCharge->Label) || !Item.OfferedUnit || Item.OfferedUnit->ModelIds.Num() != 1 ||
        Item.OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield ||
        !Exact(Item.OfferedUnit->ModelIds[0], HeroicCharge->ModelId)) { return nullptr; }
    bool bHero = false, bEnemy = false, bLord = false;
    for (const auto& Model : Models)
    {
        const bool bOwn = Exact(Model.Id, HeroicCharge->ModelId);
        const bool bTarget = Exact(Model.Id, HeroicCharge->TargetModelId);
        if (bOwn != Exact(Model.PlacedUnitId, HeroicCharge->UnitId) || bTarget != Exact(Model.PlacedUnitId, HeroicCharge->TargetId) ||
            !Exact(Model.OwnerPlayerId, bTarget ? TEXT("player-b") : TEXT("player-a")) || Model.PlacedUnitId.IsEmpty() ||
            !Model.Wounds || Model.Wounds->Starting != (bOwn ? 5 : 24) || Model.Wounds->Remaining != Model.Wounds->Starting)
        { return nullptr; }
        if (bOwn) { bHero = true; }
        else if (bTarget) { bEnemy = true; }
        else { bLord = true; }
    }
    return bHero && bEnemy && bLord ? HeroicCharge.Get() : nullptr;
}

bool FLiveCoreState::HasAvailableOption(const FString& OptionId) const
{
    return !RequestId.IsEmpty() && Options.ContainsByPredicate([&](const FLiveCoreOption& Option)
    {
        return Option.bAvailable && Exact(Option.Id, OptionId) &&
            (!(Cleanse || Option.bRequiresCleanse) || LiveCoreProtocol::Cleanse::Current(*this)) &&
            (!(HasScoutGroups(*this) || Option.bRequiresScoutGroup) || CurrentScoutGroups(*this)) &&
            (!(AbilityModes || Option.bRequiresAbilityModes) || CurrentAbilityModes()) &&
            (!(HeroicCharge || Option.bRequiresHeroicCharge) || CurrentHeroicCharge()) &&
            (!(Unshakeable || Option.bRequiresUnshakeable) || CurrentUnshakeable());
    });
}

FString FLiveCoreState::FiniteOptionLabel(int32 Index) const
{
    if (!Options.IsValidIndex(Index)) { return {}; }
    if (Cleanse || Options[Index].bRequiresCleanse)
    {
        if (!LiveCoreProtocol::Cleanse::Current(*this)) { return {}; }
        return Index == 0 ? TEXT("Continue to shooting\nSkip Cleanse") :
            TEXT("Start Cleanse\nCORE Intercessor-like Infantry\nExpansion Objective 1");
    }
    if (HasScoutGroups(*this) || Options[Index].bRequiresScoutGroup)
    { return CurrentScoutGroups(*this) ? Options[Index].Label : FString(); }
    if (HeroicCharge || Options[Index].bRequiresHeroicCharge)
    { return CurrentHeroicCharge() ? Options[Index].Label : FString(); }
    if (Unshakeable || Options[Index].bRequiresUnshakeable)
    {
        const auto* Offer = CurrentUnshakeable();
        if (!Offer) { return {}; }
        return Index == Offer->UseIndex ? FString::Printf(TEXT("Use (%d CP)"), Offer->Cost) : FString(TEXT("Decline (free)"));
    }
    if (AbilityModes || Options[Index].bRequiresAbilityModes)
    { return CurrentAbilityModes() ? Options[Index].Label : FString(); }
    if (Punishment || Options[Index].bRequiresPunishment)
    { return CurrentPunishment() ? Options[Index].Label : FString(); }
    if (Options[Index].bRequiresFightPair || (FightStart && !FightStart->SecondSelectId.IsEmpty()))
    {
        const auto& Item = Options[Index];
        if (!Item.bRequiresFightPair || !Item.bAvailable || !FightStart || Options.Num() != 3 ||
            FightStart->Modifier != -1 || !MatchesTerrorIds(*FightStart) ||
            FightStart->TargetId.Compare(FightStart->SecondTargetId, ESearchCase::CaseSensitive) >= 0) { return {}; }
        if ((Exact(Item.Id, FightStart->SelectId) && Exact(Item.Label, TEXT("Select ") + FightStart->TargetId)) ||
            (Exact(Item.Id, FightStart->SecondSelectId) && Exact(Item.Label, TEXT("Select ") + FightStart->SecondTargetId)) ||
            (Exact(Item.Id, FightStart->DeclineId) && Exact(Item.Label, TEXT("Do not use this ability")))) { return Item.Label; }
        return {};
    }
    if (Options[Index].bRequiresImpactPair && (!Impact || Impact->SecondTargetId.IsEmpty())) { return {}; }
    if (Impact && !Impact->SecondTargetId.IsEmpty())
    {
        const auto& Offer = Impact.GetValue();
        const auto& Item = Options[Index];
        if (Options.Num() != 3 || !Item.bRequiresImpactPair || !Item.bAvailable || Offer.Cost != 1 ||
            Offer.TargetId.Compare(Offer.SecondTargetId, ESearchCase::CaseSensitive) >= 0 ||
            !Exact(Offer.OptionId, ImpactOptionId(Offer.UnitId, Offer.TargetId, Offer.ModelId)) ||
            !Exact(Offer.SecondOptionId, ImpactOptionId(Offer.UnitId, Offer.SecondTargetId, Offer.ModelId))) { return {}; }
        if (Exact(Item.Id, TEXT("decline_stratagem_window")) && Exact(Item.Label, TEXT("Decline Stratagem Window")))
        { return TEXT("Decline (free)"); }
        if (!Exact(Item.Label, TEXT("Crushing Impact"))) { return {}; }
        if (Exact(Item.Id, Offer.OptionId)) { return TEXT("Enemy 1 (1 CP)"); }
        if (Exact(Item.Id, Offer.SecondOptionId)) { return TEXT("Enemy 2 (1 CP)"); }
        return {};
    }
    if (ChargeTarget && !ChargeTarget->BothOptionId.IsEmpty())
    {
        const auto& Offer = ChargeTarget.GetValue();
        const auto& Item = Options[Index];
        if (Options.Num() != 4 || !Exact(Offer.OptionId, TEXT("charge-targets:0000")) ||
            !Exact(Offer.SecondOptionId, TEXT("charge-targets:0001")) ||
            !Exact(Offer.BothOptionId, TEXT("charge-targets:0002"))) { return {}; }
        if (Exact(Item.Id, Offer.OptionId) && Exact(Item.Label, Offer.TargetId)) { return TEXT("Target 1 only"); }
        if (Exact(Item.Id, Offer.SecondOptionId) && Exact(Item.Label, Offer.SecondTargetId)) { return TEXT("Target 2 only"); }
        if (Exact(Item.Id, Offer.BothOptionId) && Exact(Item.Label, Offer.TargetId + TEXT(", ") + Offer.SecondTargetId))
        { return TEXT("Both targets"); }
        if (Exact(Item.Id, TEXT("decline_charge_targets")) && Exact(Item.Label, TEXT("Do not make a Charge move")))
        { return TEXT("Decline Charge Move"); }
        return {};
    }
    if (NewOrders || MissionReplacement)
    {
        if (NewOrders && MissionReplacement) { return {}; }
        if (NewOrders && !LiveCoreProtocol::Orders::MatchesHand(*this, *NewOrders)) { return {}; }
        if (MissionReplacement && !LiveCoreProtocol::MatchesHand(*this, *MissionReplacement,
            LiveCoreProtocol::MissionReplacement::Prefix, LiveCoreProtocol::MissionReplacement::Decline)) { return {}; }
        const auto& Title = NewOrders ? NewOrders->Titles[Index] : MissionReplacement->Titles[Index];
        if (Title.IsEmpty())
        {
            if (TacticalCards.Num() == 2) { return TEXT("Keep both missions"); }
            return TacticalCards.Num() == 1 ? TEXT("Keep mission") : TEXT("Keep all missions");
        }
        return FString::Printf(TEXT("Replace %s (1 CP)"), *Title);
    }
    if (TacticalDraw)
    {
        if (Index != 0 || !Exact(Options[Index].Id, TEXT("draw"))) { return {}; }
        return FString::Printf(TEXT("Draw %d Tactical mission%s"), TacticalDraw->Count, TacticalDraw->Count == 1 ? TEXT("") : TEXT("s"));
    }
    const bool bDefence = ScoutArmour.IsSet() || (ScoutAllocation && ScoutAllocation->bInPhase);
    if (Options[Index].bRequiresScoutDefence != bDefence ||
        (bDefence && (OverwatchArmour || ScoutAttackRoll || (ScoutAllocation && ScoutArmour)))) { return {}; }
    if (ScoutAllocation)
    {
        if (!ScoutAllocation->Labels.IsValidIndex(Index) || !ScoutAllocation->ModelIds.IsValidIndex(Index) ||
            !Exact(ScoutAllocation->ModelIds[Index], Options[Index].Id)) { return {}; }
        return ScoutAllocation->Labels[Index];
    }
    if (OverwatchArmour || ScoutAttackRoll || ScoutArmour)
    {
        const auto& Roll = ScoutArmour ? ScoutArmour.GetValue() :
            ScoutAttackRoll ? ScoutAttackRoll.GetValue() : OverwatchArmour.GetValue();
        if (Exact(Options[Index].Id, Roll.DeclineId)) { return TEXT("Keep die"); }
        if (Exact(Options[Index].Id, Roll.RerollId))
        { return FString::Printf(TEXT("Command Re-roll (%d CP)"), Roll.Cost); }
        return {};
    }
    if (BattleFocus && !BattleFocus->bPathPending)
    {
        if (Exact(Options[Index].Id, ShadowsHook)) { return TEXT("Flitting Shadows"); }
        if (Exact(Options[Index].Id, SwiftHook)) { return TEXT("Swift as the Wind"); }
        if (Exact(Options[Index].Id, DeclineMoveGrant)) { return TEXT("Decline Battle Focus"); }
    }
    if (FuryReaction.IsSet())
    {
        if (FuryReaction->DistanceInches > 0)
        { return Exact(Options[Index].Id, TEXT("decline_triggered_movement")) ? TEXT("Decline Surge") : TEXT("Choose target"); }
        return Exact(Options[Index].Id, TEXT("decline_stratagem_window")) ? TEXT("Decline stratagem") : TEXT("Goaded to Fury");
    }
    if (RangerReaction.IsSet() && !RangerReaction->bPathPending)
    { return Exact(Options[Index].Id, RangerDecline) ? TEXT("Decline reaction") : TEXT("Choose Rangers"); }
    if (bEndTurnScoring && Options.Num() == 2)
    { return Index == 0 ? TEXT("Outmanoeuvre first") : TEXT("Bring It Down first"); }
    if (Exact(RequestType, TEXT("select_shooting_unit")))
    {
        const auto& Item = Options[Index];
        if (!Item.bAvailable) { return TEXT("Cannot verify which units would skip Shooting."); }
        const auto& Skipped = Item.SkippedShootingUnitIds;
        if (!Skipped.IsEmpty())
        {
            return FString::Printf(TEXT("End Shooting and skip %d unit%s\n%s"), Skipped.Num(),
                Skipped.Num() == 1 ? TEXT("") : TEXT("s"), *FString::Join(Skipped, TEXT("\n")));
        }
        if (Item.bShowShootingUnitId) { return Item.Label + TEXT("\n") + Item.Id; }
    }
    if (const auto* Offer = CurrentBlessings()) { return Offer->Choices[Index].WithDice; }
    const auto& Option = Options[Index];
    if (DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && Option.ReserveFigures &&
        Exact(RequestType, TEXT("select_reserve_declaration")) && !bHandoffPending && !bBusy && !bUnknown && !bCanReconcile &&
        ProjectionRevision == SessionRevision && Exact(Option.ReserveFigures->ViewerId, ViewerPlayerId) &&
        Exact(Option.ReserveFigures->RequestId, RequestId) && Exact(Option.ReserveFigures->OptionId, Option.Id))
    {
        const auto& Figures = Option.ReserveFigures.GetValue();
        return FString::Printf(TEXT("%s\nStrategic Reserves   +%lld pts\n%lld now   /   %lld of %lld pts after"),
            *Option.Label, static_cast<long long>(Figures.Contribution), static_cast<long long>(Figures.Current),
            static_cast<long long>(Figures.After), static_cast<long long>(Figures.Limit));
    }
    if (DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && Exact(RequestType, TEXT("select_secondary_missions")))
    {
        FString Pair = Option.Id, First, Second;
        if (Pair.RemoveFromStart(TEXT("fixed:"), ESearchCase::CaseSensitive) &&
            Pair.Split(TEXT(":"), &First, &Second) && Exact(Option.Label, TEXT("Fixed ") + First + TEXT(" ") + Second))
        {
            const FString A = LiveCoreProtocol::TacticalTitle(First.Replace(TEXT("_"), TEXT("-")));
            const FString B = LiveCoreProtocol::TacticalTitle(Second.Replace(TEXT("_"), TEXT("-")));
            if (!A.IsEmpty() && !B.IsEmpty()) { return TEXT("Fixed   /   ") + A + TEXT(" and ") + B; }
        }
    }
    return Option.Label;
}

void FLiveCoreSession::SelectOfferedOption(const FString& OptionId)
{
    check(IsInGameThread());
    if (bStopped || bCompletedSession || State.bBusy || State.bUnknown || !State.bHasSession || PendingCommand.IsSet()) { return; }
    if (State.HeroicCharge || State.Options.ContainsByPredicate([](const auto& Item) { return Item.bRequiresHeroicCharge; }))
    { return; }
    // Both the free and paid IDs require an explicit review of this delivery.
    if (State.OtherUnshakeable && (Profile != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::Unshakeable::CanSubmitOther(State, ExpectedViewerPlayerId, VerifiedGameId))) { return; }
    if (State.Unshakeable || (!State.OtherUnshakeable && Profile == LiveCoreProtocol::ECoreProfile::Core494 &&
        State.Options.ContainsByPredicate(LiveCoreProtocol::Unshakeable::IdentifiesChoice))) { return; }
    const bool bScoutGroups = HasScoutGroups(State) ||
        State.Options.ContainsByPredicate([](const auto& Item) { return Item.bRequiresScoutGroup; });
    if (bScoutGroups && !CurrentScoutGroups(State)) { return; }
    const bool bCleanse = State.Cleanse || State.Options.ContainsByPredicate([](const auto& Item) { return Item.bRequiresCleanse; });
    if (bCleanse && (Profile != LiveCoreProtocol::ECoreProfile::Core494 || !LiveCoreProtocol::Cleanse::Current(State) ||
        !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId) || !Exact(VerifiedGameId, State.Cleanse->GameId))) { return; }
    if (!State.HasAvailableOption(OptionId))
    { Fail(TEXT("Only an option from the current authenticated player's offered request may be submitted.")); return; }
    if (State.SessionRevision < 0 || State.SessionRevision >= E01::MaximumExactRevision) { Fail(TEXT("Session revision cannot be represented safely.")); return; }
    FPendingCommand Command; Command.Id = TEXT("unreal-choice-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision; Command.Operation = TEXT("submit_finite_decision");
    Command.Body = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, Command.Id, State.SessionRevision, State.RequestId, OptionId);
    Command.bCleanse = bCleanse;
    if (State.AbilityModes || State.Options.ContainsByPredicate([](const auto& Item) { return Item.bRequiresAbilityModes; }))
    {
        const auto* Offer = State.CurrentAbilityModes();
        if (!Offer || Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Offer->GameId) || !Exact(ExpectedViewerPlayerId, Offer->ViewerId)) { return; }
        Command.bAbilityModes = true;
    }
    if (State.Punishment || State.Options.ContainsByPredicate([](const auto& Item) { return Item.bRequiresPunishment; }))
    {
        const auto* Offer = State.CurrentPunishment();
        if (!Offer || Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Offer->GameId) || !Exact(ExpectedViewerPlayerId, Offer->ViewerId) ||
            !Exact(OptionId, Offer->OptionId)) { return; }
        Command.bPunishment = true;
    }
    if (State.MissionReplacement || (Profile == LiveCoreProtocol::ECoreProfile::Core494 &&
        Exact(State.RequestType, LiveCoreProtocol::MissionReplacement::Type)))
    {
        if (!State.MissionReplacement || State.NewOrders || Profile != LiveCoreProtocol::ECoreProfile::Core494 ||
            !Exact(State.RequestType, LiveCoreProtocol::MissionReplacement::Type) || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, State.MissionReplacement->GameId) || !Exact(State.RequestId, State.MissionReplacement->RequestId) ||
            State.SessionRevision != State.ProjectionRevision || State.MissionReplacement->Revision != State.ProjectionRevision ||
            !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId) || !Exact(State.MissionReplacement->Viewer, State.ViewerPlayerId) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile || !LiveCoreProtocol::MatchesHand(State, *State.MissionReplacement,
                LiveCoreProtocol::MissionReplacement::Prefix, LiveCoreProtocol::MissionReplacement::Decline)) { return; }
        Command.bMissionReplacement = true;
    }
    if (State.NewOrders || (Profile == LiveCoreProtocol::ECoreProfile::Core494 &&
        State.Options.ContainsByPredicate([](const FLiveCoreOption& Item)
        { return Item.Id.StartsWith(LiveCoreProtocol::Orders::Prefix, ESearchCase::CaseSensitive); })))
    {
        if (!State.NewOrders || Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(State.RequestType, TEXT("use_stratagem")) ||
            !Exact(VerifiedGameId, State.NewOrders->GameId) || !Exact(State.RequestId, State.NewOrders->RequestId) ||
            State.SessionRevision != State.ProjectionRevision || State.NewOrders->Revision != State.ProjectionRevision ||
            !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId) || !Exact(State.NewOrders->Viewer, State.ViewerPlayerId) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile || !LiveCoreProtocol::Orders::MatchesHand(State, *State.NewOrders)) { return; }
        Command.bNewOrders = true;
    }
    if (State.TacticalDraw || (Profile == LiveCoreProtocol::ECoreProfile::Core494 &&
        Exact(State.RequestType, TEXT("draw_tactical_secondary_missions"))))
    {
        if (!State.TacticalDraw || Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(State.RequestType, TEXT("draw_tactical_secondary_missions")) ||
            !Exact(OptionId, TEXT("draw")) || State.Options.Num() != 1 ||
            !Exact(VerifiedGameId, State.TacticalDraw->GameId) || !Exact(State.RequestId, State.TacticalDraw->RequestId) ||
            State.SessionRevision != State.ProjectionRevision || State.TacticalDraw->Revision != State.ProjectionRevision ||
            !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId) || !Exact(State.TacticalDraw->Viewer, State.ViewerPlayerId) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile) { return; }
        Command.bTacticalDraw = true;
    }
    if (State.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.bRequiresFightPair; }) ||
        (State.FightStart && (!State.FightStart->SecondSelectId.IsEmpty() || !State.FightStart->SecondTargetId.IsEmpty() ||
            !State.FightStart->GameId.IsEmpty() || State.Options.Num() == 3)))
    {
        if (!State.FightStart) { return; }
        const auto& Offer = State.FightStart.GetValue();
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Offer.GameId) || !Exact(Offer.RequestId, State.RequestId) ||
            !Exact(ExpectedViewerPlayerId, Offer.Viewer) || !Exact(Offer.Viewer, State.ViewerPlayerId) ||
            State.SessionRevision != State.ProjectionRevision || State.ProjectionRevision != Offer.Revision ||
            !Exact(State.RequestType, TEXT("select_faction_rule_fight_phase_start_option")) ||
            State.Options.Num() != 3 || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile) { return; }
        TSet<FString> Ids;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            if (State.FiniteOptionLabel(Index).IsEmpty() || Ids.Contains(State.Options[Index].Id)) { return; }
            Ids.Add(State.Options[Index].Id);
        }
        Command.bFightTargets = true;
    }
    if (State.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.bRequiresImpactPair; }) ||
        (State.Impact && (!State.Impact->SecondOptionId.IsEmpty() || !State.Impact->SecondTargetId.IsEmpty() ||
            !State.Impact->GameId.IsEmpty() || State.Options.Num() == 3)))
    {
        if (!State.Impact) { return; }
        const auto& Offer = State.Impact.GetValue();
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            Offer.SecondTargetId.IsEmpty() || !Exact(VerifiedGameId, Offer.GameId) ||
            !Exact(Offer.RequestId, State.RequestId) || !Exact(ExpectedViewerPlayerId, Offer.Viewer) ||
            !Exact(Offer.Viewer, State.ViewerPlayerId) || State.SessionRevision != State.ProjectionRevision ||
            State.ProjectionRevision != Offer.Revision || !Exact(State.RequestType, TEXT("use_stratagem")) ||
            State.Options.Num() != 3 || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile) { return; }
        TSet<FString> Ids;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            if (State.FiniteOptionLabel(Index).IsEmpty() || Ids.Contains(State.Options[Index].Id)) { return; }
            Ids.Add(State.Options[Index].Id);
        }
        Command.bImpactTargets = true;
    }
    if ((State.ChargeTarget && !State.ChargeTarget->BothOptionId.IsEmpty()) ||
        (Profile == LiveCoreProtocol::ECoreProfile::Core494 && Exact(State.RequestType, TEXT("select_charge_targets")) &&
            State.Options.Num() == 4 && State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
            { return Exact(Option.Id, TEXT("decline_charge_targets")); })))
    {
        if (!State.ChargeTarget || State.ChargeTarget->BothOptionId.IsEmpty()) { return; }
        const auto& Offer = State.ChargeTarget.GetValue();
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Offer.GameId) || !Exact(Offer.RequestId, State.RequestId) ||
            !Exact(ExpectedViewerPlayerId, Offer.Viewer) || !Exact(Offer.Viewer, State.ViewerPlayerId) ||
            State.SessionRevision != State.ProjectionRevision || State.ProjectionRevision != Offer.Revision ||
            !Exact(State.RequestType, TEXT("select_charge_targets")) || State.Options.Num() != 4 ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile) { return; }
        TSet<FString> Ids;
        for (int32 Index = 0; Index != 4; ++Index)
        {
            if (State.FiniteOptionLabel(Index).IsEmpty() || Ids.Contains(State.Options[Index].Id)) { return; }
            Ids.Add(State.Options[Index].Id);
        }
        Command.bChargeTargets = true;
    }
    // Never submit an orphaned defence button as an ordinary finite choice.
    const bool bDefence = State.ScoutArmour.IsSet() || (State.ScoutAllocation && State.ScoutAllocation->bInPhase);
    if (bDefence || State.Options.ContainsByPredicate([](const FLiveCoreOption& Item) { return Item.bRequiresScoutDefence; }))
    {
        if (!bDefence || !Exact(ExpectedViewerPlayerId, TEXT("player-b")) ||
            (State.ScoutArmour && (State.Options.Num() != 2 || State.ScoutArmour->Cost != 1 ||
                !Exact(State.ScoutArmour->TargetId, TEXT("army-beta:scout-redeploy-unit")))) ||
            (State.ScoutAllocation && State.Options.Num() != State.ScoutAllocation->ModelIds.Num())) { return; }
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            if (!State.Options[I].bRequiresScoutDefence || State.FiniteOptionLabel(I).IsEmpty()) { return; }
        }
    }
    if (State.ScoutAllocation)
    {
        const auto& Choice = State.ScoutAllocation.GetValue();
        const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Item) { return Exact(Item.Id, OptionId); });
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Choice.GameId) || !Exact(Choice.RequestId, State.RequestId) ||
            State.SessionRevision != State.ProjectionRevision || Choice.Revision != State.ProjectionRevision ||
            !Exact(ExpectedViewerPlayerId, bDefence ? TEXT("player-b") : TEXT("player-a")) ||
            !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId) ||
            !Exact(State.RequestType, TEXT("select_damage_allocation_model")) || State.FiniteOptionLabel(Index).IsEmpty() ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile) { return; }
        Command.bScoutAllocation = true;
    }
    if (State.OverwatchArmour || State.ScoutAttackRoll || State.ScoutArmour)
    {
        const auto& Roll = State.ScoutArmour ? State.ScoutArmour.GetValue() :
            State.ScoutAttackRoll ? State.ScoutAttackRoll.GetValue() : State.OverwatchArmour.GetValue();
        const bool bShooterB = State.ScoutAttackRoll && Exact(Roll.TargetId, TEXT("army-beta:scout-redeploy-unit"));
        if (bShooterB && (bDefence || State.OverwatchArmour || Roll.bWound || Roll.Cost != 1 ||
            !SecondTurnScoutState(State))) { return; }
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Roll.GameId) || !Exact(Roll.RequestId, State.RequestId) ||
            State.SessionRevision != State.ProjectionRevision || Roll.Revision != State.ProjectionRevision ||
            !Exact(ExpectedViewerPlayerId, bDefence || bShooterB ? TEXT("player-b") : TEXT("player-a")) ||
            !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId) ||
            !Exact(State.RequestType, TEXT("use_stratagem")) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.bHandoffPending || State.bCanReconcile ||
            (!Exact(OptionId, Roll.DeclineId) && !Exact(OptionId, Roll.RerollId))) { return; }
        Command.bOverwatchSave = State.OverwatchArmour.IsSet();
        Command.bNormalSquad = State.ScoutAttackRoll.IsSet() || State.ScoutArmour.IsSet();
    }
    if (bScoutGroups)
    {
        const auto& Groups = State.WeaponGroups.GetValue();
        if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || VerifiedGameId.IsEmpty() ||
            !Exact(VerifiedGameId, Groups.IsInPhaseSquad() ? Groups.SquadGameId : Groups.SnapGameId) ||
            !Exact(ExpectedViewerPlayerId, State.ViewerPlayerId)) { return; }
        Command.bOverwatchSnap = Groups.bOverwatchSnap;
        Command.bNormalSquad = Groups.InPhaseSquad == ELiveCoreInPhaseSquad::Normal;
        Command.bAssaultSquad = Groups.IsAssault();
    }
    if (State.ChargeRoll.IsSet() && !State.ChargeRoll->RequestDigest.IsEmpty() &&
        Exact(OptionId, TEXT("decline_stratagem_window")))
    {
        Command.RollChoice = LiveCoreAttackOutcome::FChoice{State.ChargeRoll->RequestDigest, OptionId, INDEX_NONE, true};
    }
    else if (State.SaveRoll.IsSet() && !State.SaveRoll->RequestDigest.IsEmpty() &&
        State.SaveRoll->Cost == 1 && Exact(OptionId, State.SaveRoll->RerollOption))
    {
        auto& Choice = Command.RollChoice.Emplace();
        Choice.RequestDigest = State.SaveRoll->RequestDigest;
        Choice.OptionId = OptionId;
        Choice.bSaveUse = true;
    }
    else if (State.WoundRoll.IsSet() && !State.WoundRoll->RequestDigest.IsEmpty() &&
        State.WoundRoll->Cost == 1 && Exact(OptionId, State.WoundRoll->RerollOption))
    {
        Command.RollChoice = LiveCoreAttackOutcome::FChoice{State.WoundRoll->RequestDigest, OptionId, INDEX_NONE, false, false, false, true};
    }
    else if (State.HitRoll.IsSet() && !State.HitRoll->RequestDigest.IsEmpty() &&
        Exact(OptionId, TEXT("decline_stratagem_window")))
    {
        Command.RollChoice = LiveCoreAttackOutcome::FChoice{State.HitRoll->RequestDigest, OptionId, INDEX_NONE, false, false, true};
    }
    else if (State.FightStart.IsSet() && !State.FightStart->RequestDigest.IsEmpty() &&
        (Exact(State.FightStart->SelectId, OptionId) ||
            (Command.bFightTargets && Exact(State.FightStart->SecondSelectId, OptionId))))
    {
        Command.RollChoice = LiveCoreAttackOutcome::FChoice{State.FightStart->RequestDigest, OptionId, INDEX_NONE, false, true};
    }
    else if (State.AttackDice.IsSet() && !State.AttackDice->RequestDigest.IsEmpty())
    {
        const auto& Dice = State.AttackDice.GetValue();
        for (int32 Index = 0; Index < 2; ++Index)
        {
            if (Exact(Dice.OptionIds[Index], OptionId))
            {
                Command.RollChoice = LiveCoreAttackOutcome::FChoice{Dice.RequestDigest, OptionId, Index};
                break;
            }
        }
    }
    BeginPlayerCommand(MoveTemp(Command));
}
bool FLiveCoreSession::SubmitShooting(const FLiveCoreShootingOffer& Offer)
{
    if (Offer.EligibleCount != 1 || Offer.UsesExplicitSelection()) { return false; }
    return SubmitShooting(Offer, {Offer.EligibleIndex});
}

bool FLiveCoreSession::SubmitShooting(const FLiveCoreShootingOffer& Offer, const TArray<int32>& Selected,
    ELiveCoreShootingChoice Choice)
{
    check(IsInGameThread());
    if (bStopped || bCompletedSession || PendingCommand.IsSet() || ActiveRequest.IsValid() ||
        !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId)) { return false; }
    if (Offer.UsesScoutRifles() && (Profile != LiveCoreProtocol::ECoreProfile::Core494 ||
        VerifiedGameId.IsEmpty() || !Exact(Offer.IsInPhaseSquad() ? Offer.SquadGameId : Offer.SnapGameId, VerifiedGameId))) { return false; }
    FPendingCommand Command;
    Command.bOverwatchSnap = Offer.bOverwatchSnap;
    Command.bNormalSquad = Offer.InPhaseSquad == FLiveCoreShootingOffer::EInPhaseSquad::Normal;
    Command.bAssaultSquad = Offer.IsAssault();
    Command.Id = TEXT("unreal-shoot-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.Body = LiveCoreProtocol::MakeShootingCommand(State, Offer, Command.Id, Selected, Choice);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}

bool FLiveCoreUnshakeableReview::Begin(const FLiveCoreState& State, const FString& OptionId)
{
    if (Reviewed.IsValid() || !State.CurrentUnshakeable()) { return false; }
    Index = State.Options.IndexOfByPredicate([&](const auto& Item) { return Exact(Item.Id, OptionId); });
    if (Index == INDEX_NONE) { return false; }
    Reviewed = State.Unshakeable;
    return true;
}

bool FLiveCoreUnshakeableReview::IsCurrent(const FLiveCoreState& State) const
{
    return State.Options.IsValidIndex(Index) && Reviewed.Pin() == State.Unshakeable && State.CurrentUnshakeable();
}

bool FLiveCoreUnshakeableReview::Confirm(FLiveCoreSession& Session)
{
    const auto Offer = Reviewed.Pin();
    const int32 Selection = Index;
    Cancel();
    return Offer && Session.SubmitUnshakeable(*Offer, Selection);
}

bool FLiveCoreSession::SubmitHeroicCharge(const FLiveCoreHeroicCharge& Offer)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid() || !Exact(ExpectedViewerPlayerId, Offer.ViewerId) ||
        !Exact(VerifiedGameId, Offer.GameId) || State.CurrentHeroicCharge() != &Offer) { return false; }
    FPendingCommand Pending;
    Pending.bHeroicCharge = true;
    Pending.Id = TEXT("unreal-choice-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Pending.Operation = TEXT("submit_finite_decision");
    Pending.ExpectedRevision = Offer.Revision;
    Pending.Body = LiveCoreProtocol::MakeFiniteCommand(Offer.SessionId, Pending.Id, Offer.Revision,
        Offer.RequestId, State.Options[0].Id);
    if (Pending.Body.IsEmpty()) { return false; }
    auto& Choice = Pending.RollChoice.Emplace();
    Choice.RequestDigest = Offer.RequestDigest;
    Choice.OptionId = State.Options[0].Id;
    Choice.HeroicTargetId = Offer.TargetId;
    BeginPlayerCommand(MoveTemp(Pending));
    return true;
}

bool FLiveCoreSession::SubmitUnshakeable(const FLiveCoreUnshakeable& Offer, int32 Index)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid() || !Exact(ExpectedViewerPlayerId, Offer.ViewerId) ||
        !Exact(VerifiedGameId, Offer.GameId) || State.CurrentUnshakeable() != &Offer ||
        !State.Options.IsValidIndex(Index)) { return false; }
    FPendingCommand Pending;
    Pending.bUnshakeable = true;
    Pending.Id = TEXT("unreal-choice-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Pending.Operation = TEXT("submit_finite_decision");
    Pending.ExpectedRevision = Offer.Revision;
    Pending.Body = LiveCoreProtocol::MakeFiniteCommand(Offer.SessionId, Pending.Id, Offer.Revision,
        Offer.RequestId, State.Options[Index].Id);
    if (Pending.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Pending));
    return true;
}

bool FLiveCorePledgeReview::Begin(const FLiveCoreState& State, const FString& Text)
{
    if (Reviewed.IsValid() || !LiveCoreProtocol::CanReviewPledge(State) ||
        !LiveCoreProtocol::ParsePledgeQuantity(Text, Quantity)) { return false; }
    Reviewed = State.CoteriePledge;
    return true;
}

bool FLiveCorePledgeReview::Matches(const FLiveCoreState& State) const
{
    return Quantity >= 0 && Reviewed.Pin() == State.CoteriePledge && LiveCoreProtocol::CanReviewPledge(State);
}

bool FLiveCorePledgeReview::Confirm(FLiveCoreSession& Session)
{
    const auto Offer = Reviewed.Pin();
    const int64 Amount = Quantity;
    const bool bCurrent = Matches(Session.GetState());
    Cancel();
    return Offer && bCurrent && Session.SubmitPledge(*Offer, Amount);
}

bool FLiveCoreSession::SubmitPledge(const FLiveCorePledgeOffer& Offer, int64 Quantity)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid() || !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId) ||
        !Exact(Offer.GameId, VerifiedGameId) || State.CoteriePledge.Get() != &Offer ||
        !LiveCoreProtocol::CanReviewPledge(State) || Quantity < 0 || Quantity > E01::MaximumExactRevision)
    { return false; }

    // battle_round_quantity names the descriptor variant only. The two-field
    // payload takes the full decision type and an integer token, including zero.
    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("submission_kind"), State.RequestType);
    Payload->SetField(TEXT("quantity"), MakeShared<FJsonValueNumberString>(LexToString(Quantity)));
    auto Submission = MakeShared<FJsonObject>();
    Submission->SetStringField(TEXT("submission_kind"), TEXT("parameterized_payload"));
    Submission->SetObjectField(TEXT("payload"), Payload);
    FPendingCommand Pending;
    Pending.bCoteriePledge = true;
    Pending.Id = TEXT("unreal-pledge-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Pending.ExpectedRevision = Offer.Revision;
    Pending.Operation = TEXT("submit_parameterized_decision");
    Pending.Body = Command(Offer.SessionId, Pending.Id, Offer.Revision, &Offer.RequestId, Submission);
    if (Pending.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Pending));
    return true;
}

bool FLiveCoreSession::SubmitMelee(const FLiveCoreMeleeOffer& Offer, int32 Index)
{
    check(IsInGameThread());
    if (bStopped || bCompletedSession || PendingCommand.IsSet() || ActiveRequest.IsValid() ||
        !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId)) { return false; }
    FPendingCommand Command;
    Command.Id = TEXT("unreal-melee-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.Body = LiveCoreProtocol::MakeMeleeCommand(State, Offer, Command.Id, Index);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}
bool FLiveCoreSession::SubmitIntoTheFray(const FLiveCoreHeroicOffer& Offer)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid() || !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId) ||
        !Exact(Offer.GameId, VerifiedGameId)) { return false; }
    FPendingCommand Command;
    Command.bIntoTheFray = true;
    Command.Id = TEXT("unreal-heroic-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.Body = LiveCoreProtocol::MakeIntoTheFray(State, Offer, Command.Id);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}

bool FLiveCoreSession::SubmitStratagemUse(const FLiveCoreDeclineOffer& Offer)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid() || !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId) ||
        !Offer.Binding || VerifiedGameId.IsEmpty() || !IsString(Offer.Binding->Context, TEXT("game_id"), *VerifiedGameId))
    { return false; }
    FPendingCommand Command;
    Command.bOverwatchUse = State.Overwatch.IsValid();
    Command.bCounterUse = State.Counteroffensive.IsValid();
    Command.Id = (Command.bOverwatchUse ? TEXT("unreal-overwatch-") : TEXT("unreal-counter-")) +
        FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.Body = LiveCoreProtocol::MakeStratagemUse(State, Offer, Command.Id);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}

bool FLiveCoreSession::DeclineStratagem(const FLiveCoreDeclineOffer& Offer)
{
    return SubmitStratagemDecline(Offer, false);
}

bool FLiveCoreSession::SubmitStratagemDecline(const FLiveCoreDeclineOffer& Offer, bool bReviewedHeroic)
{
    check(IsInGameThread());
    if (bReviewedHeroic != State.HeroicIntervention.IsValid() ||
        (bReviewedHeroic && (!LiveCoreProtocol::CanDeclineHeroic(State) ||
            !Exact(VerifiedGameId, State.HeroicIntervention->GameId)))) { return false; }
    const bool bSupported = Offer.bDiagnostic
        ? Profile == LiveCoreProtocol::ECoreProfile::Core493
        : Profile == LiveCoreProtocol::ECoreProfile::Core494;
    if (!bSupported || bStopped || bCompletedSession || PendingCommand.IsSet() || ActiveRequest.IsValid() ||
        !Exact(State.ViewerPlayerId, ExpectedViewerPlayerId)) { return false; }
    FPendingCommand Command;
    Command.Id = TEXT("unreal-decline-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = State.SessionRevision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.bHeroicDecline = bReviewedHeroic;
    Command.bStratagemDecline = true;
    Command.Body = LiveCoreProtocol::MakeStratagemDecline(State, Offer, Command.Id);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}
bool FLiveCoreSession::SubmitChargeMoveDecline(const FLiveCoreDeploymentRequest& Offer)
{
    check(IsInGameThread());
    if (Profile != LiveCoreProtocol::ECoreProfile::Core494 || bStopped || bCompletedSession ||
        PendingCommand || ActiveRequest || !Exact(Offer.GameId, VerifiedGameId) ||
        !Exact(ExpectedViewerPlayerId, Offer.PlayerId)) { return false; }

    FPendingCommand Command;
    Command.Id = TEXT("unreal-charge-decline-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = Offer.Revision;
    Command.Operation = TEXT("submit_parameterized_decision");
    Command.bChargeMoveDecline = true;
    // No path was attempted. A bare error must never enter placement edit recovery.
    Command.Body = LiveCoreProtocol::MakeChargeMoveDecline(State, Offer, Command.Id);
    if (Command.Body.IsEmpty()) { return false; }
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}

bool FLiveCoreSession::SubmitDeployment(const FLiveCoreDeploymentRequest& Offer,
    const TArray<FLiveCoreDeploymentPose>& Poses, ELiveCorePlacementChoice Choice)
{
    check(IsInGameThread());
    if (bStopped || bCompletedSession || State.bBusy || State.bUnknown || State.bHandoffPending || !State.bHasSession ||
        PendingCommand.IsSet() || ActiveRequest.IsValid()) { return false; }
    if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment.IsSet() ||
        !State.Deployment->Matches(Offer) || !Exact(State.RequestType, Offer.DecisionType()) ||
        ((Offer.IsRectangularAdvance() || Offer.IsEllipticalAdvance()) &&
            (VerifiedGameId.IsEmpty() || !Exact(VerifiedGameId, Offer.GameId))) ||
        (Offer.bTwoReachable && (Profile != LiveCoreProtocol::ECoreProfile::Core494 ||
            !Exact(VerifiedGameId, Offer.GameId) || !Offer.ChargeDelivery || Offer.ChargeDelivery->ProjectionVersion != State.ProjectionVersion ||
            Offer.ChargeDelivery != State.Deployment->ChargeDelivery)) ||
        (Offer.ArrivalMethods && (Profile != LiveCoreProtocol::ECoreProfile::Core494 ||
            !Exact(VerifiedGameId, Offer.GameId) || Offer.ArrivalMethods != State.Deployment->ArrivalMethods ||
            Offer.ArrivalMethods->ProjectionVersion != State.ProjectionVersion || !Offer.AcceptsArrivalChoice(Choice))) ||
        !Exact(State.RequestId, Offer.RequestId) ||
        !Exact(State.SessionId, Offer.SessionId) || !Exact(State.ViewerPlayerId, Offer.PlayerId) ||
        !Exact(ExpectedViewerPlayerId, Offer.PlayerId) || State.SessionRevision != Offer.Revision ||
        State.ProjectionRevision != Offer.Revision || Offer.Revision < 0 || Offer.Revision >= E01::MaximumExactRevision)
    { Fail(TEXT("Only a reviewed action from this player's current projection may be submitted.")); return false; }
    FPendingCommand Command;
    Command.Id = TEXT("unreal-deploy-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Command.ExpectedRevision = Offer.Revision; Command.Operation = TEXT("submit_parameterized_decision");
    Command.Body = LiveCoreProtocol::MakeDeploymentCommand(Offer, Command.Id, Poses, Choice);
    if (Command.Body.IsEmpty()) { Fail(TEXT("The reviewed action could not be encoded.")); return false; }
    Command.Deployment = Offer;
    // Preserve the receipt check if a rejected draft no longer matches the board.
    Command.bArrivalMethods = Offer.ArrivalMethods.IsValid();
    Command.bPairMove = Offer.bTwoReachable;
    Command.bVehicleAdvance = Offer.IsRectangularAdvance() || Offer.IsEllipticalAdvance();
    BeginPlayerCommand(MoveTemp(Command));
    return true;
}
void FLiveCoreSession::BeginPlayerCommand(FPendingCommand&& Command)
{
    Command.ViewerPlayerId = ExpectedViewerPlayerId;
    PendingCommand = MoveTemp(Command);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    State.bDisplayDeclineSnapshot = PendingCommand->bStratagemDecline && Profile == LiveCoreProtocol::ECoreProfile::Core493;
    State.Error.Reset(); State.RecordedCommandError.Reset(); State.LastOutcomeCode.Reset();
    State.bLastCommandHasOutcome = false; State.bLastCommandAccepted = false; State.bLastCommandCommitted = false;
    SendPendingCommand();
}
void FLiveCoreSession::SendPendingCommand()
{
    if (!PendingCommand.IsSet() || State.bBusy || bStopped) { return; }
    const FPendingCommand& Retained = PendingCommand.GetValue();
    State.Status = State.bUnknown ? TEXT("Reconciling the exact retained command…") : TEXT("Waiting for the authoritative command outcome…");
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    Request(TEXT("POST"), TEXT("/sessions/") + State.SessionId + TEXT("/commands"), Retained.Credential, Retained.Body, true,
        [Weak](int32 Status, const FString& Text)
        {
            if (const auto Self = Weak.Pin()) { Self->HandleCommandReply(Status, Text); }
        });
}
void FLiveCoreSession::HandleCommandReply(int32 Status, const FString& Text)
{
    check(IsInGameThread());
    if (bStopped || !PendingCommand.IsSet()) { return; }
    const FPendingCommand& Retained = PendingCommand.GetValue();
    const bool bAdministrator = Retained.Credential == ECredential::Administrator;
    LiveCoreProtocol::FOutcome Outcome; FString Error;
    if (!LiveCoreProtocol::ReadOutcome(Text, Status, Retained.Id, State.SessionId, Retained.ExpectedRevision,
        bAdministrator, Retained.Operation, Outcome, Error, Retained.ViewerPlayerId,
        Retained.RollChoice.IsSet() && Retained.RollChoice->bHitDecline, Profile))
    { MarkUnknown(ErrorText(Status, TEXT("unusable_receipt"), Error), false); return; }
    if (Outcome.bError)
    {
        State.bLastCommandHasOutcome = false; State.LastOutcomeCode = Outcome.Code;
        const FString Diagnostic = ErrorText(Status, Outcome.Code, Outcome.Message);
        const bool bInvalidDeployment = Retained.Deployment.IsSet() && Status == 422 && Exact(Outcome.Code, TEXT("proposal_invalid"));
        // Core 49.3 journals committed commands before publishing them. Only an
        // explicit replay returning the same unbound rejection can start this
        // read. Remain UNKNOWN with the original body until scope is revalidated.
        if (bInvalidDeployment && State.bUnknown && Exact(Retained.InvalidDeploymentResponse, Diagnostic))
        {
            State.Status = TEXT("Checking whether Core still offers the same request and starting state…");
            FetchProjection();
            return;
        }
        const bool bDeclineSchemaError = Retained.bStratagemDecline && Status == 400 && Exact(Outcome.Code, TEXT("canonical_schema_invalid"));
        MarkUnknown(Diagnostic, false, bInvalidDeployment, bDeclineSchemaError);
        return;
    }
    if ((Retained.bArrivalMethods || Retained.bPairMove || Retained.bVehicleAdvance) &&
        !LiveCoreProtocol::MatchesMovementReceipt(Outcome, Status, VerifiedGameId, Retained.ExpectedRevision))
    {
        MarkUnknown(ErrorText(Status, TEXT("unusable_receipt"),
            Retained.bVehicleAdvance ? TEXT("Advance receipt has a different game or lacks a committed visible advance.") :
            Retained.bPairMove ? TEXT("Charge Move receipt has a different game or lacks a committed visible advance.") :
            TEXT("Arrival receipt has a different game or lacks a committed visible advance.")), false);
        return;
    }
    // A 49.4 stratagem response produces visible events. The size of the advance belongs to Core.
    const bool bStratagem494 =
        (Retained.bStratagemDecline || Retained.bCounterUse || Retained.bOverwatchUse || Retained.bIntoTheFray) &&
        Profile == LiveCoreProtocol::ECoreProfile::Core494;
    if (bStratagem494 &&
        (VerifiedGameId.IsEmpty() || !Exact(Outcome.GameId, VerifiedGameId) ||
            (Outcome.bAccepted && (Outcome.Revision <= Retained.ExpectedRevision ||
                ((Retained.bHeroicDecline || Retained.bIntoTheFray) && (!Outcome.bCommitted || Status != 200))))))
    {
        MarkUnknown(ErrorText(Status, TEXT("unusable_receipt"),
            Retained.bIntoTheFray ? TEXT("Into the Fray receipt has a different game or lacks a committed visible advance.") :
            Retained.bHeroicDecline ? TEXT("Heroic Intervention decline receipt has a different game or lacks a committed visible advance.") :
            Retained.bOverwatchUse ? TEXT("Fire Overwatch receipt has a different game or no visible revision advance.") :
            Retained.bCounterUse ? TEXT("Counteroffensive receipt has a different game or no visible revision advance.") :
                TEXT("Decline receipt has a different game or no visible revision advance.")), false);
        return;
    }
    const bool bGuardedChoice = Retained.bHeroicCharge || Retained.bFightTargets || Retained.bImpactTargets || Retained.bChargeTargets || Retained.bMissionReplacement || Retained.bNewOrders || Retained.bTacticalDraw || Retained.bChargeMoveDecline || Retained.bOverwatchSnap || Retained.bNormalSquad || Retained.bAssaultSquad ||
        Retained.bOverwatchSave || Retained.bCoteriePledge || Retained.bPunishment || Retained.bAbilityModes ||
        Retained.bScoutAllocation || Retained.bUnshakeable || Retained.bCleanse;
    if (bGuardedChoice &&
        (VerifiedGameId.IsEmpty() || !Exact(Outcome.GameId, VerifiedGameId) ||
        (Outcome.bAccepted && (!Outcome.bCommitted || Status != 200 || Outcome.Revision <= Retained.ExpectedRevision))))
    {
        MarkUnknown(ErrorText(Status, TEXT("unusable_receipt"),
            Retained.bFightTargets ? TEXT("Terror of Khorne receipt has a different game or lacks a committed visible advance.") :
            Retained.bImpactTargets ? TEXT("Crushing Impact receipt has a different game or lacks a committed visible advance.") :
            Retained.bHeroicCharge ? TEXT("Interrupted Charge receipt has a different game or lacks a committed visible advance.") :
            Retained.bChargeTargets ? TEXT("Charge target receipt has a different game or lacks a committed visible advance.") :
            Retained.bMissionReplacement ? TEXT("Replacement receipt has a different game or lacks a committed visible advance.") :
            Retained.bNewOrders ? TEXT("New Orders receipt has a different game or lacks a committed visible advance.") :
            Retained.bTacticalDraw ? TEXT("Mission draw receipt has a different game or lacks a committed visible advance.") :
            Retained.bScoutAllocation ? TEXT("Scout allocation receipt has a different game or lacks a committed visible advance.") :
            Retained.bCoteriePledge ? TEXT("Coterie pledge receipt has a different game or lacks a committed visible advance.") :
            Retained.bCleanse ? TEXT("Cleanse receipt has a different game or lacks a committed visible advance.") :
            Retained.bPunishment ? TEXT("Punishment receipt has a different game or lacks a committed visible advance.") :
            Retained.bAbilityModes ? TEXT("Ability receipt has a different game or lacks a committed visible advance.") :
            Retained.bUnshakeable ? TEXT("Unshakeable Opponents receipt has a different game or lacks a committed visible advance.") :
            Retained.bOverwatchSave ? TEXT("Armour choice receipt has a different game or lacks a committed visible advance.") :
            Retained.bAssaultSquad ? TEXT("Assault shooting receipt has a different game or lacks a committed visible advance.") :
            Retained.bNormalSquad ? TEXT("Normal shooting receipt has a different game or lacks a committed visible advance.") :
            Retained.bOverwatchSnap ? TEXT("Snap Shooting receipt has a different game or lacks a committed visible advance.") :
                TEXT("Charge Move decline receipt has a different game or lacks a committed visible advance.")), false);
        return;
    }
    if (!LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, Status, !bAdministrator, State))
    { MarkUnknown(TEXT("Known command receipt could not be applied without regressing session state."), false); return; }
    if (bGuardedChoice && !Outcome.bAccepted)
    {
        // Preserve the bound rejection and block replay, including a journaled rejection.
        State.bUnknown = false;
        State.bCanReconcile = false;
        State.Status = Retained.bFightTargets
            ? TEXT("Core rejected the Terror of Khorne choice. Reopen the session to inspect the current decision.")
            : Retained.bImpactTargets
            ? TEXT("Core rejected the Crushing Impact choice. Reopen the session to inspect the current decision.")
            : Retained.bHeroicCharge
            ? TEXT("Core rejected the interrupted Charge. Reopen the session to inspect the current decision.")
            : Retained.bChargeTargets
            ? TEXT("Core rejected the Charge targets. Reopen the session to inspect the current decision.")
            : Retained.bMissionReplacement
            ? TEXT("Core rejected the replacement choice. Reopen the session to inspect the current decision.")
            : Retained.bNewOrders
            ? TEXT("Core rejected New Orders. Reopen the session to inspect the current decision.")
            : Retained.bTacticalDraw
            ? TEXT("Core rejected the Tactical draw. Reopen the session to inspect the current decision.")
            : Retained.bScoutAllocation
            ? TEXT("Core rejected the Scout allocation. Reopen the session to inspect the current decision.")
            : Retained.bCoteriePledge
            ? TEXT("Core rejected the Coterie pledge. Reopen the session to inspect the current decision.")
            : Retained.bCleanse
            ? TEXT("Core rejected the Cleanse choice. Reopen the session to inspect the current decision.")
            : Retained.bPunishment
            ? TEXT("Core rejected the Punishment target. Reopen the session to inspect the current decision.")
            : Retained.bAbilityModes
            ? TEXT("Core rejected the ability mode. Reopen the session to inspect the current decision.")
            : Retained.bUnshakeable
            ? TEXT("Core rejected the Unshakeable Opponents choice. Reopen the session to inspect the current decision.")
            : Retained.bOverwatchSave
            ? TEXT("Core rejected the armour choice. Reopen the session to inspect the current decision.")
            : Retained.bAssaultSquad
            ? TEXT("Core rejected Assault shooting. Reopen the session to inspect the current decision.")
            : Retained.bNormalSquad
            ? TEXT("Core rejected Normal shooting. Reopen the session to inspect the current decision.")
            : Retained.bOverwatchSnap
            ? TEXT("Core rejected Snap Shooting. Reopen the session to inspect the current decision.")
            : TEXT("Core rejected the Charge Move decline. Reopen the session to inspect the current decision.");
        Changed();
        return;
    }
    if (bStratagem494 && !Outcome.bAccepted)
    {
        // This is a known rejection, including when Core journaled it. Never replay it.
        State.bUnknown = false;
        State.bCanReconcile = false;
        State.Status = Retained.bIntoTheFray
            ? TEXT("Core rejected Into the Fray. Close and reopen the session to inspect the current decision.")
            : Retained.bOverwatchUse
            ? TEXT("Core rejected Fire Overwatch. Close and reopen the session to inspect the current decision.")
            : Retained.bCounterUse
            ? TEXT("Core rejected Counteroffensive. Close and reopen the session to inspect the current decision.")
            : TEXT("Core rejected the decline. Close and reopen the session to inspect the current decision.");
        Changed();
        return;
    }
    TOptional<LiveCoreAttackOutcome::FRead> History;
    if (Retained.RollChoice.IsSet() && Outcome.EventRange.IsSet() &&
        Exact(Outcome.EventRange->Viewer, Retained.ViewerPlayerId) && Exact(Outcome.EventRange->Game, VerifiedGameId))
    {
        History.Emplace();
        History->Choice = Retained.RollChoice.GetValue();
        History->Range = MoveTemp(Outcome.EventRange.GetValue());
    }
    else if ((Retained.bFightTargets || Retained.bHeroicCharge) && Retained.RollChoice)
    {
        // Keep the accepted receipt. An empty range cannot match the next
        // projection and must never cause an unscoped history fetch.
        History.Emplace();
        History->Choice = *Retained.RollChoice;
    }
    PendingCommand.Reset(); State.bUnknown = false; State.bCanReconcile = false;
    // Administrator start and the first player projection use separate revision namespaces.
    if (bAdministrator) { State.SessionRevision = -1; }
    FetchProjection(MoveTemp(History));
}
void FLiveCoreSession::FetchProjection(TOptional<LiveCoreAttackOutcome::FRead> History)
{
    // No old offered action or roster disclosure survives a pending/failed refresh.
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    Request(TEXT("GET"), TEXT("/sessions/") + (State.bHandoffPending ? HandoffSessionId : State.SessionId) + TEXT("/projection"), ECredential::Player, FString(), false,
        [Weak, History = MoveTemp(History)](int32 Status, const FString& Text) mutable
        {
            if (const auto Self = Weak.Pin()) { Self->HandleProjectionReply(Status, Text, MoveTemp(History)); }
        });
}
void FLiveCoreSession::HandleProjectionReply(int32 Status, const FString& Text, TOptional<LiveCoreAttackOutcome::FRead> History)
{
    check(IsInGameThread()); State.LastHttpStatus = Status;
    if (Status != 200)
    {
        LiveCoreProtocol::FOutcome Error; FString ParseError;
        if (LiveCoreProtocol::ReadOutcome(Text, Status, FString(), FString(), 0, false, FString(), Error, ParseError,
            ExpectedViewerPlayerId, false, Profile) && Error.bError)
        { Fail(ErrorText(Status, Error.Code, Error.Message)); }
        else { Fail(ErrorText(Status, TEXT("projection_failed"), TEXT("No usable authenticated projection was supplied."))); }
        return;
    }
    FString Error;
    FLiveCoreState Candidate = State;
    const bool bHandoff = State.bHandoffPending;
    if (bHandoff)
    {
        Candidate.Endpoint = HandoffEndpoint; Candidate.SessionId = HandoffSessionId;
        Candidate.SessionRevision = HandoffMinimumRevision; Candidate.bHasSession = true;
    }
    TOptional<LiveCoreProtocol::FCompletedView> Completed;
    if (!LiveCoreProtocol::ReadProjection(Text, Candidate.SessionId, Candidate, Error, ExpectedViewerPlayerId, VerifiedGameId,
        History.IsSet() ? &History.GetValue() : nullptr, &Completed, Profile))
    { LiveCoreProtocol::InvalidateProjectionPresentation(State); Fail(Error); return; }
    if (State.bUnknown)
    {
        // Never publish a different offer, actor or revision as evidence that
        // the previous draft can be edited again. A GET is not a receipt.
        if (!PendingCommand.IsSet() || PendingCommand->InvalidDeploymentResponse.IsEmpty() ||
            !PendingCommand->Deployment.IsSet() || !Candidate.Deployment.IsSet() ||
            Candidate.SessionRevision != PendingCommand->ExpectedRevision ||
            !Candidate.Deployment->Matches(PendingCommand->Deployment.GetValue()))
        {
            // Observed drift permanently disqualifies this draft. Keep the exact
            // command for receipt recovery, even if the old offer appears later.
            if (PendingCommand.IsSet()) { PendingCommand->Deployment.Reset(); }
            MarkUnknown(TEXT("Core did not confirm the same request and starting state. The command remains unresolved."), false);
            return;
        }
        Candidate.Error = PendingCommand->InvalidDeploymentResponse;
        Candidate.Status = TEXT("Core still offers the same request and starting state. Edit and review again. No command receipt was supplied.");
        Candidate.bUnknown = false; Candidate.bCanReconcile = false;
        PendingCommand.Reset();
        State = MoveTemp(Candidate);
        Changed();
        return;
    }
    if (Completed.IsSet())
    {
        if (!PendingFinalResult.IsSet())
        {
            // An active game can finish between reads or on the last accepted choice.
            // Keep the parsed board private until the player's metadata confirms it.
            bCompletedSession = true;
            PendingFinalView = MakeUnique<FPendingFinalView>();
            PendingFinalView->Candidate = MoveTemp(Candidate);
            PendingFinalView->View = MoveTemp(Completed.GetValue());
            State.Status = TEXT("Checking the final result with Core…");
            FetchPlayerMetadata(PendingFinalView->View.SessionId);
            return;
        }
        if (!LiveCoreProtocol::BindFinalResult(Candidate, Completed.GetValue(), PendingFinalResult.GetValue(), Error))
        { Fail(Error); return; }
        PendingFinalResult.Reset();
        PublishProjection(MoveTemp(Candidate));
        return;
    }
    if (bCompletedSession)
    { Fail(TEXT("The player projection does not confirm the completed game.")); return; }
    if (!bHandoff && History.IsSet() && !History->NextDigest.IsEmpty())
    {
        FetchRollOutcome(MoveTemp(Candidate), MoveTemp(History.GetValue()));
        return;
    }
    PublishProjection(MoveTemp(Candidate), History && History->Choice.bFightUse,
        History && !History->Choice.HeroicTargetId.IsEmpty());
}
void FLiveCoreSession::PublishProjection(FLiveCoreState&& Candidate, bool bMissingShock, bool bMissingHeroicRoll)
{
    const bool bHandoff = State.bHandoffPending;
    Candidate.bHandoffPending = false; Candidate.HandoffTargetPlayerId.Reset();
    State = MoveTemp(Candidate);
    if (bHandoff) { HandoffEndpoint.Reset(); HandoffSessionId.Reset(); HandoffMinimumRevision = -1; }
    State.Status = bMissingHeroicRoll ? TEXT("Core accepted the interrupted Charge selection. Roll history unavailable.") :
        bMissingShock ? TEXT("Core accepted the action. Battle-shock history unavailable.") :
        State.FinalResult.IsSet() ? TEXT("Game complete. The final board is read-only.") :
        !State.RecordedCommandError.IsEmpty() ? TEXT("Core recorded a rejected command; authoritative state refreshed.") :
        State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.AcceptedActionCount > 0
            ? TEXT("Core accepted the player action. Authoritative state refreshed.")
            : TEXT("Connected. Authoritative state refreshed.");
    Changed();
}
void FLiveCoreSession::FetchRollOutcome(FLiveCoreState&& Candidate, LiveCoreAttackOutcome::FRead&& History)
{
    const TWeakPtr<FLiveCoreSession> Weak = AsShared();
    // Hit declines may contain just four visible events. Every lookup is capped at 500. Do not request
    // another player's later turn even if the host has advanced since projection.
    const int64 PageSize = History.Range.ToRevision - History.Range.FromRevision;
    const FString Path = TEXT("/sessions/") + State.SessionId + TEXT("/events?cursor=") +
        History.Range.FromCursor + TEXT("&limit=") + LexToString(PageSize);
    // Hold the next controls until this single bounded lookup completes.
    // The command is already resolved. Only the optional annotation can fail.
    auto Ready = MakeShared<FLiveCoreState>(MoveTemp(Candidate));
    State.Status = History.Choice.bFightUse
        ? TEXT("Core accepted the action. Reading the Battle-shock result…")
        : History.Choice.bChargeDecline || !History.Choice.HeroicTargetId.IsEmpty()
        ? TEXT("Core accepted the action. Reading the Charge result…")
        : TEXT("Core accepted the action. Reading the attack result…");
    Request(TEXT("GET"), Path, ECredential::Player, FString(), false,
        [Weak, Ready, History = MoveTemp(History)](int32 Status, const FString& Text)
        {
            const auto Self = Weak.Pin();
            if (!Self || Self->bStopped) { return; }
            Ready->LastHttpStatus = Status;
            if (History.Choice.bSaveUse)
            {
                if (Status == 200)
                {
                    Ready->SaveOutcome = LiveCoreAttackOutcome::ReadSave(Text, History.Range, History.Choice,
                        History.NextDigest, &History.SaveView);
                }
                Ready->Status = Ready->SaveOutcome.IsSet()
                    ? TEXT("Core accepted the action. Authoritative state refreshed.")
                    : TEXT("Core accepted the action. Save result unavailable.");
            }
            else if (History.Choice.bWoundUse)
            {
                if (Status == 200)
                { Ready->WoundOutcome = LiveCoreAttackOutcome::ReadWound(Text, History.Range, History.Choice, History.NextDigest); }
                Ready->Status = Ready->WoundOutcome.IsSet()
                    ? TEXT("Core accepted the action. Authoritative state refreshed.")
                    : TEXT("Core accepted the action. Wound history unavailable.");
            }
            else if (History.Choice.bHitDecline)
            {
                if (Status == 200)
                {
                    Ready->HitOutcome = LiveCoreAttackOutcome::ReadHit(Text, History.Range, History.Choice, History.NextDigest);
                }
                Ready->Status = Ready->HitOutcome.IsSet()
                    ? TEXT("Core accepted the action. Authoritative state refreshed.")
                    : TEXT("Core accepted the action. Hit history unavailable.");
            }
            else if (History.Choice.bFightUse)
            {
                if (Status == 200)
                {
                    Ready->ShockOutcome = LiveCoreAttackOutcome::ReadShock(Text, History.Range, History.Choice, History.NextDigest);
                }
                Ready->Status = Ready->ShockOutcome.IsSet()
                    ? TEXT("Core accepted the action. Authoritative state refreshed.")
                    : TEXT("Core accepted the action. Battle-shock history unavailable.");
            }
            else if (!History.Choice.HeroicTargetId.IsEmpty())
            {
                if (Status == 200)
                {
                    Ready->HeroicChargeRoll = LiveCoreAttackOutcome::ReadHeroicCharge(Text, History.Range, History.Choice,
                        History.NextDigest, Exact(Ready->RequestType, TEXT("select_charge_targets")));
                }
                Ready->Status = Ready->HeroicChargeRoll
                    ? TEXT("Core accepted the interrupted Charge selection. Authoritative state refreshed.")
                    : TEXT("Core accepted the interrupted Charge selection. Roll history unavailable.");
            }
            else if (History.Choice.bChargeDecline)
            {
                if (Status == 200)
                {
                    Ready->ChargeOutcome = LiveCoreAttackOutcome::ReadChargeMiss(Text, History.Range, History.Choice, History.NextDigest);
                }
                Ready->Status = Ready->ChargeOutcome.IsSet()
                    ? TEXT("Core accepted the decline. Authoritative state refreshed.")
                    : TEXT("Core accepted the decline. Charge history unavailable.");
            }
            else
            {
                if (Status == 200)
                {
                    Ready->AttackOutcome = LiveCoreAttackOutcome::ReadDelta(Text, History.Range, History.Choice, History.NextDigest);
                }
                Ready->Status = Ready->AttackOutcome.IsSet()
                    ? TEXT("Core accepted the re-roll. Attack count updated.")
                    : TEXT("Core accepted the action. Attack history unavailable.");
            }
            Self->State = MoveTemp(*Ready);
            Self->Changed();
        }, true);
}

bool FLiveCoreSession::CanRefresh() const
{
    return !bStopped && State.bHasSession && !State.bBusy && !State.bUnknown && !PendingCommand.IsSet();
}
void FLiveCoreSession::Refresh()
{
    check(IsInGameThread());
    if (CanRefresh())
    {
        State.Status = TEXT("Refreshing the current player view…");
        if (bCompletedSession)
        {
            LiveCoreProtocol::InvalidateProjectionPresentation(State);
            FetchPlayerMetadata(State.SessionId);
            return;
        }
        FetchProjection();
    }
}
void FLiveCoreSession::ReconcileUnknown()
{
    check(IsInGameThread());
    if (!bStopped && State.bUnknown && State.bCanReconcile && PendingCommand.IsSet() && !State.bBusy) { SendPendingCommand(); }
}
void FLiveCoreSession::Shutdown()
{
    bStopped = true; ++Generation;
    if (State.OtherUnshakeable) { LiveCoreProtocol::InvalidateProjectionPresentation(State); }
    State.BattleTurn.Reset();
    State.DeploymentZones.Reset();
    if (ActiveRequest.IsValid()) { ActiveRequest->OnProcessRequestComplete().Unbind(); ActiveRequest->CancelRequest(); ActiveRequest.Reset(); }
    State.AttackOutcome.Reset(); State.ChargeOutcome.Reset(); State.ShockOutcome.Reset(); State.HitOutcome.Reset(); State.WoundOutcome.Reset(); State.SaveOutcome.Reset();
    State.HeroicChargeRoll.Reset();
    if (State.FinalResult.IsSet() || State.CoteriePledge || State.Punishment || State.AbilityModes || State.Unshakeable || State.HeroicCharge)
    { LiveCoreProtocol::InvalidateProjectionPresentation(State); }
    PendingFinalResult.Reset(); PendingFinalView.Reset();
    OnChanged.Unbind(); PendingCommand.Reset(); AdministratorToken.Reset(); PlayerToken.Reset(); State.bBusy = false;
    VerifiedGameId.Reset(); HandoffEndpoint.Reset(); HandoffSessionId.Reset(); HandoffMinimumRevision = -1;
    // This client attaches to a service. It never stops a host or closes its sessions on teardown.
}
