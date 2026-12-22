#pragma once

#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

namespace LiveCoreSnap494Integration
{
using Presentation = ELiveCoreDecisionPresentation;
inline constexpr TCHAR PlayerA[] = TEXT("player-a");
inline constexpr TCHAR PlayerB[] = TEXT("player-b");
inline constexpr TCHAR ReserveMethodGame[] = TEXT("WH_P4METHOD494_DISPOSABLE_SESSION");
inline constexpr TCHAR ReserveDeepGame[] = TEXT("WH_P4DEEP494_DISPOSABLE_SESSION");
inline constexpr TCHAR ReserveStrategicGame[] = TEXT("WH_P4EDGE494_DISPOSABLE_SESSION");
inline constexpr TCHAR ReserveSquadGame[] = TEXT("WH_P4SQUAD494_DISPOSABLE_SESSION");
inline constexpr TCHAR ReplaceGame[] = TEXT("WH_P5REPLACE494_DISPOSABLE_SESSION");
inline constexpr TCHAR OrdersGame[] = TEXT("WH_P5ORDERS494_DISPOSABLE_SESSION");
inline constexpr TCHAR TacticalGame[] = TEXT("WH_P5TACTICAL494_DISPOSABLE_SESSION");
inline constexpr TCHAR ShootingSkipGame[] = TEXT("WH_P5SKIP494_DISPOSABLE_SESSION");
inline constexpr TCHAR CleanseGame[] = TEXT("WH_P5CLEANSE494_DISPOSABLE_SESSION");
inline constexpr TCHAR CleanseStartGame[] = TEXT("WH_P5CLEANSESTART494_DISPOSABLE_SESSION");
inline constexpr TCHAR SingleGame[] = TEXT("WH_P5SNAP494_DISPOSABLE_SESSION");
inline constexpr TCHAR VolleyGame[] = TEXT("WH_P5VOLLEY494_DISPOSABLE_SESSION");
inline constexpr TCHAR FightPairGame[] = TEXT("WH_P5FIGHTPAIR494_DISPOSABLE_SESSION");
inline constexpr TCHAR ImpactPairGame[] = TEXT("WH_P5IMPACTPAIR494_DISPOSABLE_SESSION");
inline constexpr TCHAR PairDeclineGame[] = TEXT("WH_P4PAIRDECLINE494_DISPOSABLE_SESSION");
inline constexpr TCHAR HeroicGame[] = TEXT("WH_P5HEROIC494_DISPOSABLE_SESSION");
inline constexpr TCHAR BlessingChoiceGame[] = TEXT("WH_P5BLESSINGCHOICE494_DISPOSABLE_SESSION");
inline constexpr TCHAR BlessingsSecondGame[] = TEXT("WH_P5BLESSINGS494_DISPOSABLE_SESSION");
inline constexpr TCHAR PledgeGame[] = TEXT("WH_P5PLEDGE494_DISPOSABLE_SESSION");
inline constexpr TCHAR PunishmentGame[] = TEXT("WH_P5PUNISHMENT494_DISPOSABLE_SESSION");
inline constexpr TCHAR CommandModeGame[] = TEXT("WH_P5COMMANDMODE494_DISPOSABLE_SESSION");
inline constexpr TCHAR UnshakeGame[] = TEXT("WH_P5UNSHAKE494_DISPOSABLE_SESSION");
inline constexpr TCHAR HeroicSingleGame[] = TEXT("WH_P5HEROSINGLE494_DISPOSABLE_SESSION");
inline constexpr TCHAR HeroicPaidGame[] = TEXT("WH_P5HEROICPAID494_DISPOSABLE_SESSION");
inline constexpr TCHAR PairMoveGame[] = TEXT("WH_P4CHARGEPAIR494_DISPOSABLE_SESSION");
inline constexpr TCHAR ChargePairGame[] = TEXT("WH_P5CHARGEPAIR494_DISPOSABLE_SESSION");
inline constexpr TCHAR SecondHitGame[] = TEXT("WH_P5SECONDHIT494_DISPOSABLE_SESSION");
inline constexpr TCHAR NormalHitGame[] = TEXT("WH_P5NORMALHIT494_DISPOSABLE_SESSION");
inline constexpr TCHAR AssaultOrderGame[] = TEXT("WH_P5ASSAULTORDER494_DISPOSABLE_SESSION");
inline constexpr TCHAR NormalVolleyGame[] = TEXT("WH_P5NORMALVOLLEY494_DISPOSABLE_SESSION");
inline constexpr TCHAR NormalOrderGame[] = TEXT("WH_P5NORMALORDER494_DISPOSABLE_SESSION");
inline constexpr TCHAR AssaultGame[] = TEXT("WH_P5ASSAULT494_DISPOSABLE_SESSION");
inline constexpr TCHAR SoloScoutGame[] = TEXT("WH_P5SOLOSCOUT494_DISPOSABLE_SESSION");
inline constexpr TCHAR FullOrderGame[] = TEXT("WH_P5FULLORDER494_DISPOSABLE_SESSION");
inline constexpr TCHAR FullSquadGame[] = TEXT("WH_P5FULLSQUAD494_DISPOSABLE_SESSION");
inline constexpr TCHAR ShortSquadGame[] = TEXT("WH_P5SHORTSQUAD494_DISPOSABLE_SESSION");
inline constexpr TCHAR SquadGame[] = TEXT("WH_P5SQUAD494_DISPOSABLE_SESSION");
inline constexpr TCHAR BShootGame[] = TEXT("WH_P5BSHOOT494_DISPOSABLE_SESSION");
inline constexpr TCHAR BOrderGame[] = TEXT("WH_P5BORDER494_DISPOSABLE_SESSION");
inline constexpr TCHAR RerollGame[] = TEXT("WH_P5REROLL494_DISPOSABLE_SESSION");
inline constexpr TCHAR AllocateGame[] = TEXT("WH_P5ALLOCATE494_DISPOSABLE_SESSION");
inline constexpr TCHAR KeepGame[] = TEXT("WH_P5KEEP494_DISPOSABLE_SESSION");
inline constexpr TCHAR ArmourGame[] = TEXT("WH_P5ARMOUR494_DISPOSABLE_SESSION");
inline constexpr TCHAR PairGame[] = TEXT("WH_P5PAIR494_DISPOSABLE_SESSION");
inline constexpr TCHAR TrioGame[] = TEXT("WH_P5TRIO494_DISPOSABLE_SESSION");
inline constexpr TCHAR OrderGame[] = TEXT("WH_P5ORDER494_DISPOSABLE_SESSION");

inline bool Exact(const FString& Left, const FString& Right)
{ return Left.Equals(Right, ESearchCase::CaseSensitive); }

inline bool ReadGame(FAutomationTestBase& Test, const TCHAR* Variable, FString& Id)
{
    Id = FPlatformMisc::GetEnvironmentVariable(Variable);
    const bool bDualReserve = Exact(Variable, ReserveMethodGame) || Exact(Variable, ReserveDeepGame) ||
        Exact(Variable, ReserveStrategicGame);
    const FString Prefix = (Exact(Variable, ChargePairGame) || Exact(Variable, PairMoveGame) || Exact(Variable, PairDeclineGame) || Exact(Variable, ImpactPairGame) ||
        Exact(Variable, HeroicGame) || Exact(Variable, HeroicPaidGame) || Exact(Variable, BlessingsSecondGame) ||
        Exact(Variable, BlessingChoiceGame) || Exact(Variable, FightPairGame)) ? TEXT("session-p5chargepair494-") :
        Exact(Variable, HeroicSingleGame) ? TEXT("session-p5chargepair494-") :
        Exact(Variable, ReserveSquadGame) ? TEXT("session-squad494-") :
        Exact(Variable, PledgeGame) ? TEXT("session-p5pledge494-") :
        Exact(Variable, PunishmentGame) ? TEXT("session-p5punishment494-") :
        Exact(Variable, CommandModeGame) ? TEXT("session-p5commandmode494-") :
        Exact(Variable, UnshakeGame) ? TEXT("session-p5unshake494-") :
        Exact(Variable, CleanseGame) ? TEXT("session-p5cleanse494-") :
        Exact(Variable, CleanseStartGame) ? TEXT("session-p5cleansestart494-") :
        bDualReserve ? TEXT("session-dual494-") :
        (Exact(Variable, TacticalGame) || Exact(Variable, OrdersGame) || Exact(Variable, ReplaceGame) || Exact(Variable, ShootingSkipGame))
        ? TEXT("session-p5ow494-") : TEXT("session-p5owuse494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { Test.AddError(TEXT("Select Core 49.4.0 and prepare a fresh disposable game on port 19159.")); return false; }
    const TCHAR* Games[] = {FightPairGame, ImpactPairGame, PairMoveGame, PairDeclineGame, ChargePairGame, SingleGame, VolleyGame, OrderGame, PairGame, TrioGame, ArmourGame, KeepGame,
        AllocateGame, RerollGame, AssaultGame, SquadGame, BShootGame, BOrderGame, SoloScoutGame, ShortSquadGame, FullSquadGame, FullOrderGame, AssaultOrderGame, NormalOrderGame, SecondHitGame, NormalHitGame, TacticalGame, OrdersGame, ReplaceGame,
        ReserveMethodGame, ReserveDeepGame, ReserveStrategicGame, ReserveSquadGame, TEXT("WH_P5OW494_DISPOSABLE_SESSION"),
        CleanseGame, CleanseStartGame,
        HeroicGame, HeroicPaidGame, PledgeGame, PunishmentGame, CommandModeGame, BlessingsSecondGame, BlessingChoiceGame, ShootingSkipGame,
        HeroicSingleGame, UnshakeGame, NormalVolleyGame, TEXT("WH_P5OWUSE494_DISPOSABLE_SESSION")};
    for (const TCHAR* Other : Games)
    {
        if (!Exact(Variable, Other) && Exact(Id, FPlatformMisc::GetEnvironmentVariable(Other)))
        { Test.AddError(TEXT("Prepare a separate disposable game for each test.")); return false; }
    }
    return true;
}

inline bool ClearedOffer(const FLiveCoreState& State)
{
    return State.DecisionPresentation == Presentation::Unavailable && !State.Shooting && !State.PublicPoints &&
        !State.WeaponGroups && !State.ScoutAllocation && !State.OverwatchArmour && !State.ScoutArmour && !State.ScoutAttackRoll &&
        !State.AttackCount && !State.AttackDice && State.Options.IsEmpty() &&
        State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
}

inline bool PrivateHandoff(FLiveCoreSession& Session, const FLiveCoreState& State, const TCHAR* Target)
{
    return Session.BeginPlayerHandoff() && State.bHandoffPending && Exact(State.HandoffTargetPlayerId, Target) &&
        ClearedOffer(State) && State.SessionId.IsEmpty() && State.ViewerPlayerId.IsEmpty() && State.Models.IsEmpty() &&
        State.PublicArmyRosters.IsEmpty() && State.MissionSummary.IsEmpty();
}

inline bool PendingWeaponGroups(const FLiveCoreState& State, bool bA, int32 Count = 4)
{
    if (!Exact(State.Phase, TEXT("battle / movement")) ||
        !Exact(State.RequestType, TEXT("select_attack_weapon_group"))) { return false; }
    if (bA) { return State.DecisionPresentation == Presentation::OtherActor && !State.WeaponGroups && State.Options.IsEmpty(); }
    if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != Count) { return false; }
    TSet<FString> Groups;
    for (const auto& Option : State.Options)
    {
        if (!Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty() || Groups.Contains(Option.Id))
        { return false; }
        Groups.Add(Option.Id);
    }
    return true;
}
}

