#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Start at the two issued Normal groups. Core selects the last group and
// resolves forced allocations. The history verifier binds the dice to rifles.
class FNormalVolleyCheck final : public IAutomationLatentCommand
{
public:
    FNormalVolleyCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                if (bAwaitingReceipt) { Requests.CaptureReceipt(Session->GetState(), Commands); }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Scout volley timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (++Views > 24 || !Current(State))
        { return Finish(TEXT("Expected a fresh authenticated view and exactly one committed HTTP 200 receipt per choice.")); }

        FString Selected;
        if (Commands == 0)
        {
            if (!Opening(State, Selected))
            { return Finish(TEXT("Expected A's two Normal rifles at (1, 39) and (1, 40.8).")); }
            return Submit(State, Selected);
        }
        if (Exact(State.Phase, TEXT("battle / movement"))) { return Movement(State); }
        if (!Exact(State.Phase, TEXT("battle / shooting")) || State.WeaponGroups || bSawMovement ||
            (!Exact(State.RequestType, TEXT("use_stratagem")) &&
             !Exact(State.RequestType, TEXT("select_damage_allocation_model"))))
        { return Finish(TEXT("Unexpected decision during the two-rifle volley. No further choices sent.")); }

        if (State.DecisionPresentation == Presentation::OtherActor)
        {
            if (!bAwaitingReceipt || !Waiting(State))
            { return Finish(TEXT("Expected the waiting viewer to have no die, allocation or actions.")); }
            return Handoff(State);
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions)
        { return Finish(TEXT("Expected an issued finite Scout decision.")); }

        if (Exact(State.RequestType, TEXT("use_stratagem")))
        {
            if (!KeepDie(State, Selected))
            { return Finish(TEXT("Unexpected Scout roll, actor or Command Re-roll actions.")); }
        }
        else if (!Allocate(State, Selected))
        { return Finish(TEXT("Expected an offered B Scout and a kept armour die from the current rifle.")); }
        return Submit(State, Selected);
    }

