#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The disposable game starts after B declined Crushing Impact. Only B's selection goes to Core.
class FFightPairCheck final : public IAutomationLatentCommand
{
public:
    FFightPairCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id, true);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Two-target Terror of Khorne timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }

        const bool bA = Step == EStep::OpenA || Step == EStep::ReturnedA;
        const bool bAfter = Step == EStep::ReceiptB || Step == EStep::ClearedB || Step == EStep::ReturnedA;
        const int32 Projections = Step == EStep::ReceiptB ? 1 : Step == EStep::ClearedB ? 2 : Step == EStep::ReturnedA ? 3 : 0;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || Requests.HistoryReads != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != Projections || !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            State.RequestId.IsEmpty() || !Exact(State.Phase, TEXT("battle / fight")) ||
            !Exact(State.RequestType, TEXT("select_faction_rule_fight_phase_start_option")) || HasOtherControls(State))
        { return Finish(TEXT("Expected the current Fight request and only the intended submission and history read.")); }
        if (!CheckBoard(State, bA ? BeforeA : BeforeB))
        { return Finish(TEXT("Expected the same three unwounded models, positions, VP and 2 CP each.")); }
        if (Step != EStep::ReceiptB && State.ShockOutcome)
        { return Finish(TEXT("Battle-shock remained visible outside the committed selection.")); }
        if (bAfter && !FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId))
        { return Finish(TEXT("The Fight selection changed games.")); }
        if (bAfter && !bA) { return ResultB(State); }
        if (!NoReceipt(State)) { return Finish(TEXT("Unexpected command or receipt in a fresh player view.")); }
        if (Step == EStep::OpenA)
        {
            if (!Waiting(State)) { return Finish(TEXT("A received B's Fight choices.")); }
            return Handoff(State, PlayerB, EStep::FirstB);
        }
        if (Step == EStep::ReturnedA)
        {
            if (State.ProjectionRevision <= BeforeA.Revision || Exact(State.RequestId, BeforeA.Request) ||
                !Reciprocal(State))
            { return Finish(TEXT("Expected A's new single-target Terror of Khorne against B with both choices available.")); }
            Test->AddInfo(TEXT("B selected the opposing Lord once. A has not answered."));
            return Finish(nullptr);
        }

        if (!PairChoices(State)) { return Finish(TEXT("Expected B's two Terror of Khorne targets and decline.")); }
        const auto& Offer = State.FightStart.GetValue();
        if (Step == EStep::FirstB)
        {
            Original = Offer;
            return RefreshB(State, EStep::RefreshedB);
        }
        if (State.ProjectionVersion <= DeliveryB || State.ProjectionRevision != BeforeB.Revision ||
            !Exact(State.RequestId, BeforeB.Request) || !Exact(Offer.GameId, Original.GameId) ||
            !Exact(Offer.RequestDigest, Original.RequestDigest) || !Exact(Offer.SelectId, Original.SelectId) ||
            !Exact(Offer.SecondSelectId, Original.SecondSelectId) || !Exact(Offer.DeclineId, Original.DeclineId))
        { return Finish(TEXT("Refresh changed B's original Fight offer or failed to deliver a new view.")); }

        DeliveryB = State.ProjectionVersion;
        Step = EStep::ReceiptB;
        Session->SelectOfferedOption(Original.SecondSelectId);
        if (Requests.Posts != 1 || Requests.HistoryReads || !State.bBusy || !Cleared(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked selection with the old offer cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReceiptB, ClearedB, ReturnedA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        FString Charger, Hero, Lord;
        int32 VictoryA = INDEX_NONE, VictoryB = INDEX_NONE;
    };

    static const FLiveCoreModel* Model(const FLiveCoreState& State, const TCHAR* Owner, const TCHAR* Unit,
        const FVector& Position, double Facing, int32 Wounds)
    {
        return State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
        {
            return !Item.Id.IsEmpty() && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing &&
                Item.Wounds && Item.Wounds->Starting == Wounds && Item.Wounds->Remaining == Wounds;
        });
    }

    // Request IDs, revisions and snapshots are compared only within one viewer's history.
    bool CheckBoard(const FLiveCoreState& State, FBefore& Before) const
    {
        const auto* Charger = Model(State, PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"), FVector(26.25, 57.46, 0), 180, 24);
        const auto* Hero = Model(State, PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5);
        const auto* Lord = Model(State, PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24);
        if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 || !Charger || !Hero || !Lord ||
            !Charger->Rectangle || !Lord->Rectangle || Exact(Charger->Id, Hero->Id) || Exact(Charger->Id, Lord->Id) ||
            Exact(Hero->Id, Lord->Id) || !State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return false; }
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        {
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id,
                State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        return Exact(Before.Charger, Charger->Id) && Exact(Before.Hero, Hero->Id) && Exact(Before.Lord, Lord->Id) &&
            Before.VictoryA == State.PublicPoints->VictoryA && Before.VictoryB == State.PublicPoints->VictoryB;
    }

    // Match the issued IDs to both the wire labels and the displayed buttons, regardless of order.
    static const FLiveCoreOption* Offered(const FLiveCoreState& State, const TCHAR* Label)
    {
        const int32 Index = State.Options.IndexOfByPredicate([Label](const FLiveCoreOption& Item)
        { return Item.bAvailable && !Item.Id.IsEmpty() && Exact(Item.Label, Label); });
        return Index != INDEX_NONE && Exact(State.FiniteOptionLabel(Index), Label) ? &State.Options[Index] : nullptr;
    }

    bool PairChoices(const FLiveCoreState& State) const
    {
        if (!State.FightStart || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3)
        { return false; }
        const auto& Offer = State.FightStart.GetValue();
        const auto* Hero = Offered(State, TEXT("Select vehicles-a:kharn-the-betrayer"));
        const auto* Lord = Offered(State, TEXT("Select vehicles-a:khorne-lord-of-skulls"));
        const auto* Decline = Offered(State, TEXT("Do not use this ability"));
        return Hero && Lord && Decline && !Exact(Hero->Id, Lord->Id) && !Exact(Hero->Id, Decline->Id) &&
            !Exact(Lord->Id, Decline->Id) && FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) &&
            Exact(Offer.Viewer, PlayerB) && Exact(Offer.RequestId, State.RequestId) && Offer.Revision == State.ProjectionRevision &&
            !Offer.RequestDigest.IsEmpty() && Exact(Offer.Ability, TEXT("Terror of Khorne")) && Offer.Modifier == -1 &&
            Exact(Offer.UnitId, TEXT("vehicles-b:khorne-lord-of-skulls")) &&
            Exact(Offer.TargetId, TEXT("vehicles-a:kharn-the-betrayer")) && Exact(Offer.SelectId, Hero->Id) &&
            Exact(Offer.SecondTargetId, TEXT("vehicles-a:khorne-lord-of-skulls")) && Exact(Offer.SecondSelectId, Lord->Id) &&
            Exact(Offer.DeclineId, Decline->Id);
    }

    static bool Reciprocal(const FLiveCoreState& State)
    {
        if (!State.FightStart || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2)
        { return false; }
        const auto& Offer = State.FightStart.GetValue();
        const auto* Select = Offered(State, TEXT("Select vehicles-b:khorne-lord-of-skulls"));
        const auto* Decline = Offered(State, TEXT("Do not use this ability"));
        return Select && Decline && !Exact(Select->Id, Decline->Id) && Exact(Offer.SelectId, Select->Id) &&
            Exact(Offer.Ability, TEXT("Terror of Khorne")) && Offer.Modifier == -1 &&
            Exact(Offer.UnitId, TEXT("vehicles-a:khorne-lord-of-skulls")) &&
            Exact(Offer.TargetId, TEXT("vehicles-b:khorne-lord-of-skulls")) &&
            Offer.SecondTargetId.IsEmpty() && Offer.SecondSelectId.IsEmpty();
    }

    bool ResultB(const FLiveCoreState& State)
    {
        if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
            State.ProjectionRevision <= BeforeB.Revision || State.ProjectionVersion <= DeliveryB ||
            Exact(State.RequestId, BeforeB.Request) || !Waiting(State) || !State.bLastCommandHasOutcome ||
            !State.bLastCommandAccepted || !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected one committed HTTP 200 selection and B waiting for A's new request.")); }
        if (Step == EStep::ClearedB)
        {
            if (!Exact(State.RequestId, NextRequestB)) { return Finish(TEXT("Refresh changed A's pending Fight request.")); }
            return Handoff(State, PlayerA, EStep::ReturnedA);
        }
        if (!State.ShockOutcome) { return Finish(TEXT("Missing Battle-shock result for A's Lord of Skulls.")); }
        const auto& Shock = State.ShockOutcome.GetValue();
        if (!Exact(Shock.UnitId, Original.SecondTargetId) || Shock.Values[0] < 1 || Shock.Values[0] > 6 ||
            Shock.Values[1] < 1 || Shock.Values[1] > 6 || Shock.Modifier != -1 || Shock.Leadership != 6 ||
            Shock.Total != Shock.Values[0] + Shock.Values[1] - 1 || Shock.bPassed != (Shock.Total >= Shock.Leadership))
        { return Finish(TEXT("Unexpected Battle-shock target, dice, modifier, total, Leadership or outcome.")); }
        Test->AddInfo(FString::Printf(TEXT("Battle-shock dice %d %d modifier %d total %d Leadership %d %s"),
            Shock.Values[0], Shock.Values[1], Shock.Modifier, Shock.Total, Shock.Leadership,
            Shock.bPassed ? TEXT("passed") : TEXT("failed")));
        NextRequestB = State.RequestId;
        return RefreshB(State, EStep::ClearedB);
    }

    static bool HasOtherControls(const FLiveCoreState& State)
    {
        return State.Deployment || State.Overwatch || State.Counteroffensive || State.Shooting || State.Melee ||
            State.WeaponGroups || State.AttackCount || State.AttackDice || State.AttackOutcome || State.ChargeRoll ||
            State.ChargeTarget || State.ChargeOutcome || State.Impact || State.FightStratagem;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool Waiting(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() && !State.FightStart;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !HasOtherControls(State) && !State.FightStart && !State.ShockOutcome;
    }

    bool RefreshB(const FLiveCoreState& State, EStep Next)
    {
        DeliveryB = State.ProjectionVersion;
        Step = Next;
        Session->Refresh();
        if (!State.bBusy || !Cleared(State) || Requests.Posts != (Next == EStep::ClearedB ? 1 : 0))
        { return Finish(TEXT("Refresh retained a Fight offer or result, or submitted another command.")); }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !NoReceipt(State) ||
            Requests.Posts != (Next == EStep::ReturnedA ? 1 : 0))
        { return Finish(TEXT("Handoff retained choices, a result or a receipt, or changed the submission count.")); }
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
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCoreFightStart Original;
    uint64 DeliveryB = 0;
    FString NextRequestB;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightPair494RealTest,
    "Warhammer.LiveCore.Fight.TargetPair494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFightPair494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, FightPairGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FFightPairCheck(this, Id));
    return true;
}
#endif