struct FLiveCoreSnap494TestAccess
{
    int32 Posts = 0;
    int32 ProjectionsAfterPost = 0;
    int32 HistoryReads = 0;
    int32 ReceiptStatus = -1;
    int64 ReceiptRevision = -1;
    int32 RequestsSeen = 0;
    bool bUnexpected = false;

    static bool SameGame(const FLiveCoreSession& Client, const FString& Game)
    {
        return !Game.IsEmpty() && LiveCoreSnap494Integration::Exact(Client.VerifiedGameId, Game);
    }

    // The end of the Command mode test and start of the paid test must agree on the offer.
    static bool UnshakeableOffer(const FLiveCoreSession& Client)
    {
        using LiveCoreSnap494Integration::Exact;
        using LiveCoreSnap494Integration::PlayerA;
        using LiveCoreSnap494Integration::Presentation;
        const auto& State = Client.GetState();
        const auto* Offer = State.CurrentUnshakeable();
        if (!Offer || Offer != State.Unshakeable.Get() || State.AbilityModes || State.CurrentAbilityModes() ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            !Exact(State.RequestType, TEXT("use_stratagem")) || !Exact(State.ViewerPlayerId, PlayerA) ||
            !SameGame(Client, Offer->GameId) || !Exact(Offer->SessionId, State.SessionId) ||
            !Exact(Offer->ViewerId, PlayerA) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            Offer->Cost != 1 || !Exact(Offer->TargetId, TEXT("court-a:fulgrim")) || !Exact(Offer->TargetName, TEXT("Fulgrim")) ||
            !Exact(Offer->ModelId, TEXT("court-a:fulgrim:000004077:fulgrim-epic-hero:001")) ||
            !Exact(Offer->Summary, TEXT("Your unit   /   Fulgrim\nplayer-a   /   court-a:fulgrim\n\n")
                TEXT("Review either choice before sending it to Core."))) { return false; }

        const auto& Decline = State.Options[0];
        const auto& Use = State.Options[1];
        return !Decline.bRequiresAbilityModes && !Use.bRequiresAbilityModes && Decline.bAvailable && Use.bAvailable &&
            Exact(Decline.Id, TEXT("decline_stratagem_window")) && Exact(Decline.Label, TEXT("Decline Stratagem Window")) &&
            Exact(Use.Id, TEXT("use-stratagem:000010015003:target:court-a:fulgrim")) && Exact(Use.Label, TEXT("UNSHAKEABLE OPPONENTS")) &&
            Exact(Offer->DeclineId, Decline.Id) && Exact(Offer->UseId, Use.Id) &&
            State.HasAvailableOption(Decline.Id) && State.HasAvailableOption(Use.Id) &&
            Exact(State.FiniteOptionLabel(0), TEXT("Decline (free)")) && Exact(State.FiniteOptionLabel(1), TEXT("Use (1 CP)"));
    }

