#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
class FSnapKeepCheck final : public IAutomationLatentCommand
{
public:
    FSnapKeepCheck(FAutomationTestBase* InTest, FString InId)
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
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Keeping the armour die timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!Current(State))
        { return Finish(TEXT("Expected the current Movement view, A at 1 CP, B at 0 CP and only the intended command.")); }
        if (Step == EStep::OpenA)
        {
            if (!ArmourChoices(State))
            { return Finish(TEXT("Expected A's Scout armour die with Keep die and Command Re-roll (1 CP).")); }
            InitialRequest = State.RequestId;
            InitialRevision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Face = State.OverwatchArmour->Die;
            // Dispatch invalidates the offer. Copy its issued decline before submitting.
            const FString Decline = State.OverwatchArmour->DeclineId;
            Step = EStep::ResultA;
            Session->SelectOfferedOption(Decline);
            if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
                Session->CanRefresh() || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Expected one locked dispatch with the old armour offer cleared.")); }
            return false;
        }
        if (Step == EStep::WaitB)
        {
            if (!Exact(State.RequestType, NextType) || State.DecisionPresentation != Presentation::OtherActor ||
                State.OverwatchArmour || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's die or choices.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }
        if (Exact(State.RequestId, InitialRequest) || (!ArmourChoices(State) && !AllocationChoices(State)))
        { return Finish(TEXT("Expected a new unanswered Scout allocation or armour offer for A.")); }
        if (Step == EStep::ResultA)
        {
            if (State.ProjectionVersion <= Delivery)
            { return Finish(TEXT("Expected a fresh A projection after keeping the die.")); }
            Delivery = State.ProjectionVersion;
            NextRequest = State.RequestId;
            NextType = State.RequestType;
            NextOptions = State.Options;
            NextArmour = State.OverwatchArmour;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts != 1)
            { return Finish(TEXT("Refresh retained the offer or sent another command.")); }
            return false;
        }
        if (!SameDecision(State))
        { return Finish(TEXT("A's next unanswered request changed during refresh or handoff.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }
        Test->AddInfo(FString::Printf(TEXT("Armour die %d kept once. A's next choice stayed unanswered."), Face));
        return Finish(nullptr);
    }

private:
    // Each step after the POST requires exactly one additional projection.
    enum class EStep { OpenA = 0, ResultA = 1, RefreshA = 2, WaitB = 3, ReturnA = 4 };

    bool Current(const FLiveCoreState& State) const
    {
        const bool bA = Step != EStep::WaitB;
        const bool bAfter = Step != EStep::OpenA;
        const auto& Points = State.PublicPoints;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != static_cast<int32>(Step) || !Warhammer::LiveCore::CanInspect(State) ||
            State.bCanReconcile || State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            !Exact(State.Phase, TEXT("battle / movement")) || State.RequestId.IsEmpty() ||
            !Points || !Exact(Points->SessionId, Id) || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != 1 || Points->CommandB != 0 || Points->VictoryA != 0 || Points->VictoryB != 0 ||
            State.WeaponGroups || State.Shooting || State.Overwatch || State.Counteroffensive || State.Melee ||
            State.Deployment || State.AttackCount || State.AttackDice || State.SaveRoll || State.WoundRoll || State.HitRoll)
        { return false; }
        if (bAfter && (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision <= InitialRevision ||
            (bA && State.ProjectionRevision != Requests.ReceiptRevision))) { return false; }
        // A refresh preserves the outcome. A handoff clears it for both newly opened views.
        const bool bOwnReceipt = Step == EStep::ResultA || Step == EStep::RefreshA;
        return State.bLastCommandHasOutcome == bOwnReceipt && State.bLastCommandAccepted == bOwnReceipt &&
            State.bLastCommandCommitted == bOwnReceipt && State.AcceptedActionCount == (bOwnReceipt ? 1 : 0);
    }

    static bool ArmourChoices(const FLiveCoreState& State)
    {
        if (!Exact(State.RequestType, TEXT("use_stratagem")) || !State.OverwatchArmour ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2) { return false; }
        const auto& Offer = State.OverwatchArmour.GetValue();
        if (Offer.Die < 1 || Offer.Die > 6 || Offer.Cost != 1 || !Exact(Offer.TargetId, TEXT("army-alpha:scout-redeploy-unit")) ||
            Offer.DeclineId.IsEmpty() || Offer.RerollId.IsEmpty() || Exact(Offer.DeclineId, Offer.RerollId)) { return false; }
        const int32 Keep = State.Options.IndexOfByPredicate([&Offer](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Offer.DeclineId); });
        const int32 Reroll = State.Options.IndexOfByPredicate([&Offer](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Offer.RerollId); });
        return Keep != INDEX_NONE && Reroll != INDEX_NONE && Exact(State.FiniteOptionLabel(Keep), TEXT("Keep die")) &&
            Exact(State.FiniteOptionLabel(Reroll), TEXT("Command Re-roll (1 CP)"));
    }

    static bool AllocationChoices(const FLiveCoreState& State)
    {
        if (!Exact(State.RequestType, TEXT("select_damage_allocation_model")) || State.OverwatchArmour ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 5) { return false; }
        TSet<FString> Offered;
        for (const auto& Option : State.Options)
        {
            if (!Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty() || Offered.Contains(Option.Id) ||
                !State.Models.ContainsByPredicate([&Option](const FLiveCoreModel& Model)
                {
                    return Exact(Model.Id, Option.Id) && Exact(Model.OwnerPlayerId, PlayerA) &&
                        Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit"));
                })) { return false; }
            Offered.Add(Option.Id);
        }
        return true;
    }

    bool SameDecision(const FLiveCoreState& State) const
    {
        if (!Exact(State.RequestId, NextRequest) || !Exact(State.RequestType, NextType) ||
            State.Options.Num() != NextOptions.Num() || State.OverwatchArmour.IsSet() != NextArmour.IsSet()) { return false; }
        for (int32 Index = 0; Index < NextOptions.Num(); ++Index)
        {
            if (!Exact(State.Options[Index].Id, NextOptions[Index].Id) ||
                !Exact(State.Options[Index].Label, NextOptions[Index].Label)) { return false; }
        }
        return !NextArmour || (State.OverwatchArmour->Die == NextArmour->Die &&
            Exact(State.OverwatchArmour->DeclineId, NextArmour->DeclineId) &&
            Exact(State.OverwatchArmour->RerollId, NextArmour->RerollId));
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 ||
            Requests.Posts != 1) { return Finish(TEXT("Handoff retained a private view or sent another command.")); }
        Step = Next;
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
    FString InitialRequest, NextRequest, NextType;
    int64 InitialRevision = -1;
    uint64 Delivery = 0;
    int32 Face = 0;
    TArray<FLiveCoreOption> NextOptions;
    TOptional<FLiveCoreOverwatchArmour> NextArmour;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapKeep494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchKeep494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapKeep494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, KeepGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapKeepCheck(this, Id));
    return true;
}
#endif
