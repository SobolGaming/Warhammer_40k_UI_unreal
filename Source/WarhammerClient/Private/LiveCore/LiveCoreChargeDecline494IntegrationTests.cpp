#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

struct FLiveCoreChargeDeclineTestAccess
{
    int32 Commands = 0;
    int32 ReadsAfterCommand = 0;
    bool bUnexpected = false;

    void Observe(FLiveCoreSession& Client, const FString& Id)
    {
        const FString Base = TEXT("/sessions/") + Id;
        Client.RequestObserverForTests = [this, Base](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            if (bAdmin) { bUnexpected = true; }
            if (bMutation)
            {
                ++Commands;
                if (Verb != TEXT("POST") || Path != Base + TEXT("/commands")) { bUnexpected = true; }
            }
            else if (Verb != TEXT("GET") || (Path != Base && Path != Base + TEXT("/projection"))) { bUnexpected = true; }
            else if (Commands && Path == Base + TEXT("/projection")) { ++ReadsAfterCommand; }
        };
    }
};

namespace LiveCoreChargeDeclineIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;
using Presentation = ELiveCoreDecisionPresentation;

class FChargeDeclineSessionCheck final : public IAutomationLatentCommand
{
public:
    FChargeDeclineSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Draft.OnSessionChanged(Current);
                // Capture the POST status before the projection GET replaces it.
                if (Step == EStep::ReceiptB && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, TEXT("player-b"));
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Charge Move decline timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ReceiptB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Commands != (bAfter ? 1 : 0) || State.bUnknown || State.bCanReconcile ||
            State.bHandoffPending || !Warhammer::LiveCore::CanInspect(State) || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.SessionRevision != State.ProjectionRevision ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected a verified current player projection and only the intended command.")); }
        if (!State.PublicPoints || State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2 ||
            State.Models.Num() != 2 || State.UnplacedModelCount != 0 || State.RequestId.IsEmpty() ||
            State.ChargeRoll || State.ChargeTarget || State.Melee || State.Shooting || State.CurrentDecline())
        { return Finish(TEXT("Unexpected board, decision or CP balance.")); }
        const auto* A = Vehicle(State, TEXT("player-a"), TEXT("vehicles-a:khorne-lord-of-skulls"), 21.5, 0.0);
        const auto* B = Vehicle(State, TEXT("player-b"), TEXT("vehicles-b:khorne-lord-of-skulls"), 31.25, 180.0);
        if (!A || !B || A->Id.Equals(B->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected two unchanged, undamaged vehicles.")); }

        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::FirstB || Step == EStep::WaitA)
        { Before = {State.RequestId, State.ProjectionRevision, A->Id, B->Id}; }
        if (!Before.Target.Equals(A->Id, ESearchCase::CaseSensitive) || !Before.Mover.Equals(B->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("A vehicle changed identity in the same viewer's projection.")); }
        if (bAfter) { return Result(State, Before); }
        if (!State.Phase.Equals(TEXT("battle / charge"), ESearchCase::CaseSensitive) || !State.Options.IsEmpty() ||
            !State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive) ||
            !Before.Request.Equals(State.RequestId, ESearchCase::CaseSensitive) || State.ProjectionRevision != Before.Revision ||
            State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome || !DraftEmpty())
        { return Finish(TEXT("Expected the unchanged Charge Move with no previous submission.")); }
        if (bA)
        {
            if (State.Deployment || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("A received B's Charge Move controls.")); }
            return Handoff(TEXT("player-b"), EStep::ReturnB);
        }
        if (!State.Deployment || !LiveCoreProtocol::CanDeclineChargeMove(State, *State.Deployment))
        { return Finish(TEXT("B has no optional Charge Move.")); }
        const auto& Move = *State.Deployment;
        if (!Move.IsPathMove() || !Move.UnitId.Equals(B->PlacedUnitId, ESearchCase::CaseSensitive) ||
            !Move.ChargeTargetId.Equals(A->PlacedUnitId, ESearchCase::CaseSensitive) || Move.Members.Num() != 1 ||
            !Move.Members[0].ModelId.Equals(B->Id, ESearchCase::CaseSensitive) ||
            FVector(Move.Members[0].StartInches, 0.0) != B->PositionInches || Move.Members[0].StartFacingDegrees != 180.0)
        { return Finish(TEXT("Expected B's path editor with A as its committed target.")); }
        const TArray<FDeploymentRow> Rows = {{B->Id, TEXT("29.5"), TEXT("57.46"), TEXT("180")}};
        if (Step == EStep::FirstB)
        {
            Original = Move;
            if (!Draft.Review(Move, Rows) || Draft.Poses.Num() != 1 || Draft.ReviewChargeDecline(State, Rows))
            { return Finish(TEXT("Could not review B's path independently.")); }
            Draft.Edit();
            if (!Draft.ReviewChargeDecline(State, Rows) || !Draft.Poses.IsEmpty())
            { return Finish(TEXT("Decline retained coordinates or could not be reviewed.")); }
            Draft = FDeploymentDraft(); // The panel's local Cancel.
            if (!DraftEmpty() || State.AcceptedActionCount || Requests.Commands || !Draft.ReviewChargeDecline(State, Rows))
            { return Finish(TEXT("Cancellation changed the request or sent a command.")); }
            return Handoff(TEXT("player-a"), EStep::WaitA);
        }
        if (!Move.Matches(Original) || LiveCoreProtocol::CanDeclineChargeMove(State, Original))
        { return Finish(TEXT("A stale confirmation survived a handoff or refresh.")); }
        if (Step == EStep::ReturnB)
        {
            Original = Move;
            if (!Draft.ReviewChargeDecline(State, Rows)) { return Finish(TEXT("Could not review after handoff.")); }
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty() || Requests.Commands)
            { return Finish(TEXT("Refresh retained the previous editor or sent a command.")); }
            return false;
        }
        if (Step != EStep::RefreshedB || !Draft.ReviewChargeDecline(State, Rows) ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::DeclineCharge || !Draft.Poses.IsEmpty())
        { return Finish(TEXT("Expected a fresh decline review after refresh.")); }
        Step = EStep::ReceiptB;
        if (!Draft.ConfirmChargeDecline(*Session) || !State.bBusy || Requests.Commands != 1 ||
            !Cleared(State) || !DraftEmpty() || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected exactly one guarded decline dispatch.")); }
        return false;
    }

