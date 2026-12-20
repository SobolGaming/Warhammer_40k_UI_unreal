#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

struct FLiveCoreOverwatchTestAccess
{
    int32 Posts = 0;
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
        };
    }
};

namespace
{
class FOverwatchSessionCheck final : public IAutomationLatentCommand
{
public:
    FOverwatchSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInCore494 = false)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bCore494(bInCore494) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0) { return Finish(TEXT("Overwatch check timed out.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.Models.Num() != 10 || State.Deployment ||
            State.Counteroffensive || Requests.bUnexpected || Requests.Posts != (Submitted ? 1 : 0))
        { return Finish(TEXT("Unexpected board, scope or number of commands.")); }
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
    enum class EStep { PlayerA, PlayerB, Refreshed, Rejected, Accepted, Returned };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bCore494;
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
#endif
