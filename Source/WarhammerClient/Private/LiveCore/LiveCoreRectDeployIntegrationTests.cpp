#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreRectDeployIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;
using EPresentation = ELiveCoreDecisionPresentation;

// Use prepare_p3_rect.py's two-vehicle fixture stopped at B's first placement.
class FRectDeploySessionCheck final : public IAutomationLatentCommand
{
public:
    FRectDeploySessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Vehicle deployment timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bViewerA = Step == EStep::OpenA || Step == EStep::ResultA;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.RequestId.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bViewerA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("setup / deploy_armies"), ESearchCase::CaseSensitive) || !DraftEmpty())
        { return Finish(TEXT("Expected a clean player projection during deployment.")); }
        if (Step != EStep::PlacedB && (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome))
        { return Finish(TEXT("Unexpected command outcome for this viewer.")); }
        if (Step == EStep::PlacedB || Step == EStep::ResultA) { return CheckResult(State); }

        if (!State.RequestType.Equals(TEXT("submit_deployment_placement"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || !State.Models.IsEmpty() || State.UnplacedModelCount != 2)
        { return Finish(TEXT("Expected the first placement with both vehicles unplaced.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != EPresentation::OtherActor || State.Deployment.IsSet())
            { return Finish(TEXT("A received B's deployment controls.")); }
            return Handoff(TEXT("player-b"), EStep::OfferB);
        }
        if (State.DecisionPresentation != EPresentation::Deployment || !State.Deployment.IsSet())
        { return Finish(TEXT("Missing B's vehicle placement editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (Offer.Action != ELiveCoreGroundAction::Deployment || !Offer.IsRectangularDeployment() ||
            !Offer.SessionId.Equals(Id, ESearchCase::CaseSensitive) || Offer.ProposalDigest.IsEmpty() ||
            !Offer.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Offer.ArmyId.Equals(TEXT("vehicles-b"), ESearchCase::CaseSensitive) ||
            !Offer.UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            Offer.Members.Num() != 1 || !Offer.Members[0].PlacedPoseDigest.IsEmpty() ||
            !Vehicle(Offer.Members[0].ModelId, Offer.Members[0].RadiusInches, Offer.Members[0].Rectangle))
        { return Finish(TEXT("Unexpected deployment identity or rectangular support.")); }

        if (Step == EStep::OfferB)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("B could not review the vehicle.")); }
            Step = EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained B's editor or review.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || !Offer.Matches(Original) || !Review(Offer))
        { return Finish(TEXT("Expected the same vehicle offer after refresh.")); }
        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer.IsSet() || !Draft.Poses.IsEmpty() ||
            Draft.Rows.Num() != 1 || !Draft.Rows[0].ModelId.Equals(Offer.Members[0].ModelId, ESearchCase::CaseSensitive) ||
            Draft.Rows[0].X != TEXT("40") || Draft.Rows[0].Y != TEXT("57.4") || Draft.Rows[0].Facing != TEXT("180"))
        { return Finish(TEXT("Edit did not restore the vehicle row.")); }
        Draft = FDeploymentDraft(); // Mirror the panel's local Cancel.
        if (State.bBusy || State.AcceptedActionCount != 0 || !Offer.Matches(Original) || !DraftEmpty() || !Review(Offer))
        { return Finish(TEXT("Local cancellation changed the pending placement.")); }

        // Dispatch invalidates the live offer synchronously.
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::PlacedB;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !State.bBusy || State.Deployment.IsSet())
        { return Finish(TEXT("Could not dispatch the reviewed placement and retire its controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OfferB, RefreshB, PlacedB, ResultA };

    static bool Vehicle(const FString& ModelId, double Radius, const TOptional<FLiveCoreRectangle>& Hull)
    {
        return ModelId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001"),
            ESearchCase::CaseSensitive) && Radius == 0.0 && Hull.IsSet() && *Hull == FLiveCoreRectangle{7.5, 5.0, 0.0};
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        const auto& Model = Offer.Members[0].ModelId;
        return Draft.Review(Offer, {{Model, TEXT("40"), TEXT("57.4"), TEXT("180")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) &&
            Draft.Poses.Num() == 1 && Draft.Poses[0].ModelId.Equals(Model, ESearchCase::CaseSensitive) &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(40, 57.4), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 180.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            !Draft.Offer.IsSet() && Draft.Poses.IsEmpty();
    }

    bool Cleared(const FLiveCoreState& State) const
    {
        return State.DecisionPresentation == EPresentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment.IsSet() && DraftEmpty();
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
            State.Deployment.IsSet() || State.Models.Num() != 1 || State.UnplacedModelCount != 1)
        { return Finish(TEXT("Expected one placed vehicle at the next deployment choice.")); }
        const auto& Model = State.Models[0];
        if (!Vehicle(Model.Id, Model.RadiusInches, Model.Rectangle) ||
            !Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !Model.PositionInches.Equals(FVector(40, 57.4, 0), 1.e-9) || Model.FacingDegrees != 180.0)
        { return Finish(TEXT("Core's placed vehicle differs from B's reviewed pose or support.")); }
        if (Step == EStep::PlacedB)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Original.Revision ||
                State.DecisionPresentation != EPresentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected one committed HTTP 200 placement and no choice for B.")); }
            return Handoff(TEXT("player-a"), EStep::ResultA);
        }
        if (State.DecisionPresentation != EPresentation::FiniteOptions || State.Options.Num() != 1 ||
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
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 Delivery = 0;
    int32 Receipt = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectDeployRealTest,
    "Warhammer.LiveCore.Setup.RectDeploySession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRectDeployRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RECTDEPLOY_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable vehicle deployment on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRectDeployIntegration::FRectDeploySessionCheck(this, Id));
    return true;
}
#endif
