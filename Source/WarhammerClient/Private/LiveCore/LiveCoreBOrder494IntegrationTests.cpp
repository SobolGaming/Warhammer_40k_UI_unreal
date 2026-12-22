#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Preparation stops after B's declaration. The history verifier joins the
// selected group to its rifle and the first hit die in each public history.
class FBOrder494Check final : public IAutomationLatentCommand
{
public:
    FBOrder494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("B's weapon order timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::RefreshedA || Step == EStep::ReturnA ||
            Step == EStep::ResultA || Step == EStep::ReloadA;
        auto& View = bA ? ViewA : ViewB;
        if (!Current(State, bA))
        { return Finish(TEXT("Expected round one, B's Shooting turn and decision, 2 CP each and 0 VP.")); }
        if (!Scouts(State, View))
        { return Finish(TEXT("Expected the original ten Scouts at full wounds and four unplaced models.")); }
        if (bA && (State.DecisionPresentation != Presentation::OtherActor || State.WeaponGroups || !State.Options.IsEmpty()))
        { return Finish(TEXT("A must wait without B's controls.")); }
        if (ExpectedReads) { return Result(State, View, bA); }

        if (Step == EStep::OpenA || Step == EStep::OpenB)
        { View.Groups = {State.RequestId, State.ProjectionRevision}; }
        if (!Exact(State.RequestType, TEXT("select_attack_weapon_group")) || !View.Groups.Matches(State))
        { return Finish(TEXT("Expected the same unanswered weapon groups after refresh and handoff.")); }
        if (Step == EStep::OpenA) { return Refresh(State, EStep::RefreshedA); }
        if (Step == EStep::RefreshedA) { return Handoff(State, PlayerB, EStep::OpenB); }
        if (Step == EStep::ReturnA) { return Handoff(State, PlayerB, EStep::ReturnB); }

        FString Selected;
        if (!Inventory(State, Selected))
        { return Finish(TEXT("Expected B's two Normal rifles at (1, 17) and (1, 15.2) against A.")); }
        if (Step == EStep::OpenB) { return Refresh(State, EStep::RefreshedB); }
        if (Step == EStep::RefreshedB) { return Handoff(State, PlayerA, EStep::ReturnA); }

        // Dispatch retires the current projection. Selected owns a copy of B's issued ID.
        PriorDelivery = State.ProjectionVersion;
        Step = EStep::ResultB;
        ExpectedReads = 1;
        Session->SelectOfferedOption(Selected);
        if (!State.bBusy || !Cleared(State) || !NoReceipt(State) || Requests.bUnexpected ||
            Requests.Posts != 1 || Requests.ProjectionsAfterPost || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked group dispatch with the previous choices cleared.")); }
        return false;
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
        FRequest Groups, Hit;
        TArray<FString> ModelIds;
    };
    static constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    static constexpr const TCHAR* Beta = TEXT("army-beta:scout-redeploy-unit");

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.LastOutcomeCode.IsEmpty() && State.AcceptedActionCount == 0;
    }

