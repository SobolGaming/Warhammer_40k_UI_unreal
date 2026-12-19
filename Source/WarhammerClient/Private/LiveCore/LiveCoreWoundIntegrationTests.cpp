#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreWoundIntegration
{
// The independent verifier checks the issued selections, both viewer histories and CP ledgers.
class FWoundSessionCheck final : public IAutomationLatentCommand
{
public:
    FWoundSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Command Re-roll timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The decline is unresolved.")); }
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
        if (State.Melee || State.FightStratagem.IsSet() || State.Impact.IsSet() || State.FightStart.IsSet() || State.ShockOutcome.IsSet() ||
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
        if (State.HitOutcome.IsSet() || State.WoundRoll.IsSet())
        { return Finish(TEXT("Unexpected carried hit history or wound summary.")); }
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a pending Fight stratagem with no command submitted.")); }
        if (Step == EStep::OpenA)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || State.HitRoll.IsSet())
            { return Finish(TEXT("A received B's Command Re-roll offer.")); }
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty())
            { return Finish(TEXT("Expected a private handoff to B.")); }
            Step = EStep::FirstB;
            Session->ContinuePlayerHandoff();
            return false;
        }

        const auto* Decline = Offered(State, TEXT("Decline Stratagem Window"));
        const auto* Use = Offered(State, TEXT("Command Re-roll"));
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            State.Options.Num() != 2 || !Use || !Decline || Use->Id.Equals(Decline->Id, ESearchCase::CaseSensitive) ||
            !Decline->Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) ||
            !ValidHit(State))
        { return Finish(TEXT("Expected B's 1 CP Command Re-roll on B's vehicle and the decline choice.")); }
        if (Step == EStep::FirstB)
        {
            FighterId = Fighter->Id;
            TargetId = Target->Id;
            RequestId = State.RequestId;
            UseId = Use->Id;
            FirstFace = State.HitRoll->First;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained Command Re-roll.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
            !State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            !Use->Id.Equals(UseId, ESearchCase::CaseSensitive) || State.HitRoll->First != FirstFace)
        { return Finish(TEXT("Refresh did not return the same Command Re-roll offer.")); }

        // Capture the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString OptionId = Decline->Id;
        Step = EStep::ReceiptB;
        Session->SelectOfferedOption(OptionId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained Command Re-roll.")); }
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

    static bool ValidDie(const FLiveCoreState& State, const TOptional<FLiveCoreRollOffer>& Offer)
    {
        if (!Offer.IsSet()) { return false; }
        const auto* Use = Offered(State, TEXT("Command Re-roll"));
        return Offer->Cost == 1 && Offer->First >= 1 && Offer->First <= 6 &&
            Offer->Total == Offer->First && Offer->Second == 0 &&
            Offer->UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) &&
            Use && Use->Id.Equals(Offer->RerollOption, ESearchCase::CaseSensitive);
    }

    static bool ValidHit(const FLiveCoreState& State) { return ValidDie(State, State.HitRoll); }
    static bool ValidWound(const FLiveCoreState& State) { return ValidDie(State, State.WoundRoll); }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.FightStratagem.IsSet() && !State.HitRoll.IsSet() && !State.HitOutcome.IsSet() && !State.WoundRoll.IsSet();
    }

    bool CheckFight(const FLiveCoreState& State)
    {
        if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected one accepted and committed HTTP 200 decline.")); }
        if (State.ProjectionRevision <= Revision || State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            State.FightStratagem.IsSet() || !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            !Offered(State, TEXT("Decline Stratagem Window")) || !Offered(State, TEXT("Command Re-roll")) ||
            !ValidWound(State) || State.HitRoll.IsSet())
        { return Finish(TEXT("Expected the next wound die and a fresh pair of choices.")); }
        if (!bRefreshedWound)
        {
            if (!State.HitOutcome.IsSet() || State.HitOutcome->Face != FirstFace)
            { return Finish(TEXT("Expected the previous hit face from Core history.")); }
            Test->AddInfo(FString::Printf(TEXT("Hit face %d, successful %d, critical %d, first wound die %d"),
                FirstFace, int32(State.HitOutcome->bSuccessful), int32(State.HitOutcome->bCritical), State.WoundRoll->First));
            WoundRevision = State.ProjectionRevision;
            WoundRequest = State.RequestId;
            WoundFace = State.WoundRoll->First;
            bRefreshedWound = true;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained a past hit or pending die.")); }
            return false;
        }
        if (State.HitOutcome.IsSet() || WoundRevision != State.ProjectionRevision || State.WoundRoll->First != WoundFace ||
            !State.RequestId.Equals(WoundRequest, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Refresh changed the wound offer or retained the previous hit.")); }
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
    FString FighterId, TargetId, RequestId, UseId;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 FirstFace = 0;
    bool bRefreshedWound = false;
    FString WoundRequest;
    int64 WoundRevision = -1;
    int32 WoundFace = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWoundRealTest,
    "Warhammer.LiveCore.Fight.WoundSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreWoundRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5WOUND_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Command Re-roll game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreWoundIntegration::FWoundSessionCheck(this, Id));
    return true;
}
#endif
