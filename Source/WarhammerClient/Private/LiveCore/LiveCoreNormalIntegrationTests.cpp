#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p4_normal.py leaves the first Movement decision untouched. Follow the
// public client from unit selection through the next unit choice, then stop.
class FBattleMoveSessionCheck final : public IAutomationLatentCommand
{
public:
    FBattleMoveSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInAdvance)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bAdvance(bInAdvance) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Movement test timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || State.bUnknown || State.bCanReconcile ||
            State.SessionRevision != State.ProjectionRevision || State.SessionId != Id)
        { return Finish(TEXT("Expected a verified player projection and no uncertain command.")); }

        switch (Step)
        {
        case EStep::SelectUnit:
            if (!UnitOptions(State, true) || State.Models.Num() != 10 || State.UnplacedModelCount != 4)
            { return Finish(TEXT("Expected A's placed unit and two reserve unit choices.")); }
            Originals = State.Models;
            Step = EStep::SelectAction;
            Session->SelectOfferedOption(ScoutUnit);
            return false;

        case EStep::SelectAction:
            if (!Accepted(State, 1) || State.RequestType != TEXT("select_movement_action") ||
                !HasChoice(State, ActionId()) || !BoardMatches(State, false))
            { return Finish(TEXT("Expected A's movement option and unchanged starts.")); }
            Step = EStep::Offer;
            Session->SelectOfferedOption(ActionId());
            return false;

        case EStep::Offer:
            if (!Accepted(State, 2) || !HasExpectedOffer(State) || !BoardMatches(State, false))
            { return Finish(TEXT("Expected A's five-model movement request.")); }
            Offer = State.Deployment.GetValue();
            for (const auto& Member : Offer.Members)
            {
                const auto* Original = Originals.FindByPredicate([&Member](const FLiveCoreModel& Model)
                    { return Model.Id.Equals(Member.ModelId, ESearchCase::CaseSensitive); });
                if (!Original || Original->OwnerPlayerId != Offer.PlayerId ||
                    Original->PositionInches != FVector(Member.StartInches, 0) ||
                    Original->FacingDegrees != Member.StartFacingDegrees || Original->RadiusInches != Member.RadiusInches)
                { return Finish(TEXT("Movement member did not match the original placed model.")); }
                if (Member.StartInches == FVector2D(2, 50)) { DetourIndex = Poses.Num(); }
                Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, Member.StartInches + FVector2D(4, 0), Member.StartFacingDegrees});
            }
            if (DetourIndex == INDEX_NONE) { return Finish(TEXT("Missing model at the fixture start.")); }
            Poses[DetourIndex].Waypoints = {{FVector2D(bAdvance ? 16 : 12, 50), 0}};
            Step = EStep::Rejected;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Invalid movement did not dispatch.")); }
            return false;

        case EStep::Rejected:
            // The automatic projection GET has its own HTTP status. Verify the
            // retained command diagnostic and the new request it produced.
            if (!State.bLastCommandHasOutcome || State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 2 || State.LastOutcomeCode != TEXT("proposal_invalid") ||
                !State.RecordedCommandError.Contains(TEXT("HTTP 422")) || State.Error != State.RecordedCommandError)
            { return Finish(TEXT("Expected a recorded HTTP 422 rejection without an accepted move.")); }
            if (!HasExpectedOffer(State) || State.RequestId == Offer.RequestId || State.Deployment->Matches(Offer) ||
                State.Deployment->Members != Offer.Members || !BoardMatches(State, false))
            { return Finish(TEXT("Expected a fresh movement request with no partial movement.")); }
            if (bAdvance && (Offer.AdvanceBonusInches != State.Deployment->AdvanceBonusInches ||
                !Offer.AdvanceRollDigest.Equals(State.Deployment->AdvanceRollDigest, ESearchCase::CaseSensitive)))
            { return Finish(TEXT("Advance roll changed after rejection.")); }
            if (Session->SubmitDeployment(Offer, Poses) || State.bBusy || !HasExpectedOffer(State))
            { return Finish(TEXT("Expected the expired request to be blocked locally and the new offer retained.")); }
            Offer = State.Deployment.GetValue();
            Poses[DetourIndex].Waypoints = {{FVector2D(3, 50.1), 0}, {FVector2D(5, 50.1), 0}};
            Step = EStep::Moved;
            if (!Session->SubmitDeployment(Offer, Poses)) { return Finish(TEXT("Corrected movement did not dispatch.")); }
            return false;

        case EStep::Moved:
        {
            if (!Accepted(State, 3) || !UnitOptions(State, false) || !BoardMatches(State, true))
            { return Finish(TEXT("Expected all five endpoints with only the two reserve choices left for A.")); }
            if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Movement handoff failed.")); }
            const auto& Curtain = Session->GetState();
            if (!Curtain.bHandoffPending || Curtain.HandoffTargetPlayerId != TEXT("player-b") ||
                !Curtain.ViewerPlayerId.IsEmpty() || Curtain.Deployment.IsSet() || !Curtain.Models.IsEmpty() ||
                !Curtain.Options.IsEmpty() || !Curtain.RequestId.IsEmpty())
            { return Finish(TEXT("Former viewer state remained during handoff.")); }
            Step = EStep::OtherViewer;
            Session->ContinuePlayerHandoff();
            return false;
        }
        case EStep::OtherViewer:
            if (State.ViewerPlayerId != TEXT("player-b") || !State.Error.IsEmpty() || !BoardMatches(State, true) ||
                State.RequestType != TEXT("select_movement_unit") || State.Deployment.IsSet() || !State.Options.IsEmpty() ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor)
            { return Finish(TEXT("Expected B to see the moved models without A's controls.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected movement test stage."));
    }

