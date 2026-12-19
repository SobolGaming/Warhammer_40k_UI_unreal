#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreDamageIntegration
{
// The independent verifier checks the final save's identity, damage events,
// any destruction and both viewer histories against the public projections.
class FDamageSessionCheck final : public IAutomationLatentCommand
{
public:
    FDamageSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Final save timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("The save decline is unresolved.")); }
        const TCHAR* Viewer = Step == EStep::ResultB ? TEXT("player-b") : TEXT("player-a");
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the current player's validated projection.")); }

        FBoard Board;
        if (!ReadBoard(State, Board))
        { return Finish(TEXT("Expected each placed vehicle's public wounds and post-Pile In pose in the inspector.")); }
        if (Step == EStep::ReceiptA || Step == EStep::ResultB) { return CheckResult(State, Board); }

        const auto* Decline = Offered(State, TEXT("Decline Stratagem Window"));
        const auto* Use = Offered(State, TEXT("Command Re-roll"));
        if (Board.A != 24 || Board.B != 24 || State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            !Decline || !Use || !Decline->Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) ||
            Use->Id.Equals(Decline->Id, ESearchCase::CaseSensitive) || !State.SaveRoll.IsSet() ||
            !State.SaveRoll->UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !State.SaveRoll->RerollOption.Equals(Use->Id, ESearchCase::CaseSensitive) || State.SaveRoll->Cost != 1 ||
            State.SaveRoll->First < 1 || State.SaveRoll->First > 6 || State.SaveRoll->Second != 0 ||
            State.SaveRoll->Total != State.SaveRoll->First || !PreviousRollsClear(State) || State.FightStratagem.IsSet())
        { return Finish(TEXT("Expected A's invulnerable save and both undamaged vehicles.")); }
        if (Step == EStep::OpenA)
        {
            Before = Board;
            RequestId = State.RequestId;
            UseId = Use->Id;
            Face = State.SaveRoll->First;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained the save or inspector.")); }
            return false;
        }
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision || !Board.Matches(Before) ||
            !State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive) ||
            !Use->Id.Equals(UseId, ESearchCase::CaseSensitive) || State.SaveRoll->First != Face)
        { return Finish(TEXT("Refresh changed the final save or a vehicle.")); }

        // Capture the POST status before the projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Current = Session->GetState();
            if (ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
            { ReceiptStatus = Current.LastHttpStatus; }
        });
        const FString OptionId = Decline->Id;
        Step = EStep::ReceiptA;
        Session->SelectOfferedOption(OptionId);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained the save or inspector.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, ReceiptA, ResultB };

    struct FBoard
    {
        FString AId, BId;
        int32 A = INDEX_NONE;
        int32 B = INDEX_NONE;

        bool Matches(const FBoard& Other) const
        {
            return A == Other.A && B == Other.B && AId.Equals(Other.AId, ESearchCase::CaseSensitive) &&
                BId.Equals(Other.BId, ESearchCase::CaseSensitive);
        }
    };

    static bool ReadBoard(const FLiveCoreState& State, FBoard& Board)
    {
        for (int32 Index = 0; Index < State.Models.Num(); ++Index)
        {
            const auto& Model = State.Models[Index];
            const bool bA = Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
            FString& ModelId = bA ? Board.AId : Board.BId;
            if ((!bA && !Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) ||
                !ModelId.IsEmpty() || Model.Id.IsEmpty() || !Model.Rectangle.IsSet() ||
                !Model.PositionInches.Equals(FVector(bA ? 21.5 : 29.25, 57.46, 0.0), 1.e-9) ||
                Model.FacingDegrees != (bA ? 0.0 : 180.0) || !Model.Wounds.IsSet() ||
                Model.Wounds->Starting != 24 || Model.Wounds->Remaining < 1 || Model.Wounds->Remaining > 24)
            { return false; }
            ModelId = Model.Id;
            int32& Remaining = bA ? Board.A : Board.B;
            Remaining = Model.Wounds->Remaining;
            const FString Summary = Warhammer::LiveCore::ModelSummary(State, Index);
            if (!Summary.Contains(Model.Id, ESearchCase::CaseSensitive) ||
                !Summary.Contains(FString::Printf(TEXT("\nWounds   %d of 24 remaining\n"), Remaining), ESearchCase::CaseSensitive))
            { return false; }
        }
        return !Board.BId.IsEmpty() && !Board.AId.Equals(Board.BId, ESearchCase::CaseSensitive) &&
            State.Models.Num() == (Board.AId.IsEmpty() ? 1 : 2) &&
            State.UnplacedModelCount == (Board.AId.IsEmpty() ? 1 : 0);
    }

    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Label)
    {
        return State.Options.FindByPredicate([Label](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Id.IsEmpty() && Item.Label.Equals(Label, ESearchCase::CaseSensitive); });
    }

    static bool PreviousRollsClear(const FLiveCoreState& State)
    {
        return !State.HitRoll.IsSet() && !State.WoundRoll.IsSet() && !State.HitOutcome.IsSet() &&
            !State.WoundOutcome.IsSet() && !State.ShockOutcome.IsSet() && !State.ChargeOutcome.IsSet() &&
            !State.AttackOutcome.IsSet() && !State.AttackDice.IsSet() && !State.AttackCount.IsSet() && !State.ChargeRoll.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.SaveRoll.IsSet() && PreviousRollsClear(State) && !State.FightStratagem.IsSet() &&
            !Warhammer::LiveCore::CanInspect(State) && !Warhammer::LiveCore::ModelSummary(State, 0).Contains(TEXT("Wounds"));
    }

    bool CheckResult(const FLiveCoreState& State, const FBoard& Board)
    {
        // New abilities, reactions and movement can all follow the last save.
        if (State.SaveRoll.IsSet() || !PreviousRollsClear(State) ||
            !Board.BId.Equals(Before.BId, ESearchCase::CaseSensitive) ||
            (!Board.AId.IsEmpty() && !Board.AId.Equals(Before.AId, ESearchCase::CaseSensitive)))
        { return Finish(TEXT("The old roll survived or a public vehicle identity changed.")); }
        if (Step == EStep::ReceiptA)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(RequestId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected one committed HTTP 200 decline and a fresh A projection.")); }
            After = Board;
            if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) ||
                !State.HandoffTargetPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
                !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() || State.bLastCommandHasOutcome ||
                State.AcceptedActionCount != 0)
            { return Finish(TEXT("A's inspector or command state survived the handoff.")); }
            Step = EStep::ResultB;
            Session->ContinuePlayerHandoff();
            return false;
        }
        if (!Board.Matches(After) || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0)
        { return Finish(TEXT("B's visible vehicles or wounds differ, or a second command was recorded.")); }
        const FString AResult = Board.AId.IsEmpty() ? FString(TEXT("unplaced")) : FString::Printf(TEXT("%d/24"), Board.A);
        Test->AddInfo(FString::Printf(TEXT("Kept save %d. Both views agree on %d placed, %d unplaced, A %s, B %d/24."),
            Face, State.Models.Num(), State.UnplacedModelCount, *AResult, Board.B));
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
    FBoard Before, After;
    FString RequestId, UseId;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Face = 0;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDamageRealTest,
    "Warhammer.LiveCore.Fight.DamageSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDamageRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5DAMAGE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable final save game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreDamageIntegration::FDamageSessionCheck(this, Id));
    return true;
}
#endif
