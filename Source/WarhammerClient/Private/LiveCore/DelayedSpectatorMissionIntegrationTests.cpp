#include "LiveCore/DelayedSpectatorSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "LiveCore/LiveCoreSession.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Http.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

namespace DelayedMissionIntegration
{
struct FBoundary
{
    FString SessionId;
    int64 Revision = -1;

    bool Load(const TCHAR* SessionName, const TCHAR* RevisionName)
    {
        SessionId = FPlatformMisc::GetEnvironmentVariable(SessionName);
        const FString Number = FPlatformMisc::GetEnvironmentVariable(RevisionName);
        const FString Prefix = TEXT("session-p7watch494-");
        FGuid Suffix;
        return SessionId.Len() == Prefix.Len() + 32 &&
            FGuid::ParseExact(SessionId.Right(32), EGuidFormats::Digits, Suffix) &&
            SessionId.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive) &&
            !Number.IsEmpty() && Number.Len() <= 16 && LexTryParseString(Revision, *Number) &&
            Revision > 0 && Revision < (1LL << 53) && LexToString(Revision) == Number;
    }
};

// Read the revealed game first. A fresh spectator must not carry either
// label into the game whose delayed projection still hides the choices.
class FMissionCheck final : public IAutomationLatentCommand
{
public:
    FMissionCheck(FAutomationTestBase* InTest, const FBoundary& InRevealed, const FBoundary& InHidden)
        : Test(InTest), Revealed(InRevealed), Hidden(InHidden), Start(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (FPlatformTime::Seconds() - Start > 135.0)
        { return Fail(TEXT("Timed out waiting for delayed setup reads.")); }
        const FBoundary& Expected = bHidden ? Hidden : Revealed;
        if (!Watch)
        {
            Watch = FDelayedSpectatorSession::Create();
            if (Watch->CanReadMissions()) { return Fail(TEXT("Mission read available before opening.")); }
            Watch->Open(TEXT("http://127.0.0.1:19159"), Expected.SessionId);
            return CheckPending();
        }
        const auto& State = Watch->GetState();
        if (State.bBusy) { return CheckPending(); }
        if (State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.Details.IsSet() ||
            Watch->CanOpen() || !Watch->CanRefresh() || !Watch->CanReadMissions())
        { return Fail(TEXT("Expected an active delayed setup view with read-only controls.")); }
        const auto& Details = State.Details.GetValue();
        if (!Details.Stage.Equals(TEXT("setup"), ESearchCase::CaseSensitive) ||
            !Details.Lifecycle.Equals(TEXT("active"), ESearchCase::CaseSensitive) ||
            Details.Revision != Expected.Revision)
        { return Fail(TEXT("Delayed setup does not match the spectator baseline.")); }

        if (Step == EStep::Open || Step == EStep::Refresh)
        {
            if (Details.Missions.IsSet()) { return Fail(TEXT("Metadata retained a mission view.")); }
            Step = Step == EStep::Open ? EStep::Read : EStep::ReadAgain;
            Watch->ReadMissions();
            return CheckPending();
        }
        if (!Details.Missions.IsSet()) { return Fail(TEXT("Missing delayed mission view.")); }
        const auto& Missions = Details.Missions.GetValue();
        if (bHidden)
        {
            if (!Missions.PlayerA.IsEmpty() || !Missions.PlayerB.IsEmpty())
            { return Fail(TEXT("The unreleased setup exposed a mission choice.")); }
        }
        else if (!Missions.PlayerA.Equals(TEXT("Fixed  /  Assassination, Bring It Down"), ESearchCase::CaseSensitive) ||
            !Missions.PlayerB.Equals(TEXT("Tactical"), ESearchCase::CaseSensitive))
        { return Fail(TEXT("Public setup choices did not match the delayed reveal.")); }

        if (Step == EStep::Read)
        {
            Step = EStep::Refresh;
            Watch->Refresh();
            return CheckPending();
        }
        Watch->Shutdown();
        if (Watch->CanOpen() || Watch->CanRefresh() || Watch->CanReadMissions() ||
            State.bBusy || State.Details.IsSet() || !LogHttp.IsSuppressed(ELogVerbosity::Warning))
        { return Fail(TEXT("Spectator shutdown did not clear the view or preserve log privacy.")); }
        Watch.Reset();
        if (bHidden) { return true; }
        bHidden = true;
        Step = EStep::Open;
        return false;
    }

private:
    bool CheckPending()
    {
        const auto& State = Watch->GetState();
        if (!State.bBusy || State.Details.IsSet() || !State.Error.IsEmpty() || State.LastHttpStatus != 0 ||
            Watch->CanOpen() || Watch->CanRefresh() || Watch->CanReadMissions())
        { return Fail(TEXT("A pending spectator read retained details, status or controls.")); }
        return false;
    }

    bool Fail(const TCHAR* Reason)
    {
        if (Watch) { Watch->Shutdown(); }
        Test->AddError(Reason);
        return true;
    }

    enum class EStep { Open, Read, Refresh, ReadAgain };
    FAutomationTestBase* Test;
    FBoundary Revealed;
    FBoundary Hidden;
    double Start;
    TSharedPtr<FDelayedSpectatorSession> Watch;
    EStep Step = EStep::Open;
    bool bHidden = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedSpectatorMissions494Test,
    "Warhammer.LiveCore.Session.DelayedSpectatorMissions494",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDelayedSpectatorMissions494Test::RunTest(const FString& Parameters)
{
    using namespace DelayedMissionIntegration;
    FBoundary Revealed, Hidden;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Revealed.Load(TEXT("WH_P7_REVEALED_SESSION"), TEXT("WH_P7_REVEALED_REVISION")) ||
        !Hidden.Load(TEXT("WH_P7_HIDDEN_SESSION"), TEXT("WH_P7_HIDDEN_REVISION")) ||
        Hidden.SessionId == Revealed.SessionId)
    { AddError(TEXT("Use Test-DelayedSpectatorMissions494.ps1 with two prepared games.")); return false; }
    for (const TCHAR* Name : {TEXT("WH_CORE_ADMIN_TOKEN"), TEXT("WH_CORE_PLAYER_TOKEN"),
                              TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT("WH_LIVE_CORE_TEST_URL")})
    {
        if (!FPlatformMisc::GetEnvironmentVariable(Name).IsEmpty())
        { AddError(TEXT("Run in a spectator-only environment.")); return false; }
    }
    ADD_LATENT_AUTOMATION_COMMAND(FMissionCheck(this, Revealed, Hidden));
    return true;
}
#endif
