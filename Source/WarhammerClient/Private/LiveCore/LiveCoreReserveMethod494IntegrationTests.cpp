#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"

namespace LiveCoreSnap494Integration
{
// prepare_p4_reserve_method494.py ends at A's unanswered Ingress placement.
// Exercise local review only. The observer also catches unsuccessful dispatches.
class FReserveMethodCheck final : public IAutomationLatentCommand
{
public:
    FReserveMethodCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Draft.OnSessionChanged(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Reserve method inspection timed out.")); }
        if (Requests.bUnexpected || Requests.Posts)
        { return Finish(TEXT("Only player metadata and projection reads are permitted.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!Current(State) || !Blank())
        { return Finish(TEXT("Expected a fresh Movement view with a blank draft and no command outcome.")); }
        if (Step == EStep::WaitB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment)
            { return Finish(TEXT("B must wait without A's placement controls.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment)
        { return Finish(TEXT("A's reserve placement is unavailable.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.ArrivalMethods || Offer.ArrivalMethods->ProjectionVersion != State.ProjectionVersion ||
            !Offer.AllowsArrivalMethod(Choice::DeepStrike) || !Offer.AllowsArrivalMethod(Choice::StrategicReserves) ||
            !Offer.HasPlacementContext() || Offer.Members.Num() != 3 ||
            !Exact(Offer.UnitId, TEXT("army-alpha:strategic-reserve-unit")) || !Exact(Offer.PlayerId, PlayerA) ||
            !Exact(Offer.RequestId, State.RequestId) || !Exact(Offer.SessionId, Id) || Offer.Revision != State.ProjectionRevision ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId))
        { return Finish(TEXT("Expected both issued arrival methods for A's three Strategic Reserves models.")); }
        if (Step == EStep::OpenA)
        {
            Original = Offer;
            if (!ReviewDeepStrike(Offer))
            { return Finish(TEXT("Deep Strike must review the three entered poses in request order.")); }
            Draft.Edit();
            if (Draft.Rows.Num() != 3 || !Draft.SelectArrivalMethod(Offer, Choice::StrategicReserves) ||
                Draft.PlacementChoice() != Choice::StrategicReserves || !Draft.Offer ||
                Draft.Offer->ArrivalMethods != Offer.ArrivalMethods || !EmptyFields())
            { return Finish(TEXT("Switching to Strategic Reserves must clear all Deep Strike fields.")); }
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || State.Deployment || !Blank() || Requests.Posts)
            { return Finish(TEXT("Refresh must retire both the selection and the offer without submitting.")); }
            return false;
        }

        // A handoff resets the delivery counter. Compare A's request, revision,
        // board and members across reads, and require a new binding each time.
        if (!Offer.Matches(Original) || Offer.ArrivalMethods == Original.ArrivalMethods)
        { return Finish(TEXT("A's pending placement changed or an old editor binding survived.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Original.ArrivalMethods->ProjectionVersion || !ReviewDeepStrike(Offer))
            { return Finish(TEXT("Expected a new A projection supporting a fresh local review.")); }
            Original = Offer;
            return Handoff(State, PlayerB, EStep::WaitB);
        }
        Test->AddInfo(TEXT("A's three-model placement remains unanswered after refresh and both handoffs. Zero POSTs."));
        return Finish(nullptr);
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA };
    using Choice = ELiveCorePlacementChoice;
    using FDraft = Warhammer::LiveCore::FDeploymentDraft;

    bool Current(const FLiveCoreState& State) const
    {
        return Warhammer::LiveCore::CanInspect(State) && !State.bCanReconcile && State.LastHttpStatus == 200 &&
            State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() && Exact(State.SessionId, Id) &&
            Exact(State.ViewerPlayerId, Step == EStep::WaitB ? PlayerB : PlayerA) &&
            (Step == EStep::OpenA || FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId)) &&
            Exact(State.Phase, TEXT("battle / movement")) && Exact(State.RequestType, TEXT("submit_placement_proposal")) &&
            !State.RequestId.IsEmpty() && !Exact(State.RequestId, TEXT("hidden-request")) && State.Options.IsEmpty() &&
            State.Models.Num() == 5 && State.UnplacedModelCount == 9 && !State.bLastCommandHasOutcome &&
            !State.bLastCommandAccepted && !State.bLastCommandCommitted && State.AcceptedActionCount == 0;
    }

    bool EmptyFields() const
    {
        return Draft.Stage == FDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            Draft.Poses.IsEmpty() && Draft.Error.IsEmpty();
    }

    bool Blank() const
    {
        return EmptyFields() && !Draft.Offer && Draft.PlacementChoice() == Choice::Offered;
    }

    bool ReviewDeepStrike(const FLiveCoreDeploymentRequest& Offer)
    {
        using Warhammer::LiveCore::FDeploymentRow;
        if (!Draft.SelectArrivalMethod(Offer, Choice::DeepStrike) || !EmptyFields()) { return false; }
        TArray<FDeploymentRow> Rows;
        for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
        {
            Rows.Add(FDeploymentRow{Offer.Members[Index].ModelId, FString::FromInt(2 + 2 * Index), TEXT("56"), TEXT("45.5")});
        }
        if (!Draft.Review(Offer, MoveTemp(Rows)) || Draft.Stage != FDraft::EStage::Review ||
            Draft.PlacementChoice() != Choice::DeepStrike || Draft.Poses.Num() != 3) { return false; }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            if (!Exact(Pose.ModelId, Offer.Members[Index].ModelId) ||
                Pose.PositionInches != FVector2D(2 + 2 * Index, 56) || Pose.FacingDegrees != 45.5) { return false; }
        }
        return true;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.Deployment || !Blank() || Requests.Posts)
        { return Finish(TEXT("Handoff must hide the offer and clear all local placement data without submitting.")); }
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
    FLiveCoreDeploymentRequest Original;
    FDraft Draft;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveMethod494RealTest,
    "Warhammer.LiveCore.Movement.ReserveMethod494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReserveMethod494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ReserveMethodGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FReserveMethodCheck(this, Id));
    return true;
}
#endif
