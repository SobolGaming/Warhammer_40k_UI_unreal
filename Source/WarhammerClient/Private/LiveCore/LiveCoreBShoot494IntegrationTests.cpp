#include "LiveCore/LiveCoreShootingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

namespace LiveCoreSnap494Integration
{
// The prepared game stops at B's Normal declaration. Only Confirm sends a command.
class FBShoot494Check final : public IAutomationLatentCommand
{
public:
    FBShoot494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Review.Cancel();
                Requests.CaptureReceipt(Session->GetState());
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("B's Shooting check timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::RefreshedA || Step == EStep::ReturnA ||
            Step == EStep::ResultA || Step == EStep::ReloadA;
        const bool bAfter = ExpectedReads > 0;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the correct viewer, round one, B's Shooting turn and decision, 2 CP each and 0 VP.")); }

        // Request IDs, visible revisions and physical identities belong to one viewer.
        auto& View = bA ? ViewA : ViewB;
        if (!Scouts(State, View))
        { return Finish(TEXT("Expected the original ten Scouts at full wounds and four unplaced models.")); }
        if (Held && (Held == State.Shooting || Stale.Matches(State.Shooting) ||
            Warhammer::LiveCore::FScoutRifleRow{Held, 0}.BearerIndex(State) != INDEX_NONE))
        { return Finish(TEXT("A rifle inspection or review survived a change of projection.")); }
        if (bA && (State.DecisionPresentation != Presentation::OtherActor || State.Shooting || !State.Options.IsEmpty()))
        { return Finish(TEXT("A must wait without any of B's controls.")); }
        if (bAfter) { return Result(State, View, bA); }

        if (Step == EStep::OpenA || Step == EStep::OpenB)
        { View.Declaration = {State.RequestId, State.ProjectionRevision}; }
        if (!Exact(State.RequestType, TEXT("submit_shooting_declaration")) || !State.Options.IsEmpty() ||
            !View.Declaration.Matches(State))
        { return Finish(TEXT("Refresh or handoff changed the unanswered declaration.")); }
        if (Step == EStep::OpenA) { return Refresh(State, EStep::RefreshedA); }
        if (Step == EStep::RefreshedA) { return Handoff(State, PlayerB, EStep::OpenB); }
        if (Step == EStep::ReturnA) { return Handoff(State, PlayerB, EStep::ReturnB); }
        return Declare(State);
    }

private:
    enum class EStep { OpenA, RefreshedA, OpenB, RefreshedB, ReturnA, ReturnB, ResultB, ReloadB, ResultA, ReloadA, BackB };
    struct FRequest
    {
        FString Id;
        int64 Revision = -1;
        bool Matches(const FLiveCoreState& State) const
        { return Exact(Id, State.RequestId) && Revision == State.ProjectionRevision; }
    };
    struct FViewer
    {
        FRequest Declaration, Groups;
        TArray<FString> ModelIds;
    };
    static constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    static constexpr const TCHAR* Beta = TEXT("army-beta:scout-redeploy-unit");

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.LastOutcomeCode.IsEmpty() && State.AcceptedActionCount == 0;
    }

