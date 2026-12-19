#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p5_d3.py compares both histories and the original single D3 roll.
class FD3CountSessionCheck final : public IAutomationLatentCommand
{
public:
    FD3CountSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Attack count test timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome) { return Finish(TEXT("No command or unresolved outcome expected.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected Command Re-roll.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !State.Error.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the prepared Shooting projection.")); }

        const bool bViewerB = Step == EStep::OtherActor;
        if (!State.ViewerPlayerId.Equals(bViewerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected player after opening or handoff.")); }
        if (bViewerB)
        {
            if (State.AttackCount.IsSet() || !State.Options.IsEmpty())
            { return Finish(TEXT("B received A's roll or choices.")); }
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive))
            { return Finish(TEXT("B should be waiting for A's stratagem decision.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.RequestId.IsEmpty() || State.Options.Num() != 2)
        { return Finish(TEXT("Expected two finite options for A.")); }
        const auto Offered = [&State](const TCHAR* Expected)
        {
            return State.Options.ContainsByPredicate([Expected](const FLiveCoreOption& Item)
            { return Item.bAvailable && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
        };
        if (!State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) || !State.AttackCount.IsSet())
        { return Finish(TEXT("Missing A's pending attack count.")); }
        const auto Roll = State.AttackCount.GetValue();
        if (!Roll.UnitId.Equals(TEXT("vehicles-a:forgefiend-1"), ESearchCase::CaseSensitive) ||
            !Roll.RerollOption.Equals(TEXT("use-stratagem:command-reroll:target:vehicles-a:forgefiend-1"),
                ESearchCase::CaseSensitive) || !Offered(*Roll.RerollOption) || !Offered(TEXT("decline_stratagem_window")))
        { return Finish(TEXT("Expected the vehicle's Command Re-roll and decline options.")); }
        if (Roll.Sides != 3 || Roll.First < 1 || Roll.First > 3 || Roll.Second != 0 ||
            Roll.Total != Roll.First || Roll.Cost != 1)
        { return Finish(TEXT("Expected a pending D3 roll and a 1 CP cost.")); }
        if (Step == EStep::Open)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Original = Roll;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the attack roll.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionA || !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            Roll.First != Original.First || Roll.Second != Original.Second)
        { return Finish(TEXT("A's pending attack roll changed before submission.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("No new projection after refresh.")); }
            return Handoff(TEXT("player-b"), EStep::OtherActor);
        }

        return Finish(Step == EStep::Returned ? nullptr : TEXT("Unexpected step after handoff."));
    }

private:
    enum class EStep { Open, Refreshed, OtherActor, Returned };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            !State.AttackCount.IsSet() && State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() || !Curtain.SessionId.IsEmpty())
        { return Finish(TEXT("Expected a cleared private handoff screen for the next player.")); }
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
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Open;
    FLiveCoreRollOffer Original;
    FString RequestA;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreD3CountRealTest,
    "Warhammer.LiveCore.Shooting.D3CountSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreD3CountRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5D3_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5d3-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable attack count game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FD3CountSessionCheck(this, Id));
    return true;
}
#endif
