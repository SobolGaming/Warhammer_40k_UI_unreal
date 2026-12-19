#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCorePileInIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;

// One disposable two-vehicle Fight. B moves, A explicitly stays, then stop.
class FPileInSessionCheck final : public IAutomationLatentCommand
{
public:
    FPileInSessionCheck(FAutomationTestBase* InTest, FString InId)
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
                // Capture each POST status before the projection GET replaces it.
                if (AtReceipt() && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 300.0)
        { return Finish(TEXT("Pile In timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Pile In is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the Pile In.")); }
        const bool bViewerA = Step == EStep::OpenA || Step == EStep::ReturnedA || Step == EStep::ReceiptA;
        const TCHAR* Viewer = bViewerA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) || !DraftEmpty())
        { return Finish(TEXT("Expected a verified Fight projection without an earlier review.")); }

        const bool bMoved = Step == EStep::ReceiptB || Step == EStep::ReturnedA || Step == EStep::ReceiptA;
        const auto* VehicleA = Vehicle(State, TEXT("player-a"), 21.5, 0.0);
        const auto* VehicleB = Vehicle(State, TEXT("player-b"), bMoved ? 29.25 : 29.5, 180.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !VehicleA || !VehicleB ||
            VehicleA->Id.Equals(VehicleB->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected vehicle count, identity, pose or facing.")); }

        // Request IDs, model IDs and visible-event revisions belong to one viewer.
        auto& Before = bViewerA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        { Before = {State.RequestId, State.ProjectionRevision, VehicleA->Id, VehicleB->Id}; }
        else if (!Before.ModelA.Equals(VehicleA->Id, ESearchCase::CaseSensitive) ||
            !Before.ModelB.Equals(VehicleB->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A vehicle identity changed within one player's view.")); }
        if (bMoved && (State.ProjectionRevision <= Before.Revision ||
            State.RequestId.Equals(Before.RequestId, ESearchCase::CaseSensitive)))
        { return Finish(TEXT("Expected a new Fight decision in the current player's view.")); }
        if (AtReceipt())
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one accepted and committed HTTP 200 Pile In for this viewer.")); }
            if (Step == EStep::ReceiptA)
            {
                if (!State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
                    State.RequestId.IsEmpty() || State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                    State.Deployment.IsSet() || !State.Options.IsEmpty() || HasOtherControls(State))
                { return Finish(TEXT("Expected A to wait for B's Fight stratagem without Pile In controls.")); }
                return Finish(nullptr);
            }
        }
        else if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("Unexpected command outcome in a fresh player view.")); }

        if (State.RequestId.IsEmpty() || !State.Options.IsEmpty() || HasOtherControls(State) ||
            !State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a Fight movement request without unrelated controls.")); }
        if (Step == EStep::OpenA || Step == EStep::ReceiptB)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Deployment.IsSet())
            { return Finish(TEXT("The waiting player received the acting player's Pile In controls.")); }
            return bViewerA ? Handoff(TEXT("player-b"), EStep::FirstB) : Handoff(TEXT("player-a"), EStep::ReturnedA);
        }
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment.IsSet())
        { return Finish(TEXT("Expected the acting player's Pile In editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        const TCHAR* UnitA = TEXT("vehicles-a:khorne-lord-of-skulls");
        const TCHAR* UnitB = TEXT("vehicles-b:khorne-lord-of-skulls");
        if (!Offer.IsPileIn() || !Offer.IsPathMove() || Offer.Members.Num() != 1 ||
            !Offer.PlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            !Offer.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !Offer.UnitId.Equals(bViewerA ? UnitA : UnitB, ESearchCase::CaseSensitive) ||
            !Offer.PileInTargetId.Equals(bViewerA ? UnitB : UnitA, ESearchCase::CaseSensitive) ||
            Offer.PileInLimitInches != 3.0)
        { return Finish(TEXT("Unexpected Pile In identity, actor, target or distance.")); }
        const auto& Member = Offer.Members[0];
        const auto& Actor = bViewerA ? *VehicleA : *VehicleB;
        if (!Member.ModelId.Equals(Actor.Id, ESearchCase::CaseSensitive) || !(Member.Rectangle == Actor.Rectangle) ||
            FVector(Member.StartInches, 0.0) != Actor.PositionInches || Member.StartFacingDegrees != Actor.FacingDegrees)
        { return Finish(TEXT("Pile In start differs from the acting player's vehicle.")); }

        if (Step == EStep::FirstB)
        {
            OriginalB = Offer;
            DeliveryB = State.ProjectionVersion;
            if (!ReviewPath(Offer)) { return Finish(TEXT("B could not review the direct Pile In path.")); }
            Draft = FDeploymentDraft();
            if (!DraftEmpty() || State.bBusy || !State.Deployment.IsSet() ||
                !State.Deployment->Matches(OriginalB) || !ReviewPath(Offer))
            { return Finish(TEXT("Local cancellation changed B's Pile In offer.")); }
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty())
            { return Finish(TEXT("Refresh retained the Pile In offer or reviewed path.")); }
            return false;
        }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB || State.ProjectionRevision != BeforeB.Revision ||
                !Offer.Matches(OriginalB) || !ReviewPath(Offer))
            { return Finish(TEXT("Expected a new review of B's unchanged Pile In.")); }
            PathB = Draft.Poses;
            return Submit(State, EStep::ReceiptB);
        }

        // An expired button from B must fail locally while A has a valid editor.
        const auto CurrentA = Offer;
        const uint64 DeliveryA = State.ProjectionVersion;
        if (Session->SubmitDeployment(OriginalB, PathB) || State.bBusy || State.bUnknown ||
            State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome || State.ProjectionVersion != DeliveryA ||
            State.SessionRevision != CurrentA.Revision || !State.Deployment.IsSet() || !State.Deployment->Matches(CurrentA))
        { return Finish(TEXT("B's expired Pile In dispatched or disrupted A's current offer.")); }
        BeforeA.RequestId = CurrentA.RequestId;
        BeforeA.Revision = CurrentA.Revision;
        if (!ReviewStay(CurrentA)) { return Finish(TEXT("A could not review Stay without a path.")); }
        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer.IsSet() || !Draft.Poses.IsEmpty() ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered || !ReviewStay(CurrentA))
        { return Finish(TEXT("Editing did not clear Stay for a fresh explicit review.")); }
        return Submit(State, EStep::ReceiptA);
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB, ReturnedA, ReceiptA };
    struct FBefore
    {
        FString RequestId;
        int64 Revision = -1;
        FString ModelA;
        FString ModelB;
    };

    bool AtReceipt() const { return Step == EStep::ReceiptB || Step == EStep::ReceiptA; }

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing;
        });
    }

    bool ReviewPath(const FLiveCoreDeploymentRequest& Offer)
    {
        const FString& ModelId = Offer.Members[0].ModelId;
        return Draft.Review(Offer, {{ModelId, TEXT("29.25"), TEXT("57.46"), TEXT("180")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && Draft.Poses.Num() == 1 &&
            Draft.Poses[0].ModelId.Equals(ModelId, ESearchCase::CaseSensitive) &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(29.25, 57.46), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 180.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool ReviewStay(const FLiveCoreDeploymentRequest& Offer)
    {
        return Draft.ReviewStay(Offer, {{Offer.Members[0].ModelId, TEXT("21.5"), TEXT("57.46"), TEXT("0")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer.IsSet() && Draft.Offer->Matches(Offer) &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay && Draft.Poses.IsEmpty();
    }

    bool Submit(const FLiveCoreState& State, EStep Receipt)
    {
        // Dispatch synchronously invalidates the active controls. Only use the reviewed copies.
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        ReceiptStatus = -1;
        Step = Receipt;
        if (!Session->SubmitDeployment(Reviewed, Poses, Choice) || !State.bBusy || !Cleared(State) ||
            Draft.Stage != FDeploymentDraft::EStage::Submitted || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Pile In dispatch failed or retained live controls.")); }
        return false;
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
            !Draft.Offer.IsSet() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered;
    }

    static bool HasOtherControls(const FLiveCoreState& State)
    {
        return State.Overwatch.IsValid() || State.Shooting.IsValid() || State.WeaponGroups.IsSet() ||
            State.AttackCount.IsSet() || State.AttackDice.IsSet() || State.AttackOutcome.IsSet() ||
            State.ChargeRoll.IsSet() || State.ChargeTarget.IsSet() || State.ChargeOutcome.IsSet() ||
            State.Impact.IsSet() || State.FightStart.IsSet() || State.ShockOutcome.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.Deployment.IsSet() && !HasOtherControls(State);
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !DraftEmpty() || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty() ||
            Curtain.bLastCommandHasOutcome || Curtain.AcceptedActionCount != 0)
        { return Finish(TEXT("Former viewer data survived the Pile In handoff.")); }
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
    FBefore BeforeA;
    FBefore BeforeB;
    FLiveCoreDeploymentRequest OriginalB;
    TArray<FLiveCoreDeploymentPose> PathB;
    FDeploymentDraft Draft;
    uint64 DeliveryB = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePileInRealTest,
    "Warhammer.LiveCore.Fight.PileInSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePileInRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4PILE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Pile In game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCorePileInIntegration::FPileInSessionCheck(this, Id));
    return true;
}
#endif
