#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
class FOverwatchSessionCheck final : public IAutomationLatentCommand
{
public:
    FOverwatchSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0) { return Finish(TEXT("Overwatch diagnostic timed out.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.Models.Num() != 10 || !State.Options.IsEmpty() ||
            State.Deployment.IsSet() || State.AcceptedActionCount != 0)
        { return Finish(TEXT("Unexpected board, viewer state or action recorded.")); }

        if (Step == EStep::Rejected)
        {
            if (!State.bUnknown || State.bCanReconcile || State.bLastCommandHasOutcome || State.Overwatch ||
                State.LastHttpStatus != 400 || State.LastOutcomeCode != TEXT("canonical_schema_invalid") ||
                !State.Error.Contains(TEXT("$.submission")) || State.SessionRevision != Original->Revision ||
                !Warhammer::LiveCore::ShowDeclineSnapshot(State, Id, TEXT("player-b"), SubmittedVersion) ||
                Warhammer::LiveCore::CanInspect(State) || Session->CanBeginPlayerHandoff() || Session->DeclineOverwatch(*Original))
            { return Finish(TEXT("Expected a retained unresolved decline and the specific Core 49.3 schema error.")); }
            return Finish(nullptr);
        }
        if (State.bUnknown || !State.Error.IsEmpty() || State.UnplacedModelCount != 4 ||
            State.RequestType != TEXT("submit_stratagem_target_proposal"))
        { return Finish(TEXT("Missing end-of-Movement reaction.")); }
        if (Step == EStep::PlayerA)
        {
            if (State.ViewerPlayerId != TEXT("player-a") || State.Overwatch ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || !Session->BeginPlayerHandoff() ||
                !State.bHandoffPending || !State.Models.IsEmpty() || !State.RequestId.IsEmpty())
            { return Finish(TEXT("Unexpected response control or handoff disclosure.")); }
            Step = EStep::PlayerB;
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (State.ViewerPlayerId != TEXT("player-b") || !State.Overwatch ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Overwatch)
        { return Finish(TEXT("B did not receive the diagnostic offer.")); }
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
            Session->DeclineOverwatch(*Original) || !Session->DeclineOverwatch(*Current))
        { return Finish(TEXT("Only the fresh offer may dispatch.")); }
        Step = EStep::Rejected;
        return false;
    }

private:
    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }
    enum class EStep { PlayerA, PlayerB, Refreshed, Rejected };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    uint64 SubmittedVersion = 0;
    TSharedPtr<const FLiveCoreOverwatchOffer> Original;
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
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Fire Overwatch game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FOverwatchSessionCheck(this, Id));
    return true;
}
#endif
