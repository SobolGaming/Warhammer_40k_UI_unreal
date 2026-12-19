#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreRangerPathIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

class FRangerPathCheck final : public IAutomationLatentCommand
{
public:
    FRangerPathCheck(FAutomationTestBase* InTest, FString InId)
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
                if (Step == EStep::ResultB && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Ranger path timed out. Discard this game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ResultA;
        const bool bMoved = Step == EStep::ResultB || Step == EStep::ResultA;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !Exact(State.RequestType, bMoved ? TEXT("select_movement_unit") : TEXT("submit_movement_proposal")) ||
            !Exact(State.Phase, TEXT("battle / movement")) || !State.PublicPoints ||
            State.Models.Num() != 15 || State.UnplacedModelCount != 0)
        { return Finish(TEXT("Expected the current Movement decision, balances and 15 Rangers.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA) { Opening = Points; }
        if (Points.CommandA != Opening.CommandA || Points.CommandB != Opening.CommandB ||
            Points.VictoryA != Opening.VictoryA || Points.VictoryB != Opening.VictoryB)
        { return Finish(TEXT("Unexpected balance change.")); }
        if (Step != EStep::ResultB && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected local command outcome.")); }

        // Both revisions and identity comparisons stay within the issuing viewer.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Models}; }
        if (!CheckBoard(State, Before, bMoved)) { return Finish(TEXT("Unexpected model displacement or facing.")); }
        if (bMoved)
        {
            if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
                State.RangerReaction || State.Deployment || !DraftEmpty())
            { return Finish(TEXT("The movement request or draft survived resolution.")); }
            if (!bA)
            {
                if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                    !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
                    State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
                { return Finish(TEXT("Expected one HTTP 200 committed move and B waiting.")); }
                return Handoff(State, EStep::ResultA);
            }
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
                !State.Options[0].bAvailable || !Exact(State.Options[0].Id, TEXT("rangers-a:rangers-2")))
            { return Finish(TEXT("Expected only A's untouched squad.")); }
            return Finish(nullptr);
        }
        if (!State.Options.IsEmpty()) { return Finish(TEXT("Unexpected finite choice before the move.")); }
        if (bA)
        {
            if (State.RangerReaction || State.Deployment || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("A received B's path controls.")); }
            return Handoff(State, EStep::OpenB);
        }
        if (!State.Deployment || State.DecisionPresentation != Presentation::Deployment ||
            !State.RangerReaction || !State.RangerReaction->bPathPending)
        { return Finish(TEXT("B has no Ranger path editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsRangerMove() || !Offer.IsPathMove() || Offer.SupportsWaypoints() || Offer.AllowsStay() ||
            !Exact(Offer.MovementMode(), TEXT("normal")) || !Exact(Offer.ProposalKind(), TEXT("surge_move")) ||
            !Exact(Offer.SessionId, Id) || !Exact(Offer.PlayerId, State.ViewerPlayerId) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            !Exact(Offer.UnitId, TEXT("rangers-b:rangers-1")) || !Exact(Offer.UnitId, State.RangerReaction->UnitId) ||
            Offer.RangerBoardDigest.IsEmpty() || Offer.Members.Num() != 5 || Offer.RangerLimitInches < 1 ||
            Offer.RangerLimitInches > 6 || Offer.RangerLimitInches != State.RangerReaction->DistanceInches)
        { return Finish(TEXT("Unexpected reacting unit, allowance or movement mode.")); }
        if (Step == EStep::OpenB)
        {
            Original = Offer;
            Delivery = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("Could not review five direct paths.")); }
            Draft = FDeploymentDraft();
            if (State.bBusy || !DraftEmpty() || !Offer.Matches(Original) || !Review(Offer))
            { return Finish(TEXT("Local cancellation changed the offer.")); }
            Step = EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty() || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Refresh retained a stale review or controls.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || !Offer.Matches(Original) || !DraftEmpty() || !Review(Offer))
        { return Finish(TEXT("Expected a fresh review of B's unchanged paths.")); }

        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ResultB;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Could not dispatch the reviewed paths and clear the controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OpenB, RefreshB, ResultB, ResultA };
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
            const bool bRanger = Exact(Model.OwnerPlayerId, TEXT("player-b"));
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
            const auto* Model = BeforeB.Models.FindByPredicate([&](const auto& M) { return Exact(M.Id, Member.ModelId); });
            if (!Model || !Exact(Model->PlacedUnitId, Offer.UnitId) || !Exact(Model->OwnerPlayerId, Offer.PlayerId) ||
                Model->PositionInches != FVector(Member.StartInches, 0.0) || Model->FacingDegrees != Member.StartFacingDegrees ||
                Member.StartFacingDegrees != 180.0) { return false; }
            Rows.Add(FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.2f"), Member.StartInches.X + 0.25),
                FString::Printf(TEXT("%.2f"), Member.StartInches.Y), TEXT("180")});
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
        return State.DecisionPresentation == Presentation::Unavailable && !State.RangerReaction && !State.Deployment &&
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
    FBefore BeforeA, BeforeB;
    FLiveCorePublicPoints Opening;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 Delivery = 0;
    int32 Receipt = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerPathRealTest,
    "Warhammer.LiveCore.Movement.RangerPathSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRangerPathRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RPATH_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4surge-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Ranger path on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRangerPathIntegration::FRangerPathCheck(this, Id));
    return true;
}
#endif
