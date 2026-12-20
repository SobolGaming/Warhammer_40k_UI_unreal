#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"

namespace LiveCoreSnap494Integration
{
// Each test consumes its own prepared game. Record B's waiting view before A
// acts so each viewer's model changes and visible revisions have a local baseline.
class FReserveArrivalCheck final : public IAutomationLatentCommand
{
    using Choice = ELiveCorePlacementChoice;
    using FDraft = Warhammer::LiveCore::FDeploymentDraft;
    enum class EStep { OpenB, ReviewA, ResultA, ResultB };
    struct FBefore
    {
        TArray<FLiveCoreModel> Scouts;
        FString RequestId;
        int64 Revision = -1;
    };
    static constexpr const TCHAR* ScoutUnit = TEXT("army-alpha:scout-redeploy-unit");

public:
    FReserveArrivalCheck(FAutomationTestBase* InTest, FString InId, Choice InMethod)
        : Test(InTest), Id(MoveTemp(InId)), Method(InMethod), Started(FPlatformTime::Seconds())
    {
        if (Method == Choice::Offered)
        {
            Targets.Emplace(2, 58);
            Targets.Emplace(4, 58);
        }
    }

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Draft.OnSessionChanged(Session->GetState());
                Requests.CaptureReceipt(Session->GetState());
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Reserve arrival timed out. Discard the disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::ReviewA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / movement")) ||
            State.RequestId.IsEmpty() || Exact(State.RequestId, TEXT("hidden-request")) || !Blank() ||
            Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return Finish(TEXT("Expected the current player's Movement projection and only the scheduled requests.")); }
        if (Step != EStep::ResultA && (State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted || State.AcceptedActionCount || !State.LastOutcomeCode.IsEmpty()))
        { return Finish(TEXT("A fresh player view must have no prior command result.")); }

        auto& Before = bA ? BeforeA : BeforeB;
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.RequestType, TEXT("submit_placement_proposal")) || !State.Options.IsEmpty() ||
            State.Models.Num() != 5 || State.UnplacedModelCount != Targets.Num() + 6 ||
            State.Models.ContainsByPredicate([](const FLiveCoreModel& Row)
            { return Row.Id.IsEmpty() || !Exact(Row.OwnerPlayerId, PlayerA) || !Exact(Row.PlacedUnitId, ScoutUnit); }))
        { return Finish(TEXT("Expected five placed Scouts, the arriving group and six other unplaced models.")); }
        Before = {State.Models, State.RequestId, State.ProjectionRevision};
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment)
            { return Finish(TEXT("B must wait without A's placement controls.")); }
            return Handoff(State, PlayerA, EStep::ReviewA);
        }
        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment ||
            !Review(State, *State.Deployment) || Requests.Posts)
        { return Finish(TEXT("Expected A's current arrival method and all reviewed poses before any POST.")); }

        // Copy the frozen review as the HUD does. Dispatch invalidates the draft synchronously.
        Reviewed = *Draft.Offer;
        Poses = Draft.Poses;
        const Choice Selected = Draft.PlacementChoice();
        Draft.Stage = FDraft::EStage::Submitted;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(Reviewed, Poses, Selected) || !State.bBusy || !ClearedOffer(State) ||
            State.Deployment || !Blank() || Session->CanBeginPlayerHandoff() || Session->CanRefresh() ||
            Requests.Posts != 1 || Requests.bUnexpected)
        { return Finish(TEXT("Expected one placement POST with the draft retired and further controls locked.")); }
        return false;
    }

