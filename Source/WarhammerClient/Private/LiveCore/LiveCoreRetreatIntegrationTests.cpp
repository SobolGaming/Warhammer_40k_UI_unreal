#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreRetreatIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;
using Presentation = ELiveCoreDecisionPresentation;

// Start at A's round-two action choice. Leave the decision after the move untouched.
class FRetreatSessionCheck final : public IAutomationLatentCommand
{
public:
    FRetreatSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInEscape)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bEscape(bInEscape) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Draft.OnSessionChanged(Current);
                // Record the POST status before the automatic projection GET replaces it.
                if ((Step == EStep::Offer || Step == EStep::MovedA) && ReceiptStatus < 0 &&
                    Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 300.0)
        { return Finish(TEXT("Fall Back timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bViewerB = Step == EStep::MovedB;
        if (State.bUnknown || State.bCanReconcile || !Warhammer::LiveCore::CanInspect(State) ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bViewerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
            State.RequestId.IsEmpty() || State.RequestType.IsEmpty() || !DraftEmpty())
        { return Finish(TEXT("Expected a verified player decision without an earlier review.")); }

        const bool bMoved = Step == EStep::MovedA || bViewerB;
        const auto* A = Vehicle(State, TEXT("player-a"), bMoved ? 19.5 : 21.5, 0.0);
        const auto* B = Vehicle(State, TEXT("player-b"), 29.25, 180.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !A || !B ||
            A->Id.Equals(B->Id, ESearchCase::CaseSensitive) || (!bMoved && A->Wounds->Remaining <= 12) || B->Wounds->Remaining <= 12)
        { return Finish(TEXT("Expected two surviving vehicles at the current poses and both above half strength before moving.")); }
        if (Step == EStep::Select)
        {
            ModelA = A->Id;
            ModelB = B->Id;
            RemainingA = A->Wounds->Remaining;
            RemainingB = B->Wounds->Remaining;
        }
        // Let the independent history verifier check the actual hazard and damage
        // against the updated board. A second player must see the same remaining wounds.
        if (Step == EStep::MovedA && bEscape)
        {
            if (A->Wounds->Remaining > RemainingA) { return Finish(TEXT("Unexpected healing during escape.")); }
            RemainingA = A->Wounds->Remaining;
        }
        // Compare vehicle IDs within A's view only. Both views expose poses and wounds.
        if ((!bViewerB && (!A->Id.Equals(ModelA, ESearchCase::CaseSensitive) ||
            !B->Id.Equals(ModelB, ESearchCase::CaseSensitive))) ||
            A->Wounds->Remaining != RemainingA || B->Wounds->Remaining != RemainingB)
        { return Finish(TEXT("Unexpected vehicle identity or wounds during Fall Back.")); }

        if (Step == EStep::Select || bViewerB)
        {
            if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
            { return Finish(TEXT("A fresh viewer retained a previous command.")); }
        }
        else if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != (bMoved ? 2 : 1) ||
            State.ProjectionRevision <= ActionRevision || State.RequestId.Equals(ActionRequest, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a committed HTTP 200 and a new request after each confirmation.")); }

        if (bMoved) { return CheckResult(State, bViewerB, *B); }
        if (!State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected A's Movement phase.")); }
        if (Step == EStep::Select) { return SelectAction(State); }
        if (!HasRetreat(State, *A))
        { return Finish(TEXT("Expected A's ordinary ground Fall Back proposal with the current start.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (Step == EStep::Offer)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer, TEXT("20.5"), 20.5)) { return Finish(TEXT("Could not review the direct retreat.")); }
            Draft.Edit();
            if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer.IsSet() || !Draft.Poses.IsEmpty() ||
                Draft.Rows.Num() != 1 || Draft.Rows[0].X != TEXT("20.5") || Draft.Rows[0].Y != TEXT("57.46") ||
                Draft.Rows[0].Facing != TEXT("0") || !Draft.Rows[0].Waypoints.IsEmpty() || !Review(Offer, TEXT("19.5"), 19.5))
            { return Finish(TEXT("Edit failed to preserve the fields and allow a changed destination.")); }

            Draft = FDeploymentDraft();
            if (!DraftEmpty() || State.bBusy || State.AcceptedActionCount != 1 || State.ProjectionVersion != Delivery ||
                !Offer.Matches(Original) || !Review(Offer, TEXT("20.5"), 20.5))
            { return Finish(TEXT("Local cancellation disrupted A's offer.")); }
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty())
            { return Finish(TEXT("Refresh retained a stale retreat review or controls.")); }
            return false;
        }

        // Even an unchanged proposal needs a new review. The stale destination was 20.5.
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Original.Revision ||
            !Offer.Matches(Original) || !Review(Offer, TEXT("19.5"), 19.5))
        { return Finish(TEXT("Expected a fresh review on the unchanged retreat proposal.")); }
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        ReceiptStatus = -1;
        Step = EStep::MovedA;
        if (!Session->SubmitDeployment(Reviewed, Poses, Choice) || !State.bBusy || !Cleared(State) ||
            Draft.Stage != FDeploymentDraft::EStage::Submitted || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Retreat dispatch failed or retained live controls.")); }
        return false;
    }

private:
    enum class EStep { Select, Offer, Refreshed, MovedA, MovedB };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing && Model.Wounds.IsSet() && Model.Wounds->Starting == 24 &&
                Model.Wounds->Remaining > 0 && Model.Wounds->Remaining <= 24;
        });
    }

    bool SelectAction(const FLiveCoreState& State)
    {
        auto Option = [&State](const TCHAR* Name)
        {
            return State.Options.FindByPredicate([Name](const FLiveCoreOption& Item)
            { return Item.Id.Equals(Name, ESearchCase::CaseSensitive); });
        };
        const auto* Retreat = Option(TEXT("fall_back:ordered_retreat"));
        const auto* Escape = Option(TEXT("fall_back:desperate_escape"));
        const auto* Stationary = Option(TEXT("remain_stationary"));
        if (!State.RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment.IsSet() ||
            State.Options.Num() != 3 || !Retreat || !Retreat->bAvailable ||
            !Retreat->Label.Equals(TEXT("Fall Back - Ordered Retreat"), ESearchCase::CaseSensitive) ||
            !Escape || !Escape->bAvailable || !Escape->OffersDesperateEscape() ||
            !Escape->Label.Equals(TEXT("Fall Back - Desperate Escape"), ESearchCase::CaseSensitive) ||
             !Stationary || !Stationary->bAvailable)
        { return Finish(TEXT("Expected both Fall Back actions and Remain Stationary.")); }
        ActionRequest = State.RequestId;
        ActionRevision = State.ProjectionRevision;
        const FString IssuedId = bEscape ? Escape->Id : Retreat->Id;
        Step = EStep::Offer;
        Session->SelectOfferedOption(IssuedId);
        if (!State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Movement action dispatch failed or retained live controls.")); }
        return false;
    }

    bool HasRetreat(const FLiveCoreState& State, const FLiveCoreModel& A) const
    {
        if (!State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::Deployment || !State.Deployment.IsSet() ||
            !State.Options.IsEmpty()) { return false; }
        const auto& Offer = State.Deployment.GetValue();
        if (!(bEscape ? Offer.IsDesperateEscape() : Offer.IsOrderedRetreat()) || !Offer.IsPathMove() || !Offer.RequiresSingleMover() ||
            Offer.AllowsStay() || Offer.SupportsWaypoints() || Offer.IsTargetedMove() ||
            !Offer.HasPlacementContext() || Offer.Members.Num() != 1 || Offer.RetreatBoardDigest.IsEmpty() ||
            FCString::Strcmp(Offer.ProposalKind(), TEXT("fall_back")) != 0 ||
            FCString::Strcmp(Offer.MovementMode(), TEXT("fall_back")) != 0 ||
            !Offer.FallBackMode.Equals(bEscape ? TEXT("desperate_escape") : TEXT("ordered_retreat"), ESearchCase::CaseSensitive) ||
            !Offer.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Offer.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            !Offer.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive)) { return false; }
        const auto& Member = Offer.Members[0];
        return Member.ModelId.Equals(A.Id, ESearchCase::CaseSensitive) && Member.Rectangle == A.Rectangle &&
            FVector(Member.StartInches, 0.0) == A.PositionInches && Member.StartFacingDegrees == A.FacingDegrees;
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer, const TCHAR* X, double ExpectedX)
    {
        const auto& Mover = Offer.Members[0].ModelId;
        return Draft.Review(Offer, {{Mover, X, TEXT("57.46"), TEXT("0")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Error.IsEmpty() &&
            Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
            Draft.Poses.Num() == 1 && Draft.Poses[0].ModelId.Equals(Mover, ESearchCase::CaseSensitive) &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(ExpectedX, 57.46), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 0.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
            !Draft.Offer.IsSet() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && Draft.Error.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment.IsSet() &&
            !State.Shooting && !State.Melee && !State.Overwatch;
    }

    bool CheckResult(const FLiveCoreState& State, bool bViewerB, const FLiveCoreModel& B)
    {
        const bool bWaiting = State.DecisionPresentation == Presentation::OtherActor;
        if (!State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.Deployment.IsSet() || State.Overwatch || State.Shooting || State.Melee ||
            (!bViewerB && (!bWaiting || !State.Options.IsEmpty())) ||
            (bViewerB && (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
             !State.Options[0].bAvailable || !State.Options[0].OfferedUnit.IsSet() ||
             State.Options[0].OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield ||
             State.Options[0].OfferedUnit->ModelIds.Num() != 1 ||
             !State.Options[0].OfferedUnit->ModelIds[0].Equals(B.Id, ESearchCase::CaseSensitive))))
        { return Finish(TEXT("A must wait while B chooses the sole battlefield vehicle.")); }
        if (bViewerB)
        {
            if (bWaiting == bWaitingA || !State.RequestType.Equals(NextType, ESearchCase::CaseSensitive) ||
                !State.Phase.Equals(NextPhase, ESearchCase::CaseSensitive))
            { return Finish(TEXT("The player views disagree on the new phase, decision or acting player.")); }
            return Finish(nullptr);
        }
        if (State.ProjectionRevision <= Original.Revision || State.RequestId.Equals(Original.RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's movement request did not advance after confirmation.")); }
        NextType = State.RequestType;
        NextPhase = State.Phase;
        bWaitingA = bWaiting;
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) || !DraftEmpty() ||
            !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount != 0)
        { return Finish(TEXT("A's display survived the private handoff.")); }
        Step = EStep::MovedB;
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
    const bool bEscape;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Select;
    FDeploymentDraft Draft;
    FLiveCoreDeploymentRequest Original;
    FString ModelA, ModelB, ActionRequest, NextType, NextPhase;
    int32 RemainingA = 0, RemainingB = 0;
    int64 ActionRevision = -1;
    uint64 Delivery = 0;
    int32 ReceiptStatus = -1;
    bool bWaitingA = false;
};

bool IsDisposable(const FString& Id)
{
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    return Id.StartsWith(Prefix, ESearchCase::CaseSensitive) && Id.Len() == Prefix.Len() + 32 &&
        FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) &&
        Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRetreatRealTest,
    "Warhammer.LiveCore.Movement.RetreatSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRetreatRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RETREAT_DISPOSABLE_SESSION"));
    if (!LiveCoreRetreatIntegration::IsDisposable(Id))
    { AddError(TEXT("Prepare a disposable Ordered Retreat game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRetreatIntegration::FRetreatSessionCheck(this, Id, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEscapeRealTest,
    "Warhammer.LiveCore.Movement.EscapeSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreEscapeRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4ESCAPE_DISPOSABLE_SESSION"));
    if (!LiveCoreRetreatIntegration::IsDisposable(Id))
    { AddError(TEXT("Prepare a disposable Desperate Escape game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRetreatIntegration::FRetreatSessionCheck(this, Id, true));
    return true;
}
#endif
