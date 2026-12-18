#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreMultiDeclarationIntegration
{
// The disposable game verifier checks both physical weapons and attack pools.
class FMultiDeclarationSessionCheck final : public IAutomationLatentCommand
{
public:
    FMultiDeclarationSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Two-weapon declaration timed out. Discard this disposable game.")); }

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
            State.Models.Num() != 2 || State.UnplacedModelCount != 0)
        { return Finish(TEXT("Expected a pending Shooting decision with both vehicles placed.")); }
        if (Step == EStep::WeaponGroup) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before confirmation.")); }
        if (!State.RequestType.Equals(TEXT("submit_shooting_declaration"), ESearchCase::CaseSensitive) ||
            !State.Options.IsEmpty() || State.Deployment.IsSet() || State.Overwatch)
        { return Finish(TEXT("Expected the prepared declaration without other controls.")); }
        const TArray<int32> Both{1, 0};
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Shooting)
            { return Finish(TEXT("B received A's declaration controls.")); }
            if (Session->SubmitShooting(*Refreshed, Both))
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
            if (Session->SubmitShooting(*Current, TArray<int32>{1, 1}))
            { return Finish(TEXT("A duplicate weapon selection dispatched.")); }
            if (Session->SubmitShooting(*Current, TArray<int32>{0, 2}))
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
        if (Step == EStep::Refreshed)
        {
            if (Current == Original || Current->ProjectionVersion <= Original->ProjectionVersion)
            { return Finish(TEXT("Refresh reused the original offer.")); }
            if (Session->SubmitShooting(*Original, Both))
            { return Finish(TEXT("A stale two-weapon selection dispatched after refresh.")); }
            Refreshed = Current;
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // The local delivery number can repeat after handoff.
        if (Current == Original || Current == Refreshed || Session->SubmitShooting(*Original, Both) ||
            Session->SubmitShooting(*Refreshed, Both))
        { return Finish(TEXT("A pre-handoff offer remained usable on return.")); }
        // Observe the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Snapshot = Session->GetState();
            if (Snapshot.bBusy && Snapshot.bLastCommandHasOutcome) { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        Step = EStep::WeaponGroup;
        if (!Session->SubmitShooting(*Current, Both))
        { return Finish(TEXT("Could not dispatch both weapons in one declaration.")); }
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained declaration controls.")); }
        if (Session->SubmitShooting(*Current, Both))
        { return Finish(TEXT("A second confirmation dispatched while the first was pending.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, WeaponGroup };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && !State.Shooting &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() &&
            !State.Overwatch && !State.Deployment.IsSet() && !State.AttackCount.IsSet() && !State.AttackDice.IsSet();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected handoff target.")); }
        if (!Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() ||
            !Curtain.SessionId.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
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
        if (!Offer.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Offer.TargetUnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return TEXT("Expected A's vehicle firing at B's vehicle."); }
        if (Offer.Weapons.Num() != 2 || Offer.EligibleCount != 2 || Offer.EligibleIndex != INDEX_NONE)
        { return TEXT("Expected two eligible weapons without an implicit selection."); }
        if (Offer.Weapons[0].WeaponId.Equals(Offer.Weapons[1].WeaponId, ESearchCase::CaseSensitive))
        { return TEXT("Duplicate physical weapon identity."); }
        const auto HasWeapon = [&Offer](const TCHAR* Profile, const TCHAR* Name)
        {
            return Offer.Weapons.ContainsByPredicate([Profile, Name](const FLiveCoreShot& Shot)
            {
                return !Shot.WeaponId.IsEmpty() && Shot.UnavailableReason.IsEmpty() &&
                    Shot.ProfileId.Equals(Profile, ESearchCase::CaseSensitive) && Shot.WeaponName.Contains(Name);
            });
        };
        if (!HasWeapon(TEXT("000002642:ichor-cannon:standard"), TEXT("Ichor cannon")) ||
            !HasWeapon(TEXT("000002642:skullhurler:standard"), TEXT("Skullhurler")))
        { return TEXT("Expected an eligible Ichor cannon and Skullhurler."); }
        return nullptr;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200) { return Finish(TEXT("No HTTP 200 declaration receipt observed.")); }
        if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed declaration.")); }
        if (State.ProjectionRevision <= Original->Revision ||
            State.RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's decision did not advance.")); }
        if (State.Shooting || !State.RequestType.Equals(TEXT("select_attack_weapon_group"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            State.Options[0].Id.Equals(State.Options[1].Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected two distinct weapon group choices for A.")); }
        for (const auto& Option : State.Options)
        {
            if (!Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty())
            { return Finish(TEXT("Missing or unavailable weapon group option.")); }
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
    TSharedPtr<const FLiveCoreShootingOffer> Original;
    TSharedPtr<const FLiveCoreShootingOffer> Refreshed;
    int32 ReceiptStatus = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMultiDeclarationRealTest,
    "Warhammer.LiveCore.Shooting.MultiDeclarationSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMultiDeclarationRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5MULTI_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5decl-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable two-weapon game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreMultiDeclarationIntegration::FMultiDeclarationSessionCheck(this, Id));
    return true;
}
#endif
