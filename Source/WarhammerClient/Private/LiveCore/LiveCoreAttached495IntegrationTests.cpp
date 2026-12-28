#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/AllOf.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

// One disposable game from prepare_attached495.py. Check that the real player
// read path, including handoff, never arms a command for this proposal.
namespace AttachedDeploymentIntegration
{
constexpr const TCHAR* Endpoint = TEXT("http://127.0.0.1:19159");

class FInspect final : public IAutomationLatentCommand
{
public:
    FInspect(FAutomationTestBase* InTest, const FString& SessionId)
        : Test(InTest), Id(SessionId), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(Endpoint, Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 120.0) { return Finish(TEXT("Timed out reading the attached unit.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bActor = Visit != 1;
        if (!State.bHasSession || State.bUnknown || State.bHandoffPending || !State.Error.IsEmpty() ||
            State.LastHttpStatus != 200 || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bActor ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::AttachedDeployment ||
            State.AttachedDeployment.IsValid() != bActor || !State.SetupPrompt(true, false) ||
            State.ProjectionRevision < 0 || State.SessionRevision != State.ProjectionRevision ||
            State.Terrain.Num() != 30 || State.TerrainAreas.Num() != 16 || State.Objectives.Num() != 6 ||
            State.Models.Num() != 1 || State.UnplacedModelCount != 11 || State.PublicArmyRosters.Num() != 2 ||
            State.AcceptedActionCount || State.bLastCommandHasOutcome || State.Deployment || State.ScoutUnitOffer ||
            !State.RequestId.IsEmpty() || !State.RequestType.IsEmpty() || !State.Options.IsEmpty() ||
            !Session->CanBeginPlayerHandoff() || !Session->CanRefresh())
        { return Finish(TEXT("Expected a read-only attached deployment and one placed model for this player.")); }

        for (const auto& Marker : State.Objectives)
        {
            if (!State.TerrainAreas.ContainsByPredicate([&Marker](const FLiveCoreTerrainArea& Area)
                { return Area.ObjectiveId.Equals(Marker.Id, ESearchCase::CaseSensitive) && Area.PolygonInches.Num() >= 3; }))
            { return Finish(TEXT("Missing the linked terrain polygon for an objective.")); }
        }
        auto& Prior = Revisions[bActor ? 0 : 1];
        if (Prior >= 0 && State.ProjectionRevision != Prior)
        { return Finish(TEXT("This player's checkpoint changed without a command.")); }
        Prior = State.ProjectionRevision;
        if (!bRefreshed)
        {
            bRefreshed = true;
            Session->Refresh();
            if (!State.bBusy || State.AttachedDeployment || State.bHasPublicArmyRosters || !State.Models.IsEmpty() || !State.TerrainAreas.IsEmpty())
            { return Finish(TEXT("Refresh retained the previous deployment.")); }
            return false;
        }
        if (++Visit == 3) { return Finish(nullptr); }
        bRefreshed = false;
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || State.AttachedDeployment ||
            State.bHasPublicArmyRosters || !State.Models.IsEmpty() || !State.SessionId.IsEmpty() ||
            !State.ViewerPlayerId.IsEmpty() || !State.MissionSummary.IsEmpty() || State.SetupPrompt(true, false))
        { return Finish(TEXT("Player handoff did not conceal the previous view.")); }
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    int64 Revisions[2] = {-1, -1};
    int32 Visit = 0;
    bool bRefreshed = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedView495Test,
    "Warhammer.LiveCore.Setup.AttachedView495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedView495Test::RunTest(const FString&)
{
    using namespace AttachedDeploymentIntegration;
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_ATTACHED495_SESSION"));
    const FString Prefix = TEXT("session-attached495-");
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core495 ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL")).Equals(Endpoint, ESearchCase::CaseSensitive) ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !Algo::AllOf(Id.Mid(Prefix.Len()), [](TCHAR C) { return FChar::IsHexDigit(C); }))
    { AddError(TEXT("Use a dedicated local attached deployment game on Core 49.5.0.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FInspect(this, Id));
    return true;
}
#endif
