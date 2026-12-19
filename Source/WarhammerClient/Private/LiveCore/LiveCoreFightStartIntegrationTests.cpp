#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreTerrorIntegration
{
class FTerrorSessionCheck final : public IAutomationLatentCommand
{
public:
    FTerrorSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Terror of Khorne timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The Fight selection is unresolved.")); }
        const bool bViewerA = Step == EStep::OpenA || Step == EStep::ReturnedA;
        const TCHAR* Viewer = bViewerA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_faction_rule_fight_phase_start_option"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the current player's validated projection and pending Fight start decision.")); }
        if (HasOtherControls(State)) { return Finish(TEXT("Unexpected controls or results from an earlier phase.")); }

        const auto* VehicleA = Vehicle(State, TEXT("player-a"), 21.5, 0.0);
        const auto* VehicleB = Vehicle(State, TEXT("player-b"), 29.5, 180.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !VehicleA || !VehicleB ||
            VehicleA->Id.Equals(VehicleB->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both vehicles at their post-Charge poses.")); }
        if (Step == EStep::RefreshedB || Step == EStep::ReceiptB)
        {
            if (!VehicleA->Id.Equals(TargetId, ESearchCase::CaseSensitive) ||
                !VehicleB->Id.Equals(SourceId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A vehicle identity changed in B's view.")); }
        }
        if (Step == EStep::ReceiptB)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one accepted and committed HTTP 200 Fight selection.")); }
            if (State.ProjectionRevision <= RevisionB || State.RequestId.Equals(RequestB, ESearchCase::CaseSensitive) ||
                !Waiting(State))
            { return Finish(TEXT("Expected B to wait for A's new Fight decision without either player's controls.")); }
            if (!State.ShockOutcome.IsSet()) { return Finish(TEXT("Expected B's recorded Battle-shock result.")); }
            const auto& Shock = State.ShockOutcome.GetValue();
            if (!Shock.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
                Shock.Values[0] < 1 || Shock.Values[0] > 6 || Shock.Values[1] < 1 || Shock.Values[1] > 6 ||
                Shock.Modifier != -1 || Shock.Leadership != 6 || Shock.Total != Shock.Values[0] + Shock.Values[1] - 1 ||
                Shock.bPassed != (Shock.Total >= Shock.Leadership))
            { return Finish(TEXT("Unexpected Battle-shock result for the enemy vehicle.")); }
            Test->AddInfo(FString::Printf(TEXT("Battle-shock dice %d %d modifier %d total %d Leadership %d %s"),
                Shock.Values[0], Shock.Values[1], Shock.Modifier, Shock.Total, Shock.Leadership,
                Shock.bPassed ? TEXT("passed") : TEXT("failed")));
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::ClearedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained Battle-shock.")); }
            return false;
        }
        if (State.ShockOutcome.IsSet()) { return Finish(TEXT("Stale Battle-shock result.")); }
        if (Step == EStep::ClearedB)
        {
            if (!Waiting(State) || State.AcceptedActionCount != 1 || State.ProjectionRevision != RevisionB ||
                State.ProjectionVersion <= DeliveryB || !State.RequestId.Equals(RequestB, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected the same pending request without a further submission.")); }
            return Handoff(TEXT("player-a"), EStep::ReturnedA);
        }
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("Unexpected command in a fresh player view.")); }
        if (Step == EStep::OpenA)
        {
            if (!Waiting(State)) { return Finish(TEXT("A received B's Fight details or controls.")); }
            RequestA = State.RequestId;
            return Handoff(TEXT("player-b"), EStep::FirstB);
        }

        const TCHAR* UnitA = TEXT("vehicles-a:khorne-lord-of-skulls");
        const TCHAR* UnitB = TEXT("vehicles-b:khorne-lord-of-skulls");
        const auto* Decline = Offered(State, TEXT("Do not use this ability"));
        const auto* Select = Offered(State, bViewerA ? TEXT("Select vehicles-b:khorne-lord-of-skulls")
                                                    : TEXT("Select vehicles-a:khorne-lord-of-skulls"));
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || !Decline || !Select || Select->Id.Equals(Decline->Id, ESearchCase::CaseSensitive) ||
            !State.FightStart.IsSet() || !State.FightStart->Ability.Equals(TEXT("Terror of Khorne"), ESearchCase::CaseSensitive) ||
            !State.FightStart->UnitId.Equals(bViewerA ? UnitA : UnitB, ESearchCase::CaseSensitive) ||
            !State.FightStart->TargetId.Equals(bViewerA ? UnitB : UnitA, ESearchCase::CaseSensitive) ||
            State.FightStart->Modifier != -1)
        { return Finish(TEXT("Expected the actor's optional Terror of Khorne against the opposing vehicle at -1.")); }
        if (Step == EStep::ReturnedA)
        {
            if (State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A retained the earlier Fight request.")); }
            return Finish(nullptr);
        }
        if (Step == EStep::FirstB)
        {
            SourceId = VehicleB->Id;
            TargetId = VehicleA->Id;
            RequestB = State.RequestId;
            SelectId = Select->Id;
            DeclineId = Decline->Id;
            RevisionB = State.ProjectionRevision;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the Fight offer.")); }
            return false;
        }
        if (State.ProjectionVersion <= DeliveryB || State.ProjectionRevision != RevisionB ||
            !State.RequestId.Equals(RequestB, ESearchCase::CaseSensitive) ||
            !Select->Id.Equals(SelectId, ESearchCase::CaseSensitive) ||
            !Decline->Id.Equals(DeclineId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Refresh did not return the same Fight request and both issued choices.")); }

        // Capture the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        Step = EStep::ReceiptB;
        Session->SelectOfferedOption(SelectId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained the Fight offer.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB, ClearedB, ReturnedA };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing;
        });
    }

    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Label)
    {
        return State.Options.FindByPredicate([Label](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Id.IsEmpty() && Item.Label.Equals(Label, ESearchCase::CaseSensitive); });
    }

    static bool HasOtherControls(const FLiveCoreState& State)
    {
        return State.Deployment.IsSet() || State.Overwatch.IsValid() || State.Shooting.IsValid() ||
            State.WeaponGroups.IsSet() || State.AttackCount.IsSet() || State.AttackDice.IsSet() ||
            State.AttackOutcome.IsSet() || State.ChargeRoll.IsSet() || State.ChargeTarget.IsSet() ||
            State.ChargeOutcome.IsSet() || State.Impact.IsSet();
    }

    static bool Waiting(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            State.Options.IsEmpty() && !State.FightStart.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.FightStart.IsSet() && !State.ShockOutcome.IsSet() && !HasOtherControls(State);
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
    EStep Step = EStep::OpenA;
    FString SourceId, TargetId, RequestA, RequestB, SelectId, DeclineId;
    int64 RevisionB = -1;
    uint64 DeliveryB = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTerrorRealTest,
    "Warhammer.LiveCore.Fight.TerrorSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTerrorRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5TERROR_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Terror of Khorne game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreTerrorIntegration::FTerrorSessionCheck(this, Id));
    return true;
}
#endif
