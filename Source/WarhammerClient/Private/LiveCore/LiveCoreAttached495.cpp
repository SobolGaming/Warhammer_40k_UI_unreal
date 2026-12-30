#include "LiveCore/LiveCoreAttached495.h"

#include "LiveCore/LiveCoreSession.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include <initializer_list>

namespace LiveCoreAttached495
{
namespace
{
using FObject = TSharedPtr<FJsonObject>;
using FValue = TSharedPtr<FJsonValue>;
using FArray = TArray<FValue>;
namespace Boundary = Warhammer::Migration::E01;

constexpr auto PlayerA = TEXT("player-a");
constexpr auto PlayerB = TEXT("player-b");
constexpr auto DecisionType = TEXT("submit_deployment_placement");
constexpr auto SequencingType = TEXT("resolve_sequencing_order");
constexpr auto ShootingUnitType = TEXT("select_shooting_unit");
constexpr auto ShootingTypeDecision = TEXT("select_shooting_type");
constexpr auto DraughtUseId = TEXT("stratagem-use:player-a:round-01:000001");
constexpr auto DraughtSpendId = TEXT("command-point:player-a:round-01:000002");
constexpr auto ShootingWindowType = TEXT("use_stratagem");
constexpr auto OverwatchType = TEXT("submit_stratagem_target_proposal");
constexpr auto ActionType = TEXT("select_movement_action");
constexpr auto MovementType = TEXT("select_movement_unit");
constexpr auto FormType = TEXT("select_faction_rule_battle_round_option");
constexpr auto ProposalKind = TEXT("deployment_placement");
constexpr auto PlacementSchema = TEXT("proposal-payload.schema.json#/$defs/deployment_placement");
constexpr auto CatalogVersion = TEXT("warhammer-40000-11th-chaos-daemons-roster-2026-07");
constexpr auto SourcePackage = TEXT("data-package:core-v2-reviewed-app-mirror:reviewed-december-v1008-closed-faction-observations:app-data-1008-observed-2026-12-13");
constexpr auto CommanderRule = TEXT("faction-app:chaos-daemons:datasheet:belakor:strategic-commander");
constexpr auto ShadowRule = TEXT("gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:6");
constexpr auto ShadowAbility = TEXT("000001148:shadow-form");
constexpr auto Layout = TEXT("take-and-hold-vs-purge-the-foe-layout-1");
constexpr auto AttackerZone = TEXT("take-and-hold-vs-purge-the-foe-layout-1-attacker");

bool Same(const FString& Left, const FString& Right)
{
    return Left.Equals(Right, ESearchCase::CaseSensitive);
}

// FJsonObject's ordinary lookup can match a differently cased wire key.
FValue Field(const FObject& Object, const TCHAR* Name)
{
    if (Object)
    {
        for (const auto& Pair : Object->Values)
        {
            if (FStringView(*Pair.Key, Pair.Key.Len()).Equals(Name, ESearchCase::CaseSensitive)) { return Pair.Value; }
        }
    }
    return {};
}

FObject AsObject(const FValue& Value)
{
    return Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
}

FObject Child(const FObject& Object, const TCHAR* Name)
{
    return AsObject(Field(Object, Name));
}

bool Size(const FObject& Object, int32 Count)
{
    return Object && Object->Values.Num() == Count;
}

const FArray* Items(const FValue& Value)
{
    const FArray* Array = nullptr;
    return Value && Value->Type == EJson::Array && Value->TryGetArray(Array) ? Array : nullptr;
}

const FArray* Items(const FValue& Value, int32 Count)
{
    const auto* Array = Items(Value);
    return Array && Array->Num() == Count ? Array : nullptr;
}

const FArray* Items(const FObject& Object, const TCHAR* Name, int32 Count)
{
    return Items(Field(Object, Name), Count);
}

FObject Single(const FObject& Object, const TCHAR* Name)
{
    const auto* Array = Items(Object, Name, 1);
    return Array ? AsObject((*Array)[0]) : nullptr;
}

bool Is(const FValue& Value, const FString& Expected)
{
    return Value && Value->Type == EJson::String && Same(Value->AsString(), Expected);
}

bool Is(const FObject& Object, const TCHAR* Name, const FString& Expected)
{
    return Is(Field(Object, Name), Expected);
}

bool Strings(const FObject& Object, const TCHAR* Name, std::initializer_list<const TCHAR*> Expected)
{
    const auto* Array = Items(Object, Name, static_cast<int32>(Expected.size()));
    if (!Array) { return false; }
    int32 Index = 0;
    for (const TCHAR* Text : Expected)
    {
        if (!Is((*Array)[Index++], Text)) { return false; }
    }
    return true;
}

bool Id(const FValue& Value, FString& Out)
{
    if (!Value || Value->Type != EJson::String || !Value->TryGetString(Out) ||
        Out.IsEmpty() || Out.Len() > 256) { return false; }
    for (TCHAR C : Out)
    {
        if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
            (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('-') || C == TEXT('_') ||
            C == TEXT('.') || C == TEXT(':'))) { return false; }
    }
    return true;
}

bool Id(const FObject& Object, const TCHAR* Name, FString& Out)
{
    return Id(Field(Object, Name), Out);
}

// Match the pinned 49.5.0 history verifier's cursor alphabet. The token is
// opaque. A scoped request, record or window can never stand in for it.
bool AttachedCursor(const FValue& Value, FString& Out)
{
    return Id(Value, Out) && Out.Len() == 64 && !Out.Contains(TEXT(".")) && !Out.Contains(TEXT(":"));
}

bool HexDigest(const FString& Value)
{
    if (Value.Len() != 64) { return false; }
    for (TCHAR C : Value)
    {
        if (!((C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f')))) { return false; }
    }
    return true;
}

bool Alias(const FObject& Object, const TCHAR* Name, const TCHAR* Prefix, FString& Out)
{
    return Id(Object, Name, Out) && Out.StartsWith(Prefix, ESearchCase::CaseSensitive) &&
        HexDigest(Out.Mid(FCString::Strlen(Prefix)));
}

bool Null(const FObject& Object, const TCHAR* Name)
{
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Null;
}

bool Flag(const FObject& Object, const TCHAR* Name, bool Expected)
{
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Boolean && Value->AsBool() == Expected;
}

bool Integer(const FObject& Object, const TCHAR* Name, int64 Expected)
{
    int64 Actual;
    Boundary::FReadError Error;
    return Boundary::ReadExactRevision(Field(Object, Name), Actual, Error) && Actual == Expected;
}

bool Number(const FObject& Object, const TCHAR* Name, double& Out)
{
    const auto Value = Field(Object, Name);
    return Value && Value->Type == EJson::Number && Value->TryGetNumber(Out) && FMath::IsFinite(Out);
}

bool Dimension(const FObject& Object, const TCHAR* Name, double Expected)
{
    double Actual;
    return Number(Object, Name, Actual) && FMath::IsNearlyEqual(Actual, Expected, 1.e-12);
}

bool ExactCoordinate(const FObject& Object, const TCHAR* Name, double Expected)
{
    double Actual;
    return Number(Object, Name, Actual) && Actual == Expected;
}

bool SameObject(const FObject& Left, const FObject& Right)
{
    return Left && Right && Same(Digest(Left), Digest(Right));
}

bool Source(const FObject& Object)
{
    return Is(Object, TEXT("catalog_id"), TEXT("core-v2:chaos-daemons-monster-mash:2026-11-v995")) &&
        Is(Object, TEXT("source_package_id"), SourcePackage);
}

bool Rules(const FObject& Object, const TCHAR* Version)
{
    const auto Ruleset = Child(Object, TEXT("ruleset_id"));
    return Size(Ruleset, 3) && Is(Ruleset, TEXT("game"), TEXT("warhammer_40000")) &&
        Is(Ruleset, TEXT("edition"), TEXT("11e")) && Is(Ruleset, TEXT("version"), Version);
}

bool Delivery(const FObject& Envelope, const FObject& View, const FCheckpoint& Checkpoint)
{
    const auto Catalog = Child(View, TEXT("rules_catalog"));
    if (Checkpoint.Stage >= EStage::Form)
    {
        if (!Checkpoint.Placed() || (Checkpoint.First != ELiveCoreAttachedEffect::Commander &&
            Checkpoint.First != ELiveCoreAttachedEffect::Shadow)) { return false; }
    }
    else if (Checkpoint.First != ELiveCoreAttachedEffect::None) { return false; }
    if (Checkpoint.Placed())
    {
        const bool bDefenderTurn = Checkpoint.Stage >= EStage::DefenderCommand;
        const bool bRoundTwo = Checkpoint.Stage >= EStage::RoundTwoOrder;
        const auto Phase = Checkpoint.Stage == EStage::RoundTwoMovement ? TEXT("movement") : bRoundTwo ? TEXT("command") :
            Checkpoint.Stage == EStage::DefenderShooting ? TEXT("shooting") :
            Checkpoint.Stage >= EStage::DefenderMovement ? TEXT("movement") :
            bDefenderTurn ? TEXT("command") :
            Checkpoint.Stage == EStage::BindingShadow ? TEXT("fight") :
            Checkpoint.Stage == EStage::WarpSurge ? TEXT("charge") :
            Checkpoint.Stage >= EStage::ShootingWindow ? TEXT("shooting") :
            Checkpoint.Stage >= EStage::Movement ? TEXT("movement") : TEXT("command");
        if (!Checkpoint.Expected || !Is(View, TEXT("stage"), TEXT("battle")) ||
            !Null(View, TEXT("current_setup_step")) || !Is(View, TEXT("active_player_id"), bDefenderTurn && !bRoundTwo ? PlayerB : PlayerA) ||
            !Is(View, TEXT("current_battle_phase"), Phase) || !Integer(View, TEXT("battle_round"), bRoundTwo ? 2 : 1) ||
            ((Checkpoint.Stage == EStage::Overwatch || Checkpoint.Stage == EStage::DefenderOverwatch) ?
                !Child(View, TEXT("pending_proposal")) :
                !Null(View, TEXT("pending_proposal")))) { return false; }
    }
    else if (Checkpoint.Expected || !Is(View, TEXT("stage"), TEXT("setup")) ||
        !Is(View, TEXT("current_setup_step"), TEXT("deploy_armies")) || !Null(View, TEXT("active_player_id")) ||
        !Null(View, TEXT("current_battle_phase")) || !Integer(View, TEXT("battle_round"), 0)) { return false; }
    return Checkpoint.Revision > 0 && (Same(Checkpoint.Viewer, PlayerA) || Same(Checkpoint.Viewer, PlayerB)) &&
        Is(Envelope, TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities")) &&
        Is(Envelope, TEXT("session_id"), Checkpoint.SessionId) && Is(Envelope, TEXT("game_id"), Checkpoint.GameId) &&
        Is(Envelope, TEXT("visibility_role"), TEXT("player")) &&
        Integer(Envelope, TEXT("session_revision"), Checkpoint.Revision) &&
        Is(Envelope, TEXT("event_cursor"), Checkpoint.Cursor) &&
        Is(Envelope, TEXT("projection_state_hash"), Checkpoint.ProjectionHash) &&
        Is(View, TEXT("projection_state_hash"), Checkpoint.ProjectionHash) &&
        Is(View, TEXT("projection_schema"), TEXT("game-view-v14-viewer-identities")) &&
        Is(View, TEXT("game_id"), Checkpoint.GameId) && Is(View, TEXT("viewer_role"), TEXT("player")) &&
        Is(View, TEXT("viewer_player_id"), Checkpoint.Viewer) &&
        Strings(View, TEXT("player_ids"), {PlayerA, PlayerB}) &&
        Items(View, TEXT("nested_interaction_requests"), 0) &&
        Is(Catalog, TEXT("projection_schema"), TEXT("rules-catalog-view-v2")) &&
        Source(Catalog) && Rules(Catalog, CatalogVersion) && Is(Catalog, TEXT("source_hash"), Checkpoint.SourceHash);
}

bool Balance(const FObject& Row, const TCHAR* Player, const TCHAR* Key, int32 Expected, int32& Out)
{
    Boundary::FReadError Error;
    int64 Total = -1;
    if (!Size(Row, 3) || !Is(Row, TEXT("player_id"), Player) ||
        !Boundary::ReadExactRevision(Field(Row, Key), Total, Error) || Total != Expected) { return false; }
    Out = static_cast<int32>(Total);
    return true;
}

bool PointGain(const FObject& Grant, const TCHAR* Player, const TCHAR* Id, bool bCommandStep, bool bDefenderTurn = false,
    int32 RoundNumber = 1)
{
    return Size(Grant, 7) && Is(Grant, TEXT("transaction_id"), Id) &&
        Is(Grant, TEXT("player_id"), Player) && Integer(Grant, TEXT("battle_round"), RoundNumber) &&
        Integer(Grant, TEXT("amount"), 1) && Flag(Grant, TEXT("cap_exempt"), bCommandStep) &&
        Is(Grant, TEXT("source_kind"), bCommandStep ? TEXT("command_phase_start") : TEXT("other")) &&
        Is(Grant, TEXT("source_id"), bDefenderTurn ?
            TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b") : bCommandStep ?
            (RoundNumber == 2 ? TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a") :
                TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a")) : CommanderRule);
}

// Commander grants once before the Command step, even when resolved second.
// Read the balances and check each contributing transaction in order.
bool ReadPoints(const FObject& View, const FCheckpoint& Checkpoint, FLiveCorePublicPoints& Points)
{
    const bool bOrderedAgain = Checkpoint.Stage == EStage::RoundTwoForm || Checkpoint.Stage == EStage::RoundTwoMovement;
    if (bOrderedAgain ? Checkpoint.RoundTwoFirst != ELiveCoreAttachedEffect::Commander &&
        Checkpoint.RoundTwoFirst != ELiveCoreAttachedEffect::Shadow :
        Checkpoint.RoundTwoFirst != ELiveCoreAttachedEffect::None) { return false; }
    const bool bPass = Checkpoint.DraughtChoice == ELiveCoreDraughtChoice::Pass;
    const bool bUse = Checkpoint.DraughtChoice == ELiveCoreDraughtChoice::Use;
    if (Checkpoint.Stage >= EStage::ShootingUnit ? !(bPass || bUse) :
        Checkpoint.DraughtChoice != ELiveCoreDraughtChoice::None) { return false; }
    const auto* Command = Items(View, TEXT("public_command_point_ledgers"), 2);
    const auto* Victory = Items(View, TEXT("public_victory_point_ledgers"), 2);
    if (!Command || !Victory) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Player = Index == 0 ? PlayerA : PlayerB;
        const auto CP = AsObject((*Command)[Index]);
        const auto VP = AsObject((*Victory)[Index]);
        const bool bCommandStep = Checkpoint.Stage >= EStage::Movement;
        const bool bCommander = Index == 1 && (bCommandStep || Checkpoint.First == ELiveCoreAttachedEffect::Commander);
        const bool bDefenderTurn = Checkpoint.Stage >= EStage::DefenderCommand;
        const bool bSecondCommand = Checkpoint.Stage == EStage::RoundTwoMovement;
        const bool bSecondAward = Index == 1 &&
            (bSecondCommand || Checkpoint.RoundTwoFirst == ELiveCoreAttachedEffect::Commander);
        const int32 Count = int32(bCommandStep) + int32(bCommander) + int32(bDefenderTurn) +
            int32(bSecondAward) + int32(bSecondCommand);
        const bool bSpend = Index == 0 && bUse;
        const auto* Gains = Items(CP, TEXT("transactions"), Count + int32(bSpend));
        if (!Gains || !Balance(CP, Player, TEXT("command_points"), Count - int32(bSpend), Index == 0 ? Points.CommandA : Points.CommandB) ||
            !Balance(VP, Player, TEXT("victory_points"), 0, Index == 0 ? Points.VictoryA : Points.VictoryB) ||
            !Items(VP, TEXT("transactions"), 0)) { return false; }
        if (bCommander && !PointGain(AsObject((*Gains)[0]), PlayerB,
            TEXT("command-point:player-b:round-01:000001"), false)) { return false; }
        if (bSpend)
        {
            const auto Spend = AsObject(Gains->Last());
            // Preserve the exact signed number token. Revisions are unsigned.
            FString AmountToken;
            const auto Amount = Field(Spend, TEXT("amount"));
            if (!Amount || Amount->Type != EJson::Number || !Amount->PreferStringRepresentation() || !Amount->TryGetString(AmountToken) ||
                !Same(AmountToken, TEXT("-1")) || !Size(Spend, 7) || !Is(Spend, TEXT("transaction_id"), DraughtSpendId) ||
                !Is(Spend, TEXT("player_id"), PlayerA) || !Integer(Spend, TEXT("battle_round"), 1) ||
                !Flag(Spend, TEXT("cap_exempt"), false) ||
                !Is(Spend, TEXT("source_kind"), TEXT("stratagem_spend")) ||
                !Is(Spend, TEXT("source_id"), DraughtUseId)) { return false; }
        }
        // Balances and transaction ordinals are cumulative across rounds.
        if (bSecondCommand && !PointGain(AsObject(Gains->Last()), Player, Index == 0 ?
            TEXT("command-point:player-a:round-02:000003") : TEXT("command-point:player-b:round-02:000005"), true, false, 2))
        { return false; }
        if (bSecondAward && !PointGain(AsObject((*Gains)[3]), PlayerB,
            TEXT("command-point:player-b:round-02:000004"), false, false, 2)) { return false; }
        if (bDefenderTurn && !PointGain(AsObject((*Gains)[Index + 1]), Player, Index == 0 ?
            TEXT("command-point:player-a:round-01:000002") : TEXT("command-point:player-b:round-01:000003"), true, true))
        { return false; }
        if (bCommandStep && !PointGain(AsObject((*Gains)[int32(bCommander)]), Player, Index == 0 ?
            TEXT("command-point:player-a:round-01:000001") : TEXT("command-point:player-b:round-01:000002"), true))
        { return false; }
    }
    return true;
}

bool FixedMissions(const FObject& View, const FObject& Mission)
{
    const auto* Primaries = Items(Mission, TEXT("primary_mission_assignments"), 2);
    const auto* Choices = Items(View, TEXT("public_secondary_mission_choices"), 2);
    const auto* Cards = Items(View, TEXT("public_secondary_mission_card_states"), 4);
    if (!Primaries || !Choices || !Cards) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Player = Index == 0 ? PlayerA : PlayerB;
        const auto Primary = AsObject((*Primaries)[Index]);
        const auto Choice = AsObject((*Choices)[Index]);
        if (!Is(Primary, TEXT("player_id"), Player) ||
            !Is(Primary, TEXT("force_disposition_id"), Index == 0 ? TEXT("take-and-hold") : TEXT("purge-the-foe")) ||
            !Is(Primary, TEXT("primary_mission_id"), Index == 0 ? TEXT("primary-immovable-object") : TEXT("primary-unstoppable-force")) ||
            !Is(Choice, TEXT("player_id"), Player) || !Is(Choice, TEXT("mode"), TEXT("fixed")) ||
            !Flag(Choice, TEXT("hidden"), false) || !Flag(Choice, TEXT("selected"), true) ||
            !Strings(Choice, TEXT("fixed_mission_ids"), {TEXT("assassination"), TEXT("bring_it_down")}))
        { return false; }
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            const auto Card = AsObject((*Cards)[Index * 2 + Slot]);
            // Core's active card and setup choice use different Bring It Down keys.
            if (!Is(Card, TEXT("player_id"), Player) || !Is(Card, TEXT("mode"), TEXT("fixed")) ||
                !Is(Card, TEXT("secondary_mission_id"), Slot == 0 ? TEXT("assassination") : TEXT("bring-it-down")) ||
                !Is(Card, TEXT("status"), TEXT("active")) || !Integer(Card, TEXT("battle_round"), 1) ||
                !Flag(Card, TEXT("hidden"), false) || !Null(Card, TEXT("selection_payload")) ||
                !Null(Card, TEXT("discarded_result_id")) || !Null(Card, TEXT("scored_transaction_id")) ||
                !Null(Card, TEXT("source_result_id"))) { return false; }
        }
    }
    return true;
}

bool MissionIds(const FObject& Object)
{
    return Is(Object, TEXT("mission_pack_id"), TEXT("11e-warhammer-event-companion-2026-12")) &&
        Is(Object, TEXT("source_id"), TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12")) &&
        Is(Object, TEXT("deployment_map_id"), TEXT("take-and-hold-vs-purge-the-foe-layout-1-deployment")) &&
        Is(Object, TEXT("terrain_layout_id"), Layout);
}

// Public, game-independent Layout 1 from the pinned Core 49.5.0 setup.
// The expected digest covers the complete mission and every static board
// entity, including zones, region sources, marker links, bounds, walls,
// floors and individual volumes. Model membership and poses vary by game.
bool LayoutGeometry(const FObject& Mission, const FObject& State, const FObject& Authoritative,
    TArray<FLiveCoreTerrainArea>& Out)
{
    const auto* Features = Items(Mission, TEXT("terrain_features"), 30);
    const auto* StateFeatures = Items(State, TEXT("terrain_features"), 30);
    if (!Features || !StateFeatures || !Size(Authoritative, 6) || !Child(Authoritative, TEXT("models_by_id")))
    { return false; }

    const auto Board = MakeShared<FJsonObject>();
    for (const auto& Item : Authoritative->Values)
    {
        const FStringView Key(*Item.Key, Item.Key.Len());
        if (!Key.Equals(TEXT("models_by_id"), ESearchCase::CaseSensitive)) { Board->SetField(Key, Item.Value); }
    }
    const auto LayoutData = MakeShared<FJsonObject>();
    LayoutData->SetObjectField(TEXT("mission_setup"), Mission);
    LayoutData->SetObjectField(TEXT("authoritative"), Board);
    if (!Same(ProjectionHash(LayoutData),
        TEXT("89fae5eedab09ff7d6911c173b381d33e500531587942bf6d63103e41bb71c2c"))) { return false; }

    for (int32 Index = 0; Index < Features->Num(); ++Index)
    {
        if (!SameObject(AsObject((*Features)[Index]), AsObject((*StateFeatures)[Index]))) { return false; }
    }
    return ReadPinnedTerrainAreas(Mission, Out);
}
}

bool ReadPinnedTerrainAreas(const FObject& Mission, TArray<FLiveCoreTerrainArea>& Out)
{
    // Read the verified area polygons directly from Core, preserving its
    // mapping from each objective marker to one physical area.
    const auto* Associations = Items(Mission, TEXT("objective_terrain_areas"), 6);
    const auto* Areas = Items(Mission, TEXT("terrain_areas"), 16);
    if (!Associations || !Areas) { return false; }
    TMap<FString, FString> ObjectiveByArea;
    for (const auto& Entry : *Associations)
    {
        const auto Link = AsObject(Entry);
        const auto* Keys = Items(Link, TEXT("terrain_area_ids"), 1);
        FString MarkerId, AreaId;
        if (!Keys || !Id((*Keys)[0], AreaId) || !Id(Link, TEXT("objective_marker_id"), MarkerId)) { return false; }
        ObjectiveByArea.Add(AreaId, MarkerId);
    }
    TArray<FLiveCoreTerrainArea> Bound;
    Bound.Reserve(Areas->Num());
    for (const auto& Value : *Areas)
    {
        const auto Area = AsObject(Value);
        const auto* Polygon = Items(Field(Area, TEXT("footprint_polygon")));
        auto& Row = Bound.AddDefaulted_GetRef();
        if (!Polygon || Polygon->Num() < 3 ||
            !Id(Area, TEXT("terrain_area_id"), Row.Id) || !Id(Area, TEXT("classification"), Row.Classification) ||
            !Id(Area, TEXT("logical_terrain_area_id"), Row.LogicalId) ||
            !Id(Area, TEXT("footprint_template_id"), Row.TemplateId) ||
            !Number(Area, TEXT("center_x_inches"), Row.CenterInches.X) ||
            !Number(Area, TEXT("center_y_inches"), Row.CenterInches.Y) ||
            !Number(Area, TEXT("rotation_degrees"), Row.RotationDegrees)) { return false; }
        Row.ObjectiveId = ObjectiveByArea.FindRef(Row.Id);
        Row.PolygonInches.Reserve(Polygon->Num());
        for (const auto& Vertex : *Polygon)
        {
            FVector2D Point;
            if (!Number(AsObject(Vertex), TEXT("x_inches"), Point.X) ||
                !Number(AsObject(Vertex), TEXT("y_inches"), Point.Y)) { return false; }
            Row.PolygonInches.Add(Point);
        }
    }
    Out = MoveTemp(Bound);
    return true;
}

namespace
{
bool MissionSetup(const FObject& View, const FObject& Proposal, const FString& GameId,
    TArray<FLiveCoreTerrainArea>& Areas)
{
    const auto Mission = Child(View, TEXT("mission_setup"));
    const auto Board = Child(View, TEXT("battlefield_view"));
    const auto Bounds = Child(Board, TEXT("bounds"));
    const auto State = Child(View, TEXT("battlefield_state"));
    const auto BoardZones = Child(Child(Board, TEXT("authoritative")), TEXT("deployment_zones_by_id"));
    const auto* Zones = Items(Mission, TEXT("deployment_zones"), 2);
    // Deployment uses this game's ID and the verified Layout 1 deployment map.
    const FString BattlefieldId = GameId + TEXT(":") + Layout + TEXT("-deployment:battlefield");
    if (Proposal && (!Zones || !MissionIds(Proposal) || !SameObject(Mission, Child(Proposal, TEXT("mission_setup"))) ||
        !Strings(Proposal, TEXT("deployment_zone_ids"), {AttackerZone}) ||
        !SameObject(Single(Proposal, TEXT("legal_deployment_zones")), AsObject((*Zones)[0])))) { return false; }
    return MissionIds(Mission) &&
        Is(Mission, TEXT("battlefield_layout_id"), Layout) && Is(Mission, TEXT("source_version"), TEXT("1.4")) &&
        Is(Mission, TEXT("mission_pool_entry_id"), TEXT("mission-take-and-hold-vs-purge-the-foe-layout-1")) &&
        Is(Mission, TEXT("attacker_player_id"), PlayerA) && Is(Mission, TEXT("defender_player_id"), PlayerB) &&
        Is(Mission, TEXT("attacker_battlefield_edge"), TEXT("north")) && Is(Mission, TEXT("defender_battlefield_edge"), TEXT("south")) &&
        Dimension(Mission, TEXT("battlefield_depth_inches"), 60) && Dimension(Mission, TEXT("battlefield_width_inches"), 44) &&
        Dimension(State, TEXT("battlefield_depth_inches"), 60) && Dimension(State, TEXT("battlefield_width_inches"), 44) &&
        Is(State, TEXT("battlefield_id"), BattlefieldId) && Is(Board, TEXT("battlefield_id"), BattlefieldId) &&
        Is(Board, TEXT("schema_version"), TEXT("battlefield-view-v5-rules-unit-membership")) &&
        Is(Board, TEXT("coordinate_spec_version"), TEXT("battlefield-coordinate-v1")) &&
        Is(Board, TEXT("coordinate_space"), TEXT("battlefield_inches_right_handed_z_up")) &&
        Dimension(Bounds, TEXT("min_x_inches"), 0) && Dimension(Bounds, TEXT("min_y_inches"), 0) &&
        Dimension(Bounds, TEXT("min_z_inches"), 0) && Dimension(Bounds, TEXT("max_x_inches"), 44) &&
        Dimension(Bounds, TEXT("max_y_inches"), 60) && Zones && Size(BoardZones, 2) &&
        LayoutGeometry(Mission, State, Child(Board, TEXT("authoritative")), Areas) &&
        FixedMissions(View, Mission);
}

bool Interaction(const FObject& Descriptor, const FString& RuleId)
{
    const auto Constraints = Child(Descriptor, TEXT("constraints"));
    const auto Variant = Single(Descriptor, TEXT("submission_variants"));
    const auto Hints = Child(Descriptor, TEXT("display_hints"));
    return Size(Descriptor, 9) && Is(Descriptor, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        Is(Descriptor, TEXT("interaction_kind"), TEXT("multi_model_placement")) &&
        Is(Descriptor, TEXT("proposal_kind"), ProposalKind) && Is(Descriptor, TEXT("submission_kind"), TEXT("parameterized")) &&
        Strings(Descriptor, TEXT("selected_entity_ids"), {*RuleId}) && Strings(Descriptor, TEXT("required_inputs"), {TEXT("model_poses")}) &&
        Size(Hints, 2) && Is(Hints, TEXT("confirm_label"), TEXT("Submit Placement")) && Null(Hints, TEXT("decline_label")) &&
        Size(Variant, 5) && Is(Variant, TEXT("variant_id"), ProposalKind) && Is(Variant, TEXT("display_label"), TEXT("Submit Placement")) &&
        Is(Variant, TEXT("interaction_kind"), TEXT("multi_model_placement")) && Is(Variant, TEXT("proposal_schema_ref"), PlacementSchema) &&
        Strings(Variant, TEXT("required_inputs"), {TEXT("model_poses")}) &&
        Size(Constraints, 12) && Strings(Constraints, TEXT("candidate_option_ids"), {TEXT("submit_parameterized_payload")}) &&
        Strings(Constraints, TEXT("entity_kinds"), {TEXT("unit"), TEXT("model")}) &&
        Strings(Constraints, TEXT("placement_kinds"), {TEXT("deployment")}) &&
        Integer(Constraints, TEXT("exact_model_count"), 11) && Integer(Constraints, TEXT("minimum_selections"), 11) &&
        Integer(Constraints, TEXT("maximum_selections"), 11) && Flag(Constraints, TEXT("must_preserve_coherency"), true) &&
        Null(Constraints, TEXT("maximum_distance_in")) && Null(Constraints, TEXT("minimum_enemy_distance_in")) &&
        Null(Constraints, TEXT("may_enter_engagement_range")) && Is(Constraints, TEXT("proposal_schema_ref"), PlacementSchema) &&
        Is(Constraints, TEXT("submission_schema_ref"), TEXT("parameterized-submission.schema.json"));
}

bool IssuedPlacement(const FObject& View, const FObject& Proposal, const FCheckpoint& Checkpoint, FString& RuleId)
{
    const auto Decision = Child(View, TEXT("pending_decision"));
    const auto Option = Single(Decision, TEXT("options"));
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Context = Child(Proposal, TEXT("context"));
    const auto Selection = Child(Child(View, TEXT("battlefield_view")), TEXT("interaction"));
    FString SourceRequest, SourceResult;
    return Size(Decision, 8) && Is(Decision, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) &&
        Is(Decision, TEXT("actor_id"), PlayerA) && Is(Decision, TEXT("request_id"), Checkpoint.RequestId) &&
        Is(Decision, TEXT("decision_type"), DecisionType) && Flag(Decision, TEXT("is_parameterized"), true) &&
        Size(Option, 3) && Is(Option, TEXT("option_id"), TEXT("submit_parameterized_payload")) &&
        Is(Option, TEXT("label"), TEXT("Submit Parameterized Payload")) && Size(Child(Option, TEXT("payload")), 1) &&
        Is(Child(Option, TEXT("payload")), TEXT("submission_kind"), TEXT("parameterized")) &&
        Size(Payload, 1) && Size(Proposal, 22) && SameObject(Child(Payload, TEXT("proposal_request")), Proposal) &&
        Is(Proposal, TEXT("actor_id"), PlayerA) && Is(Proposal, TEXT("player_id"), PlayerA) &&
        Is(Proposal, TEXT("request_id"), Checkpoint.RequestId) && Is(Proposal, TEXT("game_id"), Checkpoint.GameId) &&
        Is(Proposal, TEXT("ruleset_descriptor_hash"), Checkpoint.Ruleset) &&
        Is(Proposal, TEXT("decision_type"), DecisionType) && Is(Proposal, TEXT("setup_step"), TEXT("deploy_armies")) &&
        Is(Proposal, TEXT("proposal_kind"), ProposalKind) && Is(Proposal, TEXT("placement_kind"), TEXT("deployment")) &&
        Alias(Proposal, TEXT("source_decision_request_id"), TEXT("view-request-"), SourceRequest) &&
        !Same(SourceRequest, Checkpoint.RequestId) &&
        Alias(Proposal, TEXT("source_decision_result_id"), TEXT("view-result-"), SourceResult) &&
        Size(Context, 2) && Flag(Context, TEXT("is_attached_rules_unit"), true) &&
        Is(Context, TEXT("source_rule_id"), TEXT("core_rules_deploy_armies")) && Id(Proposal, TEXT("unit_instance_id"), RuleId) &&
        Interaction(Child(Decision, TEXT("interaction")), RuleId) && Size(Selection, 5) &&
        Is(Selection, TEXT("request_id"), Checkpoint.RequestId) && Strings(Selection, TEXT("selected_or_acting_entity_ids"), {*RuleId}) &&
        Items(Selection, TEXT("legal_candidate_refs"), 0) && Items(Selection, TEXT("measurement_overlays"), 0) &&
        Items(Selection, TEXT("path_overlays"), 0);
}

// A deliberately narrow public roster. These are the three supported
// datasheets and their display dimensions, never an attachment eligibility test.
struct FUnitSpec
{
    const TCHAR* Sheet;
    const TCHAR* FirstProfile;
    int32 Count;
    int32 Points;
    int32 Wounds;
    double LengthMm, WidthMm, HeightMm;
    const TCHAR* PointsName;
    // SHA-256 of the complete public source_metadata object in canonical
    // Core 49.5.0 JSON, separately for the unit and its first model profile.
    const TCHAR* UnitSources;
    const TCHAR* FirstProfileSources;
};

constexpr FUnitSpec Leader{TEXT("000001589"), TEXT("000001589:infernal-enrapturess"), 1, 60, 3, 60, 35.5, 90, TEXT("infernal-enrapturess"),
    TEXT("27607db6237911cb571b106789f6a08e791c5cc0edf805085fb4ceb03baa7bee"),
    TEXT("e273785c79d1bf4d7d437e37cc0d631c9e164629e390381e6e2cdb9c6fa4c832")};
constexpr FUnitSpec Guard{TEXT("000001142"), TEXT("000001142:alluress"), 10, 90, 1, 25, 25, 40, TEXT("daemonettes"),
    TEXT("8c51470c5b903b406110e82b6705f11de013e02cf208b0cc910d3610b6748409"),
    TEXT("2f110237218924fe5fcf3d22c7b6f7392d43a15f604b8d62a8d75e49aba53ec8")};
constexpr FUnitSpec Defender{TEXT("000001148"), TEXT("000001148:belakor-epic-hero"), 1, 390, 20, 100, 100, 170, TEXT("belakor"),
    TEXT("6bdf275fb47716718fe86299ee9dc812a1907298a3d87bd5dc82a712538471e4"),
    TEXT("8d33d402700ea21aacbfe046d454618f1f128a836609ea37cd45a93d5b032a52")};
constexpr auto GuardProfile = TEXT("000001142:daemonettes");
constexpr auto GuardSources = TEXT("a57f550af84ef9f9ebde43c57c9a7a4190e7f6c7335fcfa968f3570324608816");

bool Roster(const FObject& Row, bool bAttacker, FString& Army)
{
    const auto Detachment = Child(Row, TEXT("detachment_selection"));
    const auto Warlord = Child(Row, TEXT("warlord_selection"));
    return Size(Row, 16) && Source(Row) && Rules(Row, CatalogVersion) && Id(Row, TEXT("army_id"), Army) &&
        Is(Row, TEXT("player_id"), bAttacker ? PlayerA : PlayerB) &&
        Is(Row, TEXT("force_disposition_id"), bAttacker ? TEXT("take-and-hold") : TEXT("purge-the-foe")) &&
        Is(Row, TEXT("battle_size"), TEXT("strike_force")) &&
        Is(Row, TEXT("points_source_package_id"), TEXT("gw-11e-mfm-2026-12")) &&
        Items(Row, TEXT("enhancement_assignments"), 0) && Items(Row, TEXT("enhancement_point_values"), 0) &&
        Items(Row, TEXT("dedicated_transport_manifests"), 0) && Items(Row, TEXT("attachment_declarations"), bAttacker ? 1 : 0) &&
        Size(Detachment, 4) && Is(Detachment, TEXT("faction_id"), TEXT("chaos-daemons")) &&
        Items(Detachment, TEXT("enhancement_ids"), 0) && Items(Detachment, TEXT("stratagem_ids"), 0) &&
        (bAttacker ? Strings(Detachment, TEXT("detachment_ids"), {TEXT("daemonic-incursion")}) :
            Strings(Detachment, TEXT("detachment_ids"), {TEXT("cavalcade-of-chaos"), TEXT("shadow-legion")})) &&
        Size(Warlord, 4) && Is(Warlord, TEXT("source_id"), bAttacker ?
            TEXT("player-army-list:monster-mash:warlord") : TEXT("player-army-list:cavalcade-shadow-bloodthirster:warlord")) &&
        Is(Warlord, TEXT("model_profile_id"), bAttacker ? Leader.FirstProfile : Defender.FirstProfile) &&
        Integer(Warlord, TEXT("model_index"), 1);
}

FObject BySelection(const FObject& Row, const TCHAR* Key, int32 Count, const FString& Selection)
{
    const auto* Entries = Items(Row, Key, Count);
    if (!Entries) { return {}; }
    for (const auto& Entry : *Entries)
    {
        const auto Object = AsObject(Entry);
        if (Is(Object, TEXT("unit_selection_id"), Selection)) { return Object; }
    }
    return {};
}

bool SelectionMatches(const FObject& Row, const FString& Army, const FString& Selection, const FString& Unit, const FUnitSpec& Spec)
{
    // Section 25's physical instance join uses the army and original
    // selection. Verify the issued unit ID, never create a replacement ID.
    if (!Unit.StartsWith(Army + TEXT(":"), ESearchCase::CaseSensitive) ||
        !Same(Unit.Mid(Army.Len() + 1), Selection)) { return false; }
    const int32 Units = Is(Row, TEXT("player_id"), PlayerA) ? 2 : 1;
    const auto Selected = BySelection(Row, TEXT("unit_selections"), Units, Selection);
    const auto Price = BySelection(Row, TEXT("unit_points"), Units, Selection);
    const FString PriceSheet = FString(TEXT("gw-11e-mfm-2026-12:faction:chaos-daemons:unit:units-")) + Spec.PointsName;
    const FString PriceLine = PriceSheet + TEXT(":cost:your-unit-costs");
    const auto* Profiles = Items(Selected, TEXT("model_profile_selections"), Spec.Count == 1 ? 1 : 2);
    return Profiles && Size(Selected, 5) && Is(Selected, TEXT("datasheet_id"), Spec.Sheet) &&
        Items(Selected, TEXT("mustering_option_selections"), 0) && Items(Selected, TEXT("wargear_selections"), 0) &&
        Size(Price, 3) && Integer(Price, TEXT("points"), Spec.Points) &&
        Is(Price, TEXT("source_id"), PriceSheet + TEXT(";") + PriceLine + TEXT(";") + PriceLine + TEXT(":1")) &&
        Is(AsObject((*Profiles)[0]), TEXT("model_profile_id"), Spec.FirstProfile) &&
        Integer(AsObject((*Profiles)[0]), TEXT("model_count"), 1) &&
        (Spec.Count == 1 || (Is(AsObject((*Profiles)[1]), TEXT("model_profile_id"), GuardProfile) &&
            Integer(AsObject((*Profiles)[1]), TEXT("model_count"), Spec.Count - 1)));
}

bool Geometry(const FObject& Model, const FObject& Card, const FUnitSpec& Spec, const FString& Profile)
{
    const auto Physical = Child(Model, TEXT("geometry"));
    const auto Shape = Child(Physical, TEXT("support_shape"));
    const auto Center = Child(Shape, TEXT("center"));
    const auto Base = Child(Card, TEXT("base_size"));
    const auto Display = Child(Card, TEXT("geometry"));
    const auto Part = Single(Display, TEXT("parts"));
    const bool bOval = Spec.LengthMm != Spec.WidthMm;
    const auto Kind = bOval ? TEXT("oval") : TEXT("circular");
    const double Length = Spec.LengthMm / 25.4;
    const double Width = Spec.WidthMm / 25.4;
    // All four profiles use a single catalog footprint. Equal dimensions
    // alone cannot identify which Bodyguard profile supplied the geometry.
    for (const auto& Record : {Physical, Display})
    {
        if (!Is(Record, TEXT("geometry_source_kind"), TEXT("catalog_geometry_record")) ||
            !Is(Record, TEXT("geometry_source_id"), TEXT("model-geometry:") + Profile) ||
            !Is(Record, TEXT("height_source_kind"), TEXT("catalog_geometry_record")) ||
            !Is(Record, TEXT("height_source_id"), Profile + TEXT(":height")) ||
            !Dimension(Record, TEXT("height_inches"), Spec.HeightMm / 25.4)) { return false; }
    }
    if (!Size(Physical, 8) || !Size(Display, 7) || !Size(Part, 6) || !Size(Base, 5) ||
        !Is(Base, TEXT("base_size_id"), TEXT("base-size:") + Profile) || !Is(Physical, TEXT("measurement_basis"), TEXT("base")) ||
        !Size(Shape, 7) || !Size(Center, 2) || !Dimension(Center, TEXT("x_inches"), 0) || !Dimension(Center, TEXT("y_inches"), 0) ||
        !Dimension(Shape, TEXT("rotation_degrees"), 0) || !Items(Shape, TEXT("vertices"), 0) ||
        !SameObject(Shape, Single(Physical, TEXT("measurement_shapes"))) ||
        !Is(Base, TEXT("kind"), Kind) || !Is(Display, TEXT("footprint_kind"), Kind) ||
        !Is(Part, TEXT("part_id"), TEXT("base")) || !Is(Part, TEXT("footprint_kind"), Kind) ||
        !Dimension(Part, TEXT("offset_x_inches"), 0) || !Dimension(Part, TEXT("offset_y_inches"), 0) ||
        !Dimension(Part, TEXT("radius_x_inches"), Length / 2) || !Dimension(Part, TEXT("radius_y_inches"), Width / 2))
    { return false; }
    if (bOval)
    {
        return Is(Shape, TEXT("kind"), TEXT("ellipse")) && Null(Shape, TEXT("radius_inches")) &&
            Dimension(Shape, TEXT("length_inches"), Length) && Dimension(Shape, TEXT("width_inches"), Width) &&
            Null(Base, TEXT("diameter_mm")) && Dimension(Base, TEXT("length_mm"), Spec.LengthMm) &&
            Dimension(Base, TEXT("width_mm"), Spec.WidthMm);
    }
    return Is(Shape, TEXT("kind"), TEXT("circle")) && Null(Shape, TEXT("length_inches")) && Null(Shape, TEXT("width_inches")) &&
        Dimension(Shape, TEXT("radius_inches"), Width / 2) && Dimension(Base, TEXT("diameter_mm"), Spec.WidthMm) &&
        Null(Base, TEXT("length_mm")) && Null(Base, TEXT("width_mm"));
}

bool VisibleCard(const FObject& Card, const FString& UnitId, const FUnitSpec& Spec, const TCHAR* ExpectedSources)
{
    const auto Redaction = Child(Card, TEXT("redaction"));
    const auto Metadata = Child(Card, TEXT("source_metadata"));
    // Equal bases do not establish which profile supplied the card. Some
    // profiles cite catalog entries without an explicit geometry source.
    return Size(Metadata, 3) && Source(Metadata) && Same(ProjectionHash(Metadata), ExpectedSources) &&
        Is(Card, TEXT("unit_instance_id"), UnitId) &&
        Is(Card, TEXT("datasheet_id"), Spec.Sheet) && Is(Card, TEXT("visible_status"), TEXT("visible")) &&
        Flag(Redaction, TEXT("hidden"), false) && Null(Redaction, TEXT("reason"));
}

// Check both representations of the same Core pose. Geometry conversions
// permit a tolerance, but an edited position or facing must round-trip exactly.
bool MatchesPose(const FObject& Pose, bool bBoard, FVector2D PositionInches, double FacingDegrees)
{
    const auto Position = Child(Pose, TEXT("position"));
    const auto Facing = bBoard ? Pose : Child(Pose, TEXT("facing"));
    return Size(Pose, 2) && Size(Position, 3) && (bBoard || Size(Facing, 1)) &&
        ExactCoordinate(Position, bBoard ? TEXT("x_inches") : TEXT("x"), PositionInches.X) &&
        ExactCoordinate(Position, bBoard ? TEXT("y_inches") : TEXT("y"), PositionInches.Y) &&
        ExactCoordinate(Position, bBoard ? TEXT("z_inches") : TEXT("z"), 0) &&
        ExactCoordinate(Facing, bBoard ? TEXT("facing_degrees") : TEXT("degrees"), FacingDegrees);
}

bool OwnerMatches(const FObject& Object, const FString& ArmyId, const TCHAR* Player)
{
    return Is(Object, TEXT("army_id"), ArmyId) && Is(Object, TEXT("player_id"), Player);
}

struct FInventory
{
    FObject Units, Cards, Models;
    const FArray* Requested;
    const FReviewedPlacement* Expected;
    FLiveCoreDeploymentRequest& Offer;
    FString& DefenderModel;
    const TArray<FLiveCoreTerrainArea>& LayoutAreas;
    TSet<FString> Seen;

    bool CheckUnit(const FString& UnitId, const FUnitSpec& Spec, int32 Offset,
        const FObject& Placement, const FString& Army)
    {
        const bool bDefender = Offset == INDEX_NONE;
        const bool bPlaced = bDefender || Expected;
        const auto Owner = bDefender ? PlayerB : PlayerA;
        const auto Unit = Child(Units, *UnitId);
        const auto* Members = Items(Unit, TEXT("model_instance_ids"), Spec.Count);
        const auto* Rows = Items(Placement, TEXT("model_placements"), Spec.Count);
        if (!Members || !VisibleCard(Unit, UnitId, Spec, Spec.UnitSources) || !Is(Unit, TEXT("owner_player_id"), Owner) ||
            (bPlaced && (!Rows || !Size(Placement, 4) || !OwnerMatches(Placement, Army, Owner) ||
                !Is(Placement, TEXT("unit_instance_id"), UnitId)))) { return false; }

        for (int32 Index = 0; Index < Spec.Count; ++Index)
        {
            FString Member;
            if (!Id((*Members)[Index], Member) || Seen.Contains(Member) || Field(Units, *Member) || Same(Member, Offer.UnitId))
            { return false; }
            const auto Model = Child(Models, *Member);
            const auto Context = Child(Model, TEXT("state_context"));
            const auto Card = Child(Cards, *Member);
            const auto Profile = Index == 0 ? Spec.FirstProfile : GuardProfile;
            // Native 49.5.0 muster numbers models from one within each
            // profile. Check the issued bearer without replacing its ID.
            const int32 Ordinal = Index == 0 ? 1 : Index;
            if (!Same(Member, FString::Printf(TEXT("%s:%s:%03d"), *UnitId, Profile, Ordinal))) { return false; }
            if (!Size(Model, 9) || !Is(Model, TEXT("entity_kind"), TEXT("model")) ||
                !Is(Model, TEXT("model_instance_id"), Member) || !Is(Model, TEXT("unit_instance_id"), UnitId) ||
                !Is(Model, TEXT("rules_unit_instance_id"), bDefender ? UnitId : Offer.UnitId) ||
                !Is(Model, TEXT("owner_player_id"), Owner) ||
                !Is(Model, TEXT("state"), bPlaced ? TEXT("placed") : TEXT("undeployed")) ||
                !Size(Context, 2) || !Null(Context, TEXT("reserve_kind")) || !Null(Context, TEXT("transport_unit_instance_id")) ||
                !VisibleCard(Card, UnitId, Spec, Index == 0 ? Spec.FirstProfileSources : GuardSources) ||
                !Is(Card, TEXT("model_instance_id"), Member) ||
                !Is(Card, TEXT("model_profile_id"), Profile) ||
                !Integer(Card, TEXT("starting_wounds"), Spec.Wounds) || !Integer(Card, TEXT("wounds_remaining"), Spec.Wounds) ||
                !Geometry(Model, Card, Spec, Profile)) { return false; }

            FVector2D Position(40.8, 2.4);
            double Facing = 0.0;
            if (bDefender) { DefenderModel = Member; }
            else
            {
                // Use the wire dimensions of this model's support in the preview.
                const auto Shape = Child(Child(Model, TEXT("geometry")), TEXT("support_shape"));
                auto& Checked = Offer.Members.AddDefaulted_GetRef();
                Checked.ModelId = Member;
                Checked.PhysicalUnitId = UnitId;
                if (Spec.LengthMm != Spec.WidthMm)
                {
                    FLiveCoreEllipse Oval;
                    if (!Number(Shape, TEXT("length_inches"), Oval.LengthInches) ||
                        !Number(Shape, TEXT("width_inches"), Oval.WidthInches) ||
                        !Number(Shape, TEXT("rotation_degrees"), Oval.RotationDegrees)) { return false; }
                    Checked.Ellipse = Oval;
                }
                else if (!Number(Shape, TEXT("radius_inches"), Checked.RadiusInches)) { return false; }

                const int32 Slot = Offset + Index;
                if (Expected)
                {
                    const auto& Pose = Expected->Poses[Slot];
                    if (!(Checked == Expected->Offer.Members[Slot]) || !Same(Pose.ModelId, Member) ||
                        !Pose.Waypoints.IsEmpty()) { return false; }
                    Position = Pose.PositionInches;
                    Facing = Pose.FacingDegrees;
                }
                else if (!Is((*Requested)[Slot], Member) || !Null(Model, TEXT("pose"))) { return false; }
            }
            if (bPlaced)
            {
                const auto Row = AsObject((*Rows)[Index]);
                if (!Size(Row, 5) || !OwnerMatches(Row, Army, Owner) || !Is(Row, TEXT("unit_instance_id"), UnitId) ||
                    !Is(Row, TEXT("model_instance_id"), Member) ||
                    !MatchesPose(Child(Row, TEXT("pose")), false, Position, Facing) ||
                    !MatchesPose(Child(Model, TEXT("pose")), true, Position, Facing)) { return false; }
            }
            Seen.Add(Member);
        }
        return true;
    }
};

bool TurnPositionEvidence(const FObject& Component, const FArray& Evaluated,
    const TArray<FLiveCoreTerrainArea>& LayoutAreas)
{
    const auto* Areas = Items(Field(Component, TEXT("logical_terrain_area_ids")));
    const auto* Witnesses = Items(Field(Component, TEXT("objective_marker_witnesses")));
    if (!Areas || !Witnesses) { return false; }
    TSet<FString> AreaIds, MarkerIds;
    for (const auto& Area : *Areas)
    {
        FString AreaId;
        // Core determines proximity. Check only that its references belong to
        // this layout. Several physical areas can share a logical area.
        if (!Id(Area, AreaId) || AreaIds.Contains(AreaId) ||
            !LayoutAreas.ContainsByPredicate([&AreaId](const FLiveCoreTerrainArea& Row)
            { return Same(Row.LogicalId, AreaId); })) { return false; }
        AreaIds.Add(AreaId);
    }
    for (const auto& Value : *Witnesses)
    {
        const auto Witness = AsObject(Value);
        const auto* Models = Items(Field(Witness, TEXT("model_instance_ids")));
        FString MarkerId;
        if (!Size(Witness, 2) || !Id(Witness, TEXT("objective_marker_id"), MarkerId) || MarkerIds.Contains(MarkerId) ||
            !Models || Models->IsEmpty() || Models->Num() > Evaluated.Num() ||
            !LayoutAreas.ContainsByPredicate([&MarkerId](const FLiveCoreTerrainArea& Row)
            { return Same(Row.ObjectiveId, MarkerId); })) { return false; }
        MarkerIds.Add(MarkerId);
        TSet<FString> ModelIds;
        for (const auto& Model : *Models)
        {
            FString ModelId;
            if (!Id(Model, ModelId) || ModelIds.Contains(ModelId) ||
                !Evaluated.ContainsByPredicate([&](const FValue& Item) { return Is(Item, ModelId); })) { return false; }
            ModelIds.Add(ModelId);
        }
    }
    return true;
}

// Bind each physical component to its rules unit independently of row order.
bool TurnMembership(const FObject& Snapshot, const FInventory& Inventory, const FString& DefenderUnit,
    const TCHAR* ActivePlayer, int32 RoundNumber, TMap<FString, FObject>& ByUnit)
{
    const auto* Rows = Items(Snapshot, TEXT("rules_unit_memberships"), 2);
    if (!Rows || !Is(Snapshot, TEXT("game_id"), Inventory.Offer.GameId) ||
        !Is(Snapshot, TEXT("active_player_id"), ActivePlayer) || !Integer(Snapshot, TEXT("battle_round"), RoundNumber)) { return false; }
    const auto& GuardUnit = Inventory.Offer.Members[0].PhysicalUnitId;
    const auto& LeaderUnit = Inventory.Offer.Members.Last().PhysicalUnitId;
    for (const auto& Value : *Rows)
    {
        const auto Row = AsObject(Value);
        const bool bDefender = Is(Row, TEXT("rules_unit_instance_id"), DefenderUnit);
        const auto* Components = Items(Row, TEXT("component_memberships"), bDefender ? 1 : 2);
        if (!Size(Row, 2) || !Components ||
            (!bDefender && !Is(Row, TEXT("rules_unit_instance_id"), Inventory.Offer.UnitId))) { return false; }
        for (const auto& Part : *Components)
        {
            const auto Component = AsObject(Part);
            FString UnitId;
            if (!Size(Component, 4) || !Id(Component, TEXT("unit_instance_id"), UnitId) || ByUnit.Contains(UnitId) ||
                (bDefender ? !Same(UnitId, DefenderUnit) : !Same(UnitId, GuardUnit) && !Same(UnitId, LeaderUnit)))
            { return false; }
            const int32 Count = Same(UnitId, GuardUnit) ? Guard.Count : 1;
            const auto* Ids = Items(Component, TEXT("evaluated_model_instance_ids"), Count);
            const auto* Card = Items(Child(Inventory.Units, *UnitId), TEXT("model_instance_ids"), Count);
            if (!Ids || !Card || !TurnPositionEvidence(Component, *Ids, Inventory.LayoutAreas)) { return false; }
            for (int32 Slot = 0; Slot < Count; ++Slot)
            {
                if (!Is((*Ids)[Slot], (*Card)[Slot]->AsString())) { return false; }
            }
            ByUnit.Add(UnitId, Component);
        }
    }
    return ByUnit.Num() == 3;
}

bool TurnSnapshots(const FObject& View, const FInventory& Inventory, const FString& DefenderUnit, bool bDefenderTurn,
    FString& OutTurnDigest, bool bRoundTwo)
{
    const auto* Snapshots = Items(View, TEXT("primary_rules_unit_turn_start_snapshots"), bRoundTwo ? 3 : bDefenderTurn ? 2 : 1);
    if (!Snapshots) { return false; }
    TMap<FString, FObject> Opening, DefenderStart, NextOpening;
    for (int32 Index = 0; Index < Snapshots->Num(); ++Index)
    {
        const auto Snapshot = AsObject((*Snapshots)[Index]);
        const auto Active = Index == 1 ? PlayerB : PlayerA;
        auto& ByUnit = Index == 0 ? Opening : Index == 1 ? DefenderStart : NextOpening;
        if (!TurnMembership(Snapshot, Inventory, DefenderUnit, Active, Index == 2 ? 2 : 1, ByUnit)) { return false; }
        const FString Suffix = FString(Index == 2 ? TEXT(":round-02:") : TEXT(":round-01:")) + Active;
        if (!Size(Snapshot, 6) ||
            !Is(Snapshot, TEXT("snapshot_id"), TEXT("primary-rules-unit-turn-start:") + Inventory.Offer.GameId + Suffix) ||
            !Is(Snapshot, TEXT("source_id"), Inventory.Offer.GameId + TEXT(":primary-rules-unit-turn-start") + Suffix))
        { return false; }
    }
    // Nobody moved on this path. Compare Core's evidence without recomputing proximity.
    for (const auto& Pair : DefenderStart)
    {
        if (!SameObject(Opening.FindRef(Pair.Key), Pair.Value) ||
            (bRoundTwo && !SameObject(NextOpening.FindRef(Pair.Key), Pair.Value))) { return false; }
    }
    // Key by physical unit so a different row order in either view is harmless.
    const auto Evidence = MakeShared<FJsonObject>();
    for (const auto& Pair : Opening) { Evidence->SetObjectField(Pair.Key, Pair.Value); }
    OutTurnDigest = Digest(Evidence);
    return !OutTurnDigest.IsEmpty();
}

struct FDefenderIds
{
    FString Model, Unit;
};

bool Membership(const FObject& View, const FObject& Proposal, const FReviewedPlacement* Expected,
    FLiveCoreDeploymentRequest& Offer, FDefenderIds& DefenderIds, const TArray<FLiveCoreTerrainArea>& LayoutAreas,
    FString& OutTurnDigest, bool bDefenderTurn = false, bool bRoundTwo = false)
{
    const auto State = Child(View, TEXT("battlefield_state"));
    const auto* Rosters = Items(View, TEXT("public_army_rosters"), 2);
    const auto* Armies = Items(State, TEXT("placed_armies"), Expected ? 2 : 1);
    if (!Rosters || !Armies || !Items(State, TEXT("removed_model_ids"), 0)) { return false; }
    const auto A = AsObject((*Rosters)[0]);
    const auto B = AsObject((*Rosters)[1]);
    const auto Declaration = Single(A, TEXT("attachment_declarations"));
    const auto PlacedB = AsObject(Armies->Last());
    const auto Defence = Single(PlacedB, TEXT("unit_placements"));
    const FArray* Requested = nullptr;
    FObject Bodyguards, Commander;
    FString ArmyB, LeaderKey, GuardKey, DefenderKey, LeaderId, GuardId;
    if (!Roster(A, true, Offer.ArmyId) || !Roster(B, false, ArmyB) || Same(Offer.ArmyId, ArmyB) ||
        !Size(Declaration, 2) || !Id(Declaration, TEXT("source_unit_selection_id"), LeaderKey) ||
        !Id(Declaration, TEXT("bodyguard_unit_selection_id"), GuardKey) || Same(LeaderKey, GuardKey) ||
        !Is(Child(A, TEXT("warlord_selection")), TEXT("unit_selection_id"), LeaderKey) ||
        !Id(Child(B, TEXT("warlord_selection")), TEXT("unit_selection_id"), DefenderKey) ||
        !Size(PlacedB, 3) || !OwnerMatches(PlacedB, ArmyB, PlayerB) ||
        !Id(Defence, TEXT("unit_instance_id"), DefenderIds.Unit)) { return false; }
    if (Expected)
    {
        const auto PlacedA = AsObject((*Armies)[0]);
        const auto* Units = Items(PlacedA, TEXT("unit_placements"), 2);
        if (!Units || !Size(PlacedA, 3) || !OwnerMatches(PlacedA, Offer.ArmyId, PlayerA) ||
            !Same(Expected->Offer.ArmyId, Offer.ArmyId) || Expected->Poses.Num() != Guard.Count + Leader.Count ||
            Expected->Offer.Members.Num() != Expected->Poses.Num()) { return false; }
        Bodyguards = AsObject((*Units)[0]);
        Commander = AsObject((*Units)[1]);
        if (!Id(Bodyguards, TEXT("unit_instance_id"), GuardId) ||
            !Id(Commander, TEXT("unit_instance_id"), LeaderId)) { return false; }
    }
    else
    {
        const auto* Components = Items(Proposal, TEXT("component_unit_instance_ids"), 2);
        Requested = Items(Proposal, TEXT("model_instance_ids"), Guard.Count + Leader.Count);
        if (!Components || !Requested || !Id((*Components)[0], GuardId) || !Id((*Components)[1], LeaderId) ||
            !Items(View, TEXT("primary_rules_unit_turn_start_snapshots"), 0)) { return false; }
    }
    if (!Offer.UnitId.StartsWith(TEXT("attached-unit:"), ESearchCase::CaseSensitive) ||
        !Same(Offer.UnitId.Mid(FCString::Strlen(TEXT("attached-unit:"))), GuardId) ||
        !SelectionMatches(A, Offer.ArmyId, LeaderKey, LeaderId, Leader) ||
        !SelectionMatches(A, Offer.ArmyId, GuardKey, GuardId, Guard) ||
        !SelectionMatches(B, ArmyB, DefenderKey, DefenderIds.Unit, Defender)) { return false; }

    const auto Board = Child(Child(View, TEXT("battlefield_view")), TEXT("authoritative"));
    FInventory Inventory{Child(View, TEXT("unit_display_by_id")), Child(View, TEXT("model_display_by_id")),
        Child(Board, TEXT("models_by_id")), Requested, Expected, Offer, DefenderIds.Model, LayoutAreas, {}};
    return Size(Inventory.Units, 3) && !Field(Inventory.Units, *Offer.UnitId) &&
        Size(Inventory.Models, 12) && Size(Inventory.Cards, 12) &&
        Inventory.CheckUnit(GuardId, Guard, 0, Bodyguards, Offer.ArmyId) &&
        Inventory.CheckUnit(LeaderId, Leader, Guard.Count, Commander, Offer.ArmyId) &&
        Inventory.CheckUnit(DefenderIds.Unit, Defender, INDEX_NONE, Defence, ArmyB) && Inventory.Seen.Num() == 12 &&
        (!Expected || TurnSnapshots(View, Inventory, DefenderIds.Unit, bDefenderTurn, OutTurnDigest, bRoundTwo));
}

// Bind all public geometry (including B's position), physical cards,
// disclosures and missions. Only A's placement fields change on this path.
// Never include a player's request, aliases, cursor, or interaction overlays.
FString PublicBaseline(const FObject& View, const FLiveCoreDeploymentRequest& Offer)
{
    const auto Public = MakeShared<FJsonObject>();
    const auto Board = Child(View, TEXT("battlefield_view"));
    auto Authority = MakeShared<FJsonObject>(*Child(Board, TEXT("authoritative")));
    auto Models = MakeShared<FJsonObject>(*Child(Authority, TEXT("models_by_id")));
    for (const auto& Member : Offer.Members)
    {
        auto Row = MakeShared<FJsonObject>(*Child(Models, *Member.ModelId));
        Row->RemoveField(TEXT("state"));
        Row->RemoveField(TEXT("pose"));
        Models->SetObjectField(Member.ModelId, Row);
    }
    Authority->SetObjectField(TEXT("models_by_id"), Models);
    Public->SetObjectField(TEXT("authoritative"), Authority);
    Public->SetObjectField(TEXT("bounds"), Child(Board, TEXT("bounds")));
    auto State = MakeShared<FJsonObject>(*Child(View, TEXT("battlefield_state")));
    State->RemoveField(TEXT("placed_armies"));
    Public->SetObjectField(TEXT("battlefield_state"), State);
    for (const TCHAR* Name : {TEXT("mission_setup"), TEXT("public_army_rosters"), TEXT("public_secondary_mission_choices"),
        TEXT("public_secondary_mission_card_states"), TEXT("unit_display_by_id"), TEXT("model_display_by_id")})
    {
        Public->SetField(Name, Field(View, Name));
    }
    return Digest(Public);
}

bool FiniteInteraction(const FObject& Descriptor, EStage Stage, std::initializer_list<const TCHAR*> Options,
    const TCHAR* SelectedUnit = nullptr)
{
    const auto Constraints = Child(Descriptor, TEXT("constraints"));
    const auto Variant = Single(Descriptor, TEXT("submission_variants"));
    const auto Hints = Child(Descriptor, TEXT("display_hints"));
    const bool bForm = Stage == EStage::Form || Stage == EStage::ShootingWindow ||
        Stage == EStage::WarpSurge || Stage == EStage::BindingShadow || DeathWindow(Stage);
    const bool bUnit = Stage == EStage::Movement || Stage == EStage::DefenderMovement || Stage == EStage::ShootingUnit;
    const bool bAction = Stage == EStage::Action || Stage == EStage::DefenderAction || Stage == EStage::ShootingType;
    const auto Kind = bAction ? TEXT("finite_option_list") : bUnit ? TEXT("entity_selection") : bForm ? TEXT("opportunity_window") : TEXT("ordered_sequencing");
    const auto Input = bUnit ? TEXT("selected_entities") : bForm || bAction ? TEXT("selected_option") : TEXT("ordered_options");
    const auto Label = bAction ? TEXT("Confirm Option") : bUnit ? TEXT("Confirm Selection") : bForm ? TEXT("Resolve Opportunity") : TEXT("Confirm Order");
    return Size(Descriptor, 9) && Is(Descriptor, TEXT("schema_version"), TEXT("interaction-descriptor-v2-variants")) &&
        Is(Descriptor, TEXT("interaction_kind"), Kind) && Null(Descriptor, TEXT("proposal_kind")) &&
        Is(Descriptor, TEXT("submission_kind"), TEXT("finite")) &&
        (bAction ? SelectedUnit && Strings(Descriptor, TEXT("selected_entity_ids"), {SelectedUnit}) :
            Items(Descriptor, TEXT("selected_entity_ids"), 0) != nullptr) &&
        Strings(Descriptor, TEXT("required_inputs"), {Input}) && Size(Hints, 2) && Is(Hints, TEXT("confirm_label"), Label) &&
        (bForm ? Is(Hints, TEXT("decline_label"), TEXT("Decline")) : Null(Hints, TEXT("decline_label"))) &&
        Size(Variant, 5) && Is(Variant, TEXT("variant_id"), TEXT("finite_option")) &&
        Is(Variant, TEXT("display_label"), Label) && Is(Variant, TEXT("interaction_kind"), Kind) &&
        Null(Variant, TEXT("proposal_schema_ref")) && Strings(Variant, TEXT("required_inputs"), {Input}) &&
        Size(Constraints, 12) && Strings(Constraints, TEXT("candidate_option_ids"), Options) &&
        (bUnit ? Strings(Constraints, TEXT("entity_kinds"), {TEXT("unit")}) : Items(Constraints, TEXT("entity_kinds"), 0) != nullptr) &&
        Items(Constraints, TEXT("placement_kinds"), 0) &&
        (Stage != EStage::Order ? Integer(Constraints, TEXT("minimum_selections"), 1) && Integer(Constraints, TEXT("maximum_selections"), 1) :
            Null(Constraints, TEXT("minimum_selections")) && Null(Constraints, TEXT("maximum_selections"))) &&
        Null(Constraints, TEXT("exact_model_count")) && Null(Constraints, TEXT("must_preserve_coherency")) &&
        Null(Constraints, TEXT("maximum_distance_in")) && Null(Constraints, TEXT("minimum_enemy_distance_in")) &&
        Null(Constraints, TEXT("may_enter_engagement_range")) && Null(Constraints, TEXT("proposal_schema_ref")) &&
        Is(Constraints, TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json"));
}

bool Movement(const FObject& View, const FObject& Decision, const FLiveCoreDeploymentRequest& Offer, int32 RoundNumber)
{
    const auto Selection = Child(Child(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Ref = Single(Selection, TEXT("legal_candidate_refs"));
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Option = Single(Decision, TEXT("options"));
    const auto Unit = Child(Option, TEXT("payload"));
    const auto* Models = Items(Unit, TEXT("model_instance_ids"), Offer.Members.Num());
    if (!Models || Offer.Members.Num() != Guard.Count + Leader.Count ||
        !Size(Ref, 2) || !Is(Ref, TEXT("reference_id"), Offer.UnitId) ||
        !Is(Ref, TEXT("reference_kind"), TEXT("decision_option")) ||
        !Size(Payload, 5) || !Is(Payload, TEXT("active_player_id"), PlayerA) || !Integer(Payload, TEXT("battle_round"), RoundNumber) ||
        !Is(Payload, TEXT("game_id"), Offer.GameId) || !Is(Payload, TEXT("phase"), TEXT("movement")) ||
        !Is(Payload, TEXT("source_rule_id"), TEXT("gw-11e-core-rules:movement-phase:move-units-step")) ||
        !Size(Option, 3) || !Is(Option, TEXT("option_id"), Offer.UnitId) ||
        !Is(Option, TEXT("label"), TEXT("Daemonettes + Infernal Enrapturess")) ||
        !Size(Unit, 4) || !Is(Unit, TEXT("unit_instance_id"), Offer.UnitId) ||
        !Is(Unit, TEXT("unit_location"), TEXT("battlefield")) ||
        !Strings(Unit, TEXT("component_unit_instance_ids"),
            {*Offer.Members[0].PhysicalUnitId, *Offer.Members[Guard.Count].PhysicalUnitId}) ||
        !FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::Movement, {*Offer.UnitId})) { return false; }
    for (int32 Index = 0; Index < Models->Num(); ++Index)
    {
        if (!Is((*Models)[Index], Offer.Members[Index].ModelId)) { return false; }
    }
    return true;
}

bool DefenderMovement(const FObject& View, const FObject& Decision,
    const FLiveCoreDeploymentRequest& Offer, const FDefenderIds& DefenderIds)
{
    const auto Selection = Child(Child(View, TEXT("battlefield_view")), TEXT("interaction"));
    const auto Ref = Single(Selection, TEXT("legal_candidate_refs"));
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Option = Single(Decision, TEXT("options"));
    const auto Unit = Child(Option, TEXT("payload"));
    return Size(Ref, 2) && Is(Ref, TEXT("reference_id"), DefenderIds.Unit) &&
        Is(Ref, TEXT("reference_kind"), TEXT("decision_option")) &&
        Size(Payload, 5) && Is(Payload, TEXT("active_player_id"), PlayerB) && Integer(Payload, TEXT("battle_round"), 1) &&
        Is(Payload, TEXT("game_id"), Offer.GameId) && Is(Payload, TEXT("phase"), TEXT("movement")) &&
        Is(Payload, TEXT("source_rule_id"), TEXT("gw-11e-core-rules:movement-phase:move-units-step")) &&
        Size(Option, 3) && Is(Option, TEXT("option_id"), DefenderIds.Unit) && Is(Option, TEXT("label"), TEXT("Be'lakor")) &&
        Size(Unit, 4) && Is(Unit, TEXT("unit_instance_id"), DefenderIds.Unit) && Is(Unit, TEXT("unit_location"), TEXT("battlefield")) &&
        Strings(Unit, TEXT("component_unit_instance_ids"), {*DefenderIds.Unit}) &&
        Strings(Unit, TEXT("model_instance_ids"), {*DefenderIds.Model}) &&
        FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::DefenderMovement, {*DefenderIds.Unit});
}

bool MovementAction(const FObject& Decision, const FString& GameId, const FString& Unit, bool bDefender)
{
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto* Options = Items(Decision, TEXT("options"), bDefender ? 5 : 3);
    const auto Interaction = Child(Decision, TEXT("interaction"));
    if (!Options || !Size(Payload, 6) || !Is(Payload, TEXT("unit_instance_id"), Unit) ||
        !Is(Payload, TEXT("active_player_id"), bDefender ? PlayerB : PlayerA) || !Integer(Payload, TEXT("battle_round"), 1) ||
        !Is(Payload, TEXT("game_id"), GameId) || !Is(Payload, TEXT("phase"), TEXT("movement")) ||
        !Is(Payload, TEXT("source_rule_id"), TEXT("gw-11e-core-rules:movement-phase:move-units-step")) ||
        !(bDefender ? FiniteInteraction(Interaction, EStage::DefenderAction,
            {TEXT("advance"), TEXT("advance:fly_take_to_skies"), TEXT("normal_move"),
             TEXT("normal_move:fly_take_to_skies"), TEXT("remain_stationary")}, *Unit) :
            FiniteInteraction(Interaction, EStage::Action,
            {TEXT("advance"), TEXT("normal_move"), TEXT("remain_stationary")}, *Unit))) { return false; }
    const auto Matches = [&](int32 Index, const TCHAR* Id, const TCHAR* Label, const TCHAR* Mode, const TCHAR* BaseAction = nullptr)
    {
        const auto Row = AsObject((*Options)[Index]);
        const auto Action = Child(Row, TEXT("payload"));
        return Size(Row, 3) && Is(Row, TEXT("option_id"), Id) && Is(Row, TEXT("label"), Label) &&
            Is(Action, TEXT("movement_phase_action"), BaseAction ? BaseAction : Id) && Is(Action, TEXT("unit_instance_id"), Unit) &&
            (Mode ? Size(Action, 3) && Is(Action, TEXT("movement_mode"), Mode) :
                Size(Action, 5) && Integer(Action, TEXT("movement_inches"), 0) &&
                Items(Action, TEXT("model_movements"), 0) && Null(Action, TEXT("witness")));
    };
    return Matches(0, TEXT("advance"), TEXT("Advance"), TEXT("advance")) &&
        Matches(bDefender ? 2 : 1, TEXT("normal_move"), TEXT("Normal Move"), TEXT("normal")) &&
        Matches(bDefender ? 4 : 2, TEXT("remain_stationary"), TEXT("Remain Stationary"), nullptr) &&
        (!bDefender || (Matches(1, TEXT("advance:fly_take_to_skies"), TEXT("Advance - Take To Skies"),
            TEXT("fly_take_to_skies"), TEXT("advance")) &&
            Matches(3, TEXT("normal_move:fly_take_to_skies"), TEXT("Normal Move - Take To Skies"),
            TEXT("fly_take_to_skies"), TEXT("normal_move"))));
}

// Recognize the public catalog entry and target, without interpreting its rules.
bool IncursionCatalog(const FObject& Catalog, const TCHAR* Phase, const TCHAR* TargetPolicy)
{
    FString Record;
    const auto Definition = Child(Catalog, TEXT("definition"));
    const auto Timing = Child(Definition, TEXT("timing"));
    const auto Spec = Child(Definition, TEXT("target_spec"));
    return Size(Catalog, 5) && Alias(Catalog, TEXT("record_id"), TEXT("view-record-"), Record) &&
        Is(Catalog, TEXT("availability_kind"), TEXT("detachment")) &&
        Is(Catalog, TEXT("detachment_id"), TEXT("daemonic-incursion")) && Flag(Catalog, TEXT("disabled"), false) &&
        Size(Definition, 15) && Integer(Definition, TEXT("command_point_cost"), 1) &&
        Is(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) && Items(Definition, TEXT("eligible_roll_types"), 0) &&
        Size(Timing, 3) && Is(Timing, TEXT("phase"), Phase) && Null(Timing, TEXT("timing_window_id")) &&
        Is(Timing, TEXT("trigger_kind"), TEXT("during_phase")) &&
        Size(Spec, 8) && Flag(Spec, TEXT("enumerable"), true) && Is(Spec, TEXT("target_kind"), TEXT("friendly_unit")) &&
        Is(Spec, TEXT("target_policy_id"), TargetPolicy) &&
        Strings(Spec, TEXT("required_faction_keywords"), {TEXT("LEGIONES DAEMONICA")}) &&
        Items(Spec, TEXT("required_keywords"), 0) && Items(Spec, TEXT("required_keywords_any"), 0) &&
        Items(Spec, TEXT("excluded_keywords"), 0) && Items(Spec, TEXT("excluded_faction_keywords"), 0);
}

bool DraughtCatalog(const FObject& Catalog)
{
    const auto Definition = Child(Catalog, TEXT("definition"));
    const auto Effect = Child(Definition, TEXT("effect_payload"));
    const auto Rule = Child(Effect, TEXT("rule_ir"));
    return IncursionCatalog(Catalog, TEXT("shooting"), TEXT("not_selected_to_shoot_unit")) &&
        Is(Definition, TEXT("stratagem_id"), TEXT("000008437004")) &&
        Is(Definition, TEXT("source_id"), TEXT("phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437004")) &&
        Is(Definition, TEXT("name"), TEXT("Draught of Terror")) && Is(Definition, TEXT("category"), TEXT("battle_tactic")) &&
        Size(Effect, 2) && Flag(Effect, TEXT("requires_own_turn"), true) &&
        Is(Rule, TEXT("ir_hash"), TEXT("20be2391a5ab34d5236ec55f9494892dab95248a88035328f8071ca88f0753d6"));
}

bool WarpCatalog(const FObject& Catalog)
{
    const auto Definition = Child(Catalog, TEXT("definition"));
    const auto Effect = Child(Definition, TEXT("effect_payload"));
    const auto Policy = Child(Definition, TEXT("restriction_policy"));
    for (const TCHAR* Name : {TEXT("when_descriptor"), TEXT("target_descriptor"),
        TEXT("effect_descriptor"), TEXT("restrictions_descriptor")})
    {
        const auto Descriptor = Field(Definition, Name);
        if (!Descriptor || Descriptor->Type != EJson::String) { return false; }
    }
    return IncursionCatalog(Catalog, TEXT("charge"), TEXT("friendly_unit")) &&
        Is(Definition, TEXT("stratagem_id"), TEXT("000008437003")) &&
        Is(Definition, TEXT("source_id"), TEXT("phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437003")) &&
        Is(Definition, TEXT("name"), TEXT("Warp Surge")) && Is(Definition, TEXT("category"), TEXT("strategic_ploy")) &&
        Size(Policy, 6) && Flag(Policy, TEXT("same_stratagem_per_phase"), true) &&
        Flag(Policy, TEXT("same_unit_target_per_phase"), true) && Flag(Policy, TEXT("allow_battle_shocked_targets"), false) &&
        Flag(Policy, TEXT("once_per_battle"), false) && Flag(Policy, TEXT("once_per_turn"), false) &&
        Flag(Policy, TEXT("once_per_target_per_phase"), false) &&
        Size(Effect, 3) && Flag(Effect, TEXT("requires_own_turn"), true) &&
        Is(Effect, TEXT("target_required_contextual_status"), TEXT("warhammer_40000_11th:chaos_daemons:army_rule:shadow_of_chaos")) &&
        Is(Child(Effect, TEXT("rule_ir")), TEXT("ir_hash"), TEXT("df0a0b6b513b1835c10bc900f8cd290bf42fe6babb907dd733ace6bf0bdfb2a9"));
}

constexpr auto DeclineWindow = TEXT("decline_stratagem_window");

bool FreeDecline(const FObject& Pass)
{
    const auto Free = Child(Pass, TEXT("payload"));
    return Size(Pass, 3) && Is(Pass, TEXT("option_id"), DeclineWindow) &&
        Is(Pass, TEXT("label"), TEXT("Decline Stratagem Window")) &&
        Size(Free, 1) && Is(Free, TEXT("submission_kind"), DeclineWindow);
}

bool ShootingWindow(const FObject& View, const FObject& Decision, const FLiveCoreDeploymentRequest& Offer)
{
    const FString UseId = TEXT("use-stratagem:000008437004:target:") + Offer.UnitId;
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Context = Child(Payload, TEXT("stratagem_context"));
    const auto Trigger = Child(Context, TEXT("trigger_payload"));
    const auto* Options = Items(Decision, TEXT("options"), 2);
    FString Window;
    if (!Options || !Items(View, TEXT("public_stratagem_use_records"), 0) ||
        !FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::ShootingWindow, {DeclineWindow, *UseId}) ||
        !Size(Payload, 2) || !Flag(Payload, TEXT("finite"), true) || !Size(Context, 8) ||
        !Is(Context, TEXT("game_id"), Offer.GameId) || !Is(Context, TEXT("player_id"), PlayerA) ||
        !Is(Context, TEXT("active_player_id"), PlayerA) || !Integer(Context, TEXT("battle_round"), 1) ||
        !Is(Context, TEXT("phase"), TEXT("shooting")) || !Is(Context, TEXT("trigger_kind"), TEXT("during_phase")) ||
        !Alias(Context, TEXT("timing_window_id"), TEXT("view-window-"), Window) || !Size(Trigger, 3) ||
        !Items(Trigger, TEXT("selected_unit_instance_ids"), 0) || !Items(Trigger, TEXT("shot_unit_instance_ids"), 0) ||
        !Items(Trigger, TEXT("skipped_unit_instance_ids"), 0)) { return false; }

    const auto Use = AsObject((*Options)[1]);
    const auto Action = Child(Use, TEXT("payload"));
    const auto Target = Child(Action, TEXT("target_binding"));
    return FreeDecline(AsObject((*Options)[0])) &&
        Size(Use, 3) && Is(Use, TEXT("option_id"), UseId) && Is(Use, TEXT("label"), TEXT("Draught of Terror")) &&
        Size(Action, 5) && Is(Action, TEXT("submission_kind"), ShootingWindowType) &&
        SameObject(Context, Child(Action, TEXT("context"))) && Null(Action, TEXT("effect_selection")) &&
        Size(Target, 3) && Is(Target, TEXT("target_kind"), TEXT("friendly_unit")) &&
        Is(Target, TEXT("target_player_id"), PlayerA) && Is(Target, TEXT("target_unit_instance_id"), Offer.UnitId) &&
        DraughtCatalog(Child(Action, TEXT("catalog_record")));
}

bool DraughtResult(const FObject& View, const FCheckpoint& Checkpoint, const FString& Unit)
{
    if (!Checkpoint.PriorRequests.Contains(Checkpoint.DraughtRequest) || Checkpoint.ShootingWindowId.IsEmpty() ||
        Checkpoint.ShootingRecordId.IsEmpty() || Checkpoint.DraughtEffectDigest.IsEmpty()) { return false; }
    if (Checkpoint.DraughtChoice == ELiveCoreDraughtChoice::Pass)
    { return Checkpoint.DraughtResultId.IsEmpty() && Items(View, TEXT("public_stratagem_use_records"), 0) != nullptr; }

    const auto Use = Single(View, TEXT("public_stratagem_use_records"));
    const auto Target = Child(Use, TEXT("target_binding"));
    const auto Effect = Child(Use, TEXT("effect_payload"));
    FString Result;
    return Checkpoint.DraughtChoice == ELiveCoreDraughtChoice::Use && Size(Use, 23) &&
        Is(Use, TEXT("use_id"), DraughtUseId) && Is(Use, TEXT("command_point_transaction_id"), DraughtSpendId) &&
        Is(Use, TEXT("request_id"), Checkpoint.DraughtRequest) && Is(Use, TEXT("timing_window_id"), Checkpoint.ShootingWindowId) &&
        Alias(Use, TEXT("result_id"), TEXT("view-result-"), Result) && Is(Use, TEXT("player_id"), PlayerA) &&
        !Same(Result, Checkpoint.SelectionResult) &&
        (Checkpoint.DraughtResultId.IsEmpty() || Same(Result, Checkpoint.DraughtResultId)) &&
        !Same(Result, Checkpoint.Cursor) && !Checkpoint.HasPriorCursor(Result) &&
        Is(Use, TEXT("active_player_id"), PlayerA) && Integer(Use, TEXT("battle_round"), 1) &&
        Is(Use, TEXT("phase"), TEXT("shooting")) && Integer(Use, TEXT("command_point_cost"), 1) &&
        Items(Use, TEXT("command_point_modifier_ids"), 0) && Items(Use, TEXT("command_point_modifier_source_ids"), 0) &&
        Is(Use, TEXT("stratagem_id"), TEXT("000008437004")) && Is(Use, TEXT("handler_id"), TEXT("generic:rule-ir")) &&
        Is(Use, TEXT("source_id"), TEXT("phase17f:phase17e:stratagem:chaos-daemons:daemonic-incursion:000008437004")) &&
        Is(Use, TEXT("selected_option_id"), TEXT("use-stratagem:000008437004:target:") + Unit) &&
        Flag(Use, TEXT("effects_resolved"), true) && Null(Use, TEXT("unresolved_reason")) && Null(Use, TEXT("effect_selection")) &&
        Effect && Same(Digest(Effect), Checkpoint.DraughtEffectDigest) &&
        Strings(Use, TEXT("targeted_unit_instance_ids"), {*Unit}) && Strings(Use, TEXT("affected_unit_instance_ids"), {*Unit}) &&
        Size(Target, 3) && Is(Target, TEXT("target_kind"), TEXT("friendly_unit")) &&
        Is(Target, TEXT("target_player_id"), PlayerA) && Is(Target, TEXT("target_unit_instance_id"), Unit);
}

bool ShootingPhase(const FObject& Data, const FCheckpoint& Checkpoint)
{
    return Is(Data, TEXT("active_player_id"), Checkpoint.Stage == EStage::DefenderShooting ? PlayerB : PlayerA) && Integer(Data, TEXT("battle_round"), 1) &&
        Is(Data, TEXT("game_id"), Checkpoint.GameId) && Is(Data, TEXT("phase"), TEXT("shooting"));
}

bool ShootingUnit(const FObject& View, const FObject& Decision, const FCheckpoint& Checkpoint, const FString& Unit)
{
    constexpr auto End = TEXT("complete_shooting_phase");
    const auto* Options = Items(Decision, TEXT("options"), 2);
    const auto* Refs = Items(Child(Child(View, TEXT("battlefield_view")), TEXT("interaction")), TEXT("legal_candidate_refs"), 2);
    const auto Payload = Child(Decision, TEXT("payload"));
    if (!Options || !Refs || !Size(Payload, 4) || !ShootingPhase(Payload, Checkpoint) ||
        !DraughtResult(View, Checkpoint, Unit) ||
        !FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::ShootingUnit, {*Unit, End})) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Ref = AsObject((*Refs)[Index]);
        if (!Size(Ref, 2) || !Is(Ref, TEXT("reference_kind"), TEXT("decision_option")) ||
            !Is(Ref, TEXT("reference_id"), Index == 0 ? *Unit : End)) { return false; }
    }
    const auto Select = AsObject((*Options)[0]);
    const auto Selected = Child(Select, TEXT("payload"));
    const auto Finish = AsObject((*Options)[1]);
    const auto Skip = Child(Finish, TEXT("payload"));
    return Size(Select, 3) && Is(Select, TEXT("option_id"), Unit) &&
        Is(Select, TEXT("label"), Checkpoint.Stage == EStage::DefenderShooting ?
            TEXT("Be'lakor") : TEXT("Attached Unit: Daemonettes / Infernal Enrapturess")) &&
        Size(Selected, 1) && Is(Selected, TEXT("unit_instance_id"), Unit) &&
        Size(Finish, 3) && Is(Finish, TEXT("option_id"), End) && Is(Finish, TEXT("label"), TEXT("Complete Shooting Phase")) &&
        Size(Skip, 7) && ShootingPhase(Skip, Checkpoint) && Is(Skip, TEXT("submission_kind"), End) &&
        Is(Skip, TEXT("phase_body_status"), TEXT("shooting_phase_complete")) && Strings(Skip, TEXT("skipped_unit_ids"), {*Unit});
}

bool ShootingType(const FObject& View, const FObject& Decision, const FCheckpoint& Checkpoint, const FString& Unit,
    FString& IssuedOption)
{
    constexpr auto Normal = TEXT("normal");
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Option = Single(Decision, TEXT("options"));
    const auto Choice = Child(Option, TEXT("payload"));
    FString Request, Result;
    if (!Size(Payload, 8) || !Alias(Payload, TEXT("source_decision_request_id"), TEXT("view-request-"), Request) ||
        !Alias(Payload, TEXT("source_decision_result_id"), TEXT("view-result-"), Result) ||
        Same(Request, Checkpoint.RequestId) || Same(Request, Checkpoint.Cursor) || Checkpoint.HasPriorCursor(Request) ||
        Same(Result, Checkpoint.SelectionResult) || Same(Result, Checkpoint.Cursor) || Checkpoint.HasPriorCursor(Result) ||
        (!Checkpoint.ShooterResult.IsEmpty() && !Same(Result, Checkpoint.ShooterResult))) { return false; }

    if (Same(Request, Checkpoint.DraughtRequest) || !DraughtResult(View, Checkpoint, Unit) ||
        Is(Single(View, TEXT("public_stratagem_use_records")), TEXT("result_id"), Result)) { return false; }

    // A selected the shooter using A's issued request. B can first learn
    // the alias here after a handoff, provided it has never been used before.
    if (Checkpoint.ShooterRequest.IsEmpty())
    {
        if (!Same(Checkpoint.Viewer, PlayerB) || Checkpoint.PriorRequests.Contains(Request)) { return false; }
    }
    else if (!Same(Request, Checkpoint.ShooterRequest) || !Checkpoint.PriorRequests.Contains(Request)) { return false; }

    const auto MatchesSelection = [&](const FObject& Data)
    {
        return ShootingPhase(Data, Checkpoint) && Is(Data, TEXT("unit_instance_id"), Unit) &&
            Is(Data, TEXT("source_decision_request_id"), Request) && Is(Data, TEXT("source_decision_result_id"), Result);
    };
    return MatchesSelection(Payload) && Strings(Payload, TEXT("legal_shooting_types"), {Normal}) &&
        Size(Option, 3) && Id(Option, TEXT("option_id"), IssuedOption) && Same(IssuedOption, Normal) &&
        Is(Option, TEXT("label"), TEXT("Normal Shooting")) &&
        Size(Choice, 9) && MatchesSelection(Choice) && Is(Choice, TEXT("submission_kind"), ShootingTypeDecision) &&
        Is(Choice, TEXT("shooting_type"), Normal) &&
        FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::ShootingType, {Normal}, *Unit);
}

bool AfterFreeShooting(const FObject& View, const FCheckpoint& Checkpoint,
    const FLiveCoreDeploymentRequest& Offer)
{
    // Core supplies no Shooting source aliases here. A must already have
    // verified them. B may have missed either or both Shooting prompts.
    if (Checkpoint.DraughtChoice != ELiveCoreDraughtChoice::Pass ||
        !DraughtResult(View, Checkpoint, Offer.UnitId) ||
        (Same(Checkpoint.Viewer, PlayerA) && Checkpoint.ShooterResult.IsEmpty()) ||
        (Checkpoint.ShooterRequest.IsEmpty() ? !Checkpoint.ShooterResult.IsEmpty() :
            !Checkpoint.PriorRequests.Contains(Checkpoint.ShooterRequest) ||
            Same(Checkpoint.ShooterRequest, Checkpoint.DraughtRequest))) { return false; }

    const auto Progress = Child(View, TEXT("primary_mission_progress_state"));
    return Size(Progress, 3) && Items(Progress, TEXT("markers"), 0) &&
        Items(Progress, TEXT("condemned_selections"), 0) && Items(Progress, TEXT("consecration_designations"), 0);
}

bool WarpSurge(const FObject& View, const FObject& Decision, const FCheckpoint& Checkpoint,
    const FLiveCoreDeploymentRequest& Offer, FLiveCoreAttachedWarp& Delivery)
{
    if (!AfterFreeShooting(View, Checkpoint, Offer)) { return false; }
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Context = Child(Payload, TEXT("stratagem_context"));
    const auto* Options = Items(Decision, TEXT("options"), 3);
    FString Window;
    if (!Options || !FreeDecline(AsObject((*Options)[0])) ||
        !Size(Payload, 2) || !Flag(Payload, TEXT("finite"), true) || !Size(Context, 7) ||
        !Is(Context, TEXT("game_id"), Offer.GameId) || !Is(Context, TEXT("player_id"), PlayerA) ||
        !Is(Context, TEXT("active_player_id"), PlayerA) || !Integer(Context, TEXT("battle_round"), 1) ||
        !Is(Context, TEXT("phase"), TEXT("charge")) || !Is(Context, TEXT("trigger_kind"), TEXT("during_phase")) ||
        !Alias(Context, TEXT("timing_window_id"), TEXT("view-window-"), Window) ||
        Same(Window, Checkpoint.ShootingWindowId) || Same(Window, Checkpoint.Cursor) || Checkpoint.HasPriorCursor(Window) ||
        (!Checkpoint.WarpWindow.IsEmpty() && !Same(Window, Checkpoint.WarpWindow))) { return false; }

    // The two issued targets are physical components of the reviewed group.
    // Keep both paid choices read-only and publish just the issued decline.
    if (Offer.Members.Num() != Guard.Count + Leader.Count) { return false; }
    const auto& Guards = Offer.Members[0].PhysicalUnitId;
    const auto& Commander = Offer.Members[Guard.Count].PhysicalUnitId;
    const auto Catalog = Child(Child(AsObject((*Options)[1]), TEXT("payload")), TEXT("catalog_record"));
    const auto MatchesTarget = [&](int32 Index, const FString& Unit, FString& OptionId)
    {
        const auto Row = AsObject((*Options)[Index]);
        const auto Action = Child(Row, TEXT("payload"));
        const auto Target = Child(Action, TEXT("target_binding"));
        return Size(Row, 3) && Id(Row, TEXT("option_id"), OptionId) &&
            Same(OptionId, TEXT("use-stratagem:000008437003:target:") + Unit) && Is(Row, TEXT("label"), TEXT("Warp Surge")) &&
            Size(Action, 5) && Is(Action, TEXT("submission_kind"), ShootingWindowType) &&
            SameObject(Context, Child(Action, TEXT("context"))) && Null(Action, TEXT("effect_selection")) &&
            Size(Target, 3) && Is(Target, TEXT("target_kind"), TEXT("friendly_unit")) &&
            Is(Target, TEXT("target_player_id"), PlayerA) && Is(Target, TEXT("target_unit_instance_id"), Unit) &&
            (Index == 1 ? WarpCatalog(Catalog) : SameObject(Catalog, Child(Action, TEXT("catalog_record"))));
    };
    FString GuardOption, LeaderOption;
    if (Same(Guards, Commander) || !MatchesTarget(1, Guards, GuardOption) || !MatchesTarget(2, Commander, LeaderOption) ||
        !FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::WarpSurge, {DeclineWindow, *GuardOption, *LeaderOption}))
    { return false; }
    Delivery.WindowId = MoveTemp(Window);
    return Id(AsObject((*Options)[0]), TEXT("option_id"), Delivery.PassId);
}

bool ShadowLegionCatalog(const FObject& Catalog, bool bCommand)
{
    FString Record;
    const auto Definition = Child(Catalog, TEXT("definition"));
    const auto Timing = Child(Definition, TEXT("timing"));
    const auto Spec = Child(Definition, TEXT("target_spec"));
    const auto Effect = Child(Definition, TEXT("effect_payload"));
    const auto Policy = Child(Definition, TEXT("restriction_policy"));
    for (const TCHAR* Name : {TEXT("when_descriptor"), TEXT("target_descriptor"),
        TEXT("effect_descriptor"), TEXT("restrictions_descriptor")})
    {
        const auto Descriptor = Field(Definition, Name);
        if (!Descriptor || Descriptor->Type != EJson::String) { return false; }
    }
    // Recognize the supplied Shadow Legion record. The client never resolves
    // the target, companion or recovery rules.
    const bool bValid = Size(Catalog, 5) && Alias(Catalog, TEXT("record_id"), TEXT("view-record-"), Record) &&
        Is(Catalog, TEXT("availability_kind"), TEXT("detachment")) &&
        Is(Catalog, TEXT("detachment_id"), TEXT("shadow-legion")) && Flag(Catalog, TEXT("disabled"), false) &&
        Size(Definition, 15) && Integer(Definition, TEXT("command_point_cost"), 1) &&
        Is(Definition, TEXT("handler_id"), TEXT("generic:rule-ir")) && Items(Definition, TEXT("eligible_roll_types"), 0) &&
        Size(Timing, 3) && Null(Timing, TEXT("timing_window_id")) &&
        Size(Spec, 8) && Flag(Spec, TEXT("enumerable"), true) && Is(Spec, TEXT("target_kind"), TEXT("friendly_unit")) &&
        Is(Spec, TEXT("target_policy_id"), TEXT("friendly_unit")) && Items(Spec, TEXT("required_faction_keywords"), 0) &&
        Strings(Spec, TEXT("required_keywords"), {TEXT("SHADOW LEGION")}) &&
        Items(Spec, TEXT("required_keywords_any"), 0) && Items(Spec, TEXT("excluded_keywords"), 0) &&
        Items(Spec, TEXT("excluded_faction_keywords"), 0) &&
        Size(Policy, 6) && Flag(Policy, TEXT("same_stratagem_per_phase"), true) &&
        Flag(Policy, TEXT("same_unit_target_per_phase"), true) && Flag(Policy, TEXT("allow_battle_shocked_targets"), false) &&
        Flag(Policy, TEXT("once_per_battle"), false) && Flag(Policy, TEXT("once_per_turn"), false) &&
        Flag(Policy, TEXT("once_per_target_per_phase"), false);
    if (!bValid) { return false; }
    if (bCommand)
    {
        return Is(Definition, TEXT("stratagem_id"), TEXT("000009979004")) &&
            Is(Definition, TEXT("source_id"), TEXT("gw-11e-phase17e-exact-faction-subrules-2026-27:stratagem:chaos-daemons:shadow-legion:000009979004")) &&
            Is(Definition, TEXT("name"), TEXT("DEATH DENIED")) && Is(Definition, TEXT("category"), TEXT("battle_tactic")) &&
            Is(Timing, TEXT("phase"), TEXT("command")) && Is(Timing, TEXT("trigger_kind"), TEXT("during_phase")) &&
            Size(Effect, 2) && Flag(Effect, TEXT("requires_own_turn"), true) &&
            Is(Child(Effect, TEXT("rule_ir")), TEXT("ir_hash"), TEXT("6610a856e64124906c531360fdbf59c03960d7699331f0de13b2bede0b3831a5"));
    }
    return Is(Definition, TEXT("stratagem_id"), TEXT("000009979007")) &&
        Is(Definition, TEXT("source_id"), TEXT("gw-11e-phase17e-exact-faction-subrules-2026-27:stratagem:chaos-daemons:shadow-legion:000009979007")) &&
        Is(Definition, TEXT("name"), TEXT("BINDING SHADOW")) && Is(Definition, TEXT("category"), TEXT("strategic_ploy")) &&
        Is(Timing, TEXT("phase"), TEXT("fight")) && Is(Timing, TEXT("trigger_kind"), TEXT("end_phase")) &&
        Size(Effect, 11) && Flag(Effect, TEXT("requires_opponent_turn"), true) &&
        Flag(Effect, TEXT("target_forbidden_if_within_engagement_range"), true) &&
        Flag(Effect, TEXT("declare_fight_end_stratagem_window"), true) &&
        Flag(Effect, TEXT("companion_canonical_rules_unit"), true) &&
        Flag(Effect, TEXT("companion_forbidden_if_within_engagement_range"), true) &&
        Flag(Effect, TEXT("companion_is_stratagem_target"), true) && Flag(Effect, TEXT("companion_optional"), true) &&
        Flag(Effect, TEXT("companion_matches_target_policy"), true) &&
        Strings(Effect, TEXT("companion_faction_pair"), {TEXT("HERETIC ASTARTES"), TEXT("LEGIONES DAEMONICA")}) &&
        Is(Effect, TEXT("effect_selection_kind"), TEXT("selected_friendly_companion_unit")) &&
        Is(Child(Effect, TEXT("rule_ir")), TEXT("ir_hash"), TEXT("5c18c0a3128b6e48da355f438ad414b7c1d662a159425d1b10bd242beb9c62d9"));
}

bool DefenderStratagem(const FObject& View, const FObject& Decision, const FCheckpoint& Checkpoint,
    const FLiveCoreDeploymentRequest& Offer, const FString& DefenderUnit, FLiveCoreAttachedBinding& Binding)
{
    const bool bCommand = DeathWindow(Checkpoint.Stage);
    const bool bParticipant = !bCommand || Checkpoint.Stage == EStage::DefenderCommand;
    if (!AfterFreeShooting(View, Checkpoint, Offer) ||
        (bCommand && Checkpoint.BindingWindow.IsEmpty()) ||
        (Same(Checkpoint.Viewer, PlayerA) && Checkpoint.WarpWindow.IsEmpty())) { return false; }
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Context = Child(Payload, TEXT("stratagem_context"));
    const auto* Options = Items(Decision, TEXT("options"), 2);
    FString Window;
    // Core names the timing participant only on the first Death Denied
    // opportunity. Later requests must omit it entirely.
    const FString Participant = bCommand ?
        TEXT("stratagem:command-stratagems:") + Offer.GameId +
            TEXT(":1:player-b:player-b:gw-11e-phase17s-faction-stratagem-activation-2026-27:")
            TEXT("phase17s:stratagem:chaos-daemons:shadow-legion:000009979004:phase:command") :
        FString(TEXT("stratagem:end-fight:1:player-a:player-b:player-b:gw-11e-phase17s-faction-stratagem-activation-2026-27:")
            TEXT("phase17s:stratagem:chaos-daemons:shadow-legion:000009979007:phase:fight"));
    if (!Options || !FreeDecline(AsObject((*Options)[0])) ||
        !Size(Payload, bParticipant ? 3 : 2) || !Flag(Payload, TEXT("finite"), true) ||
        (bParticipant && !Is(Payload, TEXT("timing_participant_id"), Participant)) ||
        !Size(Context, 7) || !Is(Context, TEXT("game_id"), Offer.GameId) ||
        !Is(Context, TEXT("active_player_id"), bCommand ? PlayerB : PlayerA) || !Is(Context, TEXT("player_id"), PlayerB) ||
        !Integer(Context, TEXT("battle_round"), 1) || !Is(Context, TEXT("phase"), bCommand ? TEXT("command") : TEXT("fight")) ||
        !Is(Context, TEXT("trigger_kind"), bCommand ? TEXT("during_phase") : TEXT("end_phase")) ||
        !Alias(Context, TEXT("timing_window_id"), TEXT("view-window-"), Window) ||
        Same(Window, Checkpoint.WarpWindow) || Same(Window, Checkpoint.ShootingWindowId) ||
        (bCommand ? Same(Window, Checkpoint.BindingWindow) :
            !Checkpoint.BindingWindow.IsEmpty() && !Same(Window, Checkpoint.BindingWindow))) { return false; }

    const auto Row = AsObject((*Options)[1]);
    const auto Action = Child(Row, TEXT("payload"));
    const auto Target = Child(Action, TEXT("target_binding"));
    FString OptionId;
    if (Same(Checkpoint.Viewer, PlayerB))
    {
        Binding.WindowId = Window;
        if (!Id(AsObject((*Options)[0]), TEXT("option_id"), Binding.PassId)) { return false; }
    }
    const TCHAR* TargetPrefix = bCommand ? TEXT("use-stratagem:000009979004:target:") : TEXT("use-stratagem:000009979007:target:");
    return Size(Row, 3) && Id(Row, TEXT("option_id"), OptionId) &&
        Same(OptionId, TargetPrefix + DefenderUnit) &&
        Is(Row, TEXT("label"), bCommand ? TEXT("DEATH DENIED") : TEXT("BINDING SHADOW")) && Size(Action, 5) &&
        Is(Action, TEXT("submission_kind"), ShootingWindowType) && SameObject(Context, Child(Action, TEXT("context"))) &&
        Null(Action, TEXT("effect_selection")) && ShadowLegionCatalog(Child(Action, TEXT("catalog_record")), bCommand) &&
        Size(Target, 3) && Is(Target, TEXT("target_kind"), TEXT("friendly_unit")) &&
        Is(Target, TEXT("target_player_id"), PlayerB) && Is(Target, TEXT("target_unit_instance_id"), DefenderUnit) &&
        FiniteInteraction(Child(Decision, TEXT("interaction")), Checkpoint.Stage, {DeclineWindow, *OptionId});
}

bool BattleDecision(const FObject& View, const FObject& Decision, const FCheckpoint& Checkpoint,
    const FString& DefenderUnit)
{
    const auto Selection = Child(Child(View, TEXT("battlefield_view")), TEXT("interaction"));
    if (!Size(Decision, 8) || !Is(Decision, TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")) ||
        !Is(Decision, TEXT("request_id"), Checkpoint.RequestId)) { return false; }
    if (Checkpoint.Stage == EStage::Overwatch || Checkpoint.Stage == EStage::DefenderOverwatch)
    {
        const bool bTurnB = Checkpoint.Stage == EStage::DefenderOverwatch;
        return Is(Decision, TEXT("actor_id"), bTurnB ? PlayerA : PlayerB) &&
            Is(Decision, TEXT("decision_type"), OverwatchType) && Flag(Decision, TEXT("is_parameterized"), true) &&
            ReadOverwatch(View, Decision, Checkpoint.RequestId, bTurnB);
    }
    const bool bMovement = Checkpoint.Stage == EStage::Movement || Checkpoint.Stage == EStage::RoundTwoMovement ||
        Checkpoint.Stage == EStage::DefenderMovement;
    const bool bAActs = (Checkpoint.Stage >= EStage::Movement && Checkpoint.Stage < EStage::BindingShadow) ||
        Checkpoint.Stage == EStage::RoundTwoMovement;
    return Is(Decision, TEXT("actor_id"), bAActs ? PlayerA : PlayerB) &&
        Is(Decision, TEXT("decision_type"), Checkpoint.Stage == EStage::ShootingType ? ShootingTypeDecision :
            (Checkpoint.Stage == EStage::ShootingUnit || Checkpoint.Stage == EStage::DefenderShooting) ? ShootingUnitType :
            (Checkpoint.Stage == EStage::ShootingWindow || Checkpoint.Stage == EStage::WarpSurge ||
                Checkpoint.Stage == EStage::BindingShadow || DeathWindow(Checkpoint.Stage)) ? ShootingWindowType :
            (Checkpoint.Stage == EStage::Action || Checkpoint.Stage == EStage::DefenderAction) ? ActionType :
            bMovement ? MovementType :
            (Checkpoint.Stage == EStage::Form || Checkpoint.Stage == EStage::RoundTwoForm) ? FormType : SequencingType) &&
        Flag(Decision, TEXT("is_parameterized"), false) && Size(Selection, 5) &&
        Is(Selection, TEXT("request_id"), Checkpoint.RequestId) &&
        (Checkpoint.Stage == EStage::DefenderAction ?
            Strings(Selection, TEXT("selected_or_acting_entity_ids"), {*DefenderUnit}) :
            Checkpoint.Stage == EStage::Action || Checkpoint.Stage == EStage::ShootingType ?
            Strings(Selection, TEXT("selected_or_acting_entity_ids"), {*Checkpoint.Expected->Offer.UnitId}) :
            Items(Selection, TEXT("selected_or_acting_entity_ids"), 0) != nullptr) &&
        Items(Selection, TEXT("legal_candidate_refs"),
            (Checkpoint.Stage == EStage::ShootingUnit || Checkpoint.Stage == EStage::DefenderShooting) ? 2 :
            bMovement ? 1 : 0) &&
        Items(Selection, TEXT("measurement_overlays"), 0) &&
        Items(Selection, TEXT("path_overlays"), 0);
}

FString CatalogRecord(const TCHAR* Ability)
{
    return FString(SourcePackage) + TEXT(":catalog-ability:000001148:") + Ability;
}

// B owns this round-start tier during A's first Command phase. The two
// participants identify the defender through different public entity types.
bool Sequencing(const FObject& Decision, const FCheckpoint& Checkpoint, const FDefenderIds& DefenderIds,
    FLiveCoreAttachedOrder& Order)
{
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto Conflict = Child(Payload, TEXT("sequencing_conflict"));
    const auto Window = Child(Conflict, TEXT("timing_window"));
    const auto Timing = Child(Window, TEXT("descriptor"));
    const auto* Options = Items(Decision, TEXT("options"), 2);
    const auto* Participants = Items(Payload, TEXT("participants"), 2);
    const bool bRoundTwo = Checkpoint.Stage == EStage::RoundTwoOrder;
    const int32 RoundNumber = bRoundTwo ? 2 : 1;
    const FString ConflictId = TEXT("timing-batch:battle-round-start:") + Checkpoint.GameId +
        (bRoundTwo ? TEXT(":2:generation-0:tier-2") : TEXT(":1:generation-0:tier-2"));
    const FString DescriptorId = TEXT("timing-window:") + Checkpoint.GameId +
        (bRoundTwo ? TEXT(":round-02:battle-round:start:descriptor") : TEXT(":round-01:battle-round:start:descriptor"));
    FString WindowId;
    if (!Options || !Participants || !Size(Payload, 7) || !Flag(Payload, TEXT("secret"), false) ||
        !Is(Payload, TEXT("sequencing_model"), TEXT("select_next_participant")) ||
        !Is(Payload, TEXT("sequencing_source_rule_id"), TEXT("gw-11e-core-sequencing:rules-sequencing")) ||
        !Integer(Payload, TEXT("eligible_tier"), 2) || !Items(Payload, TEXT("previously_selected_participant_ids"), 0) ||
        !Size(Conflict, 6) || !Is(Conflict, TEXT("conflict_id"), ConflictId) || !Is(Conflict, TEXT("game_id"), Checkpoint.GameId) ||
        !Is(Conflict, TEXT("active_player_id"), PlayerA) || !Strings(Conflict, TEXT("player_ids"), {PlayerA, PlayerB}) ||
        !Null(Conflict, TEXT("sequence_exception_source_id")) || !Size(Window, 7) ||
        !Alias(Window, TEXT("window_id"), TEXT("view-window-"), WindowId) || !Is(Window, TEXT("game_id"), Checkpoint.GameId) ||
        !Is(Window, TEXT("active_player_id"), PlayerA) || !Integer(Window, TEXT("battle_round"), RoundNumber) ||
        !Null(Window, TEXT("phase")) || !Null(Window, TEXT("trigger_event_id")) ||
        !Size(Timing, 6) || !Is(Timing, TEXT("descriptor_id"), DescriptorId) || !Null(Timing, TEXT("phase")) ||
        !Is(Timing, TEXT("source_rule_id"), TEXT("core-rules-lifecycle-timing")) || !Null(Timing, TEXT("metadata")) ||
        !Is(Timing, TEXT("source_step"), TEXT("battle_round")) || !Is(Timing, TEXT("trigger_kind"), TEXT("start_battle_round")))
    { return false; }

    const FString ParticipantIds[] = {
        FString(CommanderRule) + TEXT(":player-b:") + DefenderIds.Model + (bRoundTwo ? TEXT(":round:2") : TEXT(":round:1")),
        FString(ShadowRule) + TEXT(":") + CatalogRecord(ShadowAbility) + TEXT(":") + DefenderIds.Unit
    };
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Participant = AsObject((*Participants)[Index]);
        const auto Data = Child(Participant, TEXT("payload"));
        if (!Size(Participant, 8) || !Is(Participant, TEXT("player_id"), PlayerB) ||
            !Is(Participant, TEXT("participant_id"), ParticipantIds[Index]) ||
            !Is(Participant, TEXT("source_rule_id"), Index == 0 ? CommanderRule : ShadowRule) || !Null(Participant, TEXT("label")) ||
            !Is(Participant, TEXT("requirement"), TEXT("mandatory")) || !Is(Participant, TEXT("origin"), TEXT("player")) ||
            !Flag(Participant, TEXT("secret"), false) ||
            (Index == 0 ? !Size(Data, 2) || !Integer(Data, TEXT("battle_round"), RoundNumber) ||
                !Is(Data, TEXT("source_model_id"), DefenderIds.Model) : !Null(Participant, TEXT("payload")))) { return false; }
        const auto Option = AsObject((*Options)[Index]);
        const auto Choice = Child(Option, TEXT("payload"));
        const auto OptionId = Field(Option, TEXT("option_id"));
        if (!Size(Option, 3) || !Is(OptionId, TEXT("next:") + ParticipantIds[Index]) ||
            !Is(Option, TEXT("label"), ParticipantIds[Index]) || !Size(Choice, 6) ||
            !Is(Choice, TEXT("deciding_player_id"), PlayerB) || !Is(Choice, TEXT("sequencing_conflict_id"), ConflictId) ||
            !Items(Choice, TEXT("previously_selected_participant_ids"), 0) ||
            !Strings(Choice, TEXT("remaining_participant_ids"), {*ParticipantIds[0], *ParticipantIds[1]}) ||
            !Is(Choice, TEXT("selected_participant_id"), ParticipantIds[Index]) ||
            !SameObject(Child(Choice, TEXT("timing_window")), Window)) { return false; }
        // Retain the actual option string. In particular the Shadow Form
        // option can exceed the 256 characters allowed for simple entities.
        (Index == 0 ? Order.CommanderId : Order.ShadowId) = OptionId->AsString();
    }
    return FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::Order, {*Order.CommanderId, *Order.ShadowId});
}

// Core 49.5.0, december_2026/monster-mash.json, datasheet 000001148.
// The public RuleIR identities and the catalog_shadow_form_runtime.py
// option order are specific to this catalog. Only B may submit an issued option.
struct FShadowOption
{
    const TCHAR* Id;
    const TCHAR* Label;
    const TCHAR* Rule;
    const TCHAR* Hash;
    const TCHAR* Ability;
    const TCHAR* Clause;
};

constexpr FShadowOption Forms[] = {
    {TEXT("catalog-shadow-form:08a0b31ed26719ce"), TEXT("Wreathed in Shadows (Aura, Psychic)"),
        TEXT("gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:8"),
        TEXT("327588bd760fce4351ec1f1098482c69f9ab88ff50e981ff03ccb30041626456"),
        TEXT("000001148:wreathed-in-shadows-aura-psychic"), TEXT("belakor-wreathed-in-shadows-shadow-legion")},
    {TEXT("catalog-shadow-form:0a79fd4936eced08"), TEXT("Pall of Despair (Aura, Psychic)"),
        TEXT("gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:9"),
        TEXT("c0e8975676f7e78c641bc730fa6f4f0262e110e94d0e6c90558bba4e7d73397a"),
        TEXT("000001148:pall-of-despair-aura-psychic"), TEXT("belakor-pall-of-despair-02-failed-battle-shock-heal")},
    {TEXT("catalog-shadow-form:201675cb390e5562"), TEXT("Shadow Lord (Aura, Psychic)"),
        TEXT("gw-11e-chaos-daemons-datasheet-ir-2026-27:datasheet:000001148:10"),
        TEXT("191ed42d21ac8314e407ce1112a924f337a68e146ad5bcb295c68085bafb3580"),
        TEXT("000001148:shadow-lord-aura-psychic"), TEXT("belakor-shadow-lord-shadow-legion")}
};

bool ShadowSource(const FObject& Payload, const FString& Unit, int32 RoundNumber)
{
    return Is(Payload, TEXT("submission_kind"), TEXT("catalog_shadow_form_selection")) &&
        Is(Payload, TEXT("hook_id"), TEXT("catalog-ir:shadow-form-choice")) &&
        Integer(Payload, TEXT("battle_round"), RoundNumber) && Is(Payload, TEXT("source_unit_instance_id"), Unit);
}

bool ShadowForm(const FObject& Decision, const FCheckpoint& Checkpoint, const FString& DefenderUnit,
    FLiveCoreAttachedForms& Delivery)
{
    const auto Payload = Child(Decision, TEXT("payload"));
    const auto* Options = Items(Decision, TEXT("options"), static_cast<int32>(UE_ARRAY_COUNT(Forms)));
    const int32 RoundNumber = Checkpoint.Stage == EStage::RoundTwoForm ? 2 : 1;
    if (!Options || !Size(Payload, 13) || !ShadowSource(Payload, DefenderUnit, RoundNumber) ||
        !Is(Payload, TEXT("player_id"), PlayerB) || !Is(Payload, TEXT("active_player_id"), PlayerA) ||
        !Is(Payload, TEXT("game_id"), Checkpoint.GameId) || !Is(Payload, TEXT("phase"), TEXT("command")) ||
        !Is(Payload, TEXT("catalog_record_id"), CatalogRecord(ShadowAbility)) ||
        !Is(Payload, TEXT("source_ability_id"), ShadowAbility) || !Is(Payload, TEXT("source_rule_id"), ShadowRule) ||
        !Is(Payload, TEXT("source_rule_ir_hash"), TEXT("5061a93bfa9c482434bea1aefad6416d637ba56aafb6e5d43720dad13adb1690")) ||
        !Strings(Payload, TEXT("available_shadow_form_source_ids"), {Forms[0].Rule, Forms[1].Rule, Forms[2].Rule}))
    { return false; }
    for (int32 Index = 0; Index < Options->Num(); ++Index)
    {
        const auto& Form = Forms[Index];
        const auto Option = AsObject((*Options)[Index]);
        const auto Choice = Child(Option, TEXT("payload"));
        if (!Size(Option, 3) || !Is(Option, TEXT("option_id"), Form.Id) || !Is(Option, TEXT("label"), Form.Label) ||
            !Size(Choice, 8) || !ShadowSource(Choice, DefenderUnit, RoundNumber) ||
            !Is(Choice, TEXT("selected_shadow_form_source_id"), Form.Rule) ||
            !Is(Choice, TEXT("selected_shadow_form_rule_ir_hash"), Form.Hash) ||
            !Is(Choice, TEXT("selected_catalog_record_id"), CatalogRecord(Form.Ability) + TEXT(":") + Form.Clause) ||
            !Is(Choice, TEXT("selected_ability_id"), Form.Ability)) { return false; }
        Delivery.Choices.Add(FLiveCoreAttachedForms::FChoice{
            Field(Option, TEXT("option_id"))->AsString(), Field(Option, TEXT("label"))->AsString()});
    }
    return FiniteInteraction(Child(Decision, TEXT("interaction")), EStage::Form, {Forms[0].Id, Forms[1].Id, Forms[2].Id});
}
}

