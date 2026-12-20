#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreStratagemReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

struct FLiveCoreOverwatchTestAccess
{
    int32 Posts = 0;
    int32 ProjectionReadsAfterPost = 0;
    static bool RetainedUse(const FLiveCoreSession& Client, const FLiveCoreDeclineOffer& Offer)
    {
        const auto& Command = Client.PendingCommand;
        return Command.IsSet() && Command->bOverwatchUse && !Command->bCounterUse && !Command->bStratagemDecline &&
            !Command->Id.IsEmpty() && Command->ExpectedRevision == Offer.Revision &&
            Command->ViewerPlayerId.Equals(Offer.ViewerId, ESearchCase::CaseSensitive);
    }

    bool bUnexpected = false;

    void Observe(FLiveCoreSession& Client, const FString& Id)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, Base](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bAdmin) { bUnexpected = true; }
            if (bMutation)
            {
                ++Posts;
                if (Verb != TEXT("POST") || Path != Base + TEXT("/commands")) { bUnexpected = true; }
            }
            else if (Verb != TEXT("GET") || (Path != Base && Path != Base + TEXT("/projection"))) { bUnexpected = true; }
            else if (Posts && Path == Base + TEXT("/projection")) { ++ProjectionReadsAfterPost; }
        };
    }
};

