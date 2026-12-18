#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreWeaponGroupIntegration
{
// The disposable game's verifier checks the chosen group's profile and event history.
class FWeaponGroupSessionCheck final : public IAutomationLatentCommand
{
public:
    FWeaponGroupSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Group selection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Weapon group outcome is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the weapon group.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !State.Error.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection of the prepared game.")); }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        if (!State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected authenticated player.")); }
        if (Step == EStep::Receipt) { return CheckResult(State); }

        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before choosing a group.")); }
        if (!State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("select_attack_weapon_group"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a pending Shooting weapon group decision.")); }
        if (State.Shooting || State.AttackCount.IsSet() || State.AttackDice.IsSet())
        { return Finish(TEXT("Unexpected declaration or die controls during group selection.")); }
        if (Step == EStep::OtherViewer)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                State.WeaponGroups.IsSet() || !State.Options.IsEmpty())
            { return Finish(TEXT("B received A's weapon group details or controls.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            !State.WeaponGroups.IsSet() || State.Options.Num() != 2)
        { return Finish(TEXT("Expected A's two finite weapon groups.")); }
        const auto& Groups = State.WeaponGroups.GetValue();
        if (!Groups.ShooterId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !Groups.TargetId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected A's vehicle firing at B's vehicle.")); }
        const auto FindChoice = [&State](const TCHAR* Label)
        {
            return State.Options.FindByPredicate([Label](const FLiveCoreOption& Item)
            {
                return Item.bAvailable && !Item.Id.IsEmpty() && Item.Label.Equals(Label, ESearchCase::CaseSensitive);
            });
        };
        const auto* Skull = FindChoice(TEXT("Resolve Skullhurler"));
        const auto* Ichor = FindChoice(TEXT("Resolve Ichor cannon"));
        if (!Skull || !Ichor) { return Finish(TEXT("Expected both named weapon buttons to be available.")); }
        if (Skull->Id.Equals(Ichor->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("The two weapon buttons share an option ID.")); }
        if (Step == EStep::Open)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            SkullId = Skull->Id;
            IchorId = Ichor->Id;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained group controls.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionA || !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            !Skull->Id.Equals(SkullId, ESearchCase::CaseSensitive) || !Ichor->Id.Equals(IchorId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A's pending request or weapon identities changed before selection.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(TEXT("player-b"), EStep::OtherViewer);
        }

        // Observe the POST before the projection GET replaces the status.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Snapshot = Session->GetState();
            if (Snapshot.bBusy && Snapshot.bLastCommandHasOutcome) { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        // Copy the current issuer's option before dispatch invalidates the array.
        const FString Selected = Skull->Id;
        Step = EStep::Receipt;
        Session->SelectOfferedOption(Selected);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained group controls.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Receipt };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            !State.WeaponGroups.IsSet() && State.Options.IsEmpty() && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && !State.Shooting && !State.AttackCount.IsSet() && !State.AttackDice.IsSet();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected handoff target.")); }
        if (!Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Prior player data survived the handoff curtain.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool CheckResult(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200) { return Finish(TEXT("No HTTP 200 weapon group receipt observed.")); }
        if (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected exactly one accepted and committed group choice.")); }
        if (State.ProjectionRevision <= RevisionA || State.RequestId.IsEmpty() || State.RequestType.IsEmpty() ||
            State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive))
        { return Finish(TEXT("The projection did not advance to a new request.")); }
        if (State.WeaponGroups.IsSet() || State.Options.ContainsByPredicate([this](const FLiveCoreOption& Item)
            { return Item.Id.Equals(SkullId, ESearchCase::CaseSensitive) || Item.Id.Equals(IchorId, ESearchCase::CaseSensitive); }))
        { return Finish(TEXT("The next request retained the previous weapon groups.")); }
        if (!State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            !State.AttackCount.IsSet() || State.Options.Num() != 2)
        { return Finish(TEXT("Expected the attack-count opportunity.")); }
        const auto& Roll = State.AttackCount.GetValue();
        if (!Roll.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            Roll.First < 1 || Roll.First > 6 || Roll.Second < 1 || Roll.Second > 6 ||
            Roll.Total != Roll.First + Roll.Second || Roll.Cost != 1)
        { return Finish(TEXT("Expected the shooter's 2D6 attack count with a 1 CP re-roll.")); }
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
    FString RequestA;
    FString SkullId;
    FString IchorId;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
    int32 ReceiptStatus = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWeaponGroupRealTest,
    "Warhammer.LiveCore.Shooting.WeaponGroupSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreWeaponGroupRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5GROUP_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5decl-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable weapon group game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreWeaponGroupIntegration::FWeaponGroupSessionCheck(this, Id));
    return true;
}
#endif
