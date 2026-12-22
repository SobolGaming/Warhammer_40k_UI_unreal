#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreReturnStart494Integration
{
using LiveCoreSnap494Integration::ClearedOffer;
using LiveCoreSnap494Integration::Exact;
using LiveCoreSnap494Integration::PlayerA;
using LiveCoreSnap494Integration::PlayerB;
using LiveCoreSnap494Integration::Presentation;
using Warhammer::LiveCore::CanInspect;

bool NoReceipt(const FLiveCoreState& View)
{
    return !View.bLastCommandHasOutcome && !View.bLastCommandAccepted && !View.bLastCommandCommitted &&
        View.LastOutcomeCode.IsEmpty() && View.AcceptedActionCount == 0;
}

bool NoProjection(const FLiveCoreState& View)
{
    return ClearedOffer(View) && !CanInspect(View) && View.ProjectionVersion == 0 && View.ProjectionRevision == -1 &&
        View.Phase.IsEmpty() && View.MissionSummary.IsEmpty() && View.TacticalCards.IsEmpty() &&
        !View.bHasPublicArmyRosters && View.PublicArmyRosters.IsEmpty() && !View.BoardBoundsInches.bIsValid &&
        View.Models.IsEmpty() && View.UnplacedModelCount == 0 && View.Terrain.IsEmpty() && View.Objectives.IsEmpty() &&
        !View.Deployment && !View.DeploymentZones && !View.BattleTurn && !View.FinalResult && !View.bDisplayDeclineSnapshot;
}

bool SetupRoster(const FLiveCoreState& View, const TCHAR* Player, const TCHAR* Army)
{
    const auto* Row = View.PublicArmyRosters.FindByPredicate([&](const auto& Item)
        { return Exact(Item.PlayerId, Player) && Exact(Item.ArmyId, Army); });
    const bool bOwn = Exact(View.ViewerPlayerId, Player);
    return Row && Row->bAttachmentsDisclosed == bOwn && Row->bStartingCargoDisclosed == bOwn;
}

// One client on an already running disposable host. Take a read-only B baseline
// before creating the second game so each viewer has an independent checkpoint.
class FReturnStartCheck final : public IAutomationLatentCommand
{
public:
    FReturnStartCheck(FAutomationTestBase* InTest, FString InEndpoint)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]() { Observe(); });
            Session->CreateAndStart(Endpoint);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Timed out. Discard the disposable games without retrying.")); }
        if (bStale || Reads.bUnexpected || Reads.Posts)
        { return Finish(TEXT("Unexpected dispatch or stale viewer data during a transition.")); }
        const auto& View = Session->GetState();
        if (View.bBusy) { return false; }
        const auto Binding = Session->ReturnToStartBinding();
        if (!Binding || (OriginalBinding && Session->ReturnToStart(*OriginalBinding)) || !CurrentSetup(View))
        { return Finish(TEXT("Expected a fresh, isolated mission view with only the current Return control.")); }

        if (Step == EStep::CreateDefault)
        {
            OriginalBinding = Binding;
            FirstId = View.SessionId;
            RevisionA = View.ProjectionRevision;
            RequestA = View.RequestId;
            OptionsA = View.Options;
        }
        else if (Step == EStep::BaselineB) { RevisionB = View.ProjectionRevision; }
        else if (Step == EStep::CreateWarlords)
        {
            if (Exact(View.SessionId, FirstId)) { return Finish(TEXT("Two Warlords reused the first session.")); }
            // From here only the original game's player metadata and projection GETs are allowed.
            Reads.Observe(*Session, FirstId);
        }
        else if (Step == EStep::ReopenB)
        {
            if (Reads.RequestsSeen != 2 || View.ProjectionRevision != RevisionB)
            { return Finish(TEXT("B's read-only reopen changed the original hidden decision checkpoint.")); }
        }
        else
        {
            if (Reads.RequestsSeen != 4 || !SameOffer(View))
            { return Finish(TEXT("A's original mission request, choices or revision changed.")); }
            Test->AddInfo(TEXT("Created two games and reopened the first for both viewers. No player choices were sent."));
            return Finish(nullptr);
        }

        const int32 Before = Dispatches, BeforeForm = FormChanges;
        const FString OldGame = View.SessionId.RightChop(FCString::Strlen(TEXT("session-")));
        if (!Session->ReturnToStart(*Binding) || Session->ReturnToStart(*Binding) ||
            FLiveCoreSnap494TestAccess::SameGame(*Session, OldGame) || !AtStart(View) ||
            FormChanges != BeforeForm + 1 || Dispatches != Before || bStale)
        { return Finish(TEXT("Return must clear the view locally and expire the used control.")); }
        Dispatches = 0;
        if (Step == EStep::BaselineB)
        {
            Step = EStep::CreateWarlords;
            FLiveCoreWarlordReview Review;
            if (!Review.Begin(*Session, Endpoint) || !Review.IsOpen() || !Exact(Review.GetEndpoint(), Endpoint) ||
                !AtStart(View) || Dispatches != 0)
            { return Finish(TEXT("The Two Warlords review must remain local.")); }
            Review.Confirm();
            if (Review.IsOpen()) { return Finish(TEXT("Confirmation did not consume the preset review.")); }
        }
        else
        {
            Step = Step == EStep::CreateDefault ? EStep::BaselineB :
                Step == EStep::CreateWarlords ? EStep::ReopenB : EStep::ReopenA;
            Session->OpenExistingSession(Endpoint, FirstId, Viewer());
        }
        if (!View.bBusy || Dispatches != 1)
        { return Finish(TEXT("Expected one initial dispatch from the clean start form.")); }
        return false;
    }

