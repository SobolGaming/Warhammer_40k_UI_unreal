#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreChargeMissIntegration
{
// The disposable game verifier checks both viewer histories, the resolved roll and CP ledgers.
class FChargeMissSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeMissSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Charge miss timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The Charge decline is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the Charge decline.")); }
        const bool bViewerB = Step == EStep::WaitingB || Step == EStep::MovementB;
        const TCHAR* Viewer = bViewerB ? TEXT("player-b") : TEXT("player-a");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the current player's validated projection and a pending decision.")); }
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 ||
            !HasVehicle(State, TEXT("player-a"), 21.5, 0.0) || !HasVehicle(State, TEXT("player-b"), 40.0, 180.0))
        { return Finish(TEXT("Expected both vehicles at their prepared positions and facings.")); }
        if (State.ChargeTarget.IsSet() || State.Deployment.IsSet() || State.AttackOutcome.IsSet() ||
            State.AttackCount.IsSet() || (Step != EStep::Receipt && State.ChargeOutcome.IsSet()))
        { return Finish(TEXT("Unexpected Charge result, target, move or attack summary.")); }
        if (Step == EStep::Receipt || Step == EStep::AfterRefresh) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("Unexpected command in a fresh player view.")); }
        if (Step == EStep::MovementB)
        {
            if (!IsMovement(State) || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
                !Offered(State, TEXT("vehicles-b:khorne-lord-of-skulls")))
            { return Finish(TEXT("Expected B's own Movement unit choice without the previous Charge result.")); }
            return Finish(nullptr);
        }
        if (!State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the prepared Charge stratagem decision.")); }
        if (Step == EStep::WaitingB)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.ChargeRoll.IsSet())
            { return Finish(TEXT("B received A's pending Charge roll or choices.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        const auto* Decline = Offered(State, TEXT("decline_stratagem_window"));
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || !State.ChargeRoll.IsSet() || !Decline)
        { return Finish(TEXT("Expected A's Charge offer with an available decline option.")); }
        const auto& Roll = State.ChargeRoll.GetValue();
        if (!Roll.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Roll.RerollOption.Equals(TEXT("use-stratagem:command-reroll:target:vehicles-a:khorne-lord-of-skulls"),
                ESearchCase::CaseSensitive) || !Offered(State, *Roll.RerollOption) || Roll.Cost != 1)
        { return Finish(TEXT("Expected A's vehicle and the 1 CP Command Re-roll.")); }
        // Only this prepared fixture starts the Charge at 11 inches. Core supplies the outcome.
        if (Roll.First < 1 || Roll.First > 6 || Roll.Second < 1 || Roll.Second > 6 ||
            Roll.Total != Roll.First + Roll.Second || Roll.Total >= 11)
        { return Finish(TEXT("Prepare an unmodified initial 2D6 Charge roll below 11.")); }
        if (Step == EStep::Open)
        {
            Original = Roll;
            return Refresh(State, EStep::Refreshed);
        }
        if (!SameRequest(State) || Roll.First != Original.First || Roll.Second != Original.Second)
        { return Finish(TEXT("A's Charge offer or original dice changed before the decline.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a fresh view.")); }
            return Handoff(TEXT("player-b"), EStep::WaitingB);
        }

        // Capture the POST status before the projection and history reads replace it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString OptionId = Decline->Id;
        Step = EStep::Receipt;
        Session->SelectOfferedOption(OptionId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained the Charge offer.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, WaitingB, Returned, Receipt, AfterRefresh, MovementB };

    static bool HasVehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.ContainsByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && Model.Rectangle.IsSet() &&
                Model.PositionInches.Equals(FVector(X, 57.4, 0.0), 1.e-9) && Model.FacingDegrees == Facing;
        });
    }

    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Expected)
    {
        return State.Options.FindByPredicate([Expected](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
    }

    static bool IsMovement(const FLiveCoreState& State)
    {
        return State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) &&
            State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) &&
            !State.ChargeRoll.IsSet();
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed HTTP 200 Charge decline.")); }
        if (!IsMovement(State) || State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
            !State.Options.IsEmpty())
        { return Finish(TEXT("Expected A to wait for B's Movement without Charge controls.")); }
        if (Step == EStep::AfterRefresh)
        {
            if (State.ProjectionVersion <= DeliveryA || !SameRequest(State))
            { return Finish(TEXT("Refresh did not return the same pending Movement decision.")); }
            return Handoff(TEXT("player-b"), EStep::MovementB);
        }
        if (State.ProjectionRevision <= RevisionA || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            !State.ChargeOutcome.IsSet())
        { return Finish(TEXT("Expected A's new projection and the resolved Charge miss.")); }
        const auto& Result = State.ChargeOutcome.GetValue();
        if (!Result.UnitId.Equals(Original.UnitId, ESearchCase::CaseSensitive) || Result.bMoveAvailable ||
            Result.Values[0] != Original.First || Result.Values[1] != Original.Second || Result.Total != Original.Total)
        { return Finish(TEXT("Expected no Charge Move and the same unit, ordered dice and total.")); }
        return Refresh(State, EStep::AfterRefresh);
    }

    bool SameRequest(const FLiveCoreState& State) const
    {
        return State.ProjectionRevision == RevisionA && State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive);
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.ChargeRoll.IsSet() && !State.ChargeOutcome.IsSet() && !State.ChargeTarget.IsSet() &&
            !State.Deployment.IsSet() && !State.AttackCount.IsSet() && !State.AttackOutcome.IsSet();
    }

    bool Refresh(const FLiveCoreState& State, EStep Next)
    {
        RequestA = State.RequestId;
        RevisionA = State.ProjectionRevision;
        DeliveryA = State.ProjectionVersion;
        Step = Next;
        Session->Refresh();
        if (!State.bBusy || !Cleared(State) ||
            !State.Status.Equals(TEXT("Refreshing the current player view…"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Refresh retained Charge choices, result or stale status.")); }
        return false;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty() ||
            Curtain.bLastCommandHasOutcome || Curtain.AcceptedActionCount != 0)
        { return Finish(TEXT("Expected a cleared handoff screen for the next player.")); }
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
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeMissRealTest,
    "Warhammer.LiveCore.Charge.MissSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeMissRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5CHMISS_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Charge miss game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeMissIntegration::FChargeMissSessionCheck(this, Id));
    return true;
}
#endif