    static bool PendingPaidBravery(const FLiveCoreSession& Client, const FLiveCoreState& Reviewed);

    static bool PendingUnshakeable(const FLiveCoreSession& Client, const FString& SessionId,
        int64 Revision, const FString& RequestId, const FString& OptionId)
    {
        using LiveCoreSnap494Integration::Exact;
        const auto& Pending = Client.PendingCommand;
        return Pending && Pending->bUnshakeable && !Pending->Id.IsEmpty() && !Pending->Body.IsEmpty() &&
            Pending->ExpectedRevision == Revision && Pending->Credential == FLiveCoreSession::ECredential::Player &&
            Exact(Pending->ViewerPlayerId, LiveCoreSnap494Integration::PlayerA) &&
            Exact(Pending->Operation, TEXT("submit_finite_decision")) &&
            Exact(Pending->Body, LiveCoreProtocol::MakeFiniteCommand(
                SessionId, Pending->Id, Revision, RequestId, OptionId));
    }

    static bool PendingHeroicCharge(const FLiveCoreSession& Client, const FString& SessionId,
        int64 Revision, const FString& RequestId, const FString& OptionId)
    {
        using LiveCoreSnap494Integration::Exact;
        const auto& Pending = Client.PendingCommand;
        return Pending && Pending->bHeroicCharge && !Pending->Id.IsEmpty() && !Pending->Body.IsEmpty() &&
            Pending->ExpectedRevision == Revision && Pending->Credential == FLiveCoreSession::ECredential::Player &&
            Exact(Pending->ViewerPlayerId, LiveCoreSnap494Integration::PlayerA) &&
            Exact(Pending->Operation, TEXT("submit_finite_decision")) &&
            Exact(Pending->Body, LiveCoreProtocol::MakeFiniteCommand(
                SessionId, Pending->Id, Revision, RequestId, OptionId));
    }

