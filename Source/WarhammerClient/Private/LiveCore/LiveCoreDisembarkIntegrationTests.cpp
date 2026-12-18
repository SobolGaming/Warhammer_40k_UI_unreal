#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// The disposable game starts at A's placement offer. Tactical keeps the passenger
// active. Rapid follows the carrier's Normal Move and completes the activation.
class FDisembarkSessionCheck final : public IAutomationLatentCommand
{
public:
    FDisembarkSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInRapid)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bRapid(bInRapid) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Disembark timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!State.bHasSession || State.bHandoffPending || State.bUnknown || State.bCanReconcile ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.SessionRevision != State.ProjectionRevision ||
            State.LastHttpStatus != 200 || !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            State.Phase != TEXT("battle / movement") || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected the current viewer's Movement projection and no uncertain command.")); }

        switch (Step)
        {
        case EStep::Open:
        {
            if (!State.Error.IsEmpty() || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 ||
                !HasOffer(State) || !HasPreparedBoard(State))
            { return Finish(TEXT("Expected the prepared Disembark offer with A's transport and five opposing scouts placed.")); }
            Originals = State.Models;
            FirstOffer = State.Deployment.GetValue();
            Poses.Add(FLiveCoreDeploymentPose{FirstOffer.Members[0].ModelId, FVector2D(bRapid ? 8.5 : 10.5, 57), 0});
            if (!BoardMatches(State, false)) { return Finish(TEXT("Expected the passenger to be unplaced.")); }
            auto Invalid = Poses;
            Invalid[0].PositionInches.X = 15;
            Step = EStep::Rejected;
            if (!Session->SubmitDeployment(FirstOffer, Invalid))
            { return Finish(TEXT("The out-of-range placement did not dispatch.")); }
            return false;
        }
        case EStep::Rejected:
        {
            // The latest HTTP status belongs to the projection GET. Inspect the
            // recorded POST outcome before trying the expired placement control.
            if (!State.bLastCommandHasOutcome || State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 0 || State.LastOutcomeCode != TEXT("proposal_invalid") ||
                !State.RecordedCommandError.Contains(TEXT("HTTP 422")) ||
                !State.RecordedCommandError.Contains(TEXT("disembark_distance"), ESearchCase::CaseSensitive) ||
                State.Error != State.RecordedCommandError)
            { return Finish(TEXT("Expected a recorded HTTP 422 disembark_distance rejection.")); }
            if (!BoardMatches(State, false) || !ExpiredControlBlocked(State) ||
                State.RequestType != TEXT("select_movement_unit") || State.Options.Num() != 2 ||
                !Choice(State, bRapid ? FString(DeepUnit) : FirstOffer.TransportUnitId))
            { return Finish(TEXT("Expected the unchanged board, blocked placement and fresh unit choices.")); }
            const auto* Passenger = Choice(State, FirstOffer.UnitId);
            if (!Passenger) { return Finish(TEXT("The passenger was unavailable for reselection.")); }
            const FString SelectedUnit = Passenger->Id;
            Step = EStep::Action;
            Session->SelectOfferedOption(SelectedUnit);
            return false;
        }
        case EStep::Action:
        {
            const auto* Disembark = Choice(State, TEXT("disembark"));
            if (!Accepted(State, 1) || !BoardMatches(State, false) ||
                State.RequestType != TEXT("select_movement_action") || State.Options.Num() != 2 ||
                !Disembark || !Choice(State, TEXT("remain_stationary")))
            { return Finish(TEXT("Expected Disembark and Remain Stationary for the reselected passenger.")); }
            const FString SelectedAction = Disembark->Id;
            Step = EStep::FreshPlacement;
            Session->SelectOfferedOption(SelectedAction);
            return false;
        }
        case EStep::FreshPlacement:
        {
            if (!Accepted(State, 2) || !BoardMatches(State, false) || !HasOffer(State) ||
                State.RequestId.Equals(FirstOffer.RequestId, ESearchCase::CaseSensitive) ||
                State.Deployment->Matches(FirstOffer) || State.Deployment->Members != FirstOffer.Members)
            { return Finish(TEXT("Expected a fresh Disembark request for the same passenger and transport.")); }
            const auto Fresh = State.Deployment.GetValue();
            if (!ExpiredControlBlocked(State) || !State.Deployment.IsSet() || !State.Deployment->Matches(Fresh))
            { return Finish(TEXT("The stale control dispatched or disrupted the new placement.")); }
            Step = EStep::Placed;
            if (!Session->SubmitDeployment(Fresh, Poses))
            { return Finish(TEXT("The corrected Disembark placement did not dispatch.")); }
            return false;
        }
        case EStep::Placed:
            if (!Accepted(State, 3) || !BoardMatches(State, true))
            { return Finish(TEXT("Expected A to see the placed passenger and six unchanged tokens.")); }
            if (!bRapid)
            {
                if (State.RequestType != TEXT("select_movement_action") || State.Options.Num() != 2 ||
                    !Choice(State, TEXT("normal_move")) || !Choice(State, TEXT("advance")))
                { return Finish(TEXT("Expected only Normal Move and Advance after Tactical Disembark.")); }
                return Finish(nullptr);
            }
            if (State.RequestType != TEXT("select_movement_unit") || State.Options.Num() != 1 || !Choice(State, DeepUnit))
            { return Finish(TEXT("Expected only A's reserve unit after Rapid Disembark.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || State.HandoffTargetPlayerId != TEXT("player-b") ||
                !State.ViewerPlayerId.IsEmpty() || !State.Models.IsEmpty() || State.UnplacedModelCount != 0 ||
                !State.RequestId.IsEmpty() || State.Deployment.IsSet() || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected a handoff to B with A's board and controls cleared.")); }
            Step = EStep::OtherViewer;
            Session->ContinuePlayerHandoff();
            return false;
        case EStep::OtherViewer:
            if (!State.Error.IsEmpty() || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 ||
                !BoardMatches(State, true) || State.RequestType != TEXT("select_movement_unit") ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                State.Deployment.IsSet() || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected B to see the passenger and unchanged tokens without A's controls.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Disembark test stage."));
    }

private:
    static constexpr const TCHAR* DeepUnit = TEXT("army-alpha:deep-strike-unit");

    bool HasOffer(const FLiveCoreState& State) const
    {
        return State.RequestType == TEXT("submit_placement_proposal") && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Deployment.IsSet() &&
            State.Deployment->IsDisembark() && !State.Deployment->IsPathMove() &&
            (bRapid ? State.Deployment->IsRapidDisembark() : State.Deployment->IsTacticalDisembark()) &&
            FCString::Strcmp(State.Deployment->DisembarkMode(), bRapid ? TEXT("rapid_disembark") : TEXT("tactical_disembark")) == 0 &&
            FCString::Strcmp(State.Deployment->TransportMovementStatus(), bRapid ? TEXT("normal_move") : TEXT("not_moved")) == 0 &&
            State.Deployment->Members.Num() == 1 && !State.Deployment->TransportDigest.IsEmpty() &&
            State.Deployment->UnitId.Equals(TEXT("army-alpha:passenger-unit"), ESearchCase::CaseSensitive) &&
            State.Deployment->TransportUnitId.Equals(TEXT("army-alpha:transport-unit"), ESearchCase::CaseSensitive) &&
            State.Deployment->PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) &&
            State.Deployment->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive);
    }

    bool HasPreparedBoard(const FLiveCoreState& State) const
    {
        if (State.Models.Num() != 6 || State.UnplacedModelCount != (bRapid ? 4 : 1)) { return false; }
        int32 Transports = 0;
        for (const auto& Model : State.Models)
        {
            if (Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) { continue; }
            if (!Model.OwnerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
                Model.PositionInches != FVector(bRapid ? 5 : 7, 57, 0) || Model.FacingDegrees != 0) { return false; }
            ++Transports;
        }
        return Transports == 1;
    }

    static const FLiveCoreOption* Choice(const FLiveCoreState& State, const FString& OptionId)
    {
        if (State.Deployment.IsSet() || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions)
        { return nullptr; }
        return State.Options.FindByPredicate([&OptionId](const FLiveCoreOption& Item)
            { return Item.bAvailable && Item.Id.Equals(OptionId, ESearchCase::CaseSensitive); });
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count;
    }

    bool ExpiredControlBlocked(const FLiveCoreState& State) const
    {
        const FString Request = State.RequestId;
        const uint64 Version = State.ProjectionVersion;
        const int64 Revision = State.SessionRevision;
        const FString RecordedError = State.RecordedCommandError;
        return !Session->SubmitDeployment(FirstOffer, Poses) && !State.bBusy && !State.bUnknown &&
            State.RequestId.Equals(Request, ESearchCase::CaseSensitive) && State.ProjectionVersion == Version &&
            State.SessionRevision == Revision && State.RecordedCommandError == RecordedError;
    }

    bool BoardMatches(const FLiveCoreState& State, bool bPlaced) const
    {
        // Reserve models have no tokens. The HTTP fixture checks their full rows.
        const int32 InReserve = bRapid ? 3 : 0;
        if (State.Models.Num() != (bPlaced ? 7 : 6) || State.UnplacedModelCount != InReserve + (bPlaced ? 0 : 1))
        { return false; }
        const auto Find = [&State](const FString& ModelId)
        {
            return State.Models.FindByPredicate([&ModelId](const FLiveCoreModel& Item)
                { return Item.Id.Equals(ModelId, ESearchCase::CaseSensitive); });
        };
        for (const auto& Start : Originals)
        {
            const auto* Model = Find(Start.Id);
            if (!Model || !Model->OwnerPlayerId.Equals(Start.OwnerPlayerId, ESearchCase::CaseSensitive) ||
                Model->PositionInches != Start.PositionInches || Model->RadiusInches != Start.RadiusInches ||
                Model->FacingDegrees != Start.FacingDegrees) { return false; }
        }
        const auto& Pose = Poses[0];
        const auto* Passenger = Find(Pose.ModelId);
        if (!bPlaced) { return Passenger == nullptr; }
        return Passenger && Passenger->OwnerPlayerId.Equals(FirstOffer.PlayerId, ESearchCase::CaseSensitive) &&
            Passenger->RadiusInches == FirstOffer.Members[0].RadiusInches &&
            Passenger->PositionInches == FVector(Pose.PositionInches, 0) && Passenger->FacingDegrees == Pose.FacingDegrees;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Open, Rejected, Action, FreshPlacement, Placed, OtherViewer };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bRapid;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Open;
    TArray<FLiveCoreModel> Originals;
    FLiveCoreDeploymentRequest FirstOffer;
    TArray<FLiveCoreDeploymentPose> Poses;
};

bool StartDisembarkTest(FAutomationTestBase* Test, ELiveCoreGroundAction Action)
{
    const bool bRapid = Action == ELiveCoreGroundAction::RapidDisembark;
    const FString Id = FPlatformMisc::GetEnvironmentVariable(
        bRapid ? TEXT("WH_P4RP_DISPOSABLE_SESSION") : TEXT("WH_P4DS_DISPOSABLE_SESSION"));
    const FString Prefix = bRapid ? TEXT("session-p4rp-") : TEXT("session-p4ds-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    {
        Test->AddError(bRapid ? TEXT("Prepare a fresh disposable Rapid Disembark game on loopback port 19159.") :
            TEXT("Prepare a fresh disposable Tactical Disembark game on loopback port 19159."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FDisembarkSessionCheck(Test, Id, bRapid));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDisembarkRealTest,
    "Warhammer.LiveCore.Placement.TacticalDisembarkSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTacticalDisembarkRealTest::RunTest(const FString& Parameters)
{
    return StartDisembarkTest(this, ELiveCoreGroundAction::TacticalDisembark);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidDisembarkRealTest,
    "Warhammer.LiveCore.Placement.RapidDisembarkSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRapidDisembarkRealTest::RunTest(const FString& Parameters)
{
    return StartDisembarkTest(this, ELiveCoreGroundAction::RapidDisembark);
}
#endif