private:
    static constexpr const TCHAR* Shooter = TEXT("army-alpha:scout-redeploy-unit");
    static constexpr const TCHAR* Defender = TEXT("army-beta:scout-redeploy-unit");

    bool Current(const FLiveCoreState& State)
    {
        const auto& Points = State.PublicPoints;
        const int32 CP = Exact(State.Phase, TEXT("battle / movement")) ? 2 : 1;
        const int32 Viewer = bA ? 0 : 1;
        if (Requests.bUnexpected || Requests.Posts != Commands || Requests.ProjectionsAfterPost != Commands + Handoffs ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            State.ProjectionRevision <= Revisions[Viewer] || Seen[Viewer].Contains(State.RequestId) ||
            State.Shooting || State.Melee || State.Deployment || State.Overwatch || State.Counteroffensive ||
            State.OverwatchArmour || State.AttackCount || State.AttackDice || State.HitRoll || State.WoundRoll || State.SaveRoll ||
            !Points || !Exact(Points->SessionId, Id) || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != CP || Points->CommandB != CP || State.AcceptedActionCount != AcceptedHere ||
            State.bLastCommandHasOutcome != bAwaitingReceipt || State.bLastCommandAccepted != bAwaitingReceipt ||
            State.bLastCommandCommitted != bAwaitingReceipt)
        { return false; }

        // A new handoff starts a fresh delivery counter and clears local outcomes.
        // Revisions and request aliases are compared only within the same viewer.
        if (Commands && !FLiveCoreSnap494TestAccess::SameGame(*Session, Game)) { return false; }
        if (bAwaitingReceipt)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= Delivery) { return false; }
        }
        else if (Commands && (!Exact(State.RequestType, HandoffType) || !Exact(State.Phase, HandoffPhase)))
        { return false; }
        Seen[Viewer].Add(State.RequestId);
        Revisions[Viewer] = State.ProjectionRevision;
        return true;
    }

    bool Opening(const FLiveCoreState& State, FString& Selected)
    {
        const auto& Groups = State.WeaponGroups;
        if (!Requests.CurrentNormal(State, Id, true, false) || !Exact(State.RequestType, TEXT("select_attack_weapon_group")) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            State.ScoutAllocation || State.ScoutArmour || State.ScoutAttackRoll || !Groups || Groups->bOverwatchSnap ||
            Groups->InPhaseSquad != ELiveCoreInPhaseSquad::Normal ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Groups->SquadGameId) ||
            !Exact(Groups->RequestId, State.RequestId) || Groups->Revision != State.ProjectionRevision ||
            !Exact(Groups->ShooterId, Shooter) || !Exact(Groups->TargetId, Defender) ||
            Groups->OptionIds.Num() != 2 || Exact(State.Options[0].Id, State.Options[1].Id))
        { return false; }
        // The short and full squad preparations can offer the same two groups.
        const FVector Alpha[] = {{1, 39, 0}, {1, 40.8, 0}, {1, 42.6, 0}, {2.8, 39, 0}, {2.8, 40.8, 0}};
        const FVector Beta[] = {{1, 17, 0}, {1, 15.2, 0}, {1, 13.4, 0}, {2.8, 17, 0}, {2.8, 15.2, 0}};
        for (bool bShooter : {true, false})
        {
            for (int32 I = 0; I < 5; ++I)
            {
                if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
                {
                    return Exact(Item.OwnerPlayerId, bShooter ? PlayerA : PlayerB) &&
                        Exact(Item.PlacedUnitId, bShooter ? Shooter : Defender) &&
                        Item.PositionInches.Equals(bShooter ? Alpha[I] : Beta[I], 1.e-6);
                })) { return false; }
            }
        }
        const TCHAR* Labels[] = {
            TEXT("X 1.00   Y 39.00\n2 attacks   /   5 visible   /   4 in range"),
            TEXT("X 1.00   Y 40.80\n2 attacks   /   5 visible   /   2 in range")
        };
        for (const TCHAR* Label : Labels)
        {
            const int32 Index = State.Options.IndexOfByPredicate([Label](const FLiveCoreOption& Option)
            { return Option.bAvailable && !Option.Id.IsEmpty() && Exact(Option.Label, Label); });
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label) ||
                !Exact(State.Options[Index].Id, Groups->OptionIds[Index])) { return false; }
            if (Selected.IsEmpty()) { Selected = State.Options[Index].Id; }
        }
        Game = Groups->SquadGameId;
        return true;
    }

    // Validate the order of the offers, without computing any roll outcome.
    // Each rifle starts at hit 1. A wound or save can skip a missed attack.
    bool NextRoll(const FLiveCoreScoutRoll& Roll)
    {
        if (Roll.Attack < 1 || Roll.Attack > 2) { return false; }
        if (bA && !Roll.bWound)
        {
            if (Hits == 2 && Roll.Attack == 1 && Rifle == 1)
            {
                ++Rifle;
                Hits = 0;
                Wounds.Reset();
                Saves.Reset();
                Faces.Reset();
                bAllocated = false;
            }
            if (Hits >= 2 || Roll.Attack != Hits + 1) { return false; }
            ++Hits;
            return true;
        }
        if (Hits != 2) { return false; }
        if (bA)
        {
            if (!Saves.IsEmpty() || (!Wounds.IsEmpty() && Roll.Attack <= Wounds.Last())) { return false; }
            Wounds.Add(Roll.Attack);
            return true;
        }
        if (Roll.bWound || bAllocated || !Wounds.Contains(Roll.Attack) || Saves.Contains(Roll.Attack)) { return false; }
        Saves.Add(Roll.Attack);
        Faces.Add(Roll.Die);
        return true;
    }

    bool KeepDie(const FLiveCoreState& State, FString& Selected)
    {
        const auto& CurrentRoll = bA ? State.ScoutAttackRoll : State.ScoutArmour;
        if (!CurrentRoll || (bA ? State.ScoutArmour : State.ScoutAttackRoll) ||
            State.ScoutAllocation || State.Options.Num() != 2) { return false; }
        const auto& Roll = CurrentRoll.GetValue();
        if (!Exact(Roll.GameId, Game) || !Exact(Roll.RequestId, State.RequestId) || Roll.Revision != State.ProjectionRevision ||
            !Exact(Roll.TargetId, bA ? Shooter : Defender) || Roll.Die < 1 || Roll.Die > 6 || Roll.Cost != 1 ||
            !Exact(Roll.DeclineId, TEXT("decline_stratagem_window")) || Roll.RerollId.IsEmpty() ||
            Exact(Roll.RerollId, Roll.DeclineId)) { return false; }
        const int32 Keep = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Roll.DeclineId); });
        const int32 Pay = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Roll.RerollId); });
        if (Keep == INDEX_NONE || Pay == INDEX_NONE || !Exact(State.FiniteOptionLabel(Keep), TEXT("Keep die")) ||
            !Exact(State.FiniteOptionLabel(Pay), TEXT("Command Re-roll (1 CP)")) || !NextRoll(Roll)) { return false; }
        Selected = State.Options[Keep].Id;
        return true;
    }

    bool Allocate(const FLiveCoreState& State, FString& Selected)
    {
        const auto& Offer = State.ScoutAllocation;
        if (bA || State.ScoutAttackRoll || State.ScoutArmour || !Offer || !Offer->bInPhase || Offer->OriginalDie != 0 ||
            !Exact(Offer->GameId, Game) || !Exact(Offer->RequestId, State.RequestId) || Offer->Revision != State.ProjectionRevision ||
            !Faces.Contains(Offer->Die) || State.Options.Num() < 2 || State.Options.Num() > 5 ||
            Offer->ModelIds.Num() != State.Options.Num() || Offer->Labels.Num() != State.Options.Num()) { return false; }

        // The representative in a save reason does not determine the recipient.
        // Select by position only among Core's current eligible B models.
        FString Rear, Next;
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const auto& Option = State.Options[I];
            const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
            { return Exact(Item.Id, Option.Id) && Exact(Item.OwnerPlayerId, PlayerB) && Exact(Item.PlacedUnitId, Defender); });
            if (!Model || !Option.bAvailable || Option.Id.IsEmpty() || !Exact(Offer->ModelIds[I], Option.Id)) { return false; }
            const auto& Position = Model->PositionInches;
            if (!Exact(State.FiniteOptionLabel(I), FString::Printf(TEXT("X %.2f   Y %.2f"), Position.X, Position.Y)))
            { return false; }
            if (Position.Equals(FVector(1, 13.4, 0), 1.e-6)) { Rear = Option.Id; }
            if (Position.Equals(FVector(2.8, 15.2, 0), 1.e-6)) { Next = Option.Id; }
        }
        Selected = Rear.IsEmpty() ? Next : Rear;
        if (Selected.IsEmpty()) { return false; }
        Faces.RemoveSingle(Offer->Die);
        bAllocated = true;
        return true;
    }

    bool Submit(const FLiveCoreState& State, const FString& Selected)
    {
        // At most one group choice plus four hits, wounds, saves and allocations.
        if (Commands >= 17 || Selected.IsEmpty()) { return Finish(TEXT("Unexpected extra or empty Scout choice.")); }
        Delivery = State.ProjectionVersion;
        Requests.ReceiptStatus = -1;
        Requests.ReceiptRevision = -1;
        bAwaitingReceipt = true;
        ++Commands;
        ++AcceptedHere;
        Session->SelectOfferedOption(Selected);
        if (Requests.bUnexpected || Requests.Posts != Commands || !State.bBusy || !ClearedOffer(State) ||
            State.bLastCommandHasOutcome || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch and all old Scout controls cleared.")); }
        return false;
    }

    static bool Waiting(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() &&
            !State.WeaponGroups && !State.ScoutAttackRoll && !State.ScoutArmour && !State.ScoutAllocation;
    }

    bool Handoff(const FLiveCoreState& State)
    {
        HandoffPhase = State.Phase;
        HandoffType = State.RequestType;
        bAwaitingReceipt = false;
        bA = !bA;
        AcceptedHere = 0;
        if (++Handoffs > 5 || !PrivateHandoff(*Session, State, bA ? PlayerA : PlayerB) ||
            State.bLastCommandHasOutcome || State.bLastCommandAccepted || State.bLastCommandCommitted ||
            State.AcceptedActionCount || !State.TacticalCards.IsEmpty() || Requests.Posts != Commands)
        { return Finish(TEXT("Handoff exposed the outgoing view or changed the submission count.")); }
        Session->ContinuePlayerHandoff();
        return false;
    }

    static bool MovementChoice(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1) { return false; }
        const auto& Option = State.Options[0];
        const auto& Unit = Option.OfferedUnit;
        if (!Option.bAvailable || !Exact(Option.Id, Defender) || State.FiniteOptionLabel(0).IsEmpty() ||
            !Unit || Unit->Location != ELiveCoreUnitLocation::Battlefield || Unit->ModelIds.IsEmpty()) { return false; }
        int32 Survivors = 0;
        for (const auto& Model : State.Models)
        {
            if (!Exact(Model.OwnerPlayerId, PlayerB)) { continue; }
            if (!Exact(Model.PlacedUnitId, Defender) ||
                !Unit->ModelIds.ContainsByPredicate([&](const FString& Key) { return Exact(Key, Model.Id); })) { return false; }
            ++Survivors;
        }
        return Survivors == Unit->ModelIds.Num();
    }

    bool Movement(const FLiveCoreState& State)
    {
        if (Rifle != 2 || Hits != 2 || Commands < 5 || !Exact(State.RequestType, TEXT("select_movement_unit")) ||
            State.WeaponGroups || State.ScoutArmour || State.ScoutAttackRoll || State.ScoutAllocation ||
            !(bA ? Waiting(State) : MovementChoice(State)))
        { return Finish(TEXT("Expected B's unanswered Scout Movement choice after both rifles.")); }

        // The last Shooting command can belong to either viewer.
        if (!bSawMovement)
        {
            bSawMovement = true;
            return Handoff(State);
        }
        Test->AddInfo(FString::Printf(TEXT("Two Normal rifles resolved in %d committed choices. B's Movement is unanswered."), Commands));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error)
        {
            Test->AddError(FString::Printf(TEXT("%s Viewer %s, rifle %d, posts %d, handoffs %d, last HTTP %d."),
                Error, bA ? PlayerA : PlayerB, Rifle, Requests.Posts, Handoffs, Session->GetState().LastHttpStatus));
        }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id, Game, HandoffPhase, HandoffType;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    TSet<FString> Seen[2];
    int64 Revisions[2] = {-1, -1};
    uint64 Delivery = 0;
    int32 Views = 0, Handoffs = 0, Commands = 0, AcceptedHere = 0;
    int32 Rifle = 1, Hits = 0;
    TArray<int32> Wounds, Saves, Faces;
    bool bA = true, bAwaitingReceipt = false, bAllocated = false, bSawMovement = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalVolley494RealTest,
    "Warhammer.LiveCore.Shooting.Volley494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNormalVolley494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, NormalVolleyGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FNormalVolleyCheck(this, Id));
    return true;
}
#endif
