#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreFightActivationIntegration
{
// The independent verifier checks the issued activation, both viewer histories and CP ledgers.
class FFightActivationSessionCheck final : public IAutomationLatentCommand
{
public:
    FFightActivationSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Fight activation timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The activation is unresolved.")); }
        const TCHAR* Viewer = Step == EStep::OpenA ? TEXT("player-a") : TEXT("player-b");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected the current player's validated projection and pending decision.")); }

        const auto* Fighter = Vehicle(State, TEXT("player-b"), 29.25, 180.0);
        const auto* Target = Vehicle(State, TEXT("player-a"), 21.5, 0.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || !Fighter || !Target ||
            Fighter->Id.Equals(Target->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both vehicles at their post-Pile In poses.")); }
        if (State.Impact.IsSet() || State.FightStart.IsSet() || State.ShockOutcome.IsSet() ||
            State.Deployment.IsSet() || State.ChargeRoll.IsSet() || State.ChargeTarget.IsSet() ||
            State.ChargeOutcome.IsSet() || State.AttackCount.IsSet() || State.AttackOutcome.IsSet())
        { return Finish(TEXT("Unexpected movement controls, roll or attack summary.")); }
        if (Step == EStep::RefreshedB || Step == EStep::ReceiptB)
        {
            if (!Fighter->Id.Equals(FighterId, ESearchCase::CaseSensitive) ||
                !Target->Id.Equals(TargetId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A vehicle identity changed in B's view.")); }
        }
        if (Step == EStep::ReceiptB) { return CheckFight(State); }
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a pending Fight activation with no command submitted.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.FightStratagem.IsSet())
            { return Finish(TEXT("A received B's Fight activation offer.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty())
            { return Finish(TEXT("Expected a private handoff to B.")); }
            Step = EStep::FirstB;
            Session->ContinuePlayerHandoff();
            return false;
        }

        using namespace Warhammer::LiveCore;
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 1 || !State.Options[0].bAvailable || State.Options[0].Id.IsEmpty() ||
            State.Options[0].Id.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !State.Options[0].Label.Equals(TEXT("vehicles-b:khorne-lord-of-skulls normal"), ESearchCase::CaseSensitive) ||
            !State.Options[0].OfferedUnit.IsSet() || State.FightStratagem.IsSet())
        { return Finish(TEXT("Expected one normal activation with a distinct option ID.")); }
        const auto Members = FocusMembers(State, 0);
        if (Members.Num() != 1 || !State.Models.IsValidIndex(Members[0]) || &State.Models[Members[0]] != Fighter ||
            FocusForModel(State, Members[0]) != 0 || FocusForModel(State, 1 - Members[0]) != INDEX_NONE)
        { return Finish(TEXT("Expected bidirectional focus only for B's fighter.")); }
        if (Step == EStep::FirstB)
        {
            FighterId = Fighter->Id;
            TargetId = Target->Id;
            RequestId = State.RequestId;
            ActivationId = State.Options[0].Id;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained Fight activation.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
            !State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) || !State.Options[0].Id.Equals(ActivationId, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Refresh did not return the same Fight activation offer.")); }

        // Capture the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString OptionId = State.Options[0].Id;
        Step = EStep::ReceiptB;
        Session->SelectOfferedOption(OptionId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained Fight activation.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB };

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

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.FightStratagem.IsSet();
    }

    bool CheckFight(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected one accepted and committed HTTP 200 activation.")); }
        if (State.ProjectionRevision <= Revision || State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            !State.FightStratagem.IsSet() || !State.FightStratagem->bClarity ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            !Offered(State, TEXT("Apoplectic Clarity")) || !Offered(State, TEXT("Decline Stratagem Window")) ||
            !Warhammer::LiveCore::FocusMembers(State, 0).IsEmpty() || !Warhammer::LiveCore::FocusMembers(State, 1).IsEmpty())
        { return Finish(TEXT("Expected B's Apoplectic Clarity window without activation focus.")); }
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
    FString FighterId, TargetId, RequestId, ActivationId;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightActivationRealTest,
    "Warhammer.LiveCore.Fight.ActivationSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFightActivationRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5FIGHTER_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Fight activation game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFightActivationIntegration::FFightActivationSessionCheck(this, Id));
    return true;
}
#endif
