#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

// The external verifier checks both players' unchanged projections. Count real
// dispatch attempts too, including reads or rejected writes that leave no event.
struct FLiveCoreOpenBTestAccess
{
    void Observe(FLiveCoreSession& Client, const FString& Id)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, &Client, Base](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            const FString ExpectedPath = Remaining == 2 ? Base : Base + TEXT("/projection");
            if (Remaining <= 0 || bMutation || bAdmin || !Verb.Equals(TEXT("GET"), ESearchCase::CaseSensitive) ||
                !Path.Equals(ExpectedPath, ESearchCase::CaseSensitive) ||
                !Client.ExpectedViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
            { bUnexpected = true; }
            --Remaining;
        };
    }

    void Expect(const TCHAR* Player, bool bRefresh = false)
    {
        Viewer = Player;
        Remaining = bRefresh ? 1 : 2;
    }

    bool Complete() const { return !bUnexpected && Remaining == 0; }

private:
    FString Viewer;
    int32 Remaining = 0;
    bool bUnexpected = false;
};

namespace LiveCoreOpenBIntegration
{
using namespace Warhammer::LiveCore;
using Presentation = ELiveCoreDecisionPresentation;

// prepare_p3_oval.py leaves A's first Movement unit selection unanswered.
class FOpenBSessionCheck final : public IAutomationLatentCommand
{
public:
    FOpenBSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Session(FLiveCoreSession::Create()), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (Step == EStep::Start)
        {
            Step = EStep::OpenB;
            Requests.Observe(*Session, Id);
            Requests.Expect(TEXT("player-b"));
            Session->OnChanged.BindLambda([this]()
            {
                const auto& View = Session->GetState();
                if (Step == EStep::OpenB || Step == EStep::RefreshB || Step == EStep::ReturnB)
                {
                    bWrongView |= (!View.ViewerPlayerId.IsEmpty() &&
                        !View.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) ||
                        !View.Options.IsEmpty() || View.DecisionPresentation == Presentation::FiniteOptions;
                }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, TEXT("player-b"));
            const auto& Pending = Session->GetState();
            if (!Pending.bBusy || Pending.bHasSession || !Pending.ViewerPlayerId.IsEmpty() ||
                !Pending.RequestId.IsEmpty() || !Pending.Models.IsEmpty() || !Pending.Options.IsEmpty())
            { return Finish(TEXT("Expected an empty display while verifying B's session metadata.")); }
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Timed out reading the disposable Open as B game.")); }
        if (bWrongView) { return Finish(TEXT("B briefly received another viewer's identity or controls.")); }

        const auto& State = Session->GetState();
        if (Step == EStep::HiddenA || Step == EStep::HiddenB)
        {
            const bool bToA = Step == EStep::HiddenA;
            const TCHAR* Target = bToA ? TEXT("player-a") : TEXT("player-b");
            if (!Requests.Complete() || State.bBusy || !State.bHandoffPending || State.bHasSession ||
                !State.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
                !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() || State.PublicPoints ||
                !State.RequestId.IsEmpty() || !State.RequestType.IsEmpty() || !State.Options.IsEmpty() ||
                State.Deployment || State.DecisionPresentation != Presentation::Unavailable || CanInspect(State))
            { return Finish(TEXT("Handoff retained a view or sent a request before Ready.")); }
            Step = bToA ? EStep::ReadA : EStep::ReturnB;
            Requests.Expect(Target);
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (State.bBusy) { return false; }
        if (!Requests.Complete()) { return Finish(TEXT("Expected only the selected player's ordered GET requests.")); }
        const bool bA = Step == EStep::ReadA;
        if (!CanInspect(State) || !Session->CanBeginPlayerHandoff() || State.bCanReconcile ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.Deployment || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted)
        { return Finish(TEXT("Expected a fresh player view of the unanswered Movement choice.")); }
        if (const TCHAR* Error = CheckBoard(State, bA)) { return Finish(Error); }

        if (Step == EStep::OpenB)
        {
            BRequest = State.RequestId;
            BRevision = State.ProjectionRevision;
            BDelivery = State.ProjectionVersion;
            Step = EStep::RefreshB;
            Requests.Expect(TEXT("player-b"), true);
            Session->Refresh();
            if (!State.bBusy || CanInspect(State) || !State.RequestId.IsEmpty() || !State.Options.IsEmpty() ||
                State.DecisionPresentation != Presentation::Unavailable)
            { return Finish(TEXT("Refresh left B with stale inspection or decision controls.")); }
            return false;
        }
        // Compare revisions and request aliases only within B's own namespace.
        if (!bA && (State.ProjectionRevision != BRevision || !State.RequestId.Equals(BRequest, ESearchCase::CaseSensitive)))
        { return Finish(TEXT("B's pending Movement request or revision changed.")); }
        if (Step == EStep::RefreshB && State.ProjectionVersion <= BDelivery)
        { return Finish(TEXT("B's refresh delivered no new projection.")); }
        if (Step == EStep::ReturnB)
        {
            Test->AddInfo(TEXT("Opened and refreshed B, handed to A and back to B. Seven player GETs, no submissions."));
            return Finish(nullptr);
        }
        Step = bA ? EStep::HiddenB : EStep::HiddenA;
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not begin the private handoff.")); }
        return false;
    }

private:
    static const TCHAR* CheckBoard(const FLiveCoreState& State, bool bA)
    {
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0)
        { return TEXT("Expected both public vehicles."); }
        const int32 Forge = State.Models.IndexOfByPredicate([](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
                Model.PlacedUnitId.Equals(TEXT("vehicles-a:forgefiend-1"), ESearchCase::CaseSensitive) &&
                Model.PositionInches.Equals(FVector(11.5, 58.0, 0.0), 1.e-12) && Model.FacingDegrees == 0.0;
        });
        const int32 Lord = State.Models.IndexOfByPredicate([](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
                Model.PlacedUnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) &&
                Model.PositionInches.Equals(FVector(40.0, 57.4, 0.0), 1.e-12) && Model.FacingDegrees == 180.0;
        });
        if (Forge == INDEX_NONE || Lord == INDEX_NONE || FocusForModel(State, Lord) != INDEX_NONE)
        { return TEXT("Unexpected public vehicle pose, owner or Movement focus."); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
                !State.Options[0].bAvailable || FocusForModel(State, Forge) != 0 ||
                !State.Options[0].Id.Equals(State.Models[Forge].PlacedUnitId, ESearchCase::CaseSensitive))
            { return TEXT("A did not receive the Forgefiend Movement choice."); }
        }
        else if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
            FocusForModel(State, Forge) != INDEX_NONE)
        { return TEXT("B must wait without A's Movement controls or focus."); }
        return nullptr;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Start, OpenB, RefreshB, HiddenA, ReadA, HiddenB, ReturnB };
    FAutomationTestBase* Test;
    FString Id;
    FLiveCoreOpenBTestAccess Requests;
    TSharedRef<FLiveCoreSession> Session;
    double Started;
    EStep Step = EStep::Start;
    bool bWrongView = false;
    FString BRequest;
    int64 BRevision = -1;
    uint64 BDelivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOpenBRealTest,
    "Warhammer.LiveCore.Session.OpenAsBSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOpenBRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P2OPENB_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3oval-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable oval inspection game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreOpenBIntegration::FOpenBSessionCheck(this, Id));
    return true;
}
#endif
