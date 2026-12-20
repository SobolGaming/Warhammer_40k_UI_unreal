#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The preparation checks both public histories through A's first Keep die
// against B's paid two-rifle volley. This client submits only the allocation.
class FSnapAllocateCheck final : public IAutomationLatentCommand
{
public:
    FSnapAllocateCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Scout allocation timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!Current(State))
        { return Finish(TEXT("Expected the current viewer, A at 1 CP, B at 0 CP and only the intended command.")); }
        if (Step == EStep::ResultA)
        {
            if (!NextChoice(State))
            { return Finish(TEXT("Expected A's new Shooting unit choice or Overwatch armour offer without allocation controls.")); }
            Test->AddInfo(FString::Printf(TEXT("Armour die %d allocated once to the Scout at (1, 39). A's next %s is unanswered."),
                Face, State.OverwatchArmour ? TEXT("armour offer") : TEXT("Shooting choice")));
            return Finish(nullptr);
        }

        if (!Exact(State.Phase, TEXT("battle / movement")) || !Exact(State.RequestType, TEXT("select_damage_allocation_model")) ||
            State.OverwatchArmour || State.Models.Num() != 10 || State.UnplacedModelCount != 4)
        { return Finish(TEXT("Expected the prepared Scout allocation during Movement.")); }
        if (Step == EStep::WaitB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.ScoutAllocation || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's die or allocation controls.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        FString Selected;
        if (!Inventory(State, Selected))
        { return Finish(TEXT("Expected the same five issued Scout choices at their displayed positions in every A view.")); }
        if (Step == EStep::OpenA)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Face = State.ScoutAllocation->Die;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the old allocation or sent a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, Request) || State.ProjectionRevision != Revision || State.ScoutAllocation->Die != Face)
        { return Finish(TEXT("Refresh or handoff changed A's allocation request, revision or die.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        // Selected is a copy from the returned A view. Dispatch clears the offer.
        Delivery = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with all allocation controls cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA, ResultA };

    bool Current(const FLiveCoreState& State) const
    {
        const bool bAfter = Step == EStep::ResultA;
        const auto& Points = State.PublicPoints;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? 1 : 0) || !Warhammer::LiveCore::CanInspect(State) ||
            State.bCanReconcile || State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, Step == EStep::WaitB ? PlayerB : PlayerA) ||
            State.RequestId.IsEmpty() || !Points || !Exact(Points->SessionId, Id) ||
            !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || Points->Revision != State.ProjectionRevision ||
            Points->ProjectionVersion != State.ProjectionVersion || Points->CommandA != 1 || Points->CommandB != 0 ||
            Points->VictoryA != 0 || Points->VictoryB != 0 || State.WeaponGroups || State.Shooting || State.Overwatch ||
            State.Counteroffensive || State.Melee || State.Deployment || State.AttackCount || State.AttackDice ||
            State.SaveRoll || State.WoundRoll || State.HitRoll)
        { return false; }
        if (bAfter && (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision <= Revision ||
            Requests.ReceiptRevision != State.ProjectionRevision || State.ProjectionVersion <= Delivery ||
            Exact(State.RequestId, Request))) { return false; }
        return State.bLastCommandHasOutcome == bAfter && State.bLastCommandAccepted == bAfter &&
            State.bLastCommandCommitted == bAfter && State.AcceptedActionCount == (bAfter ? 1 : 0);
    }

    bool Inventory(const FLiveCoreState& State, FString& Selected)
    {
        if (!State.ScoutAllocation || State.ScoutAllocation->Die < 1 || State.ScoutAllocation->Die > 6 ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 5) { return false; }
        // Match each label to the model with this issued ID, independent of option and board order.
        const FVector Positions[] = {
            {1.0, 39.0, 0.0}, {1.0, 40.8, 0.0}, {1.0, 42.6, 0.0}, {2.8, 39.0, 0.0}, {2.8, 40.8, 0.0}
        };
        TSet<FString> Seen;
        for (const FVector& Position : Positions)
        {
            const auto* Model = State.Models.FindByPredicate([&Position](const FLiveCoreModel& Item)
            {
                return Exact(Item.OwnerPlayerId, PlayerA) && Exact(Item.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")) &&
                    Item.PositionInches.Equals(Position, 1.e-6);
            });
            if (!Model || Model->Id.IsEmpty() || Seen.Contains(Model->Id)) { return false; }
            Seen.Add(Model->Id);
            const int32 Index = State.Options.IndexOfByPredicate([Model](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, Model->Id); });
            const FString Label = FString::Printf(TEXT("X %.2f   Y %.2f"), Position.X, Position.Y);
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label)) { return false; }
            const FString& OptionId = State.Options[Index].Id;
            if (Step == EStep::OpenA) { InitialIds.Add(Label, OptionId); }
            else if (!Exact(InitialIds.FindRef(Label), OptionId)) { return false; }
            if (Exact(Label, TEXT("X 1.00   Y 39.00"))) { Selected = OptionId; }
        }
        return !Selected.IsEmpty();
    }

    static bool NextChoice(const FLiveCoreState& State)
    {
        if (State.ScoutAllocation || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 2) { return false; }
        const auto IndexFor = [&State](const FString& OptionId)
        {
            return State.Options.IndexOfByPredicate([&OptionId](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, OptionId) && !Option.Label.IsEmpty(); });
        };
        if (Exact(State.RequestType, TEXT("select_shooting_unit")))
        {
            return Exact(State.Phase, TEXT("battle / shooting")) && !State.OverwatchArmour &&
                IndexFor(TEXT("army-alpha:scout-redeploy-unit")) != INDEX_NONE && IndexFor(TEXT("complete_shooting_phase")) != INDEX_NONE;
        }
        if (!Exact(State.Phase, TEXT("battle / movement")) || !Exact(State.RequestType, TEXT("use_stratagem")) ||
            !State.OverwatchArmour) { return false; }
        const auto& Offer = State.OverwatchArmour.GetValue();
        const int32 Keep = IndexFor(Offer.DeclineId);
        const int32 Reroll = IndexFor(Offer.RerollId);
        return Exact(Offer.RequestId, State.RequestId) && Offer.Revision == State.ProjectionRevision &&
            Exact(Offer.TargetId, TEXT("army-alpha:scout-redeploy-unit")) && Offer.Cost == 1 &&
            Offer.Die >= 1 && Offer.Die <= 6 && !Offer.DeclineId.IsEmpty() && !Offer.RerollId.IsEmpty() &&
            Keep != INDEX_NONE && Reroll != INDEX_NONE && Keep != Reroll &&
            Exact(State.FiniteOptionLabel(Keep), TEXT("Keep die")) &&
            Exact(State.FiniteOptionLabel(Reroll), TEXT("Command Re-roll (1 CP)"));
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.bLastCommandHasOutcome || State.AcceptedActionCount || Requests.Posts)
        { return Finish(TEXT("Handoff retained a private view or sent a command.")); }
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
    FString Request;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Face = 0;
    TMap<FString, FString> InitialIds;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapAllocate494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchAllocate494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapAllocate494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, AllocateGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapAllocateCheck(this, Id));
    return true;
}
#endif