private:
    enum class EStep { FirstB, WaitA, ReturnB, RefreshedB, ReceiptB, ResultA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        FString Target;
        FString Mover;
    };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, const TCHAR* Unit,
        double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(Owner, ESearchCase::CaseSensitive) && !Model.Id.IsEmpty() &&
                Model.PlacedUnitId.Equals(Unit, ESearchCase::CaseSensitive) && Model.Rectangle && Model.Wounds &&
                Model.Wounds->Remaining == 24 && Model.Wounds->Starting == 24 &&
                Model.PositionInches.Equals(FVector(X, 57.46, 0.0), 1.e-9) && Model.FacingDegrees == Facing;
        });
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
            Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment && !State.PublicPoints;
    }

    bool Handoff(const TCHAR* Player, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Player, ESearchCase::CaseSensitive) ||
            !Cleared(Curtain) || !DraftEmpty() || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Previous viewer data survived private handoff.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before)
    {
        if (State.ProjectionRevision <= Before.Revision || State.RequestId.Equals(Before.Request, ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / command"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_faction_rule_battle_round_option"), ESearchCase::CaseSensitive) ||
            State.Deployment || !DraftEmpty())
        { return Finish(TEXT("Expected the next Command decision without Charge controls.")); }
        if (Step == EStep::ReceiptB)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || Requests.ReadsAfterCommand != 1 ||
                State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("B should see one accepted HTTP 200 decline and wait for A.")); }
            return Handoff(TEXT("player-a"), EStep::ResultA);
        }
        if (State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 || Requests.ReadsAfterCommand != 2 ||
            State.DecisionPresentation != Presentation::FiniteOptions ||
            !State.Options.ContainsByPredicate([](const FLiveCoreOption& Choice)
            { return Choice.Id.Equals(TEXT("world_eaters:blessings:none"), ESearchCase::CaseSensitive); }))
        { return Finish(TEXT("Expected A's next unanswered Blessings offer.")); }
        Test->AddInfo(TEXT("One Charge Move decline committed. Both vehicles, wounds and CP stayed fixed. A's Blessings await input."));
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
    EStep Step = EStep::FirstB;
    FBefore BeforeA;
    FBefore BeforeB;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    FLiveCoreChargeDeclineTestAccess Requests;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeDecline494RealTest,
    "Warhammer.LiveCore.Charge.Decline494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreChargeDecline494RealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4CH494_DISPOSABLE_SESSION"));
    // prepare_p4_ch494 delegates game creation to the shared two-Lord fixture.
    const FString Prefix = TEXT("session-p5co494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Select Core 49.4.0 and prepare a disposable Charge Move on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreChargeDeclineIntegration::FChargeDeclineSessionCheck(this, Id));
    return true;
}
#endif