namespace
{
class FOverwatchSessionCheck final : public IAutomationLatentCommand
{
public:
    FOverwatchSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInCore494 = false, bool bInUse = false)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bCore494(bInCore494), bUse(bInUse)
    {
        if (bUse) { Step = EStep::PlayerB; }
    }

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            if (bUse)
            {
                Session->OnChanged.BindLambda([this]()
                {
                    const auto& Current = Session->GetState();
                    if (Step == EStep::Accepted && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                    { ReceiptStatus = Current.LastHttpStatus; }
                });
            }
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, bUse ? TEXT("player-b") : TEXT("player-a"));
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0) { return Finish(TEXT("Overwatch check timed out.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.Models.Num() != 10 || State.Deployment ||
            State.Counteroffensive || Requests.bUnexpected || Requests.Posts != (Submitted ? 1 : 0))
        { return Finish(TEXT("Unexpected board, scope or number of commands.")); }
        if (bUse) { return CheckUse(State); }
        if (bCore494 && (!State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0))
        { return Finish(TEXT("Expected both players to retain one CP and zero VP.")); }
        if (Step == EStep::Accepted || Step == EStep::Returned) { return CheckShooting(State); }
        if (!State.Options.IsEmpty() || State.AcceptedActionCount != 0)
        { return Finish(TEXT("Unexpected options or accepted action.")); }

        if (Step == EStep::Rejected)
        {
            if (!State.bUnknown || State.bCanReconcile || State.bLastCommandHasOutcome || State.Overwatch ||
                State.LastHttpStatus != 400 || State.LastOutcomeCode != TEXT("canonical_schema_invalid") ||
                !State.Error.Contains(TEXT("$.submission")) || State.SessionRevision != Original->Revision ||
                !Warhammer::LiveCore::ShowDeclineSnapshot(State, Id, TEXT("player-b"), SubmittedVersion) ||
                Warhammer::LiveCore::CanInspect(State) || Session->CanBeginPlayerHandoff() || Session->DeclineStratagem(*Original))
            { return Finish(TEXT("Expected a retained unresolved decline and the specific Core 49.3 schema error.")); }
            return Finish(nullptr);
        }
        if (State.bUnknown || !State.Error.IsEmpty() || State.UnplacedModelCount != 4 ||
            State.RequestType != TEXT("submit_stratagem_target_proposal"))
        { return Finish(TEXT("Missing end-of-Movement reaction.")); }
        if (Step == EStep::PlayerA)
        {
            OriginalRevisionA = State.ProjectionRevision;
            if (State.ViewerPlayerId != TEXT("player-a") || State.Overwatch ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || !Session->BeginPlayerHandoff() ||
                !State.bHandoffPending || !State.Models.IsEmpty() || !State.RequestId.IsEmpty())
            { return Finish(TEXT("Unexpected response control or handoff disclosure.")); }
            Step = EStep::PlayerB;
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (State.ViewerPlayerId != TEXT("player-b") || !State.Overwatch ||
            State.Overwatch->bDiagnostic == bCore494 || State.DecisionPresentation != ELiveCoreDecisionPresentation::Overwatch)
        { return Finish(TEXT("B did not receive the expected version of the offer.")); }
        if (Step == EStep::PlayerB)
        {
            Original = State.Overwatch;
            Step = EStep::Refreshed;
            Session->Refresh();
            return false;
        }
        const auto Current = State.Overwatch;
        SubmittedVersion = State.ProjectionVersion;
        if (Original->Revision != Current->Revision || !Original->RequestId.Equals(Current->RequestId, ESearchCase::CaseSensitive) ||
            Session->DeclineStratagem(*Original) || !Session->DeclineStratagem(*Current))
        { return Finish(TEXT("Only the fresh offer may dispatch.")); }
        Submitted = Current;
        if (!State.bBusy || State.CurrentDecline() || !State.RequestId.IsEmpty() || State.PublicPoints ||
            Requests.Posts != 1 || Session->DeclineStratagem(*Submitted) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("The pending command must prevent further choices.")); }
        Step = bCore494 ? EStep::Accepted : EStep::Rejected;
        return false;
    }

private:
    enum class EStep { PlayerA, PlayerB, Refreshed, ReturnB, Rejected, Accepted, Returned };

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.Overwatch || State.CurrentDecline() || State.PublicPoints || Review.Matches(State) ||
            Review.Confirm(*Session) || !State.PublicArmyRosters.IsEmpty())
        { return Finish(TEXT("Handoff retained a player's display or reviewed action.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckUse(const FLiveCoreState& State)
    {
        using Presentation = ELiveCoreDecisionPresentation;
        const bool bPlayerA = Step == EStep::PlayerA || Step == EStep::Returned;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
            !State.ViewerPlayerId.Equals(bPlayerA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) ||
            (State.Shooting && (bPlayerA || !Submitted)) ||
            !State.Options.IsEmpty() || State.RequestId.IsEmpty() || State.UnplacedModelCount != 4 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != (Submitted ? 0 : 1) ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0)
        { return Finish(TEXT("Unexpected Movement viewer, editor, CP or VP.")); }
        if (Submitted)
        {
            if (ReceiptStatus != 200 || !State.RequestType.Equals(TEXT("submit_shooting_declaration"), ESearchCase::CaseSensitive) ||
                State.CurrentDecline() || State.Overwatch || Review.Matches(State) || Review.Begin(State) ||
                !LiveCoreProtocol::MakeStratagemUse(State, *Submitted, TEXT("stale-use")).IsEmpty() ||
                Session->DeclineStratagem(*Submitted) || Requests.ProjectionReadsAfterPost != (bPlayerA ? 2 : 1))
            { return Finish(TEXT("Expected one paid response and an unanswered shooting declaration in Movement.")); }
            if (bPlayerA)
            {
                if (State.DecisionPresentation != Presentation::OtherActor || State.ProjectionRevision <= OriginalRevisionA ||
                    State.bLastCommandHasOutcome || State.AcceptedActionCount != 0)
                { return Finish(TEXT("Expected A to wait for B's shooting declaration.")); }
                Test->AddInfo(TEXT("B reviewed and cancelled, refreshed, handed off and confirmed once. ")
                    TEXT("One HTTP 200 acceptance. A has 1 CP and B has 0 CP. B's declaration remains unanswered."));
                return Finish(nullptr);
            }
            if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting ||
                !State.Shooting->bOverwatchSnap || State.Shooting->EligibleCount != 4 ||
                !State.bLastCommandHasOutcome || !State.bLastCommandCommitted || !State.bLastCommandAccepted ||
                State.AcceptedActionCount != 1 || State.ProjectionRevision <= Submitted->Revision ||
                State.ProjectionVersion <= SubmittedVersion || State.RequestId.Equals(Submitted->RequestId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected acceptance, refreshed CP and B's pending Snap Shooting declaration.")); }
            return Handoff(State, EStep::Returned);
        }
        if (State.bLastCommandHasOutcome || State.AcceptedActionCount ||
            !State.RequestType.Equals(TEXT("submit_stratagem_target_proposal"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected response before confirmation.")); }
        if (bPlayerA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Overwatch ||
                Review.Matches(State) || Review.Confirm(*Session) || LiveCoreProtocol::ReviewableStratagem(State))
            { return Finish(TEXT("A must wait for B without seeing B's controls.")); }
            OriginalRevisionA = State.ProjectionRevision;
            return Handoff(State, EStep::ReturnB);
        }

        const auto* Target = LiveCoreProtocol::ReviewableStratagem(State);
        if (!Target || !State.Overwatch || Target->Cost != 1 ||
            !Target->UnitId.Equals(TEXT("army-beta:scout-redeploy-unit"), ESearchCase::CaseSensitive) ||
            Review.Confirm(*Session) || (Original && (Original->Revision != State.SessionRevision ||
                !Original->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
                !LiveCoreProtocol::MakeStratagemUse(State, *Original, TEXT("stale-use")).IsEmpty() ||
                Session->DeclineStratagem(*Original))))
        { return Finish(TEXT("Expected only the current unvalidated shooter proposal for B.")); }
        Review.Cancel();
        if (!Review.Begin(State) || !Review.Matches(State)) { return Finish(TEXT("Review unavailable.")); }
        if (Step == EStep::PlayerB)
        {
            Review.Cancel();
            if (Review.Confirm(*Session) || !Review.Begin(State) || Requests.Posts || State.bBusy)
            { return Finish(TEXT("Cancelling must keep the offer and spend nothing.")); }
            Original = State.Overwatch;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || State.CurrentDecline() || Review.Matches(State))
            { return Finish(TEXT("Refresh retained the review.")); }
            return false;
        }
        if (Step == EStep::Refreshed)
        {
            Original = State.Overwatch;
            return Handoff(State, EStep::PlayerA);
        }
        Submitted = State.Overwatch;
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::Accepted;
        if (!Review.Confirm(*Session) || !State.bBusy || State.CurrentDecline() || !State.RequestId.IsEmpty() ||
            State.PublicPoints || !Requests.RetainedUse(*Session, *Submitted) || Review.Confirm(*Session) ||
            Session->DeclineStratagem(*Submitted) || Session->CanBeginPlayerHandoff() || Requests.Posts != 1)
        { return Finish(TEXT("Expected exactly one pending Fire Overwatch use with both responses retired.")); }
        return false;
    }

    bool CheckShooting(const FLiveCoreState& State)
    {
        using Presentation = ELiveCoreDecisionPresentation;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 ||
            State.CurrentDecline() || State.UnplacedModelCount != 4 || State.RequestId.IsEmpty() ||
            !State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) ||
            Session->DeclineStratagem(*Submitted))
        { return Finish(TEXT("Expected a fresh Shooting projection without any remaining reaction control.")); }
        if (Step == EStep::Accepted)
        {
            if (State.ViewerPlayerId != TEXT("player-b") || State.DecisionPresentation != Presentation::OtherActor ||
                !State.Options.IsEmpty() || !State.bLastCommandHasOutcome || !State.bLastCommandCommitted ||
                !State.bLastCommandAccepted || State.AcceptedActionCount != 1 ||
                State.ProjectionRevision <= Submitted->Revision || State.ProjectionVersion <= SubmittedVersion ||
                State.RequestId.Equals(Submitted->RequestId, ESearchCase::CaseSensitive) ||
                !Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.SessionId.IsEmpty() ||
                !State.Models.IsEmpty() || State.PublicPoints || !State.RequestId.IsEmpty() || Session->DeclineStratagem(*Submitted))
            { return Finish(TEXT("Expected one committed decline, B waiting and a private handoff.")); }
            Step = EStep::Returned;
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (State.ViewerPlayerId != TEXT("player-a") || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.ProjectionRevision <= OriginalRevisionA || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.Options.Num() != 2 || !State.Options[0].bAvailable || !State.Options[1].bAvailable ||
            !State.Options[0].Id.Equals(TEXT("army-alpha:scout-redeploy-unit"), ESearchCase::CaseSensitive) ||
            !State.Options[1].Id.Equals(TEXT("complete_shooting_phase"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("A did not receive the two unanswered Shooting choices.")); }
        Test->AddInfo(TEXT("B declined Fire Overwatch once. A's Shooting selection remains unanswered."));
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
    bool bCore494;
    bool bUse;
    int32 ReceiptStatus = -1;
    FLiveCoreStratagemReview Review;
    FLiveCoreOverwatchTestAccess Requests;
    int64 OriginalRevisionA = -1;
    TSharedPtr<const FLiveCoreDeclineOffer> Submitted;
    TSharedPtr<FLiveCoreSession> Session;
    uint64 SubmittedVersion = 0;
    TSharedPtr<const FLiveCoreDeclineOffer> Original;
    EStep Step = EStep::PlayerA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchRealTest,
    "Warhammer.LiveCore.Reaction.OverwatchSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOverwatchRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RX_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4rx-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core493 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Fire Overwatch game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FOverwatchSessionCheck(this, Id));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatch494RealTest,
    "Warhammer.LiveCore.Reaction.OverwatchDecline494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOverwatch494RealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5OW494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5ow494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Select Core 49.4.0 and prepare a fresh Overwatch game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FOverwatchSessionCheck(this, Id, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchUse494RealTest,
    "Warhammer.LiveCore.Reaction.OverwatchUse494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOverwatchUse494RealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5OWUSE494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5owuse494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Select Core 49.4.0 and prepare a fresh Fire Overwatch use on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FOverwatchSessionCheck(this, Id, true, true));
    return true;
}
#endif
