#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreChargeMoveIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;

// Start after B has committed the target. Only the reviewed path goes to Core.
class FChargeMoveSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeMoveSessionCheck(FAutomationTestBase* InTest, FString InId)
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
                // The projection GET will replace the command's HTTP status.
                if (Step == EStep::ReceiptB && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Charge Move timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Charge Move is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the Charge Move.")); }
        const bool bViewerA = Step == EStep::OpenA || Step == EStep::ResultA;
        const TCHAR* Viewer = bViewerA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a verified projection for the current player.")); }

        const bool bMoved = Step == EStep::ReceiptB || Step == EStep::ResultA;
        const auto* Charger = Vehicle(State, TEXT("player-b"), bMoved ? 29.5 : 31.25, 180.0);
        const auto* Target = Vehicle(State, TEXT("player-a"), 21.5, 0.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !Charger || !Target ||
            Charger->Id.Equals(Target->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected vehicle count, identity, pose or facing.")); }

        // Compare model and decision identities only within their issuing viewer.
        auto& Before = bViewerA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        { Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Target->Id}; }
        else if (!Before.ChargerId.Equals(Charger->Id, ESearchCase::CaseSensitive) ||
            !Before.TargetId.Equals(Target->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A projected vehicle identity changed.")); }
        if (bMoved) { return CheckResult(State, Before); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            !State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || State.ChargeTarget.IsSet() || State.ChargeRoll.IsSet())
        { return Finish(TEXT("Expected the pending Charge Move without a prior command.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Deployment.IsSet())
            { return Finish(TEXT("A received B's movement controls.")); }
            return Handoff(TEXT("player-b"), EStep::FirstB);
        }
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment.IsSet())
        { return Finish(TEXT("Expected B's Charge Move editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsChargeMove() || !Offer.IsPathMove() || Offer.Members.Num() != 1 ||
            !Offer.PlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Offer.ChargeTargetId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !FMath::IsFinite(Offer.ChargeLimitInches) || Offer.ChargeLimitInches <= 0.0)
        { return Finish(TEXT("Unexpected Charge Move identity, target or movement limit.")); }
        const auto& Member = Offer.Members[0];
        if (!Member.ModelId.Equals(Charger->Id, ESearchCase::CaseSensitive) ||
            FVector(Member.StartInches, 0.0) != Charger->PositionInches || Member.StartFacingDegrees != Charger->FacingDegrees)
        { return Finish(TEXT("Charge path start differs from B's projected vehicle.")); }
        if (Step == EStep::FirstB)
        {
            Original = Offer;
            DeliveryB = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("B could not review the straight Charge path.")); }
            // Mirror the panel's local Cancel and start a new review before refreshing.
            Draft = FDeploymentDraft();
            if (State.bBusy || !State.Deployment.IsSet() || !State.Deployment->Matches(Original) || !Review(Offer))
            { return Finish(TEXT("Local cancellation changed the Charge Move offer.")); }
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty())
            { return Finish(TEXT("Refresh retained the old Charge Move controls or review.")); }
            return false;
        }
        if (State.ProjectionVersion <= DeliveryB || !Offer.Matches(Original) ||
            Offer.ChargeLimitInches != Original.ChargeLimitInches || !DraftEmpty() || !Review(Offer))
        { return Finish(TEXT("Expected a fresh review of B's unchanged Charge Move.")); }

        // Submit copies because dispatch synchronously invalidates the current offer.
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ReceiptB;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !State.bBusy || !Cleared(State))
        { return Finish(TEXT("Charge Move dispatch failed or left the old controls active.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB, ResultA };
    struct FBefore
    {
        FString RequestId;
        int64 Revision = -1;
        FString ChargerId;
        FString TargetId;
    };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing;
        });
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        const FString& ModelId = Offer.Members[0].ModelId;
        return Draft.Review(Offer, {{ModelId, TEXT("29.5"), TEXT("57.46"), TEXT("180")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) &&
            Draft.Poses.Num() == 1 && Draft.Poses[0].ModelId.Equals(ModelId, ESearchCase::CaseSensitive) &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(29.5, 57.46), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 180.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            Draft.Poses.IsEmpty() && !Draft.Offer.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.Deployment.IsSet() && !State.ChargeTarget.IsSet() && !State.ChargeRoll.IsSet();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !DraftEmpty() || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Former viewer data survived the Charge Move handoff.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckResult(const FLiveCoreState& State, const FBefore& Before)
    {
        const bool bHidden = State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden;
        if (State.ProjectionRevision <= Before.Revision || State.RequestType.IsEmpty() ||
            State.RequestId.IsEmpty() != bHidden || State.RequestId.Equals(Before.RequestId, ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive) ||
            State.Deployment.IsSet() || !DraftEmpty())
        { return Finish(TEXT("Expected the next decision with no previous Charge Move controls.")); }
        if (Step == EStep::ReceiptB)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected exactly one HTTP 200 accepted and committed Charge Move.")); }
            return Handoff(TEXT("player-a"), EStep::ResultA);
        }
        if (State.bLastCommandHasOutcome || State.AcceptedActionCount != 0)
        { return Finish(TEXT("A inherited B's command outcome.")); }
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
    FBefore BeforeA;
    FBefore BeforeB;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 DeliveryB = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeMoveRealTest,
    "Warhammer.LiveCore.Charge.MoveSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeMoveRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4CHMOVE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Charge Move game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeMoveIntegration::FChargeMoveSessionCheck(this, Id));
    return true;
}
#endif