private:
    static bool HasChoice(const FLiveCoreState& State, const TCHAR* Choice)
    {
        return State.Error.IsEmpty() && !State.Deployment.IsSet() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.ContainsByPredicate([Choice](const FLiveCoreOption& Item)
                { return Item.bAvailable && Item.Id.Equals(Choice, ESearchCase::CaseSensitive); });
    }

    static bool UnitOptions(const FLiveCoreState& State, bool bBefore)
    {
        return State.ViewerPlayerId == TEXT("player-a") && State.RequestType == TEXT("select_movement_unit") &&
            State.Options.Num() == (bBefore ? 3 : 2) && HasChoice(State, ScoutUnit) == bBefore &&
            HasChoice(State, TEXT("army-alpha:deep-strike-unit")) && HasChoice(State, TEXT("army-alpha:strategic-reserve-unit"));
    }

    const TCHAR* ActionId() const { return bAdvance ? TEXT("advance") : TEXT("normal_move"); }

    bool HasExpectedOffer(const FLiveCoreState& State) const
    {
        return State.RequestType == TEXT("submit_movement_proposal") && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Deployment.IsSet() &&
            (bAdvance ? State.Deployment->IsAdvance() && State.Deployment->AdvanceBonusInches > 0 &&
                !State.Deployment->AdvanceRollDigest.IsEmpty() : State.Deployment->IsNormalMove()) &&
            State.Deployment->Members.Num() == 5 &&
            State.Deployment->PlayerId == TEXT("player-a") && State.Deployment->PlayerId == State.ViewerPlayerId &&
            State.Deployment->UnitId == ScoutUnit && State.Deployment->RequestId == State.RequestId;
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() && State.ViewerPlayerId == TEXT("player-a") &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count;
    }

    bool BoardMatches(const FLiveCoreState& State, bool bMoved) const
    {
        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
        int32 MovingModels = 0;
        for (const auto& Start : Originals)
        {
            const auto* Model = State.Models.FindByPredicate([&Start](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Start.Id, ESearchCase::CaseSensitive); });
            if (!Model || Model->OwnerPlayerId != Start.OwnerPlayerId || Model->RadiusInches != Start.RadiusInches ||
                Model->FacingDegrees != Start.FacingDegrees) { return false; }
            FVector Expected = Start.PositionInches;
            if (Start.OwnerPlayerId == TEXT("player-a"))
            {
                if (bMoved) { Expected += FVector(4, 0, 0); }
                ++MovingModels;
            }
            if (!Model->PositionInches.Equals(Expected, 1.e-9)) { return false; }
        }
        return MovingModels == 5;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    static constexpr const TCHAR* ScoutUnit = TEXT("army-alpha:scout-redeploy-unit");
    enum class EStep { SelectUnit, SelectAction, Offer, Rejected, Moved, OtherViewer };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bAdvance;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::SelectUnit;
    TArray<FLiveCoreModel> Originals;
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
    int32 DetourIndex = INDEX_NONE;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalMoveRealTest,
    "Warhammer.LiveCore.Deployment.NormalSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNormalMoveRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4N_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4n-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Normal Move game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBattleMoveSessionCheck(this, Id, false));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAdvanceRealTest,
    "Warhammer.LiveCore.Deployment.AdvanceSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAdvanceRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4A_DISPOSABLE_SESSION"));
    // Use the same pre-movement fixture, with a separate fresh session for this test.
    const FString Prefix = TEXT("session-p4n-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Advance game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBattleMoveSessionCheck(this, Id, true));
    return true;
}
#endif
