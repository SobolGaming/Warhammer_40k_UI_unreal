#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace LiveCorePhysicalWeaponsIntegration
{
constexpr TCHAR Shooter[] = TEXT("vehicles-a:forgefiend-1");
constexpr TCHAR TargetUnit[] = TEXT("vehicles-b:khorne-lord-of-skulls");

// prepare_p5_physical.py verifies the exact issued IDs of copies 1 and 3 in
// offer order in both histories, including both pools and the gathered group.
class FPhysicalWeaponsSessionCheck final : public IAutomationLatentCommand
{
public:
    FPhysicalWeaponsSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Physical weapon declaration timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Declaration outcome is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the declaration.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !State.Error.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection of the prepared game.")); }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected authenticated player.")); }
        if (!State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !ExpectedModels(State))
        { return Finish(TEXT("Expected Shooting with A's oval Forgefiend and B's rectangular Lord of Skulls.")); }
        if (Step == EStep::Stratagem) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted)
        { return Finish(TEXT("A command was recorded before confirmation.")); }
        if (!State.RequestType.Equals(TEXT("submit_shooting_declaration"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || State.Deployment || State.Overwatch || State.Counteroffensive || State.Melee ||
            State.AttackCount || State.AttackDice || State.WeaponGroups)
        { return Finish(TEXT("Expected the prepared declaration without other controls.")); }
        // Skip the middle copy and select the other two in reverse order.
        const TArray<int32> Selected{2, 0};
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Shooting)
            { return Finish(TEXT("B received A's declaration controls.")); }
            if (Session->SubmitShooting(*Refreshed, Selected))
            { return Finish(TEXT("B could dispatch A's declaration.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (const TCHAR* Failure = CheckOffer(State)) { return Finish(Failure); }
        const auto Current = State.Shooting;
        if (Step == EStep::Open)
        {
            if (Session->SubmitShooting(*Current))
            { return Finish(TEXT("The single-weapon shortcut dispatched without an explicit selection.")); }
            if (Session->SubmitShooting(*Current, TArray<int32>{}))
            { return Finish(TEXT("An empty selection dispatched.")); }
            if (Session->SubmitShooting(*Current, TArray<int32>{2, 0, 2}))
            { return Finish(TEXT("A duplicate weapon selection dispatched.")); }
            if (Session->SubmitShooting(*Current, TArray<int32>{0, 3}) ||
                Session->SubmitShooting(*Current, TArray<int32>{INDEX_NONE, 2}))
            { return Finish(TEXT("A selection outside the offered inventory dispatched.")); }
            if (State.bBusy || State.Shooting != Current || !State.Error.IsEmpty())
            { return Finish(TEXT("An invalid selection disturbed the current offer.")); }
            Original = Current;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained declaration controls.")); }
            return false;
        }
        if (Current->Revision != Original->Revision ||
            !Current->RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's pending declaration changed before confirmation.")); }
        for (int32 Index = 0; Index < Current->Weapons.Num(); ++Index)
        {
            if (!Current->Weapons[Index].WeaponId.Equals(Original->Weapons[Index].WeaponId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A's weapon IDs or order changed while the declaration was pending.")); }
        }
        if (Step == EStep::Refreshed)
        {
            if (Current == Original || Current->ProjectionVersion <= Original->ProjectionVersion)
            { return Finish(TEXT("Refresh reused the original offer.")); }
            if (Session->SubmitShooting(*Original, Selected))
            { return Finish(TEXT("A stale copy selection dispatched after refresh.")); }
            Refreshed = Current;
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // The local delivery number can repeat after handoff.
        if (Current == Original || Current == Refreshed || Session->SubmitShooting(*Original, Selected) ||
            Session->SubmitShooting(*Refreshed, Selected))
        { return Finish(TEXT("A pre-handoff offer remained usable on return.")); }
        // Observe the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Snapshot = Session->GetState();
            if (Snapshot.bBusy && Snapshot.bLastCommandHasOutcome && !ReceiptStatus.IsSet())
            { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        Step = EStep::Stratagem;
        if (!Session->SubmitShooting(*Current, Selected))
        { return Finish(TEXT("Could not dispatch copies 3 and 1 in one declaration.")); }
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained declaration controls.")); }
        if (Session->SubmitShooting(*Current, Selected))
        { return Finish(TEXT("A second confirmation dispatched while the first was pending.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Stratagem };

    static bool ExpectedModels(const FLiveCoreState& State)
    {
        return State.Models.Num() == 2 && State.UnplacedModelCount == 0 &&
            State.Models.ContainsByPredicate([](const FLiveCoreModel& Model)
            {
                return Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
                    Model.PlacedUnitId.Equals(Shooter, ESearchCase::CaseSensitive) &&
                    Model.Ellipse.IsSet() && !Model.Rectangle;
            }) &&
            State.Models.ContainsByPredicate([](const FLiveCoreModel& Model)
            {
                return Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
                    Model.PlacedUnitId.Equals(TargetUnit, ESearchCase::CaseSensitive) &&
                    Model.Rectangle.IsSet() && !Model.Ellipse;
            });
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && !State.Shooting &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
            !State.Overwatch && !State.Counteroffensive && !State.Melee && !State.Deployment &&
            !State.AttackCount && !State.AttackDice && !State.WeaponGroups;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected handoff target.")); }
        if (!Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() ||
            !Curtain.SessionId.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty() ||
            Curtain.PublicPoints || Curtain.DeploymentZones)
        { return Finish(TEXT("Prior player data survived the handoff curtain.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    static const TCHAR* CheckOffer(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Shooting || !State.Shooting)
        { return TEXT("A did not receive a supported declaration."); }
        const auto& Offer = *State.Shooting;
        if (!Offer.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
            !Offer.ViewerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            Offer.Revision != State.ProjectionRevision || Offer.ProjectionVersion != State.ProjectionVersion)
        { return TEXT("Declaration does not belong to the current projection."); }
        if (Offer.Round != 1 || Offer.SourceRequestId.IsEmpty() || Offer.SourceResultId.IsEmpty() ||
            Offer.VisibilityKey.IsEmpty() || !Offer.UnitId.Equals(Shooter, ESearchCase::CaseSensitive) ||
            !Offer.TargetUnitId.Equals(TargetUnit, ESearchCase::CaseSensitive))
        { return TEXT("Expected the Forgefiend's first-round declaration against B's Lord of Skulls."); }
        for (const auto& Model : State.Models)
        {
            const bool bShooter = Model.PlacedUnitId.Equals(Offer.UnitId, ESearchCase::CaseSensitive);
            const auto& ExpectedId = bShooter ? Offer.AttackerModelId : Offer.TargetModelId;
            if (!Model.Id.Equals(ExpectedId, ESearchCase::CaseSensitive))
            { return TEXT("The declaration does not refer to the current placed models."); }
        }
        if (Offer.Weapons.Num() != 3 || Offer.EligibleCount != 3 || Offer.EligibleIndex != INDEX_NONE)
        { return TEXT("Expected three eligible physical copies without an implicit selection."); }
        for (int32 Index = 0; Index < Offer.Weapons.Num(); ++Index)
        {
            const auto& Shot = Offer.Weapons[Index];
            if (Shot.WeaponId.TrimStartAndEnd().IsEmpty() || !Shot.UnavailableReason.IsEmpty() ||
                !Shot.ProfileId.Equals(TEXT("000002638:ectoplasma-cannon:standard"), ESearchCase::CaseSensitive) ||
                !Shot.WargearId.Equals(TEXT("000002638:ectoplasma-cannon"), ESearchCase::CaseSensitive) ||
                !Shot.WeaponName.Equals(TEXT("Ectoplasma cannon"), ESearchCase::CaseSensitive))
            { return TEXT("Expected three available Ectoplasma cannons sharing one profile."); }
            for (int32 Prior = 0; Prior < Index; ++Prior)
            {
                if (Shot.WeaponId.Equals(Offer.Weapons[Prior].WeaponId, ESearchCase::CaseSensitive))
                { return TEXT("Duplicate physical weapon ID."); }
            }
        }
        return nullptr;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (!ReceiptStatus.IsSet() || *ReceiptStatus != 200) { return Finish(TEXT("No HTTP 200 declaration receipt observed.")); }
        if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed declaration.")); }
        if (State.ProjectionRevision <= Original->Revision ||
            State.RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's decision did not advance.")); }
        if (State.Shooting || State.WeaponGroups || State.Deployment || State.Melee || State.CurrentDecline() ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2)
        { return Finish(TEXT("Expected A's unanswered two-option stratagem decision.")); }
        const auto HasChoice = [&State](const TCHAR* ChoiceId)
        {
            return State.Options.ContainsByPredicate([ChoiceId](const FLiveCoreOption& Option)
            { return Option.bAvailable && !Option.Label.IsEmpty() && Option.Id.Equals(ChoiceId, ESearchCase::CaseSensitive); });
        };
        if (!HasChoice(TEXT("decline_stratagem_window")) ||
            !HasChoice(TEXT("use-stratagem:command-reroll:target:vehicles-a:forgefiend-1")))
        { return Finish(TEXT("Expected A's Command Re-roll and decline options.")); }
        // Leave both choices untouched. The public history verifier checks the first cannon's D3.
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
    TSharedPtr<const FLiveCoreShootingOffer> Original;
    TSharedPtr<const FLiveCoreShootingOffer> Refreshed;
    TOptional<int32> ReceiptStatus;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePhysicalWeaponsRealTest,
    "Warhammer.LiveCore.Shooting.PhysicalCopiesSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePhysicalWeaponsRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5PHYSICAL_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5physical-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable three-cannon game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCorePhysicalWeaponsIntegration::FPhysicalWeaponsSessionCheck(this, Id));
    return true;
}
#endif