bool FCheckpoint::DistinctAliases() const
{
    // Verify the retained history as well as the current cursor. Different
    // stages issue windows and catalog records with the same prefix.
    for (const auto* AliasId : {&RequestId, &SelectionResult, &WindowId, &ReactionWindowId,
        &ReactionRecordId, &ShootingWindowId, &ShootingRecordId, &DraughtResultId, &ShooterResult, &WarpWindow, &BindingWindow})
    {
        if (Same(*AliasId, Cursor) || HasPriorCursor(*AliasId)) { return false; }
    }
    for (const auto& Entry : TimingAliases)
    {
        if (Same(Entry.Key, Cursor) || HasPriorCursor(Entry.Key)) { return false; }
    }
    return !PriorRequests.Contains(RequestId) && !HasPriorRequest(Cursor) && !HasPriorCursor(Cursor) &&
        (ReactionWindowId.IsEmpty() || !Same(ReactionWindowId, WindowId)) &&
        (ShootingWindowId.IsEmpty() || (!Same(ShootingWindowId, WindowId) && !Same(ShootingWindowId, ReactionWindowId))) &&
        (ShootingRecordId.IsEmpty() || !Same(ShootingRecordId, ReactionRecordId)) &&
        (DraughtResultId.IsEmpty() || !Same(DraughtResultId, SelectionResult)) &&
        (ShooterResult.IsEmpty() || (!Same(ShooterResult, SelectionResult) && !Same(ShooterResult, DraughtResultId))) &&
        (ShooterRequest.IsEmpty() || (PriorRequests.Contains(ShooterRequest) && !Same(ShooterRequest, DraughtRequest) &&
            !HasPriorCursor(ShooterRequest)));
}

