#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreOvalMoveIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FDeploymentDraft;

// Open A's first Normal Move proposal. Leave both Shooting choices unanswered.
class FOvalMoveSessionCheck final : public IAutomationLatentCommand
{
public:
    FOvalMoveSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Draft.OnSessionChanged(Current);
                // The projection GET replaces the command's HTTP status.
                if (Step == EStep::ResultA && Receipt < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { Receipt = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Elliptical Normal Move timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::OpenB && Step != EStep::ResultB;
        const bool bMoved = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, bMoved ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
            !Exact(State.RequestType, bMoved ? TEXT("select_shooting_unit") : TEXT("submit_movement_proposal")) ||
            !State.PublicPoints || State.Shooting || State.Overwatch || State.RangerReaction)
        { return Finish(TEXT("Expected the current player's Movement proposal or subsequent Shooting selection.")); }
        if (Step != EStep::ResultA && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected local command outcome.")); }

        const auto* Mover = Forgefiend(State, bMoved ? 17.5 : 11.5);
        const auto* Other = LordOfSkulls(State);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !Mover || !Other)
        { return Finish(TEXT("Unexpected vehicle membership, support dimensions, position or facing.")); }

        // Compare aliases and revisions only within the issuing viewer's history.
        auto& Before = bA ? BeforeA : BeforeB;
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        { Before = {State.RequestId, State.ProjectionRevision, Mover->Id, Other->Id, Points}; }
        if (!Exact(Before.MoverId, Mover->Id) || !Exact(Before.OtherId, Other->Id) ||
            Points.CommandA != Before.Points.CommandA || Points.CommandB != Before.Points.CommandB ||
            Points.VictoryA != Before.Points.VictoryA || Points.VictoryB != Before.Points.VictoryB)
        { return Finish(TEXT("A vehicle identity or public balance changed.")); }
        if (!bA && (State.DecisionPresentation != Presentation::OtherActor || State.Deployment ||
            !State.Options.IsEmpty() || !DraftEmpty()))
        { return Finish(TEXT("B received A's decision controls or draft.")); }
        if (bMoved)
        {
            if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.RequestId) ||
                State.Deployment || !DraftEmpty())
            { return Finish(TEXT("Expected a new decision with the Normal Move draft cleared.")); }
            if (!bA) { return Finish(nullptr); }
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one HTTP 200 accepted and committed Normal Move.")); }
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
                !HasChoice(State, Mover->PlacedUnitId) || !HasChoice(State, TEXT("complete_shooting_phase")))
            { return Finish(TEXT("Expected A's moved vehicle and the option to complete Shooting.")); }
            return Handoff(TEXT("player-b"), EStep::ResultB);
        }
        if (!bA) { return Handoff(TEXT("player-a"), EStep::ReturnA); }
        if (!State.Options.IsEmpty() || State.DecisionPresentation != Presentation::Deployment || !State.Deployment ||
            !DraftEmpty() || !MatchesMover(State, *Mover))
        { return Finish(TEXT("Expected A's direct Normal Move editor bound to the projected vehicle.")); }

        const auto& Offer = State.Deployment.GetValue();
        if (Step == EStep::OpenA)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("Could not review A's destination before refresh.")); }
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty() || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Refresh retained a stale review or enabled handoff.")); }
            return false;
        }
        if (!Offer.Matches(Original) || !Review(Offer))
        { return Finish(TEXT("A's original proposal did not survive refresh or handoff.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery)
            { return Finish(TEXT("Refresh did not deliver a new projection.")); }
            return Handoff(TEXT("player-b"), EStep::OpenB);
        }

        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
            Draft.Rows.Num() != 1 || !Exact(Draft.Rows[0].ModelId, Mover->Id) ||
            !Exact(Draft.Rows[0].X, TEXT("17.5")) || !Exact(Draft.Rows[0].Y, TEXT("58")) ||
            !Exact(Draft.Rows[0].Facing, TEXT("0")) || !Draft.Rows[0].Waypoints.IsEmpty() ||
            !Draft.Review(Offer, Draft.Rows) || !Reviewed(Offer) || State.bBusy || State.AcceptedActionCount != 0 ||
            !Offer.Matches(Original) || !Forgefiend(State, 11.5))
        { return Finish(TEXT("Edit and review must retain the inputs and leave the original vehicle in place.")); }

        // Dispatch invalidates the offer synchronously. Submit only the final review.
        const auto ReviewedOffer = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(ReviewedOffer, Poses) || !State.bBusy || !Cleared(State) ||
            Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Could not dispatch the reviewed Normal Move and clear its controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, ResultA, ResultB };
    struct FBefore
    {
        FString RequestId;
        int64 Revision = -1;
        FString MoverId;
        FString OtherId;
        FLiveCorePublicPoints Points;
    };

    static bool Exact(const FString& Left, const FString& Right) { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    static const FLiveCoreModel* Forgefiend(const FLiveCoreState& State, double X)
    {
        return State.Models.FindByPredicate([X](const FLiveCoreModel& Model)
        {
            return Exact(Model.Id, TEXT("vehicles-a:forgefiend-1:000002638:forgefiend:001")) &&
                Exact(Model.OwnerPlayerId, TEXT("player-a")) && Exact(Model.PlacedUnitId, TEXT("vehicles-a:forgefiend-1")) &&
                Model.PositionInches == FVector(X, 58.0, 0.0) && Model.FacingDegrees == 0.0 &&
                Model.RadiusInches == 0.0 && !Model.Rectangle && Model.Ellipse &&
                FMath::IsNearlyEqual(Model.Ellipse->LengthInches, 120.0 / 25.4, 1.e-12) &&
                FMath::IsNearlyEqual(Model.Ellipse->WidthInches, 92.0 / 25.4, 1.e-12) &&
                Model.Ellipse->RotationDegrees == 0.0;
        });
    }

    static const FLiveCoreModel* LordOfSkulls(const FLiveCoreState& State)
    {
        return State.Models.FindByPredicate([](const FLiveCoreModel& Model)
        {
            return Exact(Model.Id, TEXT("vehicles-b:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001")) &&
                Exact(Model.OwnerPlayerId, TEXT("player-b")) &&
                Exact(Model.PlacedUnitId, TEXT("vehicles-b:khorne-lord-of-skulls")) &&
                Model.PositionInches.Equals(FVector(40.0, 57.4, 0.0), 1.e-12) && Model.FacingDegrees == 180.0 &&
                Model.RadiusInches == 0.0 && !Model.Ellipse && Model.Rectangle &&
                Model.Rectangle->LengthInches == 7.5 && Model.Rectangle->WidthInches == 5.0 &&
                Model.Rectangle->RotationDegrees == 0.0;
        });
    }

    static bool MatchesMover(const FLiveCoreState& State, const FLiveCoreModel& Mover)
    {
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsEllipticalNormalMove() || !Offer.IsNormalMove() || !Offer.IsPathMove() ||
            Offer.SupportsWaypoints() || Offer.AllowsStay() || !Offer.HasPlacementContext() ||
            !Exact(Offer.ProposalKind(), TEXT("normal_move")) || !Exact(Offer.MovementMode(), TEXT("normal")) ||
            !Exact(Offer.SessionId, State.SessionId) || !Exact(Offer.PlayerId, State.ViewerPlayerId) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            !Exact(Offer.SessionId, TEXT("session-") + Offer.GameId) || !Exact(Offer.ArmyId, TEXT("vehicles-a")) ||
            !Exact(Offer.UnitId, Mover.PlacedUnitId) || Offer.ProposalDigest.IsEmpty() || Offer.Members.Num() != 1)
        { return false; }
        const auto& Member = Offer.Members[0];
        return Exact(Member.ModelId, Mover.Id) && Member.Ellipse == Mover.Ellipse && Member.HasSupport() &&
            !Member.PlacedPoseDigest.IsEmpty() &&
            FVector(Member.StartInches, 0.0) == Mover.PositionInches && Member.StartFacingDegrees == Mover.FacingDegrees;
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        return Draft.Review(Offer, {{Offer.Members[0].ModelId, TEXT("17.5"), TEXT("58"), TEXT("0")}}) && Reviewed(Offer);
    }

    bool Reviewed(const FLiveCoreDeploymentRequest& Offer) const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer && Draft.Offer->Matches(Offer) &&
            Draft.Poses.Num() == 1 && Exact(Draft.Poses[0].ModelId, Offer.Members[0].ModelId) &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(17.5, 58), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 0.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    static bool HasChoice(const FLiveCoreState& State, const FString& Choice)
    {
        return State.Options.ContainsByPredicate([&](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Choice); });
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment &&
            !State.Shooting && !State.PublicPoints && !State.Overwatch && !State.RangerReaction;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not begin private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Exact(Curtain.HandoffTargetPlayerId, Target) || !Cleared(Curtain) ||
            !DraftEmpty() || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty() ||
            Curtain.bLastCommandHasOutcome || Curtain.AcceptedActionCount || Warhammer::LiveCore::CanInspect(Curtain))
        { return Finish(TEXT("Former viewer data survived the private handoff.")); }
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
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 Delivery = 0;
    int32 Receipt = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalMoveRealTest,
    "Warhammer.LiveCore.Movement.OvalMoveSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOvalMoveRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4OVALMV_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4ovalmv-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Forgefiend Normal Move on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreOvalMoveIntegration::FOvalMoveSessionCheck(this, Id));
    return true;
}
#endif
