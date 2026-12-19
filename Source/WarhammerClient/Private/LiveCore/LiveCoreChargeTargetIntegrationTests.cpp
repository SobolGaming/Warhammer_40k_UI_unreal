#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreChargeTargetIntegration
{
class FChargeTargetSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeTargetSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Charge target selection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Charge target selection is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the Charge target.")); }
        const bool bViewerA = Step == EStep::OpenA || Step == EStep::ReturnedA;
        const TCHAR* Viewer = bViewerA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection for the current player.")); }
        if (Step == EStep::Receipt) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before choosing the Charge target.")); }
        if (!State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("select_charge_targets"), ESearchCase::CaseSensitive) ||
            State.ChargeRoll.IsSet() || State.AttackCount.IsSet())
        { return Finish(TEXT("Expected the prepared Charge target decision without a re-roll offer.")); }
        if (bViewerA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.ChargeTarget.IsSet())
            { return Finish(TEXT("A received B's Charge target summary or controls.")); }
            return Handoff(TEXT("player-b"), Step == EStep::OpenA ? EStep::FirstB : EStep::ReturnedB);
        }

        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || !State.ChargeTarget.IsSet())
        { return Finish(TEXT("Expected B's Charge target and two finite choices.")); }
        const auto Offered = [&State](const TCHAR* Expected)
        {
            return State.Options.ContainsByPredicate([Expected](const FLiveCoreOption& Item)
            { return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
        };
        const auto Offer = State.ChargeTarget.GetValue();
        if (!Offer.UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Offer.TargetId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            Offer.OptionId.IsEmpty() || Offer.OptionId.Equals(TEXT("decline_charge_targets"), ESearchCase::CaseSensitive) ||
            !Offered(*Offer.OptionId) || !Offered(TEXT("decline_charge_targets")))
        { return Finish(TEXT("Expected B to be offered A's vehicle and the separate decline option.")); }
        if (Offer.Roll <= 0 || !FMath::IsFinite(Offer.Limit) || Offer.Limit <= 0.0 ||
            !FMath::IsFinite(Offer.Distance) || Offer.Distance <= 0.0)
        { return Finish(TEXT("Expected Core's Charge roll, movement limit and target distance.")); }
        if (Step == EStep::FirstB)
        {
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            DeliveryB = State.ProjectionVersion;
            Original = Offer;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the Charge target offer.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionB || !State.RequestId.Equals(RequestB, ESearchCase::CaseSensitive) ||
            !Offer.OptionId.Equals(Original.OptionId, ESearchCase::CaseSensitive) || Offer.Roll != Original.Roll ||
            Offer.Limit != Original.Limit || Offer.Distance != Original.Distance)
        { return Finish(TEXT("B's Charge target offer changed before submission.")); }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB) { return Finish(TEXT("Refresh did not deliver a fresh view.")); }
            return Handoff(TEXT("player-a"), EStep::ReturnedA);
        }

        // Capture the POST status before the following projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        Step = EStep::Receipt;
        Session->SelectOfferedOption(Offer.OptionId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained the Charge target offer.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReturnedA, ReturnedB, Receipt };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.ChargeTarget.IsSet() && !State.ChargeRoll.IsSet() && !State.AttackCount.IsSet();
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
        { return Finish(TEXT("Expected exactly one HTTP 200 accepted and committed Charge target choice.")); }

        // The disposable game verifier checks the exact submit_movement_proposal payload.
        const bool bHidden = State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden;
        if (State.ProjectionRevision <= RevisionB || State.RequestType.IsEmpty() ||
            State.RequestId.IsEmpty() != bHidden || State.RequestId.Equals(RequestB, ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("select_charge_targets"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a new decision after choosing the Charge target.")); }
        if (State.ChargeTarget.IsSet() ||
            (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions && !State.Options.IsEmpty()))
        { return Finish(TEXT("The Charge target summary or controls survived selection.")); }
        for (const auto& Item : State.Options)
        {
            if (Item.Id.Equals(Original.OptionId, ESearchCase::CaseSensitive) ||
                Item.Id.Equals(TEXT("decline_charge_targets"), ESearchCase::CaseSensitive))
            { return Finish(TEXT("The next decision retained a stale Charge target choice.")); }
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
    EStep Step = EStep::OpenA;
    FLiveCoreChargeTarget Original;
    FString RequestB;
    int64 RevisionB = -1;
    uint64 DeliveryB = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeTargetRealTest,
    "Warhammer.LiveCore.Charge.TargetSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeTargetRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5TARGET_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Charge target game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeTargetIntegration::FChargeTargetSessionCheck(this, Id));
    return true;
}
#endif
