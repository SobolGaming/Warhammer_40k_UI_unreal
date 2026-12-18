#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p4_redeployment.py leaves the public game at B's finite choice.
// All subsequent commands and reads here exercise the live client.
class FRedeploymentSessionCheck final : public IAutomationLatentCommand
{
public:
    FRedeploymentSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Redeployment timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || State.SessionRevision != State.ProjectionRevision)
        { return Finish(TEXT("Expected a verified player projection.")); }
        switch (Step++)
        {
        case 0:
            if (!State.Error.IsEmpty() || State.ViewerPlayerId != TEXT("player-a") || State.Deployment.IsSet() ||
                State.Models.Num() != 10 || State.UnplacedModelCount != 4 || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected A to see the deployed scouts without B's choices.")); }
            return HandOff(TEXT("player-b"));
        case 1:
        {
            const FString Choice = TEXT("redeploy:army-beta:scout-redeploy-unit");
            if (!State.Error.IsEmpty() || State.ViewerPlayerId != TEXT("player-b") ||
                State.RequestType != TEXT("select_redeploy_unit") || State.Deployment.IsSet() ||
                !State.Options.ContainsByPredicate([&Choice](const FLiveCoreOption& Item)
                    { return Item.bAvailable && Item.Id.Equals(Choice, ESearchCase::CaseSensitive); }))
            { return Finish(TEXT("Expected B's scout redeploy option.")); }
            Session->SelectOfferedOption(Choice);
            return false;
        }
        case 2:
            if (!Accepted(State, 1) || State.RequestType != TEXT("submit_redeploy_placement") ||
                !State.Options.IsEmpty() || !State.Deployment.IsSet() || State.Deployment->Members.Num() != 5 ||
                State.Deployment->PlayerId != TEXT("player-b") || State.Deployment->UnitId != TEXT("army-beta:scout-redeploy-unit"))
            { return Finish(TEXT("Expected B's five-model redeployment offer.")); }
            Offer = State.Deployment.GetValue();
            if (!ScoutsMatch(State, false)) { return Finish(TEXT("Selection changed the original placements.")); }
            for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
            {
                Poses.Add(FLiveCoreDeploymentPose{Offer.Members[Index].ModelId, Target(Index), 180});
            }
            Poses.Last().PositionInches.X = -2;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Off-board group did not dispatch.")); }
            return false;
        case 3:
            if (!State.bUnknown || !State.bCanReconcile || State.LastHttpStatus != 422 ||
                State.LastOutcomeCode != TEXT("proposal_invalid") || State.Deployment.IsSet() || !State.Options.IsEmpty() ||
                State.bLastCommandHasOutcome || State.AcceptedActionCount != 1 || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Expected HTTP 422 with unresolved redeployment locked.")); }
            Session->ReconcileUnknown();
            return false;
        case 4:
            if (State.bUnknown || State.bCanReconcile || !State.Error.Contains(TEXT("422")) || State.bLastCommandHasOutcome ||
                State.AcceptedActionCount != 1 || State.RequestType != TEXT("submit_redeploy_placement") ||
                !State.Deployment.IsSet() || !State.Deployment->Matches(Offer) || !ScoutsMatch(State, false))
            { return Finish(TEXT("Expected the unchanged offer and all five original positions after reconciliation.")); }
            Poses.Last().PositionInches = Target(Poses.Num() - 1);
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Corrected redeployment did not dispatch.")); }
            return false;
        case 5:
            if (!Accepted(State, 2) || State.Deployment.IsSet() || !ScoutsMatch(State, true))
            { return Finish(TEXT("Expected one relocation of B's five scouts without changing the counts.")); }
            return HandOff(TEXT("player-a"));
        default:
            if (State.bUnknown || !State.Error.IsEmpty() || State.ViewerPlayerId != TEXT("player-a") ||
                State.Deployment.IsSet() || State.RequestType != TEXT("select_prebattle_action") ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
                State.Options.IsEmpty() || !ScoutsMatch(State, true))
            { return Finish(TEXT("Expected relocated scouts and A's prebattle choices.")); }
            return Finish(nullptr);
        }
    }

private:
    static FVector2D Target(int32 Index)
    {
        return FVector2D(40 - 1.8 * (Index / 3), 8 + 1.8 * (Index % 3));
    }

    bool ScoutsMatch(const FLiveCoreState& State, bool bRelocated) const
    {
        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
        for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
        {
            const auto& Member = Offer.Members[Index];
            const auto* Model = State.Models.FindByPredicate([&Member](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Member.ModelId, ESearchCase::CaseSensitive); });
            const FVector2D Expected = bRelocated ? Target(Index) : FVector2D(3 + 1.8 * (Index / 3), 3 + 1.8 * (Index % 3));
            if (!Model || Model->OwnerPlayerId != Offer.PlayerId || Model->RadiusInches != Member.RadiusInches ||
                Model->FacingDegrees != 180 || !Model->PositionInches.Equals(FVector(Expected, 0), 1.e-9))
            { return false; }
        }
        return true;
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return !State.bUnknown && State.Error.IsEmpty() && State.ViewerPlayerId == TEXT("player-b") &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count;
    }

    bool HandOff(const TCHAR* TargetPlayer)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Redeployment handoff failed.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || Curtain.HandoffTargetPlayerId != TargetPlayer || !Curtain.ViewerPlayerId.IsEmpty() ||
            Curtain.Deployment.IsSet() || !Curtain.Models.IsEmpty() || !Curtain.Options.IsEmpty())
        { return Finish(TEXT("Former viewer state remained during handoff.")); }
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
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
    int32 Step = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRedeploymentRealTest,
    "Warhammer.LiveCore.Deployment.RedeploymentSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRedeploymentRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4R_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4r-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable redeployment game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FRedeploymentSessionCheck(this, Id));
    return true;
}
#endif
