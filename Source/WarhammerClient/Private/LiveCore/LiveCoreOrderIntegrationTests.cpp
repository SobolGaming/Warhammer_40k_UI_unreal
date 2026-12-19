#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreOrderIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FOrderSessionCheck final : public IAutomationLatentCommand
{
public:
    FOrderSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                if (Step == EStep::NextB && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Mission order check timed out. Discard the disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::NextA;
        const bool bAfter = Step == EStep::NextA || Step == EStep::NextB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(bAfter ? TEXT("select_faction_rule_battle_round_option") : TEXT("resolve_sequencing_order"),
                ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(bAfter ? TEXT("battle / command") : TEXT("battle / fight"), ESearchCase::CaseSensitive) ||
            State.Deployment.IsSet() || State.Models.Num() != 1 || State.UnplacedModelCount != 1)
        { return Finish(TEXT("Expected the current player, board, phase and one pending decision.")); }
        if (!State.PublicPoints.IsSet() || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("Expected CP and VP from the current player's public projection.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA) { Opening = Points; }
        if (Step == EStep::NextB) { FinalVP = Points.VictoryB; }
        if (Points.CommandA != Opening.CommandA || Points.CommandB != Opening.CommandB ||
            Points.VictoryA != Opening.VictoryA || Points.VictoryB != (bAfter ? FinalVP : Opening.VictoryB) ||
            (bAfter && FinalVP <= Opening.VictoryB))
        { return Finish(TEXT("Expected only B's VP to increase after the mission order.")); }
        Test->AddInfo(FString::Printf(TEXT("Public points %s %s   A %d CP %d VP, B %d CP %d VP"),
            bA ? TEXT("A") : TEXT("B"), bAfter ? TEXT("after") : TEXT("before"),
            Points.CommandA, Points.VictoryA, Points.CommandB, Points.VictoryB));
        const auto& Model = State.Models[0];
        if (Step == EStep::OpenA && Model.Wounds.IsSet()) { Remaining = Model.Wounds->Remaining; }
        if (!Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) || !Model.Rectangle.IsSet() ||
            !Model.PositionInches.Equals(FVector(29.25, 57.46, 0.0), 1.e-9) || Model.FacingDegrees != 180.0 ||
            !Model.Wounds.IsSet() || Model.Wounds->Starting != 24 || Remaining <= 0 || Model.Wounds->Remaining != Remaining)
        { return Finish(TEXT("Expected B's unchanged surviving fighter.")); }
        if (Step != EStep::NextB && (State.AcceptedActionCount || State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted)) { return Finish(TEXT("Unexpected local command outcome.")); }
        if (bA)
        {
            if (State.bEndTurnScoring || !State.Options.IsEmpty() || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("A should wait without B's controls.")); }
            return bAfter ? Finish(nullptr) : Handoff(State, EStep::OpenB);
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.IsEmpty())
        { return Finish(TEXT("B needs a current choice.")); }
        if (bAfter)
        {
            if (Receipt != 200 || State.bEndTurnScoring || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
                State.Options.ContainsByPredicate([](const FLiveCoreOption& O) { return O.Id.StartsWith(TEXT("next:")); }))
            { return Finish(TEXT("Expected one committed choice followed by the next round.")); }
            Test->AddInfo(TEXT("Bring It Down first committed once. B has a fresh Command choice."));
            return Handoff(State, EStep::NextA);
        }
        if (!State.bEndTurnScoring || State.Options.Num() != 2 || !State.Options[0].bAvailable || !State.Options[1].bAvailable ||
            !State.FiniteOptionLabel(0).Equals(TEXT("Outmanoeuvre first"), ESearchCase::CaseSensitive) ||
            !State.FiniteOptionLabel(1).Equals(TEXT("Bring It Down first"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both mission choices in Core order.")); }
        if (Step == EStep::OpenB)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Primary = State.Options[0].Id;
            Secondary = State.Options[1].Id;
            Step = EStep::RefreshB;
            Session->Refresh();
        }
        else
        {
            if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
                !State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
                !State.Options[0].Id.Equals(Primary, ESearchCase::CaseSensitive) ||
                !State.Options[1].Id.Equals(Secondary, ESearchCase::CaseSensitive))
            { return Finish(TEXT("B's order changed across refresh.")); }
            Step = EStep::NextB;
            Session->SelectOfferedOption(Secondary);
        }
        if (!State.bBusy || State.bEndTurnScoring || !State.Options.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.DecisionPresentation != Presentation::Unavailable || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Busy state retained the old order.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OpenB, RefreshB, NextB, NextA };

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.bEndTurnScoring || !State.Options.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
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
    FString Request, Primary, Secondary;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Receipt = -1;
    FLiveCorePublicPoints Opening;
    int32 FinalVP = 0;
    int32 Remaining = 0;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOrderRealTest,
    "Warhammer.LiveCore.Mission.OrderSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOrderRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5ORDER_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable mission order on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreOrderIntegration::FOrderSessionCheck(this, Id));
    return true;
}
#endif
