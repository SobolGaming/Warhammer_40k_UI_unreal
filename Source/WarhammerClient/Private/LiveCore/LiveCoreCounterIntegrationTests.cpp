#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

// Count requests at dispatch. A schema failure creates no event for the external verifier.
struct FLiveCoreCounterTestAccess
{
    int32 Commands = 0;
    bool bUnexpected = false;

    void Observe(FLiveCoreSession& Client, const FString& Id)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, Base](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bAdmin) { bUnexpected = true; }
            if (bMutation)
            {
                ++Commands;
                if (Verb != TEXT("POST") || Path != Base + TEXT("/commands")) { bUnexpected = true; }
            }
            else if (Verb != TEXT("GET") || (Path != Base && Path != Base + TEXT("/projection"))) { bUnexpected = true; }
        };
    }

    static bool Retained(const FLiveCoreSession& Client, const FLiveCoreCounterOffer& Offer)
    {
        const auto& Command = Client.PendingCommand;
        return Command.IsSet() && Command->bStratagemDecline && !Command->Id.IsEmpty() &&
            Command->ExpectedRevision == Offer.Revision && Command->ViewerPlayerId.Equals(Offer.ViewerId, ESearchCase::CaseSensitive);
    }
};

namespace LiveCoreCounterIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FCounterSessionCheck final : public IAutomationLatentCommand
{
public:
    FCounterSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInCore494 = false)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bCore494(bInCore494) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                // Observe the POST status before the subsequent projection GET replaces it.
                const auto& Current = Session->GetState();
                if (Step == EStep::Response && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Counteroffensive check timed out. Discard this game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bWaiting = Step == EStep::WaitB;
        if (Requests.bUnexpected || Requests.Commands != (Step == EStep::Response ? 1 : 0) ||
            !State.bHasSession || State.bHandoffPending || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bWaiting ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.Models.Num() != 2 || State.UnplacedModelCount != 0 ||
            State.Overwatch || State.Deployment.IsSet() || State.Melee || State.Shooting)
        { return Finish(TEXT("Unexpected request, viewer or board.")); }
        if (bCore494)
        {
            if (!State.PublicPoints || State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2 ||
                !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected both players to retain 2 CP in B's Fight phase.")); }
            if (Step == EStep::Response) { return CheckRemainingCombat(State); }
        }
        if (!State.Options.IsEmpty() || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted)
        { return Finish(TEXT("Unexpected options or command outcome.")); }
        if (Step == EStep::Response)
        {
            if (!State.bUnknown || State.bCanReconcile || !Requests.Retained(*Session, *Original) ||
                State.LastHttpStatus != 400 || !State.LastOutcomeCode.Equals(TEXT("canonical_schema_invalid"), ESearchCase::CaseSensitive) ||
                !State.Error.Contains(TEXT("HTTP 400"), ESearchCase::CaseSensitive) ||
                !State.Error.Contains(TEXT("canonical_schema_invalid"), ESearchCase::CaseSensitive) ||
                !State.Error.Contains(TEXT("validation at $.submission."), ESearchCase::CaseSensitive) ||
                State.SessionRevision != Original->Revision || State.DecisionPresentation != Presentation::Unavailable ||
                State.Counteroffensive || !State.RequestId.IsEmpty() || Session->CanBeginPlayerHandoff() ||
                Warhammer::LiveCore::CanInspect(State) ||
                !Warhammer::LiveCore::ShowDeclineSnapshot(State, Id, TEXT("player-a"), SubmittedVersion))
            { return Finish(TEXT("Expected HTTP 400 at $.submission, no receipt and a locked read-only board.")); }
            Test->AddInfo(TEXT("One player POST. HTTP 400 canonical_schema_invalid at $.submission. No acceptance or replay."));
            return Finish(nullptr);
        }
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("submit_stratagem_target_proposal"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the post-attack Fight reaction.")); }
        if (bWaiting)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Counteroffensive || State.CurrentDecline())
            { return Finish(TEXT("B should wait for A without a decline.")); }
            return Handoff(State, EStep::ReturnA);
        }
        const auto Offer = State.Counteroffensive;
        if (!Offer || State.DecisionPresentation != Presentation::Counteroffensive || Offer->Cost != 2 ||
            Offer->bDiagnostic == bCore494 || !Offer->ViewerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            (bCore494 && !Offer->EligibleUnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive)) ||
            Offer->EligibleUnitId.IsEmpty() || !Offer->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            Offer->Revision != State.SessionRevision || Offer->ProjectionVersion != State.ProjectionVersion)
        { return Finish(TEXT("A needs a bound Counteroffensive offer for 2 CP.")); }
        if (Step == EStep::OpenA)
        {
            Original = Offer;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || State.Counteroffensive || !State.RequestId.IsEmpty())
            { return Finish(TEXT("Refresh retained a live offer.")); }
            return false;
        }
        if (Offer->Revision != Original->Revision || !Offer->RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive) ||
            !Offer->EligibleUnitId.Equals(Original->EligibleUnitId, ESearchCase::CaseSensitive) ||
            !LiveCoreProtocol::MakeStratagemDecline(State, *Original, TEXT("stale-control")).IsEmpty())
        { return Finish(TEXT("A's offer changed or an old control remained valid.")); }
        if (Step == EStep::RefreshA) { return Handoff(State, EStep::WaitB); }
        Submitted = Offer;
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::Response;
        if (!Session->DeclineStratagem(*Offer) || !State.bBusy || State.Counteroffensive ||
            State.CurrentDecline() || !State.RequestId.IsEmpty() || State.PublicPoints ||
            !Requests.Retained(*Session, *Submitted) || Requests.Commands != 1 || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected exactly one pending decline with the controls cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA, Response };

    bool CheckRemainingCombat(const FLiveCoreState& State)
    {
        using namespace Warhammer::LiveCore;
        if (!Submitted || ReceiptStatus != 200 || State.LastHttpStatus != 200 || !State.bLastCommandHasOutcome ||
            !State.bLastCommandAccepted || !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
            State.bUnknown || State.bCanReconcile || State.bDisplayDeclineSnapshot || !CanInspect(State) ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Session->CanRefresh() ||
            State.ProjectionRevision <= Submitted->Revision || State.ProjectionVersion <= SubmittedVersion ||
            State.RequestId.IsEmpty() || State.RequestId.Equals(Submitted->RequestId, ESearchCase::CaseSensitive) ||
            State.CurrentDecline() || State.Counteroffensive ||
            !LiveCoreProtocol::MakeStratagemDecline(State, *Submitted, TEXT("stale-control")).IsEmpty())
        { return Finish(TEXT("Expected one committed HTTP 200 decline and a fresh action for A.")); }
        if (!State.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bAvailable || State.Options[0].Id.IsEmpty() ||
            !State.Options[0].OfferedUnit.IsSet() || !State.Options[0].OfferedUnit->bRemainingCombat)
        { return Finish(TEXT("Expected one unanswered Remaining Combats activation.")); }
        const auto Members = FocusMembers(State, 0);
        if (Members.Num() != 1 || !State.Models.IsValidIndex(Members[0]) ||
            !State.Models[Members[0]].OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !State.Models[Members[0]].PlacedUnitId.Equals(Submitted->EligibleUnitId, ESearchCase::CaseSensitive) ||
            FocusForModel(State, Members[0]) != 0 || FocusForModel(State, 1 - Members[0]) != INDEX_NONE)
        { return Finish(TEXT("The activation must belong only to A's surviving Lord of Skulls.")); }
        Test->AddInfo(TEXT("A declined once. HTTP 200, one acceptance, 2 CP each. A's Remaining Combats choice is open."));
        return Finish(nullptr);
    }

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.Counteroffensive || State.CurrentDecline() || !State.PublicArmyRosters.IsEmpty())
        { return Finish(TEXT("The privacy screen retained a player's display.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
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
    int32 ReceiptStatus = -1;
    FLiveCoreCounterTestAccess Requests;
    TSharedPtr<const FLiveCoreCounterOffer> Submitted;
    TSharedPtr<FLiveCoreSession> Session;
    TSharedPtr<const FLiveCoreCounterOffer> Original;
    uint64 SubmittedVersion = 0;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterRealTest,
    "Warhammer.LiveCore.Fight.CounterSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCounterRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5COUNTER_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core493 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Counteroffensive on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreCounterIntegration::FCounterSessionCheck(this, Id));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounter494RealTest,
    "Warhammer.LiveCore.Fight.CounterDecline494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCounter494RealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5CO494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5co494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Select Core 49.4.0 and prepare a disposable Counteroffensive on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreCounterIntegration::FCounterSessionCheck(this, Id, true));
    return true;
}
#endif
