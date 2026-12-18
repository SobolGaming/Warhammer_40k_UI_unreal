#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace
{
// The disposable game's verifier checks the replacement and gathered count
// against both event histories. Core may advance beyond Shooting on this choice.
class FAttackDieSessionCheck final : public IAutomationLatentCommand
{
public:
    FAttackDieSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Die selection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Die selection outcome is unresolved.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the die choice.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !State.Error.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a validated projection of the prepared game.")); }
        const TCHAR* Viewer = Step == EStep::Hidden ? TEXT("player-b") : TEXT("player-a");
        if (!State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Unexpected authenticated player.")); }
        if (Step == EStep::Receipt)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one HTTP 200 accepted and committed die choice.")); }
            if (State.ProjectionRevision <= RevisionA || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
                State.AttackDice.IsSet())
            { return Finish(TEXT("The private die decision did not clear after acceptance.")); }
            return Finish(nullptr);
        }
        if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A command was recorded before choosing a die.")); }
        if (!State.Phase.Equals(TEXT("battle / shooting"), ESearchCase::CaseSensitive) || State.AttackCount.IsSet())
        { return Finish(TEXT("Expected Shooting after the Command Re-roll spend.")); }
        if (Step == EStep::Hidden)
        {
            if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Hidden ||
                !State.RequestType.Equals(TEXT("hidden_decision"), ESearchCase::CaseSensitive) ||
                !State.RequestId.IsEmpty() || State.AttackDice.IsSet() || !State.Options.IsEmpty())
            { return Finish(TEXT("B should see a hidden decision without A's dice or options.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);
        }

        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
            !State.RequestType.Equals(TEXT("select_dice_reroll"), ESearchCase::CaseSensitive) ||
            State.RequestId.IsEmpty() || !State.AttackDice.IsSet() || State.Options.Num() != 2)
        { return Finish(TEXT("Expected A's two private attack die choices.")); }
        const auto& Dice = State.AttackDice.GetValue();
        if (!Dice.UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the attack roll for A's vehicle.")); }
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const FString& OptionId = Dice.OptionIds[Index];
            const int32 Face = Dice.Faces[Index];
            if (Face < 1 || Face > 6 || !OptionId.Equals(Index == 0 ? TEXT("reroll:0") : TEXT("reroll:1"),
                ESearchCase::CaseSensitive))
            { return Finish(TEXT("Wrong die face or prepared option identity.")); }
            const auto* Option = State.Options.FindByPredicate([&OptionId](const FLiveCoreOption& Item)
            { return Item.Id.Equals(OptionId, ESearchCase::CaseSensitive); });
            const FString Label = FString::Printf(TEXT("Die %d   /   showing %d"), Index + 1, Face);
            if (!Option || !Option->bAvailable || !Option->Label.Equals(Label, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A die choice did not show its position and current face.")); }
        }
        if (Step == EStep::Open)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Original = Dice;
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Refresh retained private die controls.")); }
            return false;
        }
        if (State.ProjectionRevision != RevisionA || !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
            Dice.Faces[0] != Original.Faces[0] || Dice.Faces[1] != Original.Faces[1])
        { return Finish(TEXT("A's die request or faces changed before selection.")); }
        if (Step == EStep::Refreshed)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(TEXT("player-b"), EStep::Hidden);
        }

        // Capture the POST status before the following projection GET replaces it.
        Session->OnChanged.BindLambda([this]()
        {
            const auto& Snapshot = Session->GetState();
            if (Snapshot.bBusy && Snapshot.bLastCommandHasOutcome) { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        // The second die can have the same face as the first. Copy its current
        // option ID before dispatch invalidates both the dice and the options.
        const FString SecondDie = Dice.OptionIds[1];
        Step = EStep::Receipt;
        Session->SelectOfferedOption(SecondDie);
        if (!State.bBusy || !Cleared(State)) { return Finish(TEXT("Dispatch retained private die controls.")); }
        return false;
    }

private:
    enum class EStep { Open, Refreshed, Hidden, Returned, Receipt };

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
            !State.AttackDice.IsSet() && !State.AttackCount.IsSet() &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() || !Curtain.SessionId.IsEmpty())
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
    EStep Step = EStep::Open;
    FLiveCoreAttackDice Original;
    FString RequestA;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
    int32 ReceiptStatus = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackDieRealTest,
    "Warhammer.LiveCore.Shooting.AttackDieSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttackDieRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5DIE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5decl-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable attack die game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FAttackDieSessionCheck(this, Id));
    return true;
}
#endif
