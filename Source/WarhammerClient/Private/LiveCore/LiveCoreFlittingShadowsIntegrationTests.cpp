#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreFlittingShadowsIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

class FFlittingShadowsCheck final : public IAutomationLatentCommand
{
public:
    FFlittingShadowsCheck(FAutomationTestBase* InTest, FString InId)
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
                // Capture the command status before the next projection replaces it.
                if ((Step == EStep::ResultA || Step == EStep::DeclinedA) && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Flitting Shadows path timed out. Discard this game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::OpenB;
        const bool bDeclined = Step == EStep::DeclinedA;
        const bool bMoved = Step == EStep::ResultA || bDeclined;
        const TCHAR* ExpectedDecision = bDeclined ? TEXT("select_shooting_unit") :
            (bMoved ? TEXT("use_stratagem") : TEXT("submit_movement_proposal"));
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !Exact(State.RequestType, ExpectedDecision) ||
            !Exact(State.Phase, bMoved ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
            !State.PublicPoints || State.Models.Num() != 6 || State.UnplacedModelCount != 0)
        { return Finish(TEXT("Expected six placed models, balances and a Movement path or Shooting selection.")); }
        if (!bMoved && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected local command outcome.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment || State.BattleFocus ||
                !State.Options.IsEmpty() || !DraftEmpty())
            { return Finish(TEXT("B received A's path controls or review.")); }
            return Handoff(State, EStep::ReturnA);
        }

