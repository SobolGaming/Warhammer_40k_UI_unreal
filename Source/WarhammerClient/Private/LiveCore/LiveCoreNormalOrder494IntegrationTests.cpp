#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The two public histories check A's earlier move, B's decline and the
// physical weapon contribution. This client only submits the current group ID.
class FScoutOrderCheck final : public IAutomationLatentCommand
{
public:
    FScoutOrderCheck(FAutomationTestBase* InTest, FString InId, bool bInAssault, bool bInFull = false)
        : Test(InTest), Id(MoveTemp(InId)), bAssault(bInAssault), bFull(bInFull), Started(FPlatformTime::Seconds()) {}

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
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Scout weapon order timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Requests.CurrentNormal(State, Id, bA, bAfter) || State.Shooting || State.OverwatchArmour || State.ScoutAllocation)
        { return Finish(TEXT("Expected the current Shooting view with both squads and 1 CP each.")); }
        if (bAfter) { return Result(State, bA); }

        if (!Exact(State.RequestType, TEXT("select_attack_weapon_group")) || !BothSquads(State))
        { return Finish(TEXT("Expected the prepared Scout positions and a pending weapon group request.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.WeaponGroups || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's groups or controls.")); }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        FString Selected;
        if (!Inventory(State, Selected))
        { return Finish(TEXT("Expected the issued rifle groups in any order with unchanged positions.")); }
        if (Step == EStep::OpenA)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a weapon choice or submitted a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA)
        { return Finish(TEXT("A's request changed before selection.")); }
        if (Step == EStep::RefreshedA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        // Dispatch invalidates the current options. Selected owns its copy.
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected a single locked group dispatch with all prior controls cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, ResultA, ResultB };

    bool BothSquads(const FLiveCoreState& State) const
    {
        const FVector PositionsA[] = {{1, 39, 0}, {1, 40.8, 0}, {2.8, 39, 0}, {2.8, 40.8, 0}, {1, bFull ? 37.2 : 42.6, 0}};
        const FVector PositionsB[] = {{1, 17, 0}, {1, 15.2, 0}, {2.8, 17, 0}, {2.8, 15.2, 0}, {1, 13.4, 0}};
        for (bool bA : {true, false})
        {
            for (int32 I = 0; I < 5; ++I)
            {
                const FVector& Position = bA ? PositionsA[I] : PositionsB[I];
                if (!State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
                {
                    return Exact(Model.OwnerPlayerId, bA ? PlayerA : PlayerB) &&
                        Exact(Model.PlacedUnitId, bA ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit")) &&
                        Model.PositionInches.Equals(Position, 1.e-6);
                })) { return false; }
            }
        }
        return true;
    }

    bool Inventory(const FLiveCoreState& State, FString& Selected)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != (bFull ? 5 : 2) ||
            !State.WeaponGroups || !State.WeaponGroups->IsInPhaseSquad() || State.WeaponGroups->IsAssault() != bAssault ||
            State.WeaponGroups->bOverwatchSnap ||
            State.WeaponGroups->SquadGameId.IsEmpty() || !Exact(State.WeaponGroups->RequestId, State.RequestId) ||
            State.WeaponGroups->Revision != State.ProjectionRevision ||
            !Exact(State.WeaponGroups->ShooterId, TEXT("army-alpha:scout-redeploy-unit")) ||
            !Exact(State.WeaponGroups->TargetId, TEXT("army-beta:scout-redeploy-unit")) ||
            Exact(State.Options[0].Id, State.Options[1].Id)) { return false; }
        const TCHAR* Labels[] = {
            TEXT("X 1.00   Y 39.00\n2 attacks   /   5 visible   /   4 in range"),
            TEXT("X 1.00   Y 40.80\n2 attacks   /   5 visible   /   2 in range"),
            TEXT("X 2.80   Y 39.00\n2 attacks   /   3 visible   /   4 in range"),
            TEXT("X 2.80   Y 40.80\n2 attacks   /   3 visible   /   2 in range"),
            TEXT("X 1.00   Y 37.20\n2 attacks   /   5 visible   /   5 in range")
        };
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const TCHAR* Label = Labels[I];
            const int32 Index = State.Options.IndexOfByPredicate([Label](const FLiveCoreOption& Option)
            { return Option.bAvailable && !Option.Id.IsEmpty() && Exact(Option.Label, Label); });
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label)) { return false; }
            const FString& Issued = State.Options[Index].Id;
            if (Step == EStep::OpenA) { InitialIds.Add(Issued); }
            else if (!InitialIds.IsValidIndex(I) || !Exact(InitialIds[I], Issued)) { return false; }
            if (I == 0) { Selected = Issued; }
        }
        return !Selected.IsEmpty();
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        // Compare each revision and request only against that same viewer's earlier projection.
        if (State.ProjectionRevision <= (bA ? RevisionA : RevisionB) || Exact(State.RequestId, bA ? RequestA : RequestB) ||
            State.WeaponGroups || !Exact(State.RequestType, TEXT("use_stratagem")))
        { return Finish(TEXT("Expected a fresh unanswered decision after the one manual group selection.")); }
        const bool bOwn = State.DecisionPresentation == Presentation::FiniteOptions;
        if (bA != bOwn || bA != State.ScoutAttackRoll.IsSet() ||
            (bA && (State.Options.Num() != 2 || State.ScoutAttackRoll->bWound || State.ScoutAttackRoll->Attack != 1)))
        { return Finish(TEXT("A should have the two Command Re-roll actions while B waits.")); }
        if (bOwn)
        {
            if (State.Options.IsEmpty() || State.Options.ContainsByPredicate([&](const FLiveCoreOption& Option)
            {
                return !Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty() ||
                    (bA && InitialIds.ContainsByPredicate([&](const FString& Old) { return Exact(Option.Id, Old); }));
            })) { return Finish(TEXT("Expected the next actor's current options without stale group controls.")); }
        }
        else if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
        { return Finish(TEXT("The waiting player must have no actions.")); }
        if (bA)
        {
            if (State.ProjectionVersion <= DeliveryA)
            { return Finish(TEXT("Expected a new A projection matching the committed HTTP 200 receipt.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        Test->AddInfo(TEXT("A chose the Scout at (1, 39) once. Both players retain 1 CP. The next decision is unanswered."));
        return Finish(nullptr);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff exposed the outgoing view or changed the submission count.")); }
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
    bool bAssault;
    bool bFull;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    TArray<FString, TInlineAllocator<5>> InitialIds;
    FString RequestA, RequestB;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFullOrder494RealTest,
    "Warhammer.LiveCore.Shooting.FullOrder494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFullOrder494RealTest::RunTest(const FString& Parameters)
{
    FString Id;
    if (!LiveCoreSnap494Integration::ReadGame(*this, LiveCoreSnap494Integration::FullOrderGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FScoutOrderCheck(this, Id, false, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalOrder494RealTest,
    "Warhammer.LiveCore.Shooting.NormalOrder494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNormalOrder494RealTest::RunTest(const FString& Parameters)
{
    FString Id;
    if (!LiveCoreSnap494Integration::ReadGame(*this, LiveCoreSnap494Integration::NormalOrderGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FScoutOrderCheck(this, Id, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAssaultOrder494RealTest,
    "Warhammer.LiveCore.Shooting.AssaultOrder494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAssaultOrder494RealTest::RunTest(const FString&)
{
    FString Id;
    if (!LiveCoreSnap494Integration::ReadGame(*this, LiveCoreSnap494Integration::AssaultOrderGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FScoutOrderCheck(this, Id, true));
    return true;
}
#endif