// Called on the provisional checkpoint after verifying the complete decision,
// including all repeated copies of its context and catalog record.
bool FCheckpoint::BindTiming(const TSharedPtr<FJsonObject>& Decision)
{
    const auto Payload = Child(Decision, TEXT("payload"));
    FObject Timing, Catalog;
    const TCHAR* Key = TEXT("window_id");
    const bool bSequence = Stage == EStage::Order || Stage == EStage::RoundTwoOrder;
    if (bSequence)
    {
        Timing = Child(Child(Payload, TEXT("sequencing_conflict")), TEXT("timing_window"));
    }
    else if (Stage == EStage::Overwatch || Stage == EStage::DefenderOverwatch)
    {
        Timing = Child(Child(Payload, TEXT("reaction_window")), TEXT("timing_window"));
        Catalog = Child(Child(Payload, TEXT("proposal_request")), TEXT("catalog_record"));
    }
    else if (Stage == EStage::ShootingWindow || Stage == EStage::WarpSurge ||
        Stage == EStage::BindingShadow || DeathWindow(Stage))
    {
        Key = TEXT("timing_window_id");
        Timing = Child(Payload, TEXT("stratagem_context"));
        const auto* Options = Items(Decision, TEXT("options"), Stage == EStage::WarpSurge ? 3 : 2);
        if (!Options) { return false; }
        Catalog = Child(Child(AsObject((*Options)[1]), TEXT("payload")), TEXT("catalog_record"));
    }
    else { return true; }

    FString Window, Record;
    if (!Alias(Timing, Key, TEXT("view-window-"), Window) ||
        (TimingAliases.Contains(Window) && TimingAliases.FindRef(Window) != Stage)) { return false; }
    // Core reuses this player's catalog record for all three Death Denied
    // requests. Only a player who saw an earlier offer can compare records.
    // Both turns use the same public Fire Overwatch catalog entry.
    // The window is new. Compare only this viewer's earlier record.
    const EStage Owner = DeathWindow(Stage) ? EStage::DefenderCommand :
        Stage == EStage::DefenderOverwatch ? EStage::Overwatch : Stage;
    if (!bSequence)
    {
        if (!Alias(Catalog, TEXT("record_id"), TEXT("view-record-"), Record)) { return false; }
        if (TimingAliases.Contains(Record) && TimingAliases.FindRef(Record) != Owner) { return false; }
        if (DeathWindow(Stage) || Stage == EStage::DefenderOverwatch)
        {
            for (const auto& Pair : TimingAliases)
            {
                if (Pair.Value == Owner && Pair.Key.StartsWith(TEXT("view-record-"), ESearchCase::CaseSensitive) &&
                    !Same(Pair.Key, Record)) { return false; }
            }
        }
    }
    // Match the decision against the separately verified proposal or option.
    // Warp Surge repeats one catalog entry for both physical targets.
    if (Stage == EStage::Order && !Same(Window, WindowId)) { return false; }
    if (Stage == EStage::Overwatch && (!Same(Window, ReactionWindowId) || !Same(Record, ReactionRecordId))) { return false; }
    if (Stage == EStage::ShootingWindow && (!Same(Window, ShootingWindowId) || !Same(Record, ShootingRecordId))) { return false; }
    if (Stage == EStage::WarpSurge)
    {
        if ((!WarpWindow.IsEmpty() && !Same(Window, WarpWindow)) || Same(Window, ShootingWindowId) ||
            Same(Window, Cursor) || Same(Window, RequestId) || PriorRequests.Contains(Window) ||
            HasPriorCursor(Window)) { return false; }
        WarpWindow = Window;
    }
    if (Stage == EStage::BindingShadow)
    {
        if ((!BindingWindow.IsEmpty() && !Same(Window, BindingWindow)) || Same(Window, WarpWindow) ||
            Same(Window, ShootingWindowId) || Same(Window, Cursor) || HasPriorCursor(Window)) { return false; }
        BindingWindow = Window;
    }
    if (!Record.IsEmpty()) { TimingAliases.Add(Record, Owner); }
    TimingAliases.Add(Window, Stage);
    return true;
}

