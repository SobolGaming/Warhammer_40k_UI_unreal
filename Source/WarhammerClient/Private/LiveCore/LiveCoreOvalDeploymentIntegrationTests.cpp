#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreOvalDeploymentIntegration
{
using Warhammer::LiveCore::CanInspect;
using Warhammer::LiveCore::FDeploymentDraft;
using EPresentation = ELiveCoreDecisionPresentation;

// prepare_p4_oval_deploy.py stops at B's first placement and independently
// checks both players' histories after this one explicit command.
class FOvalDeploymentCheck final : public IAutomationLatentCommand
{
public:
    FOvalDeploymentCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                Draft.OnSessionChanged(State);
                // Save the POST status before the projection GET replaces it.
                if (Step == EStep::PlacedB && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Oval deployment timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ResultA;
        if (!CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.RequestId.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("setup / deploy_armies"), ESearchCase::CaseSensitive) || !DraftEmpty())
        { return Finish(TEXT("Expected a clean player projection during deployment.")); }
        if (Step != EStep::PlacedB && (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected command outcome for this viewer.")); }
        if (Step == EStep::PlacedB || Step == EStep::ResultA) { return CheckResult(State); }

        if (!State.RequestType.Equals(TEXT("submit_deployment_placement"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || !State.Models.IsEmpty() || State.UnplacedModelCount != 2)
        { return Finish(TEXT("Expected the first placement with both vehicles unplaced.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != EPresentation::OtherActor || State.Deployment)
            { return Finish(TEXT("A received B's deployment controls.")); }
            RevisionA = State.ProjectionRevision;
            RequestA = State.RequestId;
            return Handoff(TEXT("player-b"), EStep::OfferB);
        }
        if (State.DecisionPresentation != EPresentation::Deployment || !State.Deployment)
        { return Finish(TEXT("Missing B's Forgefiend placement editor.")); }
        const auto& Offer = *State.Deployment;
        if (!Offer.IsEllipticalDeployment() || !Offer.HasPlacementContext() || Offer.RequiresPlacedStart() ||
            !Offer.SessionId.Equals(Id, ESearchCase::CaseSensitive) || Offer.ProposalDigest.IsEmpty() ||
            !Id.Equals(TEXT("session-") + Offer.GameId, ESearchCase::CaseSensitive) ||
            !Offer.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Offer.ArmyId.Equals(TEXT("vehicles-b"), ESearchCase::CaseSensitive) ||
            !Offer.UnitId.Equals(TEXT("vehicles-b:forgefiend-1"), ESearchCase::CaseSensitive) ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.Members[0].PlacedPoseDigest.IsEmpty() || Offer.Members[0].Rectangle ||
            !Forgefiend(Offer.Members[0].ModelId, Offer.Members[0].RadiusInches, Offer.Members[0].Ellipse))
        { return Finish(TEXT("Unexpected deployment identity or elliptical support.")); }

        if (Step == EStep::OfferB)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer, true)) { return Finish(TEXT("B could not review the rotated preview.")); }
            Step = EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained B's editor or review.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || !Offer.Matches(Original) || !Review(Offer, true))
        { return Finish(TEXT("Expected the same Forgefiend offer after refresh.")); }
        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
            Draft.Rows.Num() != 1 || !Draft.Rows[0].ModelId.Equals(Offer.Members[0].ModelId, ESearchCase::CaseSensitive) ||
            Draft.Rows[0].X != TEXT("22") || Draft.Rows[0].Y != TEXT("30") || Draft.Rows[0].Facing != TEXT("90"))
        { return Finish(TEXT("Edit did not restore the rotated preview row.")); }
        Draft = FDeploymentDraft();
        if (State.bBusy || State.AcceptedActionCount != 0 || !Offer.Matches(Original) || !DraftEmpty() ||
            !Review(Offer, false) || !State.Models.IsEmpty() || State.UnplacedModelCount != 2)
        { return Finish(TEXT("Local cancellation or review changed the pending placement.")); }

        // Dispatch invalidates the live offer synchronously. Send only the final review.
        const auto Reviewed = *Draft.Offer;
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::PlacedB;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !State.bBusy || State.Deployment)
        { return Finish(TEXT("Could not dispatch the reviewed placement and retire its controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OfferB, RefreshB, PlacedB, ResultA };

    static bool Forgefiend(const FString& ModelId, double Radius, const TOptional<FLiveCoreEllipse>& Support)
    {
        return ModelId.Equals(TEXT("vehicles-b:forgefiend-1:000002638:forgefiend:001"), ESearchCase::CaseSensitive) &&
            Radius == 0.0 && Support && Support->RotationDegrees == 0.0 &&
            FMath::IsNearlyEqual(Support->LengthInches, 120.0 / 25.4, 1.e-12) &&
            FMath::IsNearlyEqual(Support->WidthInches, 92.0 / 25.4, 1.e-12);
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer, bool bPreview)
    {
        const auto& Model = Offer.Members[0].ModelId;
        const Warhammer::LiveCore::FDeploymentRow Row = {Model, bPreview ? TEXT("22") : TEXT("40"),
            bPreview ? TEXT("30") : TEXT("57.4"), bPreview ? TEXT("90") : TEXT("180")};
        return Draft.Review(Offer, {Row}) && Draft.Stage == FDeploymentDraft::EStage::Review &&
            Draft.Offer && Draft.Offer->Matches(Offer) && Draft.Poses.Num() == 1 &&
            Draft.Poses[0].ModelId.Equals(Model, ESearchCase::CaseSensitive) &&
            Draft.Poses[0].PositionInches.Equals(bPreview ? FVector2D(22, 30) : FVector2D(40, 57.4), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == (bPreview ? 90.0 : 180.0) && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            !Draft.Offer && Draft.Poses.IsEmpty();
    }

    bool Cleared(const FLiveCoreState& State) const
    {
        return State.DecisionPresentation == EPresentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment && DraftEmpty();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not begin private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Former viewer data survived the handoff.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (!State.RequestType.Equals(TEXT("select_deployment_unit"), ESearchCase::CaseSensitive) ||
            State.Deployment || State.Models.Num() != 1 || State.UnplacedModelCount != 1)
        { return Finish(TEXT("Expected one placed vehicle at the next deployment choice.")); }
        const auto& Model = State.Models[0];
        if (Model.Rectangle || !Forgefiend(Model.Id, Model.RadiusInches, Model.Ellipse) ||
            !Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !Model.PositionInches.Equals(FVector(40, 57.4, 0), 1.e-9) || Model.FacingDegrees != 180.0 ||
            !Warhammer::LiveCore::ModelSummary(State, 0).Contains(TEXT("4.724 x 3.622")))
        { return Finish(TEXT("Core's placed Forgefiend differs from B's reviewed pose or support.")); }
        if (Step == EStep::PlacedB)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Original.Revision ||
                State.RequestId.Equals(Original.RequestId, ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != EPresentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected one committed HTTP 200 placement and no choice for B.")); }
            return Handoff(TEXT("player-a"), EStep::ResultA);
        }
        if (State.ProjectionRevision <= RevisionA || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != EPresentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bAvailable || !State.Options[0].Id.Equals(TEXT("deploy:vehicles-a:khorne-lord-of-skulls"),
                ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected A's unplaced vehicle as the next deployment choice.")); }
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
    EStep Step = EStep::OpenA;
    int64 RevisionA = -1;
    FString RequestA;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 Delivery = 0;
    int32 Receipt = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalDeploymentRealTest,
    "Warhammer.LiveCore.Deployment.OvalDeploymentSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOvalDeploymentRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4OVALDEP_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4ovaldep-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable oval deployment on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreOvalDeploymentIntegration::FOvalDeploymentCheck(this, Id));
    return true;
}
#endif