private:
    bool Blank() const
    {
        return Draft.Stage == FDraft::EStage::Editing && !Draft.Offer && Draft.PlacementChoice() == Choice::Offered &&
            Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && Draft.Error.IsEmpty();
    }

    bool Review(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer)
    {
        using Warhammer::LiveCore::FDeploymentRow;
        const bool bChooseMethod = Method != Choice::Offered;
        if (!Offer.ArrivalMethods || Offer.ArrivalMethods->ProjectionVersion != State.ProjectionVersion ||
            Offer.ArrivalMethods->BoardDigest.IsEmpty() || !Offer.IsStrategicReserves() ||
            Offer.RequiresArrivalChoice() != bChooseMethod || !Offer.AcceptsArrivalChoice(Method) ||
            Offer.AllowsArrivalMethod(Choice::DeepStrike) != bChooseMethod ||
            Offer.AllowsArrivalMethod(Choice::StrategicReserves) != bChooseMethod ||
            !Offer.HasPlacementContext() || Offer.Members.Num() != Targets.Num() ||
            !Exact(Offer.UnitId, TEXT("army-alpha:strategic-reserve-unit")) || !Exact(Offer.PlayerId, PlayerA) ||
            !Exact(Offer.RequestId, State.RequestId) || !Exact(Offer.SessionId, Id) ||
            Offer.Revision != State.ProjectionRevision || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) ||
            (bChooseMethod && !Draft.SelectArrivalMethod(Offer, Method)) ||
            Draft.PlacementChoice() != Method || !Draft.Rows.IsEmpty() || !Draft.Poses.IsEmpty()) { return false; }
        TArray<FDeploymentRow> Rows;
        for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
        {
            const auto& Member = Offer.Members[Index];
            if (!Member.HasSupport() || Member.Rectangle || Member.Ellipse ||
                !Member.PlacedPoseDigest.IsEmpty() || FindModel(State, Member.ModelId)) { return false; }
            Rows.Add(FDeploymentRow{Member.ModelId, FString::SanitizeFloat(Targets[Index].X),
                FString::SanitizeFloat(Targets[Index].Y), TEXT("0")});
        }
        if (!Draft.Review(Offer, MoveTemp(Rows)) || Draft.Stage != FDraft::EStage::Review || !Draft.Offer ||
            !Draft.Offer->Matches(Offer) || Draft.Offer->ArrivalMethods != Offer.ArrivalMethods ||
            Draft.PlacementChoice() != Method || Draft.Poses.Num() != Offer.Members.Num()) { return false; }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            if (!Exact(Pose.ModelId, Offer.Members[Index].ModelId) || Pose.PositionInches != Targets[Index] ||
                Pose.FacingDegrees != 0 || !Pose.Waypoints.IsEmpty()) { return false; }
        }
        return true;
    }

    static const FLiveCoreModel* FindModel(const FLiveCoreState& State, const FString& ModelId)
    {
        return State.Models.FindByPredicate([&](const FLiveCoreModel& Row) { return Exact(Row.Id, ModelId); });
    }

    // The session displays only placed rows. The Python verifier compares all
    // eleven non-arriving rows, including the six models still in reserve.
    bool BoardMatches(const FLiveCoreState& State, const FBefore& Before) const
    {
        if (State.Models.Num() != Before.Scouts.Num() + Targets.Num() || State.UnplacedModelCount != 6) { return false; }
        for (const auto& Scout : Before.Scouts)
        {
            const auto* Row = FindModel(State, Scout.Id);
            if (!Row || !Exact(Row->OwnerPlayerId, Scout.OwnerPlayerId) || !Exact(Row->PlacedUnitId, Scout.PlacedUnitId) ||
                Row->PositionInches != Scout.PositionInches || Row->FacingDegrees != Scout.FacingDegrees ||
                Row->RadiusInches != Scout.RadiusInches || Row->Rectangle != Scout.Rectangle || Row->Ellipse != Scout.Ellipse ||
                Row->Wounds.IsSet() != Scout.Wounds.IsSet() || (Row->Wounds &&
                (Row->Wounds->Remaining != Scout.Wounds->Remaining || Row->Wounds->Starting != Scout.Wounds->Starting)))
            { return false; }
        }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto* Row = FindModel(State, Pose.ModelId);
            if (!Row || !Exact(Row->OwnerPlayerId, PlayerA) || !Exact(Row->PlacedUnitId, Reviewed.UnitId) ||
                Row->Rectangle || Row->Ellipse || Row->RadiusInches != Reviewed.Members[Index].RadiusInches ||
                Row->PositionInches != FVector(Pose.PositionInches, 0) || Row->FacingDegrees != Pose.FacingDegrees)
            { return false; }
        }
        return true;
    }

    static bool NextDecision(const FLiveCoreState& State, bool bA)
    {
        if (State.Deployment || !Exact(State.RequestType, TEXT("select_movement_unit"))) { return false; }
        if (!bA) { return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty(); }
        const auto Available = [&State](const TCHAR* Unit)
        {
            return State.Options.ContainsByPredicate([Unit](const FLiveCoreOption& Option)
            { return Option.bAvailable && Exact(Option.Id, Unit); });
        };
        return State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            Available(ScoutUnit) && Available(TEXT("army-alpha:deep-strike-unit"));
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (bA && (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
            State.ProjectionVersion <= Reviewed.ArrivalMethods->ProjectionVersion || !State.bLastCommandHasOutcome ||
            !State.bLastCommandAccepted || !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
            !Exact(State.LastOutcomeCode, TEXT("command_committed"))))
        { return Finish(TEXT("Expected one HTTP 200 committed arrival and the matching refreshed A projection.")); }
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Reviewed.GameId) ||
            State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.RequestId) || !NextDecision(State, bA))
        { return Finish(TEXT("Expected the next unanswered Movement unit choice for A and no placement controls.")); }
        if (!BoardMatches(State, Before))
        { return Finish(TEXT("Expected all reviewed arrivals, five unchanged Scouts and six unplaced models.")); }
        if (bA) { return Handoff(State, PlayerB, EStep::ResultB); }
        Test->AddInfo(TEXT("One committed placement POST. Both viewers see all reviewed poses and unchanged Scouts."));
        return Finish(nullptr);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.Deployment || State.UnplacedModelCount ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount || !Blank() ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("The handoff must clear the outgoing player's board, draft, controls and receipt.")); }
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
    Choice Method;
    double Started;
    TArray<FVector2D> Targets = {{2, 56}, {4, 56}, {6, 56}};
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenB;
    FBefore BeforeA, BeforeB;
    FDraft Draft;
    FLiveCoreDeploymentRequest Reviewed;
    TArray<FLiveCoreDeploymentPose> Poses;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveDeep494RealTest,
    "Warhammer.LiveCore.Movement.ReserveDeep494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReserveDeep494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ReserveDeepGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FReserveArrivalCheck(this, Id, ELiveCorePlacementChoice::DeepStrike));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveStrategic494RealTest,
    "Warhammer.LiveCore.Movement.ReserveStrategic494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReserveStrategic494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ReserveStrategicGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FReserveArrivalCheck(this, Id, ELiveCorePlacementChoice::StrategicReserves));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveSquad494RealTest,
    "Warhammer.LiveCore.Movement.ReserveSquad494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReserveSquad494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ReserveSquadGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FReserveArrivalCheck(this, Id, ELiveCorePlacementChoice::Offered));
    return true;
}
#endif
