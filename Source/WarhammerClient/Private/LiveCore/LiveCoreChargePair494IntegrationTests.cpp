#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
class FChargePairCheck final : public IAutomationLatentCommand
{
public:
    FChargePairCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Charge pair check timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ReturnA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / charge")) ||
            State.RequestId.IsEmpty() || (State.Deployment && Step != EStep::ResultB) || State.ChargeRoll || State.Overwatch || State.Counteroffensive ||
            State.Models.Num() != 3 || State.UnplacedModelCount != 0 ||
            State.Shooting || State.Melee || !State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected a current Charge projection with 2 CP each and only the intended command.")); }
        if (Step != EStep::ResultB && (State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted || State.AcceptedActionCount != 0))
        { return Finish(TEXT("A command was recorded before submission or leaked across handoff.")); }
        if (Step == EStep::OpenA)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            VictoryA = State.PublicPoints->VictoryA;
            VictoryB = State.PublicPoints->VictoryB;
        }
        if (State.PublicPoints->VictoryA != VictoryA || State.PublicPoints->VictoryB != VictoryB)
        { return Finish(TEXT("Public victory points changed during Charge selection.")); }
        if (bAfter) { return Result(State, bA); }

        if (!Exact(State.RequestType, TEXT("select_charge_targets")))
        { return Finish(TEXT("Expected the prepared Charge target request.")); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.ChargeTarget || !State.Options.IsEmpty() ||
                !Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA)
            { return Finish(TEXT("A must wait on the same request without B's Charge details or choices.")); }
            return Handoff(State, PlayerB, Step == EStep::OpenA ? EStep::FirstB : EStep::ReturnB);
        }
        if (!PairChoices(State))
        { return Finish(TEXT("Expected B's Lord of Skulls, the roll, limit, both distances and four issued choices.")); }
        const auto& Offer = State.ChargeTarget.GetValue();
        if (Step == EStep::FirstB)
        {
            Original = Offer;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || State.ChargeTarget || Requests.Posts)
            { return Finish(TEXT("Refresh retained the Charge offer or submitted a command.")); }
            return false;
        }
        if (!Exact(Offer.GameId, Original.GameId) || !Exact(Offer.RequestId, Original.RequestId) ||
            Offer.Revision != Original.Revision || Offer.Roll != Original.Roll || Offer.Limit != Original.Limit ||
            Offer.Distance != Original.Distance || Offer.SecondDistance != Original.SecondDistance ||
            !Exact(Offer.OptionId, Original.OptionId) || !Exact(Offer.SecondOptionId, Original.SecondOptionId) ||
            !Exact(Offer.BothOptionId, Original.BothOptionId))
        { return Finish(TEXT("B's Charge target details or issued choices changed before submission.")); }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB) { return Finish(TEXT("Refresh did not deliver a fresh view.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        DeliveryB = State.ProjectionVersion;
        Step = EStep::ResultB;
        Session->SelectOfferedOption(Original.BothOptionId);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) || State.ChargeTarget ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with the old Charge choices cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReturnA, ReturnB, ResultB, ResultA };

    bool PairChoices(const FLiveCoreState& State) const
    {
        if (!State.ChargeTarget || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 4)
        { return false; }
        const auto& Offer = State.ChargeTarget.GetValue();
        // This disposable game has no modifiers and two distinct distances in Core's pair order.
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Offer.Viewer, PlayerB) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            !Exact(Offer.UnitId, TEXT("vehicles-b:khorne-lord-of-skulls")) ||
            !Exact(Offer.TargetId, TEXT("vehicles-a:kharn-the-betrayer")) ||
            !Exact(Offer.SecondTargetId, TEXT("vehicles-a:khorne-lord-of-skulls")) ||
            Offer.Roll < 4 || Offer.Roll > 12 || Offer.Limit != Offer.Roll ||
            !FMath::IsNearlyEqual(Offer.Distance, 3.96, 0.01) || !FMath::IsNearlyEqual(Offer.SecondDistance, 3.75, 0.01))
        { return false; }

        // Match each display label to Core's original label and ID, independent of option order.
        const auto Choice = [&State](const FString& OptionId, const FString& Issued, const TCHAR* Display)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, OptionId) && Exact(Option.Label, Issued); });
            return !OptionId.IsEmpty() && Index != INDEX_NONE && Exact(State.FiniteOptionLabel(Index), Display);
        };
        return Choice(Offer.OptionId, Offer.TargetId, TEXT("Target 1 only")) &&
            Choice(Offer.SecondOptionId, Offer.SecondTargetId, TEXT("Target 2 only")) &&
            Choice(Offer.BothOptionId, Offer.TargetId + TEXT(", ") + Offer.SecondTargetId, TEXT("Both targets")) &&
            Choice(TEXT("decline_charge_targets"), TEXT("Do not make a Charge move"), TEXT("Decline Charge Move"));
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        // The two-view history verifier checks the charge_move kind and both committed targets.
        // Compare request identities and visible revisions only within each player's own stream.
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId) ||
            !Exact(State.RequestType, TEXT("submit_movement_proposal")) ||
            Exact(State.RequestId, bA ? RequestA : Original.RequestId) ||
            State.ProjectionRevision <= (bA ? RevisionA : Original.Revision) || State.ChargeTarget || !State.Options.IsEmpty() ||
            State.DecisionPresentation != (bA ? Presentation::OtherActor : Presentation::Deployment))
        { return Finish(TEXT("Expected B's unanswered movement request without leftover target controls.")); }
        if (!bA)
        {
            if (!State.Deployment || !State.Deployment->IsChargeMove() || !State.Deployment->bTwoReachable ||
                !Exact(State.Deployment->ChargeTargetId, Original.TargetId) ||
                !Exact(State.Deployment->SecondChargeTargetId, Original.SecondTargetId) ||
                State.Deployment->ChargeLimitInches != Original.Limit)
            { return Finish(TEXT("Missing or changed pair in the unanswered Charge Move.")); }
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryB || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one HTTP 200 accepted and committed selection of both Charge targets.")); }
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        Test->AddInfo(TEXT("B selected both targets once. CP and VP stayed unchanged. The Charge Move is unanswered."));
        return Finish(nullptr);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.ChargeTarget || State.ChargeRoll || State.Deployment ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 || Requests.Posts != (Next == EStep::ResultA ? 1 : 0))
        { return Finish(TEXT("Handoff exposed the outgoing Charge view or changed the submission count.")); }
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
    FLiveCoreChargeTarget Original;
    FString RequestA;
    int64 RevisionA = -1;
    uint64 DeliveryB = 0;
    int32 VictoryA = INDEX_NONE, VictoryB = INDEX_NONE;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePair494RealTest,
    "Warhammer.LiveCore.Charge.ChargePair494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargePair494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ChargePairGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FChargePairCheck(this, Id));
    return true;
}
#endif