private:
    enum class EStep { CreateDefault, BaselineB, CreateWarlords, ReopenB, ReopenA };
    bool Creating() const { return Step == EStep::CreateDefault || Step == EStep::CreateWarlords; }
    const TCHAR* Viewer() const { return Step == EStep::BaselineB || Step == EStep::ReopenB ? PlayerB : PlayerA; }

    bool AtStart(const FLiveCoreState& View) const
    {
        return NoProjection(View) && NoReceipt(View) && !View.bBusy && !View.bHasSession && !View.bUnknown &&
            !View.bCanReconcile && !View.bHandoffPending && View.HandoffTargetPlayerId.IsEmpty() &&
            View.SessionId.IsEmpty() && View.ViewerPlayerId.IsEmpty() && View.SessionRevision == -1 &&
            View.LastHttpStatus == 0 && View.Error.IsEmpty() && View.RecordedCommandError.IsEmpty() &&
            Exact(View.Endpoint, Endpoint) && Session->CanCreateWarlords() && !Session->ReturnToStartBinding() &&
            !Session->CanBeginPlayerHandoff() && !Session->CanRefresh();
    }

    void Observe()
    {
        const auto& View = Session->GetState();
        if (!View.bBusy)
        {
            if (!View.bHasSession) { ++FormChanges; bStale |= !AtStart(View); }
            else { bStale |= !CurrentSetup(View); }
            return;
        }
        // Request publishes a busy change before every real dispatch. Check the
        // preceding reply before the next one replaces it, including both starts.
        bStale |= !NoProjection(View) || Session->ReturnToStartBinding().IsSet() || Session->CanCreateWarlords();
        if (Creating())
        {
            constexpr int32 PriorStatus[] = {0, 200, 201, 200};
            bStale |= Dispatches >= 4 || View.LastHttpStatus != PriorStatus[Dispatches] ||
                !Exact(View.ViewerPlayerId, PlayerA) || View.bHasSession != (Dispatches >= 2);
        }
        else
        {
            bStale |= !NoReceipt(View) || (Dispatches == 0
                ? View.bHasSession || !View.ViewerPlayerId.IsEmpty() || !View.SessionId.IsEmpty()
                : !Exact(View.SessionId, FirstId) || !Exact(View.ViewerPlayerId, Viewer()));
        }
        ++Dispatches;
    }

    bool CurrentSetup(const FLiveCoreState& View) const
    {
        if (!CanInspect(View) || View.bCanReconcile || View.LastHttpStatus != 200 || !View.Error.IsEmpty() ||
            !View.RecordedCommandError.IsEmpty() || !Exact(View.ViewerPlayerId, Viewer()) || !Exact(View.Endpoint, Endpoint) ||
            !View.SessionId.StartsWith(TEXT("session-unreal-live-"), ESearchCase::CaseSensitive) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, View.SessionId.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(View.Phase, TEXT("setup / select_secondary_missions")) || !View.MissionSummary.IsEmpty() ||
            !View.TacticalCards.IsEmpty() || !View.Models.IsEmpty() || !View.bHasPublicArmyRosters ||
            View.PublicArmyRosters.Num() != 2 || View.AcceptedActionCount != 0 || View.Deployment || View.FinalResult)
        { return false; }
        if (Creating())
        {
            if (Dispatches != 4 || !View.bLastCommandHasOutcome || !View.bLastCommandAccepted ||
                !View.bLastCommandCommitted || !Exact(View.LastOutcomeCode, TEXT("command_committed"))) { return false; }
        }
        else if (Dispatches != 2 || !Exact(View.SessionId, FirstId) || !NoReceipt(View)) { return false; }
        const bool bWarlords = Step == EStep::CreateWarlords;
        if (!SetupRoster(View, PlayerA, bWarlords ? TEXT("court-a") : TEXT("army-alpha")) ||
            !SetupRoster(View, PlayerB, bWarlords ? TEXT("court-b") : TEXT("army-beta"))) { return false; }
        if (Exact(View.ViewerPlayerId, PlayerB))
        {
            return View.DecisionPresentation == Presentation::Hidden && Exact(View.RequestType, TEXT("hidden_decision")) &&
                View.RequestId.IsEmpty() && View.Options.IsEmpty();
        }
        return View.DecisionPresentation == Presentation::FiniteOptions && !View.RequestId.IsEmpty() &&
            Exact(View.RequestType, TEXT("select_secondary_missions")) &&
            View.HasAvailableOption(TEXT("fixed:assassination:bring_it_down"));
    }

    bool SameOffer(const FLiveCoreState& View) const
    {
        if (View.ProjectionRevision != RevisionA || !Exact(View.RequestId, RequestA) ||
            View.Options.Num() != OptionsA.Num()) { return false; }
        for (int32 Index = 0; Index < OptionsA.Num(); ++Index)
        {
            const auto& Old = OptionsA[Index];
            const auto& Current = View.Options[Index];
            if (!Exact(Current.Id, Old.Id) || !Exact(Current.Label, Old.Label) || Current.bAvailable != Old.bAvailable)
            { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error)
        {
            Test->AddError(FString::Printf(TEXT("Return to start step %d (HTTP %d). %s"),
                static_cast<int32>(Step), Session->GetState().LastHttpStatus, Error));
        }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Endpoint, FirstId, RequestA;
    double Started;
    FLiveCoreSnap494TestAccess Reads;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::CreateDefault;
    TOptional<uint64> OriginalBinding;
    int64 RevisionA = -1, RevisionB = -1;
    TArray<FLiveCoreOption> OptionsA;
    int32 Dispatches = 0, FormChanges = 0;
    bool bStale = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnStart494RealTest,
    "Warhammer.LiveCore.Setup.ReturnStart494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReturnStart494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreReturnStart494Integration::FReturnStartCheck(this, Valid));
    return true;
}
#endif
