#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Preparation verifies B's paid two-rifle volley and the first single-die save
// in both histories. Only the returned A view may submit the re-roll.
class FSnapRerollCheck final : public IAutomationLatentCommand
{
public:
    FSnapRerollCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Armour re-roll timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!Current(State))
        { return Finish(TEXT("Unexpected Movement view, points, command count or re-roll receipt.")); }
        if (Step == EStep::WaitB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.OverwatchArmour ||
                State.ScoutAllocation || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's save or allocation controls.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }
        if (bSubmitted ? !Allocation(State) : !Armour(State))
        { return Finish(bSubmitted ? TEXT("Expected A's replacement die and five unchanged Scout positions.") :
            TEXT("Expected A's original armour die and both current options, including Command Re-roll (1 CP).")); }
        if (Step == EStep::FirstA)
        {
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts != (bSubmitted ? 1 : 0))
            { return Finish(TEXT("Refresh retained the previous choice or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }
        if (bSubmitted)
        {
            Test->AddInfo(FString::Printf(TEXT("Armour die %d re-rolled to %d. A spent 1 CP once. Scout allocation is unanswered."),
                Original.Die, Replacement));
            return Finish(nullptr);
        }

        // Dispatch invalidates the offer. Exercise a second click only while the first command is locked.
        const FString Selected = State.OverwatchArmour->RerollId;
        Delivery = State.ProjectionVersion;
        bSubmitted = true;
        Step = EStep::FirstA;
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked re-roll with the armour choices cleared.")); }
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) || !State.Error.IsEmpty())
        { return Finish(TEXT("A second click disturbed the pending command.")); }
        return false;
    }

private:
    // Repeat the same read-only sequence for the offer and the resulting allocation.
    enum class EStep { FirstA = 1, RefreshA, WaitB, ReturnA };

    bool Current(const FLiveCoreState& State) const
    {
        const auto& Points = State.PublicPoints;
        if (!Exact(State.Phase, TEXT("battle / movement")) || State.Models.Num() != 10 || State.UnplacedModelCount != 4 ||
            !Exact(State.RequestType, bSubmitted ? TEXT("select_damage_allocation_model") : TEXT("use_stratagem")) ||
            State.SessionRevision != State.ProjectionRevision || !Points || !Exact(Points->SessionId, Id) ||
            !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || Points->Revision != State.ProjectionRevision ||
            Points->ProjectionVersion != State.ProjectionVersion || State.WeaponGroups || State.Shooting || State.Overwatch ||
            State.Counteroffensive || State.Melee || State.Deployment || State.AttackCount || State.AttackDice ||
            State.SaveRoll || State.WoundRoll || State.HitRoll || State.SaveOutcome) { return false; }
        const bool bA = Step != EStep::WaitB;
        if (!bSubmitted) { return Requests.Current(State, Id, bA, false); }

        // Only compare A's visible events with the receipt. Handoff clears the local action count.
        const bool bOwn = Step == EStep::FirstA || Step == EStep::RefreshA;
        return !Requests.bUnexpected && Requests.Posts == 1 && Requests.ProjectionsAfterPost == static_cast<int32>(Step) &&
            Requests.ReceiptStatus == 200 && Requests.ReceiptRevision > Original.Revision &&
            (!bA || State.ProjectionRevision == Requests.ReceiptRevision) &&
            (Step != EStep::FirstA || State.ProjectionVersion > Delivery) && Warhammer::LiveCore::CanInspect(State) &&
            !State.bCanReconcile && State.LastHttpStatus == 200 && State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() &&
            Exact(State.SessionId, Id) && Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) && !State.RequestId.IsEmpty() &&
            Points->CommandA == 0 && Points->CommandB == 0 && Points->VictoryA == 0 && Points->VictoryB == 0 &&
            State.bLastCommandHasOutcome == bOwn && State.bLastCommandAccepted == bOwn &&
            State.bLastCommandCommitted == bOwn && State.AcceptedActionCount == (bOwn ? 1 : 0);
    }

    bool Armour(const FLiveCoreState& State)
    {
        if (!State.OverwatchArmour || State.ScoutAllocation || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 2) { return false; }
        const auto& Offer = State.OverwatchArmour.GetValue();
        const auto Available = [&State](const FString& OptionId, const TCHAR* Label)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&OptionId](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, OptionId); });
            return !OptionId.IsEmpty() && Index != INDEX_NONE && Exact(State.FiniteOptionLabel(Index), Label);
        };
        if (Offer.Die < 1 || Offer.Die > 6 || Offer.Cost != 1 || Offer.GameId.IsEmpty() ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            !Exact(Offer.TargetId, TEXT("army-alpha:scout-redeploy-unit")) || Exact(Offer.DeclineId, Offer.RerollId) ||
            !Available(Offer.DeclineId, TEXT("Keep die")) || !Available(Offer.RerollId, TEXT("Command Re-roll (1 CP)")))
        { return false; }
        if (Step == EStep::FirstA) { Original = Offer; }
        return Original.Die == Offer.Die && Original.Revision == Offer.Revision && Exact(Original.GameId, Offer.GameId) &&
            Exact(Original.RequestId, Offer.RequestId) && Exact(Original.DeclineId, Offer.DeclineId) && Exact(Original.RerollId, Offer.RerollId);
    }

    bool Allocation(const FLiveCoreState& State)
    {
        if (!State.ScoutAllocation || State.OverwatchArmour || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 5 || Exact(State.RequestId, Original.RequestId)) { return false; }
        const auto& Choice = State.ScoutAllocation.GetValue();
        if (!Exact(Choice.GameId, Original.GameId) || !Exact(Choice.RequestId, State.RequestId) ||
            Choice.Revision != State.ProjectionRevision || Choice.OriginalDie != Original.Die ||
            Choice.Die < 1 || Choice.Die > 6 || Choice.ModelIds.Num() != 5 || Choice.Labels.Num() != 5) { return false; }
        // A replacement may show the same face as the original.
        if (Step == EStep::FirstA) { AllocationId = State.RequestId; Replacement = Choice.Die; }
        if (!Exact(AllocationId, State.RequestId) || Replacement != Choice.Die) { return false; }
        const FVector Positions[] = {
            {1.0, 39.0, 0.0}, {1.0, 40.8, 0.0}, {1.0, 42.6, 0.0}, {2.8, 39.0, 0.0}, {2.8, 40.8, 0.0}
        };
        for (const FVector& Position : Positions)
        {
            const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.OwnerPlayerId, PlayerA) && Exact(Item.PlacedUnitId, Original.TargetId) &&
                    Item.PositionInches.Equals(Position, 1.e-6);
            });
            if (!Model || Model->Id.IsEmpty()) { return false; }
            const int32 Index = State.Options.IndexOfByPredicate([Model](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, Model->Id); });
            const FString Label = FString::Printf(TEXT("X %.2f   Y %.2f"), Position.X, Position.Y);
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label)) { return false; }
            if (Step == EStep::FirstA) { Scouts.Add(Label, Model->Id); }
            else if (!Exact(Scouts.FindRef(Label), Model->Id)) { return false; }
        }
        return true;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.bLastCommandHasOutcome || State.AcceptedActionCount ||
            Requests.Posts != (bSubmitted ? 1 : 0)) { return Finish(TEXT("Handoff retained a private view or sent a command.")); }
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
    EStep Step = EStep::FirstA;
    bool bSubmitted = false;
    uint64 Delivery = 0;
    FLiveCoreOverwatchArmour Original;
    int32 Replacement = 0;
    FString AllocationId;
    TMap<FString, FString> Scouts;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapReroll494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchReroll494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapReroll494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, RerollGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapRerollCheck(this, Id));
    return true;
}
#endif