static bool ReadPlayerIdentity(const FObject& Metadata, const FString& Viewer, FCheckpoint& Checked)
{
    const auto Visibility = Child(Metadata, TEXT("visibility"));
    const auto Cursor = Field(Metadata, TEXT("event_cursor"));
    Boundary::FReadError Error;
    if ((!Same(Viewer, PlayerA) && !Same(Viewer, PlayerB)) ||
        !Is(Metadata, TEXT("schema_version"), TEXT("session-metadata-v47-contract")) ||
        !Is(Metadata, TEXT("server_contract_version"), TEXT("49.5.0")) ||
        !Is(Metadata, TEXT("engine_version"), TEXT("0.1.0")) ||
        !Is(Metadata, TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326")) ||
        !Id(Metadata, TEXT("session_id"), Checked.SessionId) || !Id(Metadata, TEXT("game_id"), Checked.GameId) ||
        !Boundary::ReadExactRevision(Field(Metadata, TEXT("session_revision")), Checked.Revision, Error) || Checked.Revision <= 0 ||
        !AttachedCursor(Cursor, Checked.Cursor) ||
        !Id(Metadata, TEXT("projection_state_hash"), Checked.ProjectionHash) || !HexDigest(Checked.ProjectionHash) ||
        !Is(Metadata, TEXT("session_state"), TEXT("active")) || !Null(Metadata, TEXT("terminal_reason")) ||
        !Null(Metadata, TEXT("last_activity_at")) || !Size(Visibility, 6) ||
        !Is(Visibility, TEXT("role"), TEXT("player")) || !Is(Visibility, TEXT("player_id"), Viewer) ||
        !Integer(Visibility, TEXT("delay_revisions"), 0) || !Flag(Visibility, TEXT("may_mutate_lifecycle"), false) ||
        !Flag(Visibility, TEXT("omniscient"), false) || !Flag(Visibility, TEXT("may_submit_decision"), true)) { return false; }

    // Public 49.5.0 current_tournament_muster("monster-mash") catalog and
    // RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27().
    if (!Source(Metadata) || !Rules(Metadata, TEXT("core-v2-phase14a-ca2026-27")) || !Items(Metadata, TEXT("rules_overlay_ids"), 0) ||
        !Id(Metadata, TEXT("source_hash"), Checked.SourceHash) ||
        !Same(Checked.SourceHash, CatalogSourceHash) ||
        !Id(Metadata, TEXT("ruleset_descriptor_hash"), Checked.Ruleset) ||
        !Same(Checked.Ruleset, TEXT("da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"))) { return false; }
    return true;
}

// Core returns a bare error for an uncommitted attempt. A journaled
// refusal has no pending decision and cannot serve as the next offer.
bool ReadRecordedRejection(const FObject& Metadata, const FCheckpoint& Previous,
    const FString& Code, FCheckpoint& Out)
{
    const auto Status = Child(Metadata, TEXT("lifecycle_status"));
    const auto Message = Field(Status, TEXT("message"));
    const bool bInvalid = Same(Code, TEXT("proposal_invalid"));
    FString Reason;
    FCheckpoint Checked = Previous;
    // Core 49.5.0 marks a recorded submission as applied when advancement
    // stops at its transition budget. A refusal cannot certify that result.
    if ((!bInvalid && !Same(Code, TEXT("rule_path_unsupported"))) ||
        (!bInvalid && Is(Child(Status, TEXT("payload")), TEXT("unsupported_reason"), TEXT("transition_budget_exhausted"))) ||
        !ReadPlayerIdentity(Metadata, Previous.Viewer, Checked) ||
        !Size(Status, 7) || !Field(Status, TEXT("payload")) ||
        !Is(Status, TEXT("stage"), Previous.Placed() ? TEXT("battle") : TEXT("setup")) ||
        !Is(Status, TEXT("status_kind"), bInvalid ? TEXT("invalid") : TEXT("unsupported")) ||
        !Null(Status, TEXT("pending_request_id")) || !Null(Status, TEXT("decision_type")) || !Null(Status, TEXT("actor_id")) ||
        !Message || Message->Type != EJson::String || !Message->TryGetString(Reason) || Reason.TrimStartAndEnd().IsEmpty() ||
        !Same(Previous.SessionId, Checked.SessionId) || !Same(Previous.GameId, Checked.GameId) ||
        Checked.Revision <= Previous.Revision || Same(Previous.Cursor, Checked.Cursor) ||
        Previous.HasSeenProjection(Checked.ProjectionHash) || !Checked.DistinctAliases()) { return false; }
    Out = MoveTemp(Checked);
    return true;
}

bool ReadMetadata(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer, FCheckpoint& Out)
{
    Out = {};
    FCheckpoint Checked;
    Checked.Viewer = Viewer;
    const auto Status = Child(Metadata, TEXT("lifecycle_status"));
    if (Is(Status, TEXT("stage"), TEXT("battle")))
    {
        if (Is(Status, TEXT("decision_type"), SequencingType)) { Checked.Stage = EStage::Order; }
        else if (Is(Status, TEXT("decision_type"), FormType)) { Checked.Stage = EStage::Form; }
        else if (Is(Status, TEXT("decision_type"), ShootingTypeDecision)) { Checked.Stage = EStage::ShootingType; }
        else if (Is(Status, TEXT("decision_type"), ShootingUnitType)) { Checked.Stage = Is(Status, TEXT("actor_id"), PlayerB) ? EStage::DefenderShooting : EStage::ShootingUnit; }
        else if (Is(Status, TEXT("decision_type"), ShootingWindowType))
        {
            // Both players can receive successive windows. Session checks the
            // preceding receipt, then the projection must prove the exact phase.
            Checked.Stage = Is(Status, TEXT("actor_id"), PlayerB) ? EStage::BindingShadow : EStage::ShootingWindow;
        }
        else if (Is(Status, TEXT("decision_type"), OverwatchType))
        { Checked.Stage = Is(Status, TEXT("actor_id"), PlayerA) ? EStage::DefenderOverwatch : EStage::Overwatch; }
        else if (Is(Status, TEXT("decision_type"), ActionType))
        { Checked.Stage = Is(Status, TEXT("actor_id"), PlayerB) ? EStage::DefenderAction : EStage::Action; }
        else if (Is(Status, TEXT("decision_type"), MovementType))
        { Checked.Stage = Is(Status, TEXT("actor_id"), PlayerB) ? EStage::DefenderMovement : EStage::Movement; }
        else { return false; }
    }
    else if (!Is(Status, TEXT("stage"), TEXT("setup")) || !Is(Status, TEXT("decision_type"), DecisionType))
    { return false; }
    if (!ReadPlayerIdentity(Metadata, Viewer, Checked) || !Size(Status, 7) ||
        !Is(Status, TEXT("status_kind"), TEXT("waiting_for_decision")) ||
        !Is(Status, TEXT("actor_id"), Checked.Stage == EStage::Deployment || Checked.Stage == EStage::Movement ||
            Checked.Stage == EStage::Action || Checked.Stage == EStage::DefenderOverwatch ||
            (Checked.Stage >= EStage::ShootingWindow && Checked.Stage < EStage::BindingShadow)
            ? PlayerA : PlayerB) ||
        !Alias(Status, TEXT("pending_request_id"), TEXT("view-request-"), Checked.RequestId) ||
        !Null(Status, TEXT("payload")) || !Null(Status, TEXT("message"))) { return false; }
    Out = MoveTemp(Checked);
    return true;
}

bool ReadProjection(const TSharedPtr<FJsonObject>& Envelope, FCheckpoint& Checkpoint, FLiveCoreState& Candidate)
{
    Candidate.AttachedDeployment.Reset();
    Candidate.TerrainAreas.Reset();
    TArray<FLiveCoreTerrainArea> Areas;
    Candidate.AttachedOrder.Reset();
    Candidate.AttachedForms.Reset();
    Candidate.AttachedUnit.Reset();
    Candidate.AttachedHold.Reset();
    Candidate.AttachedDecline.Reset();
    Candidate.AttachedDraught.Reset();
    Candidate.AttachedShooter.Reset();
    Candidate.AttachedNormal.Reset();
    Candidate.AttachedWarp.Reset();
    Candidate.AttachedBinding.Reset();
    Candidate.AttachedDeath.Reset();
    Candidate.AttachedDefenderUnit.Reset();
    Candidate.AttachedDefenderHold.Reset();
    Candidate.AttachedDefenderDecline.Reset();
    Candidate.AttachedDefenderEnd.Reset();
    Candidate.PublicPoints.Reset();
    Candidate.Deployment.Reset();
    Candidate.RequestId.Reset();
    Candidate.RequestType.Reset();
    Candidate.Options.Reset();
    const auto View = Child(Envelope, TEXT("projection"));
    // Only placement proposals can supply deployment membership.
    const FObject Proposal = Checkpoint.Placed() ? nullptr : Child(View, TEXT("pending_proposal"));
    FLiveCorePublicPoints Points;
    if (!Same(Candidate.ViewerPlayerId, Checkpoint.Viewer) || !Same(Candidate.SessionId, Checkpoint.SessionId) ||
        Candidate.SessionRevision != Checkpoint.Revision || Candidate.ProjectionRevision != Checkpoint.Revision ||
        Candidate.ProjectionVersion == 0 || !Delivery(Envelope, View, Checkpoint) || !MissionSetup(View, Proposal, Checkpoint.GameId, Areas) ||
        !ReadPoints(View, Checkpoint, Points)) { return false; }

    FLiveCoreDeploymentRequest Offer;
    Offer.GameId = Checkpoint.GameId;
    FDefenderIds DefenderIds;
    FString TurnDigest;
    FLiveCoreAttachedOrder Order;
    FLiveCoreAttachedForms FormOffer;
    FString NormalOption;
    FLiveCoreAttachedWarp WarpOffer;
    FLiveCoreAttachedBinding BindingOffer;
    if (Checkpoint.Placed())
    {
        const auto& Original = Checkpoint.Expected->Offer;
        if (!Original.IsAttachedDeployment() || !Original.HasPlacementContext() ||
            !Same(Original.SessionId, Checkpoint.SessionId) || !Same(Original.GameId, Checkpoint.GameId) ||
            !Same(Original.RulesetHash, Checkpoint.Ruleset)) { return false; }
        Offer.UnitId = Original.UnitId;
        const auto Decision = Child(View, TEXT("pending_decision"));
        if (!Membership(View, Proposal, Checkpoint.Expected.Get(), Offer, DefenderIds, Areas, TurnDigest,
                Checkpoint.Stage >= EStage::DefenderCommand, Checkpoint.Stage >= EStage::RoundTwoOrder) ||
            (!Checkpoint.OpeningDigest.IsEmpty() && !Same(Checkpoint.OpeningDigest, TurnDigest)) ||
            !Same(PublicBaseline(View, Offer), Original.AttachedDelivery->PublicBaseline) ||
            !BattleDecision(View, Decision, Checkpoint, DefenderIds.Unit)) { return false; }
        if (Checkpoint.Stage == EStage::Action)
        {
            if (!MovementAction(Decision, Offer.GameId, Offer.UnitId, false)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::Movement)
        {
            if (!Movement(View, Decision, Offer, 1)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::Form)
        {
            if (!ShadowForm(Decision, Checkpoint, DefenderIds.Unit, FormOffer)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::ShootingWindow)
        {
            if (!ShootingWindow(View, Decision, Offer)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::ShootingUnit)
        {
            if (!ShootingUnit(View, Decision, Checkpoint, Offer.UnitId)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::ShootingType)
        {
            if (!ShootingType(View, Decision, Checkpoint, Offer.UnitId, NormalOption)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::WarpSurge)
        {
            if (!WarpSurge(View, Decision, Checkpoint, Offer, WarpOffer)) { return false; }
        }
        else if (Checkpoint.Stage >= EStage::RoundTwoOrder)
        {
            if (Checkpoint.BindingWindow.IsEmpty() || !AfterFreeShooting(View, Checkpoint, Offer)) { return false; }
            switch (Checkpoint.Stage)
            {
            case EStage::RoundTwoOrder:
                if (!Sequencing(Decision, Checkpoint, DefenderIds, Order)) { return false; }
                break;
            case EStage::RoundTwoForm:
                if (!ShadowForm(Decision, Checkpoint, DefenderIds.Unit, FormOffer)) { return false; }
                break;
            case EStage::RoundTwoMovement:
                if (!Movement(View, Decision, Offer, 2)) { return false; }
                break;
            default:
                return false;
            }
        }
        else if (Checkpoint.Stage == EStage::DefenderShooting)
        {
            if (Checkpoint.BindingWindow.IsEmpty() || !AfterFreeShooting(View, Checkpoint, Offer) ||
                !ShootingUnit(View, Decision, Checkpoint, DefenderIds.Unit)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::DefenderOverwatch)
        {
            if (Checkpoint.BindingWindow.IsEmpty() || !AfterFreeShooting(View, Checkpoint, Offer)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::DefenderAction)
        {
            if (Checkpoint.BindingWindow.IsEmpty() || !AfterFreeShooting(View, Checkpoint, Offer) ||
                !MovementAction(Decision, Offer.GameId, DefenderIds.Unit, true)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::DefenderMovement)
        {
            if (Checkpoint.BindingWindow.IsEmpty() || !AfterFreeShooting(View, Checkpoint, Offer) ||
                !DefenderMovement(View, Decision, Offer, DefenderIds)) { return false; }
        }
        else if (Checkpoint.Stage == EStage::BindingShadow || DeathWindow(Checkpoint.Stage))
        {
            if (!DefenderStratagem(View, Decision, Checkpoint, Offer, DefenderIds.Unit, BindingOffer)) { return false; }
        }
        // BattleDecision already checked the Overwatch offer for both viewers.
        else if (Checkpoint.Stage != EStage::Overwatch && !Sequencing(Decision, Checkpoint, DefenderIds, Order))
        { return false; }
    }
    else if (!IssuedPlacement(View, Proposal, Checkpoint, Offer.UnitId) ||
        !Membership(View, Proposal, nullptr, Offer, DefenderIds, Areas, TurnDigest)) { return false; }

    // The common reader only assigns ordinary unit IDs. These physical
    // identities are safe to publish after validating the full attached join.
    const auto Models = Child(Child(Child(View, TEXT("battlefield_view")), TEXT("authoritative")), TEXT("models_by_id"));
    const auto Units = Child(View, TEXT("unit_display_by_id"));
    for (auto& Token : Candidate.Models)
    {
        FString Unit;
        const auto Model = Child(Models, *Token.Id);
        if (!Is(Model, TEXT("state"), TEXT("placed")) || !Is(Model, TEXT("owner_player_id"), Token.OwnerPlayerId) ||
            !Id(Model, TEXT("unit_instance_id"), Unit)) { return false; }
        Token.PlacedUnitId = Unit;
        Token.PlacedUnitName = UnitName(Child(Units, *Unit), Unit);
    }

    if (!Checkpoint.Placed() && Same(Checkpoint.Viewer, PlayerA))
    {
        Offer.SessionId = Checkpoint.SessionId;
        Offer.Revision = Checkpoint.Revision;
        Offer.PlayerId = Checkpoint.Viewer;
        Offer.RequestId = Checkpoint.RequestId;
        Offer.RulesetHash = Checkpoint.Ruleset;
        Offer.SourceRuleId = Field(Child(Proposal, TEXT("context")), TEXT("source_rule_id"))->AsString();
        Offer.ProposalDigest = Digest(Proposal);
        Offer.AttachedDelivery = MakeShared<FLiveCoreAttachedDelivery>(FLiveCoreAttachedDelivery{
            Checkpoint.ProjectionHash, Candidate.ProjectionVersion, PublicBaseline(View, Offer)});
        if (!Offer.IsAttachedDeployment() || !Offer.HasPlacementContext()) { return false; }
        Candidate.RequestId = Offer.RequestId;
        Candidate.RequestType = DecisionType;
        Candidate.Deployment = MoveTemp(Offer);
        Candidate.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(
            FLiveCoreAttachedDeployment{Leader.Count, Guard.Count});
    }
    else if (Checkpoint.Stage == EStage::DefenderShooting && Same(Checkpoint.Viewer, PlayerB) && Checkpoint.HasDeathRoute())
    {
        const auto* Options = Items(Child(View, TEXT("pending_decision")), TEXT("options"), 2);
        FString Option;
        if (!Options || !Id(AsObject((*Options)[1]), TEXT("option_id"), Option)) { return false; }
        Candidate.AttachedDefenderEnd = MakeShared<FLiveCoreAttachedEnd>(FLiveCoreAttachedEnd{
            DefenderIds.Unit, Option, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingUnitType;
    }
    else if (Checkpoint.Stage == EStage::DefenderOverwatch && Same(Checkpoint.Viewer, PlayerA))
    {
        FString Window;
        if (!Alias(Child(Child(View, TEXT("pending_proposal")), TEXT("context")),
            TEXT("timing_window_id"), TEXT("view-window-"), Window)) { return false; }
        Candidate.AttachedDefenderDecline = MakeShared<FLiveCoreAttachedDecline>(FLiveCoreAttachedDecline{
            DefenderIds.Unit, Window, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = OverwatchType;
    }
    else if (Checkpoint.Stage == EStage::DefenderAction && Same(Checkpoint.Viewer, PlayerB) && Checkpoint.HasDeathRoute())
    {
        // MovementAction verified all five choices, their order and the unit.
        const auto* Options = Items(Child(View, TEXT("pending_decision")), TEXT("options"), 5);
        FString Option;
        if (!Options || !Id(AsObject((*Options)[4]), TEXT("option_id"), Option)) { return false; }
        Candidate.AttachedDefenderHold = MakeShared<FLiveCoreAttachedHold>(FLiveCoreAttachedHold{
            DefenderIds.Unit, Option, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ActionType;
    }
    else if (Checkpoint.Stage == EStage::DefenderMovement && Same(Checkpoint.Viewer, PlayerB))
    {
        Candidate.AttachedDefenderUnit = MakeShared<FLiveCoreAttachedUnit>(FLiveCoreAttachedUnit{
            DefenderIds.Unit, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = MovementType;
    }
    else if (DeathWindow(Checkpoint.Stage) && Checkpoint.HasDeathRoute() && Same(Checkpoint.Viewer, PlayerB))
    {
        Candidate.AttachedDeath = MakeShared<FLiveCoreAttachedDeath>(FLiveCoreAttachedDeath{
            BindingOffer.WindowId, BindingOffer.PassId, Candidate.ProjectionVersion, DeathNumber(Checkpoint.Stage)});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingWindowType;
    }
    else if (Checkpoint.Stage == EStage::BindingShadow && Same(Checkpoint.Viewer, PlayerB))
    {
        BindingOffer.ProjectionVersion = Candidate.ProjectionVersion;
        Candidate.AttachedBinding = MakeShared<FLiveCoreAttachedBinding>(MoveTemp(BindingOffer));
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingWindowType;
    }
    else if (Checkpoint.Stage == EStage::WarpSurge && Same(Checkpoint.Viewer, PlayerA))
    {
        WarpOffer.ProjectionVersion = Candidate.ProjectionVersion;
        Candidate.AttachedWarp = MakeShared<FLiveCoreAttachedWarp>(MoveTemp(WarpOffer));
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingWindowType;
    }
    else if (Checkpoint.Stage == EStage::ShootingType && Same(Checkpoint.Viewer, PlayerA) &&
        Checkpoint.DraughtChoice == ELiveCoreDraughtChoice::Pass)
    {
        Candidate.AttachedNormal = MakeShared<FLiveCoreAttachedNormal>(FLiveCoreAttachedNormal{
            Offer.UnitId, NormalOption, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingTypeDecision;
    }
    else if (Checkpoint.Stage == EStage::ShootingUnit && Same(Checkpoint.Viewer, PlayerA))
    {
        Candidate.AttachedShooter = MakeShared<FLiveCoreAttachedShooter>(FLiveCoreAttachedShooter{
            Offer.UnitId, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingUnitType;
    }
    else if (Checkpoint.Stage == EStage::ShootingWindow && Same(Checkpoint.Viewer, PlayerA))
    {
        const auto Request = Child(View, TEXT("pending_decision"));
        const auto Context = Child(Child(Request, TEXT("payload")), TEXT("stratagem_context"));
        const auto* Options = Items(Request, TEXT("options"), 2);
        FString Window, PassId, UseId;
        if (!Options || !Alias(Context, TEXT("timing_window_id"), TEXT("view-window-"), Window) ||
            !Id(AsObject((*Options)[0]), TEXT("option_id"), PassId) ||
            !Id(AsObject((*Options)[1]), TEXT("option_id"), UseId)) { return false; }
        Candidate.AttachedDraught = MakeShared<FLiveCoreAttachedDraught>(FLiveCoreAttachedDraught{
            Offer.UnitId, Window, PassId, UseId, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ShootingWindowType;
    }
    else if (Checkpoint.Stage == EStage::Overwatch && Same(Checkpoint.Viewer, PlayerB))
    {
        FString Window;
        if (!Alias(Child(Child(View, TEXT("pending_proposal")), TEXT("context")),
            TEXT("timing_window_id"), TEXT("view-window-"), Window)) { return false; }
        Candidate.AttachedDecline = MakeShared<FLiveCoreAttachedDecline>(FLiveCoreAttachedDecline{
            Offer.UnitId, Window, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = OverwatchType;
    }
    else if (Checkpoint.Stage == EStage::Action && Same(Checkpoint.Viewer, PlayerA))
    {
        const auto* Options = Items(Child(View, TEXT("pending_decision")), TEXT("options"), 3);
        FString Option;
        if (!Options || !Id(AsObject((*Options)[2]), TEXT("option_id"), Option)) { return false; }
        Candidate.AttachedHold = MakeShared<FLiveCoreAttachedHold>(FLiveCoreAttachedHold{
            Offer.UnitId, Option, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = ActionType;
    }
    else if (Checkpoint.Stage == EStage::Movement && Same(Checkpoint.Viewer, PlayerA))
    {
        Candidate.AttachedUnit = MakeShared<FLiveCoreAttachedUnit>(FLiveCoreAttachedUnit{
            Offer.UnitId, Candidate.ProjectionVersion});
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = MovementType;
    }
    else if ((Checkpoint.Stage == EStage::Form || (Checkpoint.Stage == EStage::RoundTwoForm &&
        Checkpoint.HasDeathRoute())) && Same(Checkpoint.Viewer, PlayerB))
    {
        FormOffer.ProjectionVersion = Candidate.ProjectionVersion;
        Candidate.AttachedForms = MakeShared<FLiveCoreAttachedForms>(MoveTemp(FormOffer));
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = FormType;
    }
    else if ((Checkpoint.Stage == EStage::Order || (Checkpoint.Stage == EStage::RoundTwoOrder &&
        Checkpoint.HasDeathRoute())) && Same(Checkpoint.Viewer, PlayerB))
    {
        Order.ProjectionVersion = Candidate.ProjectionVersion;
        Candidate.AttachedOrder = MakeShared<FLiveCoreAttachedOrder>(MoveTemp(Order));
        Candidate.RequestId = Checkpoint.RequestId;
        Candidate.RequestType = SequencingType;
    }

    Candidate.TerrainAreas = MoveTemp(Areas);
    Points.SessionId = Candidate.SessionId;
    Points.ViewerPlayerId = Candidate.ViewerPlayerId;
    Points.Revision = Candidate.ProjectionRevision;
    Points.ProjectionVersion = Candidate.ProjectionVersion;
    Candidate.PublicPoints = MoveTemp(Points);
    Checkpoint.OpeningDigest = MoveTemp(TurnDigest);
    return true;
}
}
