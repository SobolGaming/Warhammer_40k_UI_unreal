#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreChargeRollIntegration
{
// The disposable game verifier checks the replacement roll and CP ledgers in both player histories.
class FChargeRollSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeRollSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Charge re-roll timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Charge re-roll outcome is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected Command Re-roll.")); }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection for the current player.")); }
        if (Step == EStep::Receipt) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before choosing Command Re-roll.")); }
        if (!State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) || State.AttackCount.IsSet())
        { return Finish(TEXT("Expected the prepared Charge stratagem decision.")); }
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.ChargeRoll.IsSet())
            { return Finish(TEXT("B received A's Charge roll or controls.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || !State.ChargeRoll.IsSet())
        { return Finish(TEXT("Expected A's pending Charge roll and two finite choices.")); }
        const auto Offered = [&State](const TCHAR* Expected)
        {
            return State.Options.ContainsByPredicate([Expected](const FLiveCoreOption& Item)
            { return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
        };
        const auto Roll = State.ChargeRoll.GetValue();
        if (!Roll.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Roll.RerollOption.Equals(TEXT("use-stratagem:command-reroll:target:vehicles-a:khorne-lord-of-skulls"),
                ESearchCase::CaseSensitive) || !Offered(*Roll.RerollOption) || !Offered(TEXT("decline_stratagem_window")))
        { return Finish(TEXT("Expected the vehicle's Command Re-roll and decline options.")); }
        if (Roll.First < 1 || Roll.First > 6 || Roll.Second < 1 || Roll.Second > 6 ||
            Roll.Total != Roll.First + Roll.Second || Roll.Cost != 1)
        { return Finish(TEXT("Expected an unmodified 2D6 Charge roll and a 1 CP cost.")); }
        if (Step == EStep::Open)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Original = Roll;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the Charge offer.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionA || !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            Roll.First != Original.First || Roll.Second != Original.Second)
        { return Finish(TEXT("A's pending Charge roll changed before submission.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a fresh view.")); }
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // Capture the POST status before the following projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        Step = EStep::Receipt;
        Session->SelectOfferedOption(Roll.RerollOption);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained the Charge offer.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Receipt };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.ChargeRoll.IsSet() && !State.AttackCount.IsSet();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Expected a cleared handoff screen for the next player.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one HTTP 200 accepted and committed Command Re-roll.")); }

        // The next actor and phase depend on Core's resolution. A hidden decision has no issued ID for A.
        const bool bHidden = State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden;
        if (State.ProjectionRevision <= RevisionA || State.RequestType.IsEmpty() ||
            State.RequestId.IsEmpty() != bHidden || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a new decision after the Charge re-roll.")); }
        if (State.ChargeRoll.IsSet() ||
            (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions && !State.Options.IsEmpty()))
        { return Finish(TEXT("The Charge roll or controls survived the spend.")); }
        for (const auto& Item : State.Options)
        {
            // A new stratagem window can legitimately reuse the generic decline option.
            if (Item.Id.Equals(Original.RerollOption, ESearchCase::CaseSensitive) ||
                (Item.Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
                 !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive)))
            { return Finish(TEXT("The next decision retained a stale Charge choice.")); }
        }
        return Finish(nullptr);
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
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeRollRealTest,
    "Warhammer.LiveCore.Charge.RollSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeRollRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5CHROLL_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Charge roll game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeRollIntegration::FChargeRollSessionCheck(this, Id));
    return true;
}
#endif
