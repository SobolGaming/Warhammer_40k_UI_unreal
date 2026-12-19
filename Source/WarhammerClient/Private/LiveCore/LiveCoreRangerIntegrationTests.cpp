#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreRangerIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FRangerSessionCheck final : public IAutomationLatentCommand
{
public:
    FRangerSessionCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Ranger check timed out. Discard the disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::NextA;
        const bool bAfter = Step == EStep::NextB || Step == EStep::NextA;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(bAfter ? TEXT("submit_movement_proposal") : TEXT("select_triggered_movement"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) ||
            State.Models.Num() != 15 || State.UnplacedModelCount != 0 || !State.PublicPoints || State.Deployment.IsSet() != (Step == EStep::NextB))
        { return Finish(TEXT("Expected the latest Ranger decision, 15 models, public scores and the correct editor state.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA) { Opening = Points; }
        if (Points.CommandA != Opening.CommandA || Points.CommandB != Opening.CommandB ||
            Points.VictoryA != Opening.VictoryA || Points.VictoryB != Opening.VictoryB)
        { return Finish(TEXT("Unexpected balance change.")); }
        if (Step != EStep::NextB && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected command outcome.")); }
        if (bA)
        {
            if (State.RangerReaction || !State.Options.IsEmpty() || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("The turn owner received reaction controls.")); }
            return bAfter ? Finish(nullptr) : Handoff(State, EStep::OpenB);
        }
        if (!State.RangerReaction || State.RangerReaction->bPathPending != bAfter ||
            !State.RangerReaction->UnitId.Equals(TEXT("rangers-b:rangers-1"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Missing the reacting Ranger unit for B.")); }
        const int32 Distance = State.RangerReaction->DistanceInches;
        if (Step == EStep::OpenB) { Allowance = Distance; }
        if (Distance < 1 || Distance > 6 || Distance != Allowance)
        { return Finish(TEXT("Missing or changed D6 allowance.")); }
        if (bAfter)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive) || !State.Options.IsEmpty() ||
                State.DecisionPresentation != Presentation::Deployment || !State.Deployment->IsRangerMove() ||
                State.Deployment->RangerLimitInches != Distance || State.Deployment->Members.Num() != 5)
            { return Finish(TEXT("Expected one committed reaction and a distinct path request.")); }
            Test->AddInfo(FString::Printf(TEXT("B selected one Ranger unit with %d inches. Path unanswered."), Distance));
            return Handoff(State, EStep::NextA);
        }
        if (State.Options.Num() != 2 || State.DecisionPresentation != Presentation::FiniteOptions ||
            !State.Options[0].bAvailable || !State.Options[1].bAvailable ||
            !State.FiniteOptionLabel(0).Equals(TEXT("Decline reaction"), ESearchCase::CaseSensitive) ||
            !State.FiniteOptionLabel(1).Equals(TEXT("Choose Rangers"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both Ranger choices.")); }
        if (Step == EStep::OpenB)
        {
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
            Choose = State.Options[1].Id;
            Skip = State.Options[0].Id;
            Step = EStep::RefreshB;
            Session->Refresh();
        }
        else
        {
            if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != Revision ||
                !State.RequestId.Equals(Request, ESearchCase::CaseSensitive) ||
                !State.Options[1].Id.Equals(Choose, ESearchCase::CaseSensitive) ||
                !State.Options[0].Id.Equals(Skip, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Reaction changed on refresh.")); }
            Step = EStep::NextB;
            Session->SelectOfferedOption(Choose);
        }
        if (!State.bBusy || State.RangerReaction || State.PublicPoints || !State.Options.IsEmpty() ||
            !State.RequestId.IsEmpty() || State.DecisionPresentation != Presentation::Unavailable || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Busy state retained the reaction.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OpenB, RefreshB, NextB, NextA };

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.RangerReaction || !State.Options.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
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
    FString Request, Choose, Skip;
    int32 Allowance = 0;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Receipt = -1;
    FLiveCorePublicPoints Opening;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerRealTest,
    "Warhammer.LiveCore.Movement.RangerSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRangerRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4SURGE_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4surge-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Ranger session on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreRangerIntegration::FRangerSessionCheck(this, Id));
    return true;
}
#endif
