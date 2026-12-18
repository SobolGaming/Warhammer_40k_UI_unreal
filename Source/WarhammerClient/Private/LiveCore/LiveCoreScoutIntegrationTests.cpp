#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p4_scout.py stops before A chooses a prebattle action. Exercise the
// live client from there and leave B's next decision untouched.
class FScoutSessionCheck final : public IAutomationLatentCommand
{
public:
    FScoutSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Scout move timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || State.SessionRevision != State.ProjectionRevision)
        { return Finish(TEXT("Expected a verified player projection.")); }
        switch (Step)
        {
        case EStep::Select:
        {
            const FString Choice = TEXT("scout_move:army-alpha:scout-redeploy-unit");
            if (State.ViewerPlayerId != TEXT("player-a") || !HasChoice(State, Choice) ||
                State.Models.Num() != 10 || State.UnplacedModelCount != 4)
            { return Finish(TEXT("Expected A's Scout choice with ten placed and four unplaced models.")); }
            Originals = State.Models;
            Step = EStep::Offer;
            Session->SelectOfferedOption(Choice);
            return false;
        }
        case EStep::Offer:
            if (!Accepted(State, 1) || State.RequestType != TEXT("submit_scout_move") ||
                !State.Options.IsEmpty() || !State.Deployment.IsSet() || !State.Deployment->IsScoutMove() ||
                State.Deployment->ScoutDistanceInches != 6 || State.Deployment->Members.Num() != 5 ||
                State.Deployment->PlayerId != TEXT("player-a") || State.Deployment->UnitId != TEXT("army-alpha:scout-redeploy-unit"))
            { return Finish(TEXT("Expected A's five-model Scout move request.")); }
            Offer = State.Deployment.GetValue();
            if (!BoardMatches(State, false)) { return Finish(TEXT("Selection changed the starting positions.")); }
            for (int32 Index = 0; Index < Offer.Members.Num(); ++Index)
            {
                Poses.Add(FLiveCoreDeploymentPose{Offer.Members[Index].ModelId, Target(Index), 0});
            }
            // Keep all five endpoints fixed. Only the first Scout's detour exceeds six inches.
            Poses[0].Waypoints = {{FVector2D(12, 50), 0}};
            Step = EStep::Locked;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Invalid Scout move did not dispatch.")); }
            return false;
        case EStep::Locked:
            if (!State.bUnknown || !State.bCanReconcile || State.LastHttpStatus != 422 ||
                State.LastOutcomeCode != TEXT("proposal_invalid") || !State.Error.Contains(TEXT("422")) ||
                State.Deployment.IsSet() || !State.Options.IsEmpty() || State.bLastCommandHasOutcome ||
                State.AcceptedActionCount != 1 || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Expected HTTP 422 with further actions locked.")); }
            Step = EStep::Recovered;
            Session->ReconcileUnknown();
            return false;
        case EStep::Recovered:
            if (State.bUnknown || State.bCanReconcile || State.bLastCommandHasOutcome || !State.Error.Contains(TEXT("422")) ||
                State.AcceptedActionCount != 1 || State.RequestType != TEXT("submit_scout_move") ||
                !State.Deployment.IsSet() || !State.Deployment->Matches(Offer) || !BoardMatches(State, false))
            { return Finish(TEXT("Expected the same Scout offer with no partial movement after reconciliation.")); }
            Poses[0].Waypoints = {{FVector2D(3, 50.1), 0}, {FVector2D(5, 50.1), 0}};
            Step = EStep::Moved;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Corrected Scout move did not dispatch.")); }
            return false;
        case EStep::Moved:
        {
            if (!Accepted(State, 2) || State.Deployment.IsSet() || !State.Options.IsEmpty() || !BoardMatches(State, true))
            { return Finish(TEXT("Expected A's five accepted Scout endpoints and no further controls for A.")); }
            if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Scout handoff failed.")); }
            const auto& Curtain = Session->GetState();
            if (!Curtain.bHandoffPending || Curtain.HandoffTargetPlayerId != TEXT("player-b") ||
                !Curtain.ViewerPlayerId.IsEmpty() || Curtain.Deployment.IsSet() || !Curtain.Models.IsEmpty() ||
                !Curtain.Options.IsEmpty())
            { return Finish(TEXT("Former viewer state remained during handoff.")); }
            Step = EStep::OtherViewer;
            Session->ContinuePlayerHandoff();
            return false;
        }
        case EStep::OtherViewer:
            if (State.ViewerPlayerId != TEXT("player-b") || !BoardMatches(State, true) ||
                !HasChoice(State, TEXT("scout_move:army-beta:scout-redeploy-unit")) ||
                !HasChoice(State, TEXT("complete_prebattle_actions")))
            { return Finish(TEXT("Expected B's prebattle choices and the same moved models.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Scout test stage."));
    }

private:
    static bool HasChoice(const FLiveCoreState& State, const FString& Choice)
    {
        return !State.bUnknown && State.Error.IsEmpty() && !State.Deployment.IsSet() &&
            State.RequestType == TEXT("select_prebattle_action") &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.ContainsByPredicate([&Choice](const FLiveCoreOption& Item)
                { return Item.bAvailable && Item.Id.Equals(Choice, ESearchCase::CaseSensitive); });
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return !State.bUnknown && State.Error.IsEmpty() && State.ViewerPlayerId == TEXT("player-a") &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count;
    }

    static FVector2D Target(int32 Index)
    {
        return FVector2D(6 + 1.8 * (Index / 3), 50 + 1.8 * (Index % 3));
    }

    bool BoardMatches(const FLiveCoreState& State, bool bMoved) const
    {
        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
        int32 Scouts = 0;
        for (const auto& Start : Originals)
        {
            const auto* Model = State.Models.FindByPredicate([&Start](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Start.Id, ESearchCase::CaseSensitive); });
            if (!Model || Model->OwnerPlayerId != Start.OwnerPlayerId || Model->RadiusInches != Start.RadiusInches ||
                Model->FacingDegrees != Start.FacingDegrees) { return false; }
            FVector Expected = Start.PositionInches;
            if (Start.OwnerPlayerId == Offer.PlayerId)
            {
                const int32 Index = Offer.Members.IndexOfByPredicate([&Start](const FLiveCoreDeploymentMember& Member)
                    { return Member.ModelId.Equals(Start.Id, ESearchCase::CaseSensitive); });
                if (Index == INDEX_NONE || Offer.Members[Index].RadiusInches != Start.RadiusInches ||
                    Start.FacingDegrees != 0 || !Start.PositionInches.Equals(FVector(Target(Index), 0) - FVector(4, 0, 0), 1.e-9))
                { return false; }
                if (bMoved) { Expected = FVector(Target(Index), 0); }
                ++Scouts;
            }
            if (!Model->PositionInches.Equals(Expected, 1.e-9)) { return false; }
        }
        return Scouts == Offer.Members.Num();
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Select, Offer, Locked, Recovered, Moved, OtherViewer };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Select;
    TArray<FLiveCoreModel> Originals;
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutRealTest,
    "Warhammer.LiveCore.Deployment.ScoutSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreScoutRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4S_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4s-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Scout game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FScoutSessionCheck(this, Id));
    return true;
}
#endif
