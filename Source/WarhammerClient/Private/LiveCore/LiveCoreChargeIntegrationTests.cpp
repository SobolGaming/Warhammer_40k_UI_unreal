#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreChargeIntegration
{
class FChargeSelectionSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeSelectionSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Charge selection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Charge selection outcome is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the charging unit.")); }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection for the current player.")); }
        if (!State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected a pending Charge decision.")); }
        if (!BoardMatches(State)) { return Finish(TEXT("Expected the two vehicles in their original positions.")); }
        if (Step == EStep::Receipt) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before selecting the charger.")); }
        if (!State.RequestType.Equals(TEXT("select_charging_unit"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the prepared charging unit request.")); }
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || !NoFocus(State))
            { return Finish(TEXT("B received A's Charge controls or focus.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        const int32 Charger = OfferedIndex(State, TEXT("vehicles-a:khorne-lord-of-skulls"));
        const int32 Complete = OfferedIndex(State, TEXT("complete_charge_phase"));
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || Charger == INDEX_NONE || Complete == INDEX_NONE)
        { return Finish(TEXT("Expected A's Lord of Skulls and the Charge completion option.")); }
        if (!CheckFocus(State, Charger, Complete))
        { return Finish(TEXT("Only A's vehicle should map to the charger in both focus directions.")); }
        if (Step == EStep::Open)
        {
            Originals = State.Models;
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained Charge controls or focus.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionA || !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's charging unit request changed before selection.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a fresh view.")); }
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // Keep the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString Selected = State.Options[Charger].Id;
        Step = EStep::Receipt;
        Session->SelectOfferedOption(Selected);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained Charge controls or focus.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Receipt };

    static int32 OfferedIndex(const FLiveCoreState& State, const TCHAR* Expected)
    {
        return State.Options.IndexOfByPredicate([Expected](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
    }

    static bool CheckFocus(const FLiveCoreState& State, int32 Charger, int32 Complete)
    {
        using namespace Warhammer::LiveCore;
        const auto& Unit = State.Options[Charger].OfferedUnit;
        const auto Members = FocusMembers(State, Charger);
        if (!Unit.IsSet() || Unit->Location != ELiveCoreUnitLocation::Battlefield ||
            Unit->ModelIds.Num() != 1 || Members.Num() != 1 || State.Options[Complete].OfferedUnit.IsSet() ||
            !FocusMembers(State, Complete).IsEmpty()) { return false; }
        for (int32 Index = 0; Index < State.Models.Num(); ++Index)
        {
            const auto& Model = State.Models[Index];
            const bool bCharger = Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
            const FVector Centre = DisplayPoint(Model.PositionInches, State.BoardBoundsInches.GetCenter());
            const int32 Picked = PickModel(State, Centre + FVector::UpVector * 100.0, FVector::DownVector);
            if (Picked != Index || FocusForModel(State, Picked) != (bCharger ? Charger : INDEX_NONE) ||
                (Members[0] == Index) != bCharger ||
                Unit->ModelIds[0].Equals(Model.Id, ESearchCase::CaseSensitive) != bCharger) { return false; }
        }
        return true;
    }

    static bool NoFocus(const FLiveCoreState& State)
    {
        using namespace Warhammer::LiveCore;
        for (const auto& Option : State.Options)
        {
            if (Option.OfferedUnit.IsSet()) { return false; }
        }
        for (int32 Index = 0; Index < 2; ++Index)
        {
            if (FocusForModel(State, Index) != INDEX_NONE || !FocusMembers(State, Index).IsEmpty()) { return false; }
        }
        return true;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !Warhammer::LiveCore::CanInspect(State) && NoFocus(State);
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

    bool BoardMatches(const FLiveCoreState& State) const
    {
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0) { return false; }
        // There is one vehicle per owner. Never assume model aliases cross viewers.
        for (const TCHAR* Owner : {TEXT("player-a"), TEXT("player-b")})
        {
            const auto Owned = [Owner](const FLiveCoreModel& Model)
            { return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive); };
            const auto* Current = State.Models.FindByPredicate(Owned);
            if (!Current || !Current->Rectangle.IsSet() || Current->Rectangle->LengthInches != 7.5 ||
                Current->Rectangle->WidthInches != 5.0) { return false; }
            if (Step == EStep::Open) { continue; }
            const auto* Start = Originals.FindByPredicate(Owned);
            if (!Start || Current->FacingDegrees != Start->FacingDegrees || Current->PositionInches != Start->PositionInches ||
                (Step != EStep::OtherViewer && !Current->Id.Equals(Start->Id, ESearchCase::CaseSensitive))) { return false; }
        }
        return true;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200) { return Finish(TEXT("Missing HTTP 200 charging unit receipt.")); }
        if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed charging unit choice.")); }
        if (State.ProjectionRevision <= RevisionA || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            !NoFocus(State))
        { return Finish(TEXT("A's charging unit decision or focus did not clear.")); }
        if (!State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            OfferedIndex(State, TEXT("decline_stratagem_window")) == INDEX_NONE ||
            OfferedIndex(State, TEXT("use-stratagem:command-reroll:target:vehicles-a:khorne-lord-of-skulls")) == INDEX_NONE)
        { return Finish(TEXT("Expected A's Charge Command Re-roll and decline options.")); }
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
    TArray<FLiveCoreModel> Originals;
    FString RequestA;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeSelectionRealTest,
    "Warhammer.LiveCore.Charge.SelectionSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeSelectionRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5CHARGE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Charge game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeIntegration::FChargeSelectionSessionCheck(this, Id));
    return true;
}
#endif
