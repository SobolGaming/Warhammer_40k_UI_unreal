#include "LiveCore/DelayedSpectatorSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace DelayedSpectatorIntegration
{
bool Disposable(const FString& Id)
{
    const FString Prefix = TEXT("session-p7watch-");
    FGuid Suffix;
    return Id.StartsWith(Prefix, ESearchCase::CaseSensitive) && Id.Len() == Prefix.Len() + 32 &&
        FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) &&
        Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive);
}

// Exercise the two delayed boundaries independently. Each viewer stays bound
// to a single session until shutdown. The Python audit checks both player views.
class FWatchCheck final : public IAutomationLatentCommand
{
public:
    FWatchCheck(FAutomationTestBase* InTest, const FString& InCreated, const FString& InActive)
        : Test(InTest), Created(InCreated), Active(InActive), Start(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (FPlatformTime::Seconds() - Start > 135.0)
        { return Fail(TEXT("Timed out waiting for delayed metadata.")); }
        if (!Watch)
        {
            Watch = FDelayedSpectatorSession::Create();
            Watch->Open(TEXT("http://127.0.0.1:19159"), bActive ? Active : Created);
            return CheckPending();
        }
        const FDelayedSpectatorState& State = Watch->GetState();
        if (State.bBusy) { return CheckPending(); }
        if (State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.Details.IsSet() ||
            Watch->CanOpen() || !Watch->CanRefresh())
        { return Fail(TEXT("Missing verified spectator status or unexpected controls.")); }
        const auto& Details = State.Details.GetValue();
        if (!Details.Stage.Equals(TEXT("setup"), ESearchCase::CaseSensitive) ||
            !Details.Lifecycle.Equals(bActive ? TEXT("active") : TEXT("created"), ESearchCase::CaseSensitive) ||
            Details.Revision < 0)
        { return Fail(TEXT("Unexpected delayed setup boundary.")); }

        if (Revision < 0)
        {
            Revision = Details.Revision;
            Watch->Refresh();
            return CheckPending();
        }
        if (Details.Revision != Revision)
        { return Fail(TEXT("The delayed revision changed on a read-only refresh.")); }
        Watch->Shutdown();
        if (Watch->CanRefresh() || Watch->CanOpen() || Watch->GetState().Details.IsSet())
        { return Fail(TEXT("Watch retained controls or state after shutdown.")); }
        Watch.Reset();
        if (bActive) { return true; }
        bActive = true;
        Revision = -1;
        return false;
    }

private:
    bool CheckPending()
    {
        const auto& State = Watch->GetState();
        if (!State.bBusy || State.Details.IsSet() || !State.Error.IsEmpty() ||
            State.LastHttpStatus != 0 || Watch->CanOpen() || Watch->CanRefresh())
        { return Fail(TEXT("Expected a pending spectator read without stale details.")); }
        return false;
    }

    bool Fail(const TCHAR* Reason)
    {
        if (Watch) { Watch->Shutdown(); }
        Test->AddError(Reason);
        return true;
    }

    FAutomationTestBase* Test;
    FString Created;
    FString Active;
    double Start;
    TSharedPtr<FDelayedSpectatorSession> Watch;
    int64 Revision = -1;
    bool bActive = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDelayedWatchRealTest,
    "Warhammer.LiveCore.Session.DelayedWatchSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDelayedWatchRealTest::RunTest(const FString& Parameters)
{
    using namespace DelayedSpectatorIntegration;
    const FString Created = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P7WATCH_CREATED_SESSION"));
    const FString Active = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P7WATCH_DISPOSABLE_SESSION"));
    if (!Disposable(Created) || !Disposable(Active) || Created == Active)
    { AddError(TEXT("Prepare two distinct disposable spectator games on port 19159.")); return false; }
    for (const TCHAR* Name : {TEXT("WH_CORE_ADMIN_TOKEN"), TEXT("WH_CORE_PLAYER_TOKEN"),
                              TEXT("WH_CORE_PLAYER_B_TOKEN"), TEXT("WH_LIVE_CORE_TEST_URL")})
    {
        if (!FPlatformMisc::GetEnvironmentVariable(Name).IsEmpty())
        { AddError(TEXT("Run in a spectator-only environment.")); return false; }
    }
    ADD_LATENT_AUTOMATION_COMMAND(FWatchCheck(this, Created, Active));
    return true;
}
#endif