    bool Current(const FLiveCoreState& State, bool bA, bool bAfter) const
    {
        const auto& Points = State.PublicPoints;
        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B")
                                 : TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B");
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != ExpectedReads ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.PlayerHeader(), Header) || !Exact(State.Phase, TEXT("battle / shooting")) ||
            State.ProjectionVersion <= PriorDelivery || State.Deployment || State.Melee || State.Overwatch ||
            State.Counteroffensive || State.HeroicIntervention || State.WeaponGroups.IsSet() != (bAfter && !bA) || State.ScoutAllocation ||
            State.ScoutAttackRoll || State.ScoutArmour || State.OverwatchArmour || State.AttackCount || State.AttackDice ||
            State.HitRoll || State.WoundRoll || State.SaveRoll || State.AttackOutcome ||
            State.HitOutcome || State.WoundOutcome || State.SaveOutcome ||
            !Points || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            Points->CommandA != 2 || Points->CommandB != 2 || Points->VictoryA != 0 || Points->VictoryB != 0)
        { return false; }
        if (Step != EStep::ResultB && Step != EStep::ReloadB) { return NoReceipt(State); }
        return Requests.ReceiptStatus == 200 && Requests.ReceiptRevision == State.ProjectionRevision &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            Exact(State.LastOutcomeCode, TEXT("command_committed")) && State.AcceptedActionCount == 1;
    }

    static bool Scouts(const FLiveCoreState& State, FViewer& View)
    {
        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
        TArray<FString> Ids;
        for (bool bA : {true, false})
        {
            for (int32 I = 0; I < 5; ++I)
            {
                const FVector Position(1 + 1.8 * (I / 3), (bA ? 39.0 : 17.0) + (bA ? 1.8 : -1.8) * (I % 3), 0);
                const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
                { return Item.PositionInches.Equals(Position, 1.e-6); });
                if (!Model || Model->Id.IsEmpty() || Ids.Contains(Model->Id) ||
                    !Exact(Model->OwnerPlayerId, bA ? PlayerA : PlayerB) || !Exact(Model->PlacedUnitId, bA ? Alpha : Beta) ||
                    Model->FacingDegrees != (bA ? 0 : 180) || !Model->Wounds ||
                    Model->Wounds->Starting != 2 || Model->Wounds->Remaining != 2 ||
                    (!View.ModelIds.IsEmpty() && (!View.ModelIds.IsValidIndex(Ids.Num()) ||
                        !Exact(View.ModelIds[Ids.Num()], Model->Id)))) { return false; }
                Ids.Add(Model->Id);
            }
        }
        if (View.ModelIds.IsEmpty()) { View.ModelIds = MoveTemp(Ids); }
        return true;
    }

    bool Inventory(const FLiveCoreState& State, TArray<int32>& Pair) const
    {
        if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting) { return false; }
        const auto& Offer = *State.Shooting;
        if (Offer.InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Offer.bOverwatchSnap || Offer.bRangerRifle ||
            !Exact(Offer.ShootingType(), TEXT("normal")) || Offer.Round != 1 || Offer.EligibleIndex != INDEX_NONE ||
            Offer.EligibleCount != 4 || Offer.Weapons.Num() != 5 || !Offer.UsesExplicitSelection() || !Offer.SnapGameId.IsEmpty() ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.SquadGameId) || !Exact(Offer.SessionId, Id) ||
            !Exact(Offer.ViewerId, PlayerB) || !Exact(Offer.RequestId, State.RequestId) ||
            !Exact(Offer.UnitId, Beta) || !Exact(Offer.TargetUnitId, Alpha) || Offer.Revision != State.ProjectionRevision ||
            Offer.ProjectionVersion != State.ProjectionVersion || Offer.SourceRequestId.IsEmpty() ||
            Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() ||
            (Held && (!Exact(Held->SourceRequestId, Offer.SourceRequestId) ||
                !Exact(Held->SourceResultId, Offer.SourceResultId) || !Exact(Held->VisibilityKey, Offer.VisibilityKey))))
        { return false; }

        // Toggle in reverse inventory order. The history check verifies Core's issued order on the wire.
        TSet<FString> Copies;
        TSet<int32> Bearers;
        for (int32 I = Offer.Weapons.Num() - 1; I >= 0; --I)
        {
            const auto& Shot = Offer.Weapons[I];
            const Warhammer::LiveCore::FScoutRifleRow Row{State.Shooting, I};
            const int32 Bearer = Row.BearerIndex(State);
            const FString ExpectedLabel = FString::Printf(TEXT("%s\n%d. Core bolt rifle"), *Shot.AttackerModelId, I + 1);
            if (!State.Models.IsValidIndex(Bearer) || Bearers.Contains(Bearer) || !Row.Highlights(State, Bearer) ||
                !Exact(State.Models[Bearer].Id, Shot.AttackerModelId) || !Exact(State.Models[Bearer].OwnerPlayerId, PlayerB) ||
                !Exact(Offer.WeaponLabel(I), ExpectedLabel) ||
                Shot.WeaponId.IsEmpty() || Copies.Contains(Shot.WeaponId) || !Exact(Shot.WargearId, TEXT("core-bolt-rifle")) ||
                !Exact(Shot.ProfileId, TEXT("core-bolt-rifle:standard")) ||
                (Held && (!Exact(Held->Weapons[I].WeaponId, Shot.WeaponId) ||
                    !Exact(Held->Weapons[I].AttackerModelId, Shot.AttackerModelId)))) { return false; }
            Copies.Add(Shot.WeaponId);
            Bearers.Add(Bearer);
            const FVector& Position = State.Models[Bearer].PositionInches;
            if (Position.Equals(FVector(1, 13.4, 0), 1.e-6))
            {
                if (!Exact(Shot.UnavailableReason, TEXT("out_of_range")) || Offer.ToggleSelection(Pair, I)) { return false; }
            }
            else if (!Shot.UnavailableReason.IsEmpty()) { return false; }
            if ((Position.Equals(FVector(1, 17, 0), 1.e-6) || Position.Equals(FVector(1, 15.2, 0), 1.e-6)) &&
                !Offer.ToggleSelection(Pair, I)) { return false; }
        }
        return Pair.Num() == 2;
    }

    bool Declare(const FLiveCoreState& State)
    {
        TArray<int32> Pair;
        if (!Inventory(State, Pair))
        { return Finish(TEXT("Expected four available B rifles and one out of range, with the selected pair at (1, 17) and (1, 15.2).")); }
        Held = State.Shooting;
        if (Step == EStep::OpenB)
        {
            if (!Review.Begin(Held, {}, ELiveCoreShootingChoice::HoldFire) || !Review.Holding())
            { return Finish(TEXT("B could not review Hold fire.")); }
            Review.Cancel();
        }
        if (!Review.Begin(Held, Pair) || !Review.Matches(Held) || Review.Holding())
        { return Finish(TEXT("Expected a local review of B's two chosen rifles.")); }
        for (int32 I = 0; I < Held->Weapons.Num(); ++I)
        {
            if (Review.Includes(I) != Pair.Contains(I)) { return Finish(TEXT("Review changed B's chosen rifles.")); }
        }
        Stale = Review;
        if (Step == EStep::OpenB) { return Refresh(State, EStep::RefreshedB); }
        if (Step == EStep::RefreshedB) { return Handoff(State, PlayerA, EStep::ReturnA); }

        Review.Cancel();
        if (Step != EStep::ReturnB || Review.Matches(Held) || !Review.Begin(Held, Pair) ||
            Requests.Posts || State.bBusy || !NoReceipt(State))
        { return Finish(TEXT("Cancelling and reviewing the same pair must leave the declaration unanswered.")); }
        PriorDelivery = State.ProjectionVersion;
        Step = EStep::ResultB;
        ExpectedReads = 1;
        if (!Review.Confirm(*Session) || !State.bBusy || !Cleared(State) || !NoReceipt(State) ||
            Requests.bUnexpected || Requests.Posts != 1 || Requests.ProjectionsAfterPost ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked declaration with the reviewed controls retired.")); }
        return false;
    }

    bool Cleared(const FLiveCoreState& State) const
    {
        return ClearedOffer(State) && !State.BattleTurn && !State.bHasPublicArmyRosters && State.TacticalCards.IsEmpty() &&
            !Review.Matches(Held) && !Review.Holding() && !Stale.Matches(State.Shooting) &&
            Warhammer::LiveCore::FScoutRifleRow{Held, 0}.BearerIndex(State) == INDEX_NONE;
    }

    bool Refresh(const FLiveCoreState& State, EStep Next)
    {
        PriorDelivery = State.ProjectionVersion;
        Step = Next;
        Session->Refresh();
        if (!State.bBusy || !Cleared(State) || Requests.Posts != (ExpectedReads ? 1 : 0))
        { return Finish(TEXT("Refresh retained an offer, turn header or review, or sent a command.")); }
        if (ExpectedReads) { ++ExpectedReads; }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !NoReceipt(State) ||
            !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || Requests.Posts != (ExpectedReads ? 1 : 0))
        { return Finish(TEXT("Handoff retained outgoing player information or sent a command.")); }
        PriorDelivery = 0;
        Step = Next;
        if (ExpectedReads) { ++ExpectedReads; }
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Groups(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || !State.WeaponGroups || State.Options.Num() != 2 ||
            Exact(State.Options[0].Id, State.Options[1].Id)) { return false; }
        const auto& Order = State.WeaponGroups.GetValue();
        if (Order.bOverwatchSnap || !Order.SnapGameId.IsEmpty() || Order.InPhaseSquad != ELiveCoreInPhaseSquad::Normal ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Order.SquadGameId) || !Exact(Order.SessionId, Id) ||
            !Exact(Order.ViewerId, PlayerB) || !Exact(Order.ShooterId, Beta) || !Exact(Order.TargetId, Alpha) ||
            !Exact(Order.RequestId, State.RequestId) || Order.Revision != State.ProjectionRevision ||
            Order.ProjectionVersion != State.ProjectionVersion || Order.OptionIds.Num() != 2) { return false; }
        const TCHAR* Labels[] = {
            TEXT("X 1.00   Y 17.00\n2 attacks   /   5 visible   /   4 in range"),
            TEXT("X 1.00   Y 15.20\n2 attacks   /   5 visible   /   2 in range")
        };
        if (Exact(State.Options[0].Label, State.Options[1].Label)) { return false; }
        for (int32 I = 0; I < 2; ++I)
        {
            const auto& Option = State.Options[I];
            if (!State.HasAvailableOption(Option.Id) || !Exact(Option.Id, Order.OptionIds[I]) ||
                (!Exact(Option.Label, Labels[0]) && !Exact(Option.Label, Labels[1])) ||
                !Exact(State.FiniteOptionLabel(I), Option.Label) || !Option.Id.StartsWith(TEXT("attack-group:"), ESearchCase::CaseSensitive) ||
                Option.Id.Len() != 29) { return false; }
            for (int32 J = 13; J < Option.Id.Len(); ++J)
            {
                if (!FChar::IsHexDigit(Option.Id[J]) || FChar::IsUpper(Option.Id[J])) { return false; }
            }
            if (Step == EStep::ResultB) { InitialGroups.Add(Option); }
            else if (!InitialGroups.IsValidIndex(I) || !Exact(InitialGroups[I].Id, Option.Id) ||
                !Exact(InitialGroups[I].Label, Option.Label)) { return false; }
        }
        return true;
    }

    bool Result(const FLiveCoreState& State, FViewer& View, bool bA)
    {
        if (Step == EStep::ResultB || Step == EStep::ResultA)
        { View.Groups = {State.RequestId, State.ProjectionRevision}; }
        if (!Exact(State.RequestType, TEXT("select_attack_weapon_group")) || State.Shooting ||
            State.ProjectionRevision <= View.Declaration.Revision || Exact(State.RequestId, View.Declaration.Id) ||
            !View.Groups.Matches(State) || (!bA && !Groups(State)))
        { return Finish(TEXT("Expected the same two unanswered groups for B after the single declaration.")); }
        if (Step == EStep::ResultB) { return Refresh(State, EStep::ReloadB); }
        if (Step == EStep::ReloadB) { return Handoff(State, PlayerA, EStep::ResultA); }
        if (Step == EStep::ResultA) { return Refresh(State, EStep::ReloadA); }
        if (Step == EStep::ReloadA) { return Handoff(State, PlayerB, EStep::BackB); }
        Test->AddInfo(TEXT("B confirmed two Normal rifles once. A waits. Both players retain 2 CP and 0 VP. B's group choice is unanswered."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FViewer ViewA, ViewB;
    uint64 PriorDelivery = 0;
    int32 ExpectedReads = 0;
    TSharedPtr<const FLiveCoreShootingOffer> Held;
    FLiveCoreShootingReview Review, Stale;
    TArray<FLiveCoreOption> InitialGroups;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBShoot494RealTest,
    "Warhammer.LiveCore.Shooting.BShoot494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBShoot494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, BShootGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBShoot494Check(this, Id));
    return true;
}
#endif
