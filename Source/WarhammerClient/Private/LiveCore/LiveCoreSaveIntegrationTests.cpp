#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreSaveIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

// The independent verifier checks the first save, both ledgers and both event histories.
// Select the issued option once. All subsequent actions are player-scoped reads.
class FSaveSessionCheck final : public IAutomationLatentCommand
{
public:
    FSaveSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Save re-roll timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bViewerB = Step == EStep::ViewB;
        if (State.bUnknown || State.bCanReconcile || State.bHandoffPending || !Warhammer::LiveCore::CanInspect(State) ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.ViewerPlayerId.Equals(bViewerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) || !OtherRollsClear(State))
        { return Finish(TEXT("Expected a verified Fight projection without an unresolved command or earlier rolls.")); }

        const auto* A = Vehicle(State, true);
        const auto* B = Vehicle(State, false);
        if (!B || State.Models.Num() != (A ? 2 : 1) || State.UnplacedModelCount != (A ? 0 : 1) ||
            (A && A->Id.Equals(B->Id, ESearchCase::CaseSensitive)))
        { return Finish(TEXT("Wrong placed vehicles, wounds or post-Pile In poses.")); }
        if (Step == EStep::OpenA)
        {
            if (!A || A->Wounds->Remaining != 24 || B->Wounds->Remaining != 24)
            { return Finish(TEXT("The save must precede damage to either vehicle.")); }
            Defender = A->Id;
            Attacker = B->Id;
            return Pay(State);
        }
        if (State.SaveRoll.IsSet() || !Attacker.Equals(B->Id, ESearchCase::CaseSensitive) ||
            (A && !Defender.Equals(A->Id, ESearchCase::CaseSensitive)) || !Next(State, A, *B, bViewerB))
        { return Finish(TEXT("Expected only A's remaining combat or B's objective-only Consolidate.")); }
        const int32 HealthA = A ? A->Wounds->Remaining : 0;
        const int32 HealthB = B->Wounds->Remaining;
        if (Step == EStep::ReceiptA)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected exactly one committed POST 200 and a fresh request.")); }
            if (!State.SaveOutcome.IsSet())
            { return Finish(TEXT("No verified result for the paid die. Check whether A was removed before it resolved.")); }
            const auto& Result = State.SaveOutcome.GetValue();
            if (Result.Original != Face || Result.Replacement < 1 || Result.Replacement > 6 || Result.Cost != 1)
            { return Finish(TEXT("Wrong original, replacement or cost for A's save.")); }
            Test->AddInfo(FString::Printf(TEXT("Save %d to %d, successful %d, spent %d CP"),
                Result.Original, Result.Replacement, int32(Result.bSuccessful), Result.Cost));
            RemainingA = HealthA;
            RemainingB = HealthB;
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained A's result or controls.")); }
            return false;
        }
        if (State.SaveOutcome.IsSet() || HealthA != RemainingA || HealthB != RemainingB ||
            State.ProjectionRevision != State.SessionRevision)
        { return Finish(TEXT("A save summary reappeared, the public wounds changed or this view is stale.")); }
        if (bViewerB)
        {
            if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
            { return Finish(TEXT("B inherited A's command state.")); }
            return Finish(nullptr);
        }
        // Request aliases and event counters are comparable only within A's view.
        if (State.AcceptedActionCount != 1 || State.ProjectionVersion <= Delivery ||
            !State.RequestId.Equals(Request, ESearchCase::CaseSensitive) || State.ProjectionRevision != Revision)
        { return Finish(TEXT("Refresh did not preserve the unanswered decision.")); }
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
            !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() || State.bLastCommandHasOutcome ||
            State.AcceptedActionCount != 0)
        { return Finish(TEXT("Private handoff retained information from A.")); }
        Step = EStep::ViewB;
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    enum class EStep { OpenA, ReceiptA, RefreshedA, ViewB };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, bool bA)
    {
        return State.Models.FindByPredicate([bA](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) &&
                !Model.Id.IsEmpty() && Model.Rectangle.IsSet() && Model.Wounds.IsSet() &&
                Model.PositionInches.Equals(FVector(bA ? 21.5 : 29.25, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == (bA ? 0.0 : 180.0) && Model.Wounds->Starting == 24 &&
                Model.Wounds->Remaining >= 1 && Model.Wounds->Remaining <= 24;
        });
    }

    static bool OtherRollsClear(const FLiveCoreState& State)
    {
        return !State.Melee && !State.HitRoll.IsSet() && !State.WoundRoll.IsSet() && !State.HitOutcome.IsSet() &&
            !State.WoundOutcome.IsSet() && !State.FightStratagem.IsSet() && !State.AttackCount.IsSet() &&
            !State.AttackDice.IsSet() && !State.AttackOutcome.IsSet() && !State.ChargeRoll.IsSet() &&
            !State.ChargeOutcome.IsSet() && !State.ShockOutcome.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return OtherRollsClear(State) && !State.SaveRoll.IsSet() && !State.SaveOutcome.IsSet() &&
            State.DecisionPresentation == Presentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment.IsSet() &&
            !Warhammer::LiveCore::CanInspect(State);
    }

    bool Pay(const FLiveCoreState& State)
    {
        const auto* Use = State.Options.FindByPredicate([](const FLiveCoreOption& Option)
        { return Option.bAvailable && !Option.Id.IsEmpty() && Option.Label.Equals(TEXT("Command Re-roll"), ESearchCase::CaseSensitive); });
        const auto* Decline = State.Options.FindByPredicate([](const FLiveCoreOption& Option)
        { return Option.bAvailable && Option.Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive); });
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome || State.SaveOutcome.IsSet() ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) || State.Deployment.IsSet() ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            !Use || !Decline || Use == Decline || !State.SaveRoll.IsSet() || State.SaveRoll->RequestDigest.IsEmpty() ||
            !State.SaveRoll->RerollOption.Equals(Use->Id, ESearchCase::CaseSensitive) || State.SaveRoll->Cost != 1 ||
            !State.SaveRoll->UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            State.SaveRoll->First < 1 || State.SaveRoll->First > 6 || State.SaveRoll->Total != State.SaveRoll->First ||
            State.SaveRoll->Second != 0)
        { return Finish(TEXT("Expected A's first 1 CP save re-roll and decline.")); }
        Face = State.SaveRoll->First;
        Revision = State.ProjectionRevision;
        Request = State.RequestId;
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString Selected = Use->Id;
        Step = EStep::ReceiptA;
        Session->SelectOfferedOption(Selected);
        if (!State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Save payment did not dispatch cleanly.")); }
        return false;
    }

    static bool Next(const FLiveCoreState& State, const FLiveCoreModel* A, const FLiveCoreModel& B, bool bViewerB)
    {
        if (!State.RequestType.Equals(A ? TEXT("select_fight_activation") : TEXT("submit_movement_proposal"),
            ESearchCase::CaseSensitive)) { return false; }
        const bool bWaitingForOpponent = A ? bViewerB : !bViewerB;
        if (bWaitingForOpponent)
        {
            return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() &&
                !State.Deployment.IsSet();
        }
        if (A)
        {
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment.IsSet() ||
                State.Options.Num() != 1 || !State.Options[0].bAvailable || State.Options[0].Id.IsEmpty() ||
                !State.Options[0].OfferedUnit.IsSet() ||
                !State.Options[0].OfferedUnit->bRemainingCombat) { return false; }
            const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
            return Members.Num() == 1 && State.Models.IsValidIndex(Members[0]) && &State.Models[Members[0]] == A;
        }
        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment.IsSet() || !State.Options.IsEmpty())
        { return false; }
        const auto& Offer = State.Deployment.GetValue();
        return Offer.IsConsolidate() && !Offer.bOngoingConsolidation && Offer.AllowsStay() &&
            Offer.ConsolidateLimitInches == 3.0 && !Offer.ConsolidateBoardDigest.IsEmpty() &&
            Offer.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) &&
            Offer.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
            Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) && Offer.Revision == State.ProjectionRevision &&
            Offer.Members.Num() == 1 && Offer.Members[0].ModelId.Equals(B.Id, ESearchCase::CaseSensitive);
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
    int32 ReceiptStatus = -1;
    int32 Face = 0;
    int32 RemainingA = 0;
    int32 RemainingB = 0;
    FString Defender, Attacker, Request;
    int64 Revision = -1;
    uint64 Delivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSaveRealTest,
    "Warhammer.LiveCore.Fight.SaveSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSaveRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5SAVE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable save game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSaveIntegration::FSaveSessionCheck(this, Id));
    return true;
}
#endif
