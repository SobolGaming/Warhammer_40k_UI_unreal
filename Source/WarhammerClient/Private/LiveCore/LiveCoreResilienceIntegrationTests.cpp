#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreResilienceIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FResilienceSessionCheck final : public IAutomationLatentCommand
{
public:
    FResilienceSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                if (Step == EStep::NextA && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Frenzied Resilience check timed out. Discard the disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::OpenB && Step != EStep::NextB;
        const bool bAfter = Step == EStep::NextA || Step == EStep::NextB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(TEXT("use_stratagem"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            State.Models.Num() != 2 || State.UnplacedModelCount != 0 ||
            !Vehicle(State, TEXT("player-a"), 21.5, 0.0) || !Vehicle(State, TEXT("player-b"), 29.25, 180.0))
        { return Finish(TEXT("Expected a Fight stratagem and both full-strength vehicles at the post-Pile In poses.")); }
        if (!State.PublicPoints.IsSet() || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("Expected public scores.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA) { Opening = Points; }
        if (Opening.CommandA < 2 || Points.CommandA != Opening.CommandA - (bAfter ? 2 : 0) ||
            Points.CommandB != Opening.CommandB || Points.VictoryA != Opening.VictoryA || Points.VictoryB != Opening.VictoryB)
        { return Finish(TEXT("Expected exactly one 2 CP debit for A and no other balance change.")); }
        if (Step != EStep::NextA && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected local command outcome.")); }
        if (bA == bAfter)
        {
            if (State.FightStratagem || State.HitRoll || !State.Options.IsEmpty() ||
                State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("The waiting viewer received controls.")); }
            if (!bAfter) { return Handoff(State, EStep::ReturnA); }
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected one committed defense followed by a fresh decision.")); }
            Test->AddInfo(FString::Printf(TEXT("A paid once, %d to %d CP."), Opening.CommandA, Points.CommandA));
            return Handoff(State, EStep::NextB);
        }
        const auto* Decline = Offered(State, TEXT("Decline Stratagem Window"));
        if (!Decline || State.Options.Num() != 2 || State.DecisionPresentation != Presentation::FiniteOptions)
        { return Finish(TEXT("Expected both issued Fight choices.")); }
        if (bAfter)
        {
            if (State.FightStratagem || !ValidHit(State))
            { return Finish(TEXT("Expected the first melee hit die with a Command Re-roll.")); }
            Test->AddInfo(FString::Printf(TEXT("B's first hit die is %d and remains unanswered."), State.HitRoll->First));
            return Finish(nullptr);
        }
        const auto* Use = Offered(State, TEXT("Frenzied Resilience"));
        if (!State.FightStratagem || !State.FightStratagem->bResilience || State.FightStratagem->bClarity ||
            State.FightStratagem->Cost != 2 || State.HitRoll || !Use || Use->Id.Equals(Decline->Id, ESearchCase::CaseSensitive) ||
            !State.FightStratagem->UnitId.Equals(TEXT("vehicles-a:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) ||
            !State.FightStratagem->AttackerUnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the selected defender and Frenzied Resilience offer.")); }
        if (Step == EStep::OpenA)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Paid = Use->Id;
            Skip = Decline->Id;
            Step = EStep::RefreshA;
            Session->Refresh();
        }
        else
        {
            if ((Step == EStep::RefreshA && State.ProjectionVersion <= Delivery) || State.ProjectionRevision != Revision ||
                !State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
                !Use->Id.Equals(Paid, ESearchCase::CaseSensitive) || !Decline->Id.Equals(Skip, ESearchCase::CaseSensitive))
            { return Finish(TEXT("A's offer changed across refresh or handoff.")); }
            if (Step == EStep::RefreshA) { return Handoff(State, EStep::OpenB); }
            Step = EStep::NextA;
            Session->SelectOfferedOption(Paid);
        }
        if (!State.bBusy || State.FightStratagem || State.PublicPoints || !State.Options.IsEmpty() ||
            !State.RequestId.IsEmpty() || State.DecisionPresentation != Presentation::Unavailable || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Busy state retained the old defense.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, NextA, NextB };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.Rectangle.IsSet() && Model.Wounds.IsSet() && Model.Wounds->Starting == 24 &&
                Model.Wounds->Remaining == 24 && Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) &&
                Model.FacingDegrees == Facing;
        });
    }

    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Label)
    {
        return State.Options.FindByPredicate([Label](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Id.IsEmpty() && Item.Label.Equals(Label, ESearchCase::CaseSensitive); });
    }

    static bool ValidHit(const FLiveCoreState& State)
    {
        if (!State.HitRoll.IsSet()) { return false; }
        const auto& Hit = State.HitRoll.GetValue();
        const auto* Use = Offered(State, TEXT("Command Re-roll"));
        return Hit.Cost == 1 && Hit.First >= 1 && Hit.First <= 6 && Hit.Total == Hit.First && Hit.Second == 0 &&
            Hit.UnitId.Equals(TEXT("vehicles-b:khorne-lord-of-skulls"), ESearchCase::CaseSensitive) &&
            Use && Use->Id.Equals(Hit.RerollOption, ESearchCase::CaseSensitive);
    }

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.FightStratagem || State.HitRoll || !State.Options.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
            State.PublicPoints.IsSet() || !Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("The privacy screen retained a player's display.")); }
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
    FString Request, Paid, Skip;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Receipt = -1;
    FLiveCorePublicPoints Opening;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreResilienceRealTest,
    "Warhammer.LiveCore.Fight.ResilienceSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreResilienceRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5RESILIENCE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Frenzied Resilience session on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreResilienceIntegration::FResilienceSessionCheck(this, Id));
    return true;
}
#endif