    static bool PendingCommandMode(const FLiveCoreSession& Client, const FString& SessionId,
        int64 Revision, const FString& RequestId, const FString& OptionId)
    {
        using LiveCoreSnap494Integration::Exact;
        const auto& Pending = Client.PendingCommand;
        return Pending && Pending->bAbilityModes && !Pending->Id.IsEmpty() && !Pending->Body.IsEmpty() &&
            Pending->ExpectedRevision == Revision && Pending->Credential == FLiveCoreSession::ECredential::Player &&
            Exact(Pending->ViewerPlayerId, LiveCoreSnap494Integration::PlayerB) &&
            Exact(Pending->Operation, TEXT("submit_finite_decision")) &&
            Exact(Pending->Body, LiveCoreProtocol::MakeFiniteCommand(
                SessionId, Pending->Id, Revision, RequestId, OptionId));
    }

    static bool PendingCleanse(const FLiveCoreSession& Client, const FString& SessionId,
        int64 Revision, const FString& RequestId, const FString& OptionId)
    {
        using LiveCoreSnap494Integration::Exact;
        const auto& Pending = Client.PendingCommand;
        return Pending && Pending->bCleanse && !Pending->Id.IsEmpty() && !Pending->Body.IsEmpty() &&
            Pending->ExpectedRevision == Revision && Pending->Credential == FLiveCoreSession::ECredential::Player &&
            Exact(Pending->ViewerPlayerId, LiveCoreSnap494Integration::PlayerA) &&
            Exact(Pending->Operation, TEXT("submit_finite_decision")) &&
            Exact(Pending->Body, LiveCoreProtocol::MakeFiniteCommand(
                SessionId, Pending->Id, Revision, RequestId, OptionId));
    }

