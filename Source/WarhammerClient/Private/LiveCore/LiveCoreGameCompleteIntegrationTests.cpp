#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreGameCompleteIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FinalResultSummary;

class FCompletedGameCheck final : public IAutomationLatentCommand
{
public:
    FCompletedGameCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Session(FLiveCoreSession::Create()), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (Step == EStep::Start)
        {
            Step = EStep::OpenA;
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 120.0) { return Finish(TEXT("Timed out reading the completed game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::RefreshA;
        const auto Summary = FinalResultSummary(State);
        if (Summary.IsEmpty() || State.LastHttpStatus != 200 || State.AcceptedActionCount != 0 ||
            !State.Error.IsEmpty() || State.bLastCommandHasOutcome || State.bUnknown || State.bCanReconcile ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.Models.Num() != 2 ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::GameComplete || !State.FinalResult ||
            State.FinalResult->BattleRound != 5 || !Session->CanBeginPlayerHandoff() ||
            !State.RequestId.IsEmpty() || !State.RequestType.IsEmpty() || !State.Options.IsEmpty() || State.Deployment)
        { return Finish(TEXT("Expected the read-only round-five result and both vehicles.")); }

        if (Step == EStep::OpenA) { Expected = Summary; }
        if (!Summary.Equals(Expected, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Players received different outcomes.")); }
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        {
            Revision = State.SessionRevision;
            Delivery = State.ProjectionVersion;
            Step = bA ? EStep::RefreshA : EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || State.FinalResult || !FinalResultSummary(State).IsEmpty() ||
                Session->CanBeginPlayerHandoff() || State.DecisionPresentation != Presentation::Unavailable)
            { return Finish(TEXT("Refresh retained a stale result.")); }
            return false;
        }
        if (State.SessionRevision != Revision || State.ProjectionRevision != Revision)
        { return Finish(TEXT("Refresh changed the player's final revision.")); }
        if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("No fresh projection.")); }
        if (!bA) { return Finish(nullptr); }
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || State.FinalResult || State.PublicPoints ||
            !State.Models.IsEmpty() || !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() || !FinalResultSummary(State).IsEmpty())
        { return Finish(TEXT("Viewer data survived handoff.")); }
        Step = EStep::OpenB;
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    enum class EStep { Start, OpenA, RefreshA, OpenB, RefreshB };

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    TSharedRef<FLiveCoreSession> Session;
    double Started;
    EStep Step = EStep::Start;
    FString Expected;
    int64 Revision = -1;
    uint64 Delivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreGameCompleteRealTest,
    "Warhammer.LiveCore.Battle.GameCompleteSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreGameCompleteRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5COMPLETE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a completed vehicle game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreGameCompleteIntegration::FCompletedGameCheck(this, Id));
    return true;
}
#endif
