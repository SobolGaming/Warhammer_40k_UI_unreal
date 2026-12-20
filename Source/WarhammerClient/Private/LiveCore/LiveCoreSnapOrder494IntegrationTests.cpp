#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The preparation verifies the paid declaration and public positions. The
// separate history check verifies the selected physical rifle and both hit rolls.
constexpr TCHAR ScoutLabel[] = TEXT("X 1.00   Y 17.00\n2 attacks   /   5 visible   /   4 in range");

class FSnapOrderCheck final : public IAutomationLatentCommand
{
public:
    FSnapOrderCheck(FAutomationTestBase* InTest, FString InId, int32 InCount)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), Count(InCount) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Weapon order check timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (!Requests.Current(State, Id, bA, bAfter) ||
            State.Shooting || State.Overwatch || State.Counteroffensive || State.Melee || State.Deployment ||
            State.AttackCount || State.AttackDice)
        { return Finish(TEXT("Expected the paid reaction, the current viewer and only the intended command.")); }
        if (bAfter) { return Result(State, bA); }

        if (State.Models.Num() != 10 || State.UnplacedModelCount != 4 || !PendingWeaponGroups(State, bA, Count))
        { return Finish(TEXT("Expected the prepared weapon groups for B and no group details or controls for A.")); }
        if (bA)
        {
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            return Handoff(State, PlayerB, EStep::ReturnB);
        }

        FString Selected;
        if (!Inventory(State, Selected))
        { return Finish(TEXT("Expected distinct Scout positions with the same issued choices in every B view.")); }
        if (Step == EStep::OpenB)
        {
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the previous choices or posted a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, RequestB) || State.ProjectionRevision != RevisionB)
        { return Finish(TEXT("B's original request changed before selection.")); }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerA, EStep::WaitA);
        }

        // Use a copy from B's current delivery. Dispatch invalidates the options.
        DeliveryB = State.ProjectionVersion;
        Step = EStep::ResultB;
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked group dispatch with all prior choices cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenB, RefreshedB, WaitA, ReturnB, ResultB, ResultA };

    static bool ScoutGroups(const FLiveCoreState& State)
    {
        return State.WeaponGroups && State.WeaponGroups->bOverwatchSnap &&
            Exact(State.WeaponGroups->ShooterId, TEXT("army-beta:scout-redeploy-unit")) &&
            Exact(State.WeaponGroups->TargetId, TEXT("army-alpha:scout-redeploy-unit"));
    }

    bool Inventory(const FLiveCoreState& State, FString& Selected)
    {
        if (!ScoutGroups(State)) { return false; }
        const TCHAR* Labels[] = {
            ScoutLabel,
            TEXT("X 1.00   Y 15.20\n2 attacks   /   5 visible   /   2 in range"),
            TEXT("X 2.80   Y 17.00\n2 attacks   /   2 visible   /   4 in range"),
            TEXT("X 2.80   Y 15.20\n2 attacks   /   3 visible   /   2 in range")
        };
        for (int32 I = 0; I < Count; ++I)
        {
            const TCHAR* Label = Labels[I];
            const int32 Index = State.Options.IndexOfByPredicate([Label](const FLiveCoreOption& Option)
            { return Exact(Option.Label, Label); });
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label)) { return false; }
            const auto& Option = State.Options[Index];
            if (Step == EStep::OpenB) { InitialGroups.Add(Option); }
            else
            {
                const auto* Before = InitialGroup(Option.Id);
                if (!Before || !Exact(Before->Label, Label)) { return false; }
            }
            if (Exact(Label, ScoutLabel)) { Selected = Option.Id; }
        }
        return !Selected.IsEmpty();
    }

    const FLiveCoreOption* InitialGroup(const FString& OptionId) const
    {
        return InitialGroups.FindByPredicate([&OptionId](const FLiveCoreOption& Option)
        { return Exact(Option.Id, OptionId); });
    }

    bool NextChoice(const FLiveCoreState& State, bool bA) const
    {
        if (Exact(State.RequestType, TEXT("select_attack_weapon_group")))
        {
            if (Count <= 2 || !PendingWeaponGroups(State, bA, Count - 1)) { return false; }
            if (bA) { return true; }
            if (!ScoutGroups(State)) { return false; }
            for (const auto& Option : State.Options)
            {
                const auto* Before = InitialGroup(Option.Id);
                if (!Before || Exact(Before->Label, ScoutLabel) || Exact(Option.Label, ScoutLabel) ||
                    !Exact(Option.Label, Before->Label)) { return false; }
            }
            return true;
        }
        if (State.WeaponGroups) { return false; }
        if (Count == 2 && Exact(State.RequestType, TEXT("select_shooting_unit")))
        {
            return Exact(State.Phase, TEXT("battle / shooting")) &&
                (bA ? State.DecisionPresentation == Presentation::FiniteOptions && !State.Options.IsEmpty() :
                    State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty());
        }
        if (!Exact(State.Phase, TEXT("battle / movement")) || (!Exact(State.RequestType, TEXT("select_allocation_order")) &&
            !Exact(State.RequestType, TEXT("select_damage_allocation_model")) &&
            !Exact(State.RequestType, TEXT("use_stratagem")))) { return false; }
        if (!bA) { return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty(); }
        return State.DecisionPresentation == Presentation::FiniteOptions && !State.Options.IsEmpty() &&
            !State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
            { return !Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty(); });
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        if (State.ProjectionRevision <= (bA ? RevisionA : RevisionB) ||
            Exact(State.RequestId, bA ? RequestA : RequestB) || !NextChoice(State, bA))
        { return Finish(TEXT("Expected a defender choice, the remaining groups or the next Shooting decision.")); }
        if (!bA)
        {
            if (State.ProjectionVersion <= DeliveryB)
            { return Finish(TEXT("Expected a new B projection matching the committed HTTP 200 receipt.")); }
            NextType = State.RequestType;
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        if (!Exact(State.RequestType, NextType))
        { return Finish(TEXT("The two views disagree about the next decision.")); }
        Test->AddInfo(TEXT("B chose the Scout at (1, 17) once. Both players saw the next unanswered decision."));
        return Finish(nullptr);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target))
        { return Finish(TEXT("Handoff retained the outgoing view or weapon group controls.")); }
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
    const int32 Count;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenB;
    FString RequestA, RequestB, NextType;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryB = 0;
    TArray<FLiveCoreOption> InitialGroups;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapOrder494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchOrder494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapOrder494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, OrderGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapOrderCheck(this, Id, 4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapTrio494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchTrio494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapTrio494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, TrioGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapOrderCheck(this, Id, 3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapPair494RealTest,
    "Warhammer.LiveCore.Shooting.OverwatchPair494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSnapPair494RealTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, PairGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FSnapOrderCheck(this, Id, 2));
    return true;
}
#endif
