#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreConsolidateIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;

// After A's vehicle is destroyed, review B's explicit Stay and stop after one submission.
class FConsolidateSessionCheck final : public IAutomationLatentCommand
{
public:
    FConsolidateSessionCheck(FAutomationTestBase* InTest, FString InId)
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
                // Preserve the POST status before the projection GET replaces it.
                if (Step == EStep::ReceiptB && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Consolidate timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Consolidate is unresolved.")); }
        const TCHAR* Viewer = Step == EStep::OpenA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || !DraftEmpty())
        { return Finish(TEXT("Expected a fresh projection without an earlier review.")); }
        if (Step == EStep::ReceiptB) { return CheckResult(State); }

        if (!Survivor(State) || !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || !RollsClear(State))
        { return Finish(TEXT("Expected one surviving B vehicle awaiting Fight movement.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Deployment.IsSet())
            { return Finish(TEXT("A received B's consolidation controls.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) || !DraftEmpty() ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty())
            { return Finish(TEXT("A's display survived the private handoff.")); }
            Step = EStep::FirstB;
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment.IsSet())
        { return Finish(TEXT("Expected B's Consolidate offer.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsConsolidate() || !Offer.AllowsStay() || Offer.IsPathMove() || Offer.SupportsWaypoints() ||
            Offer.ConsolidateLimitInches != 3.0 || Offer.ConsolidateBoardDigest.IsEmpty() || Offer.Members.Num() != 1 ||
            !Offer.PlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            !Offer.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !Offer.UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Consolidate was not bound to B's current offer.")); }
        const auto& Member = Offer.Members[0];
        const auto& Vehicle = State.Models[0];
        if (!Member.ModelId.Equals(Vehicle.Id, ESearchCase::CaseSensitive) || !(Member.Rectangle == Vehicle.Rectangle) ||
            FVector(Member.StartInches, 0.0) != Vehicle.PositionInches || Member.StartFacingDegrees != Vehicle.FacingDegrees)
        { return Finish(TEXT("The survivor's pose differs from the offered start.")); }

        if (Step == EStep::FirstB)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!ReviewStay(Offer)) { return Finish(TEXT("B could not review Stay.")); }
            Draft.Edit();
            if (!DraftEmpty() || !ReviewStay(Offer)) { return Finish(TEXT("Edit failed to reopen the Stay choice.")); }
            Draft = FDeploymentDraft();
            if (!DraftEmpty() || !Offer.Matches(Original) || State.bBusy || State.AcceptedActionCount != 0 ||
                State.bLastCommandHasOutcome || !ReviewStay(Offer))
            { return Finish(TEXT("Local cancellation changed B's offer.")); }
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty())
            { return Finish(TEXT("Refresh retained B's review or controls.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Original.Revision ||
            !Offer.Matches(Original) || !ReviewStay(Offer))
        { return Finish(TEXT("Expected a new review of B's unchanged Consolidate offer.")); }

        const auto Reviewed = Draft.Offer.GetValue();
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ReceiptB;
        if (!Session->SubmitDeployment(Reviewed, {}, Choice) || !State.bBusy || !Cleared(State) ||
            Draft.Stage != FDeploymentDraft::EStage::Submitted || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Stay dispatch failed or retained live controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB };

    static bool Survivor(const FLiveCoreState& State)
    {
        if (State.Models.Num() != 1 || State.UnplacedModelCount != 1) { return false; }
        const auto& Model = State.Models[0];
        return Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
            Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(29.25, 57.46, 0.0), 1.e-9) &&
            Model.FacingDegrees == 180.0;
    }

    bool ReviewStay(const FLiveCoreDeploymentRequest& Offer)
    {
        return Draft.ReviewStay(Offer, {}) && Draft.Stage == FDeploymentDraft::EStage::Review &&
            Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
            Draft.Error.IsEmpty() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay;
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
            !Draft.Offer.IsSet() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered;
    }

    static bool RollsClear(const FLiveCoreState& State)
    {
        return !State.HitRoll.IsSet() && !State.WoundRoll.IsSet() && !State.SaveRoll.IsSet() &&
            !State.HitOutcome.IsSet() && !State.WoundOutcome.IsSet() && !State.FightStratagem.IsSet() && !State.Melee;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && !State.Deployment.IsSet() &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && RollsClear(State);
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected a single accepted and committed HTTP 200 Stay.")); }
        // The scoring window runs after Fight completes, while the projection
        // still says Fight. Do not answer it just to force the next round.
        const bool bScoring = State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) &&
            State.RequestType.Equals(TEXT("resolve_sequencing_order"), ESearchCase::CaseSensitive) &&
            State.Options.Num() == 2 && State.Options[0].Id.Equals(TEXT("next:") + State.Options[0].Label, ESearchCase::CaseSensitive) &&
            State.Options[1].Id.Equals(TEXT("next:") + State.Options[1].Label, ESearchCase::CaseSensitive);
        const bool bCommand = State.Phase.Equals(TEXT("battle / command"), ESearchCase::CaseSensitive) &&
            State.RequestType.Equals(TEXT("select_faction_rule_battle_round_option"), ESearchCase::CaseSensitive);
        if (State.ProjectionRevision <= Original.Revision || State.RequestId.IsEmpty() ||
            State.RequestId.Equals(Original.RequestId, ESearchCase::CaseSensitive) || State.Deployment.IsSet() ||
            (!bScoring && !bCommand) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.IsEmpty() ||
            !RollsClear(State))
        { return Finish(TEXT("Expected B's new end-turn scoring order or Command choice after Consolidate.")); }
        if (!Survivor(State) || !State.Models[0].Id.Equals(Original.Members[0].ModelId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("The survivor moved or the public inventory changed unexpectedly.")); }
        Test->AddInfo(FString::Printf(TEXT("One Stay committed. B has %d choices for %s."),
            State.Options.Num(), *State.RequestType));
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
    FDeploymentDraft Draft;
    FLiveCoreDeploymentRequest Original;
    uint64 Delivery = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreConsolidateRealTest,
    "Warhammer.LiveCore.Fight.ConsolidateSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreConsolidateRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4CONSOLIDATE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Consolidate game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreConsolidateIntegration::FConsolidateSessionCheck(this, Id));
    return true;
}
#endif