        // Only compare identifiers and revisions within A's history.
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA)
        {
            BeforeA = {State.RequestId, State.ProjectionRevision, State.Models};
            Opening = Points;
        }
        if (Points.CommandA != Opening.CommandA || Points.CommandB != Opening.CommandB ||
            Points.VictoryA != Opening.VictoryA || Points.VictoryB != Opening.VictoryB || !CheckBoard(State, BeforeA, bMoved))
        { return Finish(TEXT("Unexpected change to models or command or victory points.")); }
        if (bMoved)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != (bDeclined ? 2 : 1) ||
                State.ProjectionRevision <= (bDeclined ? WindowRevision : BeforeA.Revision) ||
                (bDeclined && Exact(State.RequestId, WindowRequest)) ||
                Exact(State.RequestId, BeforeA.Request) || State.BattleFocus || State.Deployment || !DraftEmpty())
            { return Finish(TEXT("Expected a fresh committed action and no retained path.")); }
            if (!bDeclined)
            {
                // Only this disposable game declines Outcast Ambush after the accepted move.
                const auto* Decline = State.Options.FindByPredicate([](const auto& Choice)
                { return Choice.bAvailable && Exact(Choice.Id, TEXT("decline_stratagem_window")); });
                if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 || !Decline ||
                    !State.Options.ContainsByPredicate([](const auto& Choice)
                    {
                        return Choice.bAvailable && Exact(Choice.Id,
                            TEXT("use-stratagem:aeldari:corsair-coterie:outcast-ambush:target:rangers-a:rangers-1"));
                    }))
                { return Finish(TEXT("Expected A's Outcast Ambush and decline on the moved Rangers.")); }
                WindowRevision = State.ProjectionRevision;
                WindowRequest = State.RequestId;
                const FString ChoiceId = Decline->Id;
                Receipt = -1;
                Step = EStep::DeclinedA;
                Session->SelectOfferedOption(ChoiceId);
                if (!State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
                { return Finish(TEXT("Decline retained A's controls or failed to dispatch.")); }
                return false;
            }
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
                !State.Options.ContainsByPredicate([&](const auto& Choice) { return Choice.bAvailable && Exact(Choice.Id, Original.UnitId); }) ||
                !State.Options.ContainsByPredicate([](const auto& Choice) { return Choice.bAvailable && Exact(Choice.Id, TEXT("complete_shooting_phase")); }))
            { return Finish(TEXT("Expected A's Rangers and the option to complete Shooting.")); }
            Test->AddInfo(TEXT("Five Rangers moved 0.25 inches along X. A's Shooting selection is unanswered."));
            return Finish(nullptr);
        }
        if (!State.Options.IsEmpty() || State.DecisionPresentation != Presentation::Deployment || !State.Deployment ||
            !State.BattleFocus || !State.BattleFocus->bPathPending || !DraftEmpty())
        { return Finish(TEXT("Missing the current Flitting Shadows editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsNormalMove() || !Offer.IsFlittingShadows() || !Offer.IsPathMove() || Offer.SupportsWaypoints() ||
            Offer.AllowsStay() || !Offer.HasPlacementContext() || !Exact(Offer.MovementMode(), TEXT("normal")) ||
            !Exact(Offer.ProposalKind(), TEXT("normal_move")) || !Exact(Offer.SessionId, Id) ||
            !Exact(Offer.PlayerId, State.ViewerPlayerId) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || Offer.Members.Num() != 5 ||
            !Exact(Offer.UnitId, TEXT("rangers-a:rangers-1")) || !Exact(Offer.UnitId, State.BattleFocus->UnitId) ||
            !State.BattleFocus->SwiftDigest.IsEmpty() || !Exact(State.BattleFocus->ShadowsDigest, Offer.FlittingGrantDigest))
        { return Finish(TEXT("Expected five acting Rangers with Flitting Shadows.")); }
        if (Step == EStep::OpenA)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("Could not review five direct paths.")); }
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty() || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Refresh retained A's review or enabled handoff.")); }
            return false;
        }
        if (!Offer.Matches(Original) || !Review(Offer))
        { return Finish(TEXT("Refresh or handoff changed the offer or prevented a fresh review.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Missing fresh delivery.")); }
            return Handoff(State, EStep::OpenB);
        }
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Could not dispatch the reviewed paths and clear the controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, ResultA, DeclinedA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
    };

    static bool Exact(const FString& Left, const FString& Right) { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before, bool bMoved)
    {
        int32 Rangers = 0;
        for (const auto& Model : Before.Models)
        {
            const bool bRanger = Exact(Model.OwnerPlayerId, TEXT("player-a"));
            if (bRanger) { ++Rangers; }
            const auto* Current = State.Models.FindByPredicate([&](const auto& M) { return Exact(M.Id, Model.Id); });
            const FVector Offset(bRanger && bMoved ? 0.25 : 0.0, 0.0, 0.0);
            if (!Current || !Exact(Current->OwnerPlayerId, Model.OwnerPlayerId) ||
                !Exact(Current->PlacedUnitId, Model.PlacedUnitId) || Current->FacingDegrees != Model.FacingDegrees ||
                Current->PositionInches != Model.PositionInches + Offset) { return false; }
        }
        return Rangers == 5;
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        TArray<FDeploymentRow> Rows;
        for (const auto& Member : Offer.Members)
        {
            const auto* Model = BeforeA.Models.FindByPredicate([&](const auto& M) { return Exact(M.Id, Member.ModelId); });
            if (!Model || !Exact(Model->PlacedUnitId, Offer.UnitId) || !Exact(Model->OwnerPlayerId, Offer.PlayerId) ||
                Model->PositionInches != FVector(Member.StartInches, 0.0) || Model->FacingDegrees != Member.StartFacingDegrees ||
                Member.StartFacingDegrees != 0.0) { return false; }
            Rows.Add(FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.2f"), Member.StartInches.X + 0.25),
                FString::Printf(TEXT("%.2f"), Member.StartInches.Y), TEXT("0")});
        }
        if (!Draft.Review(Offer, MoveTemp(Rows)) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            !Draft.Offer || !Draft.Offer->Matches(Offer) || Draft.Poses.Num() != 5) { return false; }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            const auto& Start = Offer.Members[Index];
            if (!Exact(Pose.ModelId, Start.ModelId) || Pose.FacingDegrees != Start.StartFacingDegrees ||
                !Pose.Waypoints.IsEmpty() || Pose.PositionInches != Start.StartInches + FVector2D(0.25, 0.0)) { return false; }
        }
        return true;
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.BattleFocus && !State.Deployment &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.PublicPoints;
    }

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) || !DraftEmpty() ||
            !State.Models.IsEmpty() || !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty())
        { return Finish(TEXT("Viewer data survived handoff.")); }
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
    FLiveCorePublicPoints Opening;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 Delivery = 0;
    FString WindowRequest;
    int64 WindowRevision = -1;
    int32 Receipt = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFlittingShadowsRealTest,
    "Warhammer.LiveCore.Movement.FlittingShadowsSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFlittingShadowsRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4FLITTING_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4focus-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Flitting Shadows path on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFlittingShadowsIntegration::FFlittingShadowsCheck(this, Id));
    return true;
}
#endif
