#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// prepare_p5_skip494.py declines Overwatch and independently checks both histories.
// The only player command here ends Shooting without selecting a shooter.
class FShootingSkip494Check final : public IAutomationLatentCommand
{
public:
    FShootingSkip494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Shooting completion timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::MovementB;
        const bool bAfter = Step == EStep::MovementA || Step == EStep::MovementB;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the current player view, correct points and only the requested dispatch.")); }

        // Keep request IDs, revisions and model aliases in their own viewer's namespace.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        {
            Before = {State.RequestId, State.ProjectionRevision, State.Models};
        }
        if (!StationaryScouts(State, Before))
        { return Finish(TEXT("Expected five unchanged Scouts per side with two wounds each and four unplaced models.")); }
        if (bAfter) { return Movement(State, Before, bA); }
        if (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request))
        { return Finish(TEXT("Refresh or handoff changed the pending Shooting choice.")); }
        if (!bA)
        {
            if (!Waiting(State)) { return Finish(TEXT("B must wait without A's shooter or completion control.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }
        if (!ShootingChoices(State))
        { return Finish(TEXT("Expected A's focusable Scouts followed by completion naming the one skipped unit.")); }
        if (Step == EStep::OpenA)
        {
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the previous Shooting choices or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshedA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Expected a fresh delivery for A.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        // A's new view can reuse a delivery number. Copy its issued ID before dispatch clears the array.
        const FString CompletionId = State.Options[1].Id;
        DeliveryA = State.ProjectionVersion;
        Step = EStep::MovementA;
        Session->SelectOfferedOption(CompletionId);
        if (!State.bBusy || !ClearedOffer(State) || !NoReceipt(State) || Requests.bUnexpected ||
            Requests.Posts != 1 || Requests.ProjectionsAfterPost || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one immediate, locked submission with the old choices retired.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, MovementA, MovementB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
    };
    static constexpr const TCHAR* Alpha = TEXT("army-alpha:scout-redeploy-unit");
    static constexpr const TCHAR* Beta = TEXT("army-beta:scout-redeploy-unit");

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.LastOutcomeCode.IsEmpty() && State.AcceptedActionCount == 0;
    }

    bool Current(const FLiveCoreState& State, bool bA, bool bAfter) const
    {
        const auto& Points = State.PublicPoints;
        const int32 CP = bAfter ? 2 : 1;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, bAfter ? TEXT("battle / movement") : TEXT("battle / shooting")) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_movement_unit") : TEXT("select_shooting_unit")) ||
            State.Deployment || State.Shooting || State.Melee || State.Overwatch || State.Counteroffensive ||
            State.AttackDice || State.AttackCount || State.WeaponGroups || State.ScoutAttackRoll || State.ScoutArmour ||
            State.ScoutAllocation || State.OverwatchArmour || State.HitRoll || State.WoundRoll || State.SaveRoll ||
            !Points || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            Points->CommandA != CP || Points->CommandB != CP || Points->VictoryA != 0 || Points->VictoryB != 0)
        { return false; }
        if (Step != EStep::MovementA) { return NoReceipt(State); }
        return Requests.ReceiptStatus == 200 && Requests.ReceiptRevision == State.ProjectionRevision &&
            State.ProjectionVersion > DeliveryA && State.bLastCommandHasOutcome && State.bLastCommandAccepted &&
            State.bLastCommandCommitted && Exact(State.LastOutcomeCode, TEXT("command_committed")) &&
            State.AcceptedActionCount == 1;
    }

    static bool StationaryScouts(const FLiveCoreState& State, const FBefore& Before)
    {
        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4) { return false; }
        TSet<FString> Seen;
        for (bool bA : {true, false})
        {
            for (int32 I = 0; I < 5; ++I)
            {
                const FVector Position((bA ? 2.0 : 3.0) + 1.8 * (I / 3), (bA ? 50.0 : 3.0) + 1.8 * (I % 3), 0);
                const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
                { return Item.PositionInches.Equals(Position, 1.e-6); });
                if (!Model || Model->Id.IsEmpty() || Seen.Contains(Model->Id) || Model->FacingDegrees != (bA ? 0 : 180) ||
                    !Exact(Model->OwnerPlayerId, bA ? PlayerA : PlayerB) || !Exact(Model->PlacedUnitId, bA ? Alpha : Beta) ||
                    !Model->Wounds || Model->Wounds->Starting != 2 || Model->Wounds->Remaining != 2 ||
                    !Before.Models.ContainsByPredicate([&](const FLiveCoreModel& Old)
                    {
                        return Exact(Old.Id, Model->Id) && Old.PositionInches == Model->PositionInches &&
                            Old.RadiusInches == Model->RadiusInches;
                    })) { return false; }
                Seen.Add(Model->Id);
            }
        }
        return true;
    }

    static bool UnitChoice(const FLiveCoreState& State, const TCHAR* UnitId)
    {
        using namespace Warhammer::LiveCore;
        const auto& Choice = State.Options[0];
        const auto Members = FocusMembers(State, 0);
        const FString ExpectedLabel = Exact(State.RequestType, TEXT("select_shooting_unit"))
            ? Choice.Label + TEXT("\n") + Choice.Id : Choice.Label;
        if (!Choice.bAvailable || !Exact(Choice.Id, UnitId) || !Choice.SkippedShootingUnitIds.IsEmpty() ||
            Choice.Label.TrimStartAndEnd().IsEmpty() || !Exact(State.FiniteOptionLabel(0), ExpectedLabel) ||
            !Choice.OfferedUnit || Choice.OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield ||
            Choice.OfferedUnit->ModelIds.Num() != 5 || Members.Num() != 5) { return false; }
        for (int32 I = 0; I < State.Models.Num(); ++I)
        {
            const bool bMember = Exact(State.Models[I].PlacedUnitId, UnitId);
            if (Members.Contains(I) != bMember || FocusForModel(State, I) != (bMember ? 0 : INDEX_NONE)) { return false; }
        }
        return true;
    }

    static bool ShootingChoices(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            !UnitChoice(State, Alpha)) { return false; }
        const auto& End = State.Options[1];
        return End.bAvailable && Exact(End.Id, TEXT("complete_shooting_phase")) &&
            !End.OfferedUnit && Warhammer::LiveCore::FocusMembers(State, 1).IsEmpty() &&
            End.SkippedShootingUnitIds.Num() == 1 && Exact(End.SkippedShootingUnitIds[0], Alpha) &&
            Exact(State.FiniteOptionLabel(1), TEXT("End Shooting and skip 1 unit\narmy-alpha:scout-redeploy-unit"));
    }

    static bool Waiting(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() &&
            State.FiniteOptionLabel(0).IsEmpty() && State.FiniteOptionLabel(1).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !NoReceipt(State) || State.UnplacedModelCount ||
            !State.Phase.IsEmpty() || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            State.LastHttpStatus != 0 || State.ProjectionVersion != 0 || State.ProjectionRevision != -1 ||
            State.SessionRevision != -1 || Requests.Posts != (Next == EStep::MovementB ? 1 : 0))
        { return Finish(TEXT("Handoff retained the outgoing view or changed the command count.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Movement(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request))
        { return Finish(TEXT("Expected a new Movement request after Shooting completion.")); }
        if (bA)
        {
            if (!Waiting(State)) { return Finish(TEXT("A must wait without B's Movement controls.")); }
            return Handoff(State, PlayerB, EStep::MovementB);
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !UnitChoice(State, Beta))
        { return Finish(TEXT("Expected B's unanswered Movement choice for all five Scouts.")); }
        Test->AddInfo(TEXT("A skipped one Scout unit in a single committed HTTP 200 action. Both players have 2 CP. ")
            TEXT("The ten Scouts are unchanged and B's first Movement choice remains unanswered."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error)
        {
            Test->AddError(FString::Printf(TEXT("%s Stage %d, posts %d, receipt HTTP %d, last HTTP %d."),
                Error, static_cast<int32>(Step), Requests.Posts, Requests.ReceiptStatus, Session->GetState().LastHttpStatus));
        }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingSkip494RealTest,
    "Warhammer.LiveCore.Shooting.Skip494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreShootingSkip494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ShootingSkipGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FShootingSkip494Check(this, Id));
    return true;
}
#endif
