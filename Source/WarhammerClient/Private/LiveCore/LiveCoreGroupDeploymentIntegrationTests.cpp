#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// The opening choices use Core 49.3's canonical deployment recipe. Every
// mutation, including the invalid group, goes through the live client API.
class FGroupDeploymentSessionCheck final : public IAutomationLatentCommand
{
public:
    FGroupDeploymentSessionCheck(FAutomationTestBase* InTest, FString InEndpoint)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->CreateAndStart(Endpoint);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Group deployment timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || State.SessionRevision != State.ProjectionRevision)
        { return Finish(TEXT("Expected a verified player session at the current revision.")); }
        switch (Step)
        {
        case EStep::Setup:
            return AdvanceSetup(State);
        case EStep::Offer:
        {
            if (!Accepted(State, 1) || !State.Deployment.IsSet() || State.Deployment->Members.Num() != 5 ||
                State.Deployment->PlayerId != TEXT("player-b") || State.Deployment->UnitId != TEXT("army-beta:scout-redeploy-unit") ||
                !State.Options.IsEmpty() || !State.Models.IsEmpty() || State.UnplacedModelCount != 14)
            { return Finish(TEXT("Expected five offered scouts and no placed models.")); }
            Offer = State.Deployment.GetValue();
            const FVector2D Inputs[] = {{3, 3}, {3, 4.8}, {3, 6.6}, {4.8, 3}, {4.8, 45}};
            for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
            {
                Poses.Add(FLiveCoreDeploymentPose{Offer.Members[Index].ModelId, Inputs[Index], 180});
            }
            Step = EStep::Locked;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Invalid group did not dispatch.")); }
            return false;
        }
        case EStep::Locked:
            if (!State.bUnknown || !State.bCanReconcile || State.LastHttpStatus != 422 ||
                State.LastOutcomeCode != TEXT("proposal_invalid") || State.Deployment.IsSet() || !State.Options.IsEmpty() ||
                State.bLastCommandHasOutcome || State.AcceptedActionCount != 1 || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Expected an unbound group 422 with mutations locked.")); }
            Step = EStep::Recovered;
            Session->ReconcileUnknown();
            return false;
        case EStep::Recovered:
            if (State.bUnknown || State.bCanReconcile || !State.Deployment.IsSet() || !State.Deployment->Matches(Offer) ||
                State.bLastCommandHasOutcome || !State.Error.Contains(TEXT("422")) || State.AcceptedActionCount != 1 ||
                !State.Models.IsEmpty() || State.UnplacedModelCount != 14)
            { return Finish(TEXT("Expected the exact original offer with no partial placements.")); }
            Poses.Last().PositionInches.Y = 4.8;
            Step = EStep::Placed;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Corrected group did not dispatch.")); }
            return false;
        case EStep::Placed:
            if (!Accepted(State, 2) || State.ViewerPlayerId != TEXT("player-b") || State.ProjectionRevision <= Offer.Revision ||
                !HasPlacedGroup(State))
            { return Finish(TEXT("Expected one accepted group and five authoritative scouts for B.")); }
            Step = EStep::OtherViewer;
            return HandOff(TEXT("player-a"));
        case EStep::OtherViewer:
            // Player A has its own revision namespace.
            if (State.bUnknown || !State.Error.IsEmpty() || State.ViewerPlayerId != TEXT("player-a") ||
                !HasPlacedGroup(State) || State.RequestType != TEXT("select_deployment_unit") ||
                !Offered(State, TEXT("deploy:army-alpha:deep-strike-unit")))
            { return Finish(TEXT("Expected the same scouts and the next deployment choice for A.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected deployment test stage."));
    }

private:
    static bool Offered(const FLiveCoreState& State, const TCHAR* Choice)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.ContainsByPredicate([Choice](const FLiveCoreOption& Item)
                { return Item.bAvailable && Item.Id.Equals(Choice, ESearchCase::CaseSensitive); });
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return !State.bUnknown && State.Error.IsEmpty() && State.bLastCommandHasOutcome &&
            State.bLastCommandAccepted && State.bLastCommandCommitted && State.AcceptedActionCount == Count;
    }

    bool AdvanceSetup(const FLiveCoreState& State)
    {
        struct FChoice { const TCHAR* Player; const TCHAR* Request; const TCHAR* Option; };
        static const FChoice Choices[] = {
            {TEXT("player-a"), TEXT("select_secondary_missions"), TEXT("fixed:assassination:bring_it_down")},
            {TEXT("player-b"), TEXT("select_secondary_missions"), TEXT("fixed:assassination:bring_it_down")},
            {TEXT("player-a"), TEXT("select_reserve_declaration"), TEXT("complete_reserve_declarations")},
            {TEXT("player-b"), TEXT("select_deployment_unit"), TEXT("deploy:army-beta:scout-redeploy-unit")}
        };
        const FChoice& Choice = Choices[ChoiceIndex];
        if (bAwaitingChoice)
        {
            if (!Accepted(State, 1)) { return Finish(TEXT("Setup choice was not committed.")); }
            bAwaitingChoice = false;
            return HandOff(Choice.Player);
        }
        if (State.bUnknown || !State.Error.IsEmpty() || State.ViewerPlayerId != Choice.Player ||
            State.RequestType != Choice.Request || !Offered(State, Choice.Option))
        { return Finish(TEXT("Expected the next player-scoped opening choice.")); }
        ++ChoiceIndex;
        if (ChoiceIndex == static_cast<int32>(UE_ARRAY_COUNT(Choices))) { Step = EStep::Offer; }
        else { bAwaitingChoice = true; }
        Session->SelectOfferedOption(Choice.Option);
        return false;
    }

    bool HandOff(const TCHAR* Target)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not begin the next local handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || Curtain.HandoffTargetPlayerId != Target || !Curtain.ViewerPlayerId.IsEmpty() ||
            Curtain.Deployment.IsSet() || !Curtain.Models.IsEmpty() || !Curtain.Options.IsEmpty())
        { return Finish(TEXT("Former viewer state remained during handoff.")); }
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool HasPlacedGroup(const FLiveCoreState& State) const
    {
        if (State.Deployment.IsSet() || State.Models.Num() != 5 || State.UnplacedModelCount != 9) { return false; }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto* Model = State.Models.FindByPredicate([&Pose](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Pose.ModelId, ESearchCase::CaseSensitive); });
            if (!Model || Model->OwnerPlayerId != Offer.PlayerId || Model->RadiusInches != Offer.Members[Index].RadiusInches ||
                Model->FacingDegrees != Pose.FacingDegrees || !Model->PositionInches.Equals(FVector(Pose.PositionInches, 0), 1.e-9))
            { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        // Never print credentials, runtime IDs or response bodies.
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Setup, Offer, Locked, Recovered, Placed, OtherViewer };
    FAutomationTestBase* Test;
    FString Endpoint;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Setup;
    int32 ChoiceIndex = 0;
    bool bAwaitingChoice = false;
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreGroupDeploymentRealTest,
    "Warhammer.LiveCore.Deployment.GroupSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreGroupDeploymentRealTest::RunTest(const FString& Parameters)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (!LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Opt into a dedicated loopback Core on port 19159 using WH_LIVE_CORE_TEST_URL.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FGroupDeploymentSessionCheck(this, Valid));
    return true;
}
#endif