    bool Current(const FLiveCoreState& State, bool bA) const
    {
        const auto& Points = State.PublicPoints;
        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B")
                                 : TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B");
        if (Requests.bUnexpected || Requests.Posts != (ExpectedReads ? 1 : 0) || Requests.ProjectionsAfterPost != ExpectedReads ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.PlayerHeader(), Header) || !Exact(State.Phase, TEXT("battle / shooting")) ||
            State.ProjectionVersion <= PriorDelivery || State.Deployment || State.Shooting || State.Melee || State.Overwatch ||
            State.Counteroffensive || State.HeroicIntervention || State.ScoutAllocation || State.ScoutArmour ||
            ((bA || !ExpectedReads) && State.ScoutAttackRoll) || State.OverwatchArmour || State.AttackCount || State.AttackDice ||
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

    bool Inventory(const FLiveCoreState& State, FString& Selected)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            !State.WeaponGroups || Exact(State.Options[0].Id, State.Options[1].Id)) { return false; }
        const auto& Groups = *State.WeaponGroups;
        if (Groups.InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Groups.bOverwatchSnap || !Groups.SnapGameId.IsEmpty() ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Groups.SquadGameId) || !Exact(Groups.SessionId, Id) ||
            !Exact(Groups.ViewerId, PlayerB) || !Exact(Groups.RequestId, State.RequestId) ||
            Groups.Revision != State.ProjectionRevision || Groups.ProjectionVersion != State.ProjectionVersion ||
            !Exact(Groups.ShooterId, Beta) || !Exact(Groups.TargetId, Alpha) ||
            Groups.OptionIds.Num() != 2 || Groups.OptionLabels.Num() != 2) { return false; }

        const TCHAR* Labels[] = {
            TEXT("X 1.00   Y 17.00\n2 attacks   /   5 visible   /   4 in range"),
            TEXT("X 1.00   Y 15.20\n2 attacks   /   5 visible   /   2 in range")
        };
        for (int32 I = 0; I < 2; ++I)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Option)
            { return Option.bRequiresScoutGroup && Option.bAvailable && Exact(Option.Label, Labels[I]); });
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Labels[I]) ||
                !Exact(Groups.OptionLabels[Index], Labels[I])) { return false; }
            const FString& Issued = State.Options[Index].Id;
            if (!Issued.StartsWith(TEXT("attack-group:"), ESearchCase::CaseSensitive) ||
                !State.HasAvailableOption(Issued) || !Exact(Groups.OptionIds[Index], Issued)) { return false; }
            if (Step == EStep::OpenB) { InitialIds.Add(Issued); }
            else if (!InitialIds.IsValidIndex(I) || !Exact(InitialIds[I], Issued)) { return false; }
            if (I == 0) { Selected = Issued; }
        }
        return !Selected.IsEmpty();
    }

    static bool HitOffer(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2) { return false; }
        const auto& Die = State.ScoutAttackRoll;
        if (!Die || Die->bWound || Die->Attack != 1 || Die->Die < 1 || Die->Die > 6 || Die->Cost != 1 ||
            !Exact(Die->TargetId, TEXT("army-beta:scout-redeploy-unit")) || !Exact(Die->RequestId, State.RequestId) ||
            Die->Revision != State.ProjectionRevision) { return false; }
        const auto Offered = [&](const TCHAR* Key, const TCHAR* Label)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Option)
            { return !Option.bRequiresScoutGroup && Exact(Option.Id, Key) && Option.bAvailable; });
            return Index != INDEX_NONE && State.HasAvailableOption(Key) && Exact(State.FiniteOptionLabel(Index), Label);
        };
        return Offered(TEXT("decline_stratagem_window"), TEXT("Keep die")) &&
            Offered(TEXT("use-stratagem:command-reroll:target:army-beta:scout-redeploy-unit"), TEXT("Command Re-roll (1 CP)"));
    }

    bool Result(const FLiveCoreState& State, FViewer& View, bool bA)
    {
        if (Step == EStep::ResultB || Step == EStep::ResultA)
        { View.Hit = {State.RequestId, State.ProjectionRevision}; }
        if (!Exact(State.RequestType, TEXT("use_stratagem")) || State.WeaponGroups ||
            State.ProjectionRevision <= View.Groups.Revision || Exact(State.RequestId, View.Groups.Id) ||
            !View.Hit.Matches(State) || (!bA && !HitOffer(State)))
        { return Finish(TEXT("Expected B's unanswered Command Re-roll after the single weapon group selection.")); }
        if (Step == EStep::ResultB)
        {
            FirstHitDie = State.ScoutAttackRoll->Die;
            return Refresh(State, EStep::ReloadB);
        }
        if (!bA && State.ScoutAttackRoll->Die != FirstHitDie)
        { return Finish(TEXT("B's unanswered hit die changed after refresh or handoff.")); }
        if (Step == EStep::ReloadB) { return Handoff(State, PlayerA, EStep::ResultA); }
        if (Step == EStep::ResultA) { return Refresh(State, EStep::ReloadA); }
        if (Step == EStep::ReloadA) { return Handoff(State, PlayerB, EStep::BackB); }
        Test->AddInfo(TEXT("B chose the rifle at (1, 17) once. Both players retain 2 CP and 0 VP. B's Command Re-roll is unanswered."));
        return Finish(nullptr);
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.BattleTurn && !State.bHasPublicArmyRosters && State.TacticalCards.IsEmpty();
    }

    bool Refresh(const FLiveCoreState& State, EStep Next)
    {
        PriorDelivery = State.ProjectionVersion;
        Step = Next;
        Session->Refresh();
        if (!State.bBusy || !Cleared(State) || Requests.Posts != (ExpectedReads ? 1 : 0))
        { return Finish(TEXT("Refresh retained an offer or turn header, or sent a command.")); }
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
    int32 FirstHitDie = 0;
    TArray<FString> InitialIds;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBOrder494RealTest,
    "Warhammer.LiveCore.Shooting.BOrder494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBOrder494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, BOrderGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBOrder494Check(this, Id));
    return true;
}
#endif
