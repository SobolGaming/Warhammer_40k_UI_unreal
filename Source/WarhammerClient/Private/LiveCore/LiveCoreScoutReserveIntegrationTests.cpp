#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p4_scout_reserve.py stops before A selects the reserve squad.
// Its separate verifier compares all eighteen rows within each player's view.
class FScoutReserveSessionCheck final : public IAutomationLatentCommand
{
public:
    FScoutReserveSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Scout reserve setup timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.RequestId.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("setup / resolve_prebattle_actions"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the current player's verified prebattle projection.")); }

        switch (Step)
        {
        case EStep::Select:
        {
            const auto* Choice = Available(State, TEXT("scout_reserve_setup:army-alpha:strategic-reserve-unit"));
            if (!Choice || !PrebattleChoices(State, 3) || !Available(State, TEXT("scout_move:army-alpha:scout-redeploy-unit")) ||
                State.Models.Num() != 10 || State.UnplacedModelCount != 8)
            { return Finish(TEXT("Expected A's Scout reserve choice with ten placed and eight unplaced.")); }
            Originals = State.Models;
            SelectionRequest = State.RequestId;
            SelectionRevision = State.ProjectionRevision;
            const FString IssuedId = Choice->Id;
            Step = EStep::Place;
            Session->SelectOfferedOption(IssuedId);
            return false;
        }
        case EStep::Place:
        {
            if (!Accepted(State, 1, SelectionRequest, SelectionRevision) ||
                !State.RequestType.Equals(TEXT("submit_scout_reserve_setup"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment ||
                !State.Options.IsEmpty() || !State.Deployment.IsSet() || !State.Deployment->IsScoutReserveSetup() ||
                !State.Deployment->IsPrebattle() || State.Deployment->IsPathMove() || State.Deployment->IsMovementPlacement() ||
                !State.Deployment->PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
                !State.Deployment->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
                !State.Deployment->UnitId.Equals(TEXT("army-alpha:strategic-reserve-unit"), ESearchCase::CaseSensitive) ||
                !State.Deployment->SourceRuleId.Equals(TEXT("core_rules:scouts"), ESearchCase::CaseSensitive) ||
                State.Deployment->Members.Num() != 5 || State.Models.Num() != 10 || State.UnplacedModelCount != 8 ||
                !OriginalsUnchanged(State))
            { return Finish(TEXT("Expected an accepted selection, unchanged board and five-model prebattle placement.")); }
            Offer = State.Deployment.GetValue();
            const FVector2D Targets[] = {{6, 50}, {6, 51.8}, {6, 53.6}, {7.8, 50}, {7.8, 51.8}};
            for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
            {
                const auto& Member = Offer.Members[Index];
                if (!Member.PlacedPoseDigest.IsEmpty() || FindModel(State, Member.ModelId))
                { return Finish(TEXT("An arriving Scout already had a placement.")); }
                Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, Targets[Index], 0});
            }
            Step = EStep::Arrived;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Scout reserve setup did not dispatch.")); }
            return false;
        }
        case EStep::Arrived:
            if (!Accepted(State, 2, Offer.RequestId, Offer.Revision) || !OriginalsUnchanged(State) || !ArrivalsMatch(State) ||
                State.Deployment.IsSet() || !State.Options.IsEmpty() ||
                !State.RequestType.Equals(TEXT("select_prebattle_action"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor)
            { return Finish(TEXT("Expected five accepted arrivals, ten unchanged Scouts and no further controls for A.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() || State.Deployment.IsSet() ||
                !State.Models.IsEmpty() || State.UnplacedModelCount != 0 || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected a private handoff to B with A's data cleared.")); }
            Step = EStep::OtherViewer;
            Session->ContinuePlayerHandoff();
            return false;

        case EStep::OtherViewer:
            if (!PrebattleChoices(State, 2) || !Available(State, TEXT("scout_move:army-beta:scout-redeploy-unit")) ||
                State.Models.Num() != 15 || State.UnplacedModelCount != 3)
            { return Finish(TEXT("Expected B's Scout Move and Complete choices with fifteen placed and three unplaced.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Scout reserve setup test stage."));
    }

private:
    static const FLiveCoreOption* Available(const FLiveCoreState& State, const TCHAR* Expected)
    {
        return State.Options.FindByPredicate([Expected](const FLiveCoreOption& Item)
            { return Item.bAvailable && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
    }

    static bool PrebattleChoices(const FLiveCoreState& State, int32 Count)
    {
        return State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome && !State.Deployment.IsSet() &&
            State.RequestType.Equals(TEXT("select_prebattle_action"), ESearchCase::CaseSensitive) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == Count && Available(State, TEXT("complete_prebattle_actions"));
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count, const FString& Request, int64 Revision)
    {
        return State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count && State.ProjectionRevision > Revision &&
            !State.RequestId.Equals(Request, ESearchCase::CaseSensitive);
    }

    static const FLiveCoreModel* FindModel(const FLiveCoreState& State, const FString& ModelId)
    {
        return State.Models.FindByPredicate([&ModelId](const FLiveCoreModel& Model)
            { return Model.Id.Equals(ModelId, ESearchCase::CaseSensitive); });
    }

    bool OriginalsUnchanged(const FLiveCoreState& State) const
    {
        for (const auto& Start : Originals)
        {
            const auto* Model = FindModel(State, Start.Id);
            if (!Model || !Model->OwnerPlayerId.Equals(Start.OwnerPlayerId, ESearchCase::CaseSensitive) ||
                Model->RadiusInches != Start.RadiusInches || Model->FacingDegrees != Start.FacingDegrees ||
                Model->PositionInches != Start.PositionInches) { return false; }
        }
        return true;
    }

    bool ArrivalsMatch(const FLiveCoreState& State) const
    {
        if (State.Models.Num() != 15 || State.UnplacedModelCount != 3) { return false; }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto* Model = FindModel(State, Pose.ModelId);
            if (!Model || !Model->OwnerPlayerId.Equals(Offer.PlayerId, ESearchCase::CaseSensitive) ||
                Model->RadiusInches != Offer.Members[Index].RadiusInches || Model->FacingDegrees != Pose.FacingDegrees ||
                !Model->PositionInches.Equals(FVector(Pose.PositionInches, 0), 1.e-9)) { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Select, Place, Arrived, OtherViewer };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Select;
    TArray<FLiveCoreModel> Originals;
    FString SelectionRequest;
    int64 SelectionRevision = -1;
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutReserveRealTest,
    "Warhammer.LiveCore.Placement.ScoutReserveSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreScoutReserveRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4SS_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4ss-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a fresh disposable Scout reserve game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FScoutReserveSessionCheck(this, Id));
    return true;
}
#endif