    // Fight has a fixed nine-event result. A Heroic charge can end in two different phases.
    bool MatchesHistory(const FString& Base, const FString& Path, int64 FromRevision) const
    {
        const int64 Count = FromRevision == INDEX_NONE ? 9 : ReceiptRevision - FromRevision;
        const FString Prefix = Base + TEXT("/events?cursor=");
        const FString Limit = TEXT("&limit=") + LexToString(Count);
        return Count > 0 && Count <= 500 && Path.StartsWith(Prefix, ESearchCase::CaseSensitive) &&
            Path.Len() > Prefix.Len() + Limit.Len() && Path.EndsWith(Limit, ESearchCase::CaseSensitive) &&
            Path.Find(TEXT("&"), ESearchCase::CaseSensitive) == Path.Len() - Limit.Len();
    }

    void Observe(FLiveCoreSession& Client, const FString& Id, bool bAllowHistory = false, int64 FromRevision = INDEX_NONE)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, Base, bAllowHistory, FromRevision](
            const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bAdmin) { bUnexpected = true; }
            ++RequestsSeen;
            if (bMutation)
            {
                ++Posts;
                if (Verb != TEXT("POST") || Path != Base + TEXT("/commands")) { bUnexpected = true; }
            }
            else if (bAllowHistory && Verb == TEXT("GET") && Posts == 1 && ProjectionsAfterPost == 1 &&
                MatchesHistory(Base, Path, FromRevision)) { ++HistoryReads; }
            else if (Verb != TEXT("GET") || (Path != Base && Path != Base + TEXT("/projection"))) { bUnexpected = true; }
            else if (Posts && Path == Base + TEXT("/projection")) { ++ProjectionsAfterPost; }
        };
    }

    void CaptureReceipt(const FLiveCoreState& State, int32 ExpectedPosts = 1)
    {
        // Capture the actual POST status before the projection GET replaces it.
        if (Posts == ExpectedPosts && ReceiptStatus < 0 && State.bBusy && State.bLastCommandHasOutcome)
        {
            ReceiptStatus = State.LastHttpStatus;
            ReceiptRevision = State.SessionRevision;
        }
    }

    bool CurrentNormal(const FLiveCoreState& State, const FString& Id, bool bA, bool bAfter,
        bool bVehiclePlaced = false) const
    {
        using LiveCoreSnap494Integration::Exact;
        using LiveCoreSnap494Integration::PlayerA;
        using LiveCoreSnap494Integration::PlayerB;
        const auto& Points = State.PublicPoints;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / shooting")) ||
            State.RequestId.IsEmpty() || State.RequestType.IsEmpty() ||
            State.Models.Num() != (bVehiclePlaced ? 11 : 10) || State.UnplacedModelCount != (bVehiclePlaced ? 3 : 4) ||
            State.Deployment || State.Overwatch || State.Counteroffensive || State.Melee || State.AttackDice || State.AttackCount ||
            !Points || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || !Exact(Points->SessionId, Id) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != 1 || Points->CommandB != 1 || Points->VictoryA != 0 || Points->VictoryB != 0 ||
            bUnexpected || Posts != (bAfter ? 1 : 0) ||
            ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return false; }
        if (bAfter && bA)
        {
            return ReceiptStatus == 200 && ReceiptRevision == State.ProjectionRevision &&
                State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.AcceptedActionCount == 1;
        }
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    bool Current(const FLiveCoreState& State, const FString& Id, bool bA, bool bAfter) const
    {
        using LiveCoreSnap494Integration::Exact;
        using LiveCoreSnap494Integration::PlayerA;
        using LiveCoreSnap494Integration::PlayerB;
        if (bUnexpected || Posts != (bAfter ? 1 : 0) || !Warhammer::LiveCore::CanInspect(State) ||
            State.bCanReconcile || State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            State.RequestId.IsEmpty() || State.RequestType.IsEmpty() || !State.PublicPoints ||
            State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 0 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0)
        { return false; }
        if (bAfter && (ReceiptStatus != 200 || ProjectionsAfterPost != (bA ? 2 : 1))) { return false; }
        if (bAfter && !bA)
        {
            return State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.AcceptedActionCount == 1 && ReceiptRevision == State.ProjectionRevision;
        }
        return !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0;
    }
};
#endif
