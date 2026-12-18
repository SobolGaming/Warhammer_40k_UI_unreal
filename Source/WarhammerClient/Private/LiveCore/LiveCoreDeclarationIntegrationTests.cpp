#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p5_declaration.py stops before A's shot and independently checks
// the recorded submission, matching attack pool and both players' projections.
class FDeclarationSessionCheck final : public IAutomationLatentCommand
{
public:
    FDeclarationSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Normal declaration timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile)
        { return Finish(TEXT("Declaration outcome is unresolved. Do not resubmit.")); }
        if (!State.RecordedCommandError.IsEmpty())
        { return Finish(TEXT("Core recorded a rejected declaration.")); }
        if (State.LastHttpStatus != 200) { return Finish(TEXT("Expected HTTP 200 for the current projection.")); }
        if (!State.Error.IsEmpty() || !Warhammer::LiveCore::CanInspect(State))
        { return Finish(TEXT("Could not inspect a validated player projection.")); }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected session or authenticated player.")); }
        if (!State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected a pending Shooting decision.")); }
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0)
        { return Finish(TEXT("Expected both vehicles on the battlefield.")); }
        if (Step == EStep::Stratagem) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before confirmation.")); }
        if (!State.RequestType.Equals(TEXT("submit_shooting_declaration"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the prepared shooting declaration request.")); }
        if (!State.Options.IsEmpty() || State.Deployment.IsSet() || State.Overwatch)
        { return Finish(TEXT("Unrelated decision controls appeared during the declaration.")); }
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || State.Shooting)
            { return Finish(TEXT("B received controls for A's declaration.")); }
            if (Session->SubmitShooting(*Refreshed))
            { return Finish(TEXT("B could submit A's declaration.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (const TCHAR* Failure = CheckOffer(State)) { return Finish(Failure); }
        const auto Current = State.Shooting;
        if (Step == EStep::Open)
        {
            Original = Current;
            Step = EStep::Refresh;
            Session->Refresh();
            if (!State.bBusy || !ControlsCleared(State))
            { return Finish(TEXT("Refresh retained declaration controls.")); }
            return false;
        }
        if (Current->Revision != Original->Revision ||
            !Current->RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's pending declaration changed before confirmation.")); }
        if (Step == EStep::Refresh)
        {
            if (Current->ProjectionVersion <= Original->ProjectionVersion || Current == Original)
            { return Finish(TEXT("Refresh reused the original declaration token.")); }
            if (Session->SubmitShooting(*Original))
            { return Finish(TEXT("A stale declaration could dispatch after refresh.")); }
            Refreshed = Current;
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // Handoff may reset the local delivery counter to its initial value.
        if (Current == Original || Current == Refreshed || Session->SubmitShooting(*Original) ||
            Session->SubmitShooting(*Refreshed))
        { return Finish(TEXT("A pre-handoff declaration remained usable on return.")); }
        // Capture the POST status while the subsequent projection GET is in flight.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Snapshot = Session->GetState();
            if (Snapshot.bBusy && Snapshot.bLastCommandHasOutcome) { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        Step = EStep::Stratagem;
        if (!Session->SubmitShooting(*Current))
        { return Finish(TEXT("Could not dispatch A's fresh declaration.")); }
        if (!State.bBusy || !ControlsCleared(State))
        { return Finish(TEXT("Dispatch retained declaration controls.")); }
        if (Session->SubmitShooting(*Current))
        { return Finish(TEXT("A second confirmation dispatched while the first was pending.")); }
        return false;
    }

private:
    enum class EStep { Open, Refresh, OtherViewer, Returned, Stratagem };

    static bool ControlsCleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && !State.Shooting &&
            State.Options.IsEmpty() && !State.Overwatch && !State.Deployment.IsSet();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected handoff target.")); }
        if (!ControlsCleared(Curtain) || !Curtain.SessionId.IsEmpty() || !Curtain.ViewerPlayerId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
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
        { return TEXT("Declaration does not belong to the current player projection."); }
        if (Offer.Round != 1 || Offer.SourceRequestId.IsEmpty() ||
            Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty())
        { return TEXT("Missing first-round source or visibility binding."); }
        if (!Offer.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Offer.TargetUnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return TEXT("Expected A's vehicle firing at B's vehicle."); }
        for (const auto& Model : State.Models)
        {
            const bool bShooter = Model.Id.Equals(Offer.AttackerModelId, ESearchCase::CaseSensitive);
            if ((!bShooter && !Model.Id.Equals(Offer.TargetModelId, ESearchCase::CaseSensitive)) ||
                !Model.OwnerPlayerId.Equals(bShooter ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive))
            { return TEXT("Attacker or target does not match its placed model."); }
        }
        if (Offer.Weapons.Num() != 2 || !Offer.Weapons.IsValidIndex(Offer.EligibleIndex))
        { return TEXT("Expected two weapon copies and one eligible index."); }
        const auto& Eligible = Offer.Weapons[Offer.EligibleIndex];
        const auto& Other = Offer.Weapons[1 - Offer.EligibleIndex];
        if (Eligible.WeaponId.IsEmpty() || Other.WeaponId.IsEmpty() ||
            Eligible.WeaponId.Equals(Other.WeaponId, ESearchCase::CaseSensitive))
        { return TEXT("Missing or duplicate physical weapon identity."); }
        if (!Eligible.ProfileId.Equals(TEXT("000002642:skullhurler:standard"), ESearchCase::CaseSensitive) ||
            !Eligible.WargearId.Equals(TEXT("000002642:skullhurler"), ESearchCase::CaseSensitive) ||
            !Eligible.WeaponName.Contains(TEXT("Skullhurler")) || !Eligible.UnavailableReason.IsEmpty())
        { return TEXT("Expected an eligible Skullhurler."); }
        if (!Other.ProfileId.Equals(TEXT("000002642:gorestorm-cannon:standard"), ESearchCase::CaseSensitive) ||
            !Other.WargearId.Equals(TEXT("000002642:gorestorm-cannon"), ESearchCase::CaseSensitive) ||
            !Other.WeaponName.Contains(TEXT("Gorestorm cannon")) ||
            !Other.UnavailableReason.Equals(TEXT("out_of_range"), ESearchCase::CaseSensitive))
        { return TEXT("Expected the Gorestorm cannon to be out of range."); }
        return nullptr;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200) { return Finish(TEXT("No HTTP 200 declaration receipt observed.")); }
        if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed shot.")); }
        if (State.ProjectionRevision <= Original->Revision ||
            State.RequestId.Equals(Original->RequestId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's projection did not advance to a new request.")); }
        if (State.Shooting || !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2)
        { return Finish(TEXT("Expected A's finite two-option stratagem decision.")); }
        const auto HasChoice = [&State](const TCHAR* IdToFind)
        {
            return State.Options.ContainsByPredicate([IdToFind](const FLiveCoreOption& Choice)
            { return Choice.bAvailable && Choice.Id.Equals(IdToFind, ESearchCase::CaseSensitive); });
        };
        if (!HasChoice(TEXT("decline_stratagem_window")) ||
            !HasChoice(TEXT("use-stratagem:command-reroll:target:vehicles-a:khorne-lord-of-skulls")))
        { return Finish(TEXT("Expected the Command Re-roll and decline choices.")); }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeclarationRealTest,
    "Warhammer.LiveCore.Shooting.DeclarationSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDeclarationRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5DECL_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5decl-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a fresh disposable declaration game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FDeclarationSessionCheck(this, Id));
    return true;
}
#endif
