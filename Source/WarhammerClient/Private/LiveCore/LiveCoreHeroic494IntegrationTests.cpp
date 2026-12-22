#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreStratagemReview.h"

namespace LiveCoreSnap494Integration
{
// The fixture already declined B's Charge Move. Only A's free response is sent here.
class FHeroic494Check final : public IAutomationLatentCommand
{
public:
    FHeroic494Check(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Heroic Intervention timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            (Step != EStep::OpenA && !FLiveCoreSnap494TestAccess::SameGame(*Session, GameId)) ||
            State.Deployment || State.ChargeRoll || State.ChargeTarget || State.Impact || State.FightStart ||
            State.Melee || State.Shooting || State.Overwatch || State.Counteroffensive ||
            LiveCoreProtocol::ReviewableStratagem(State) || !State.PublicPoints ||
            Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected the current player view, 2 CP each and no unrelated command.")); }
        const FString Header = bAfter
            ? (bA ? TEXT("PLAYER A   /   R2   /   TURN A   /   ACT A") : TEXT("PLAYER B   /   R2   /   TURN A   /   ACT A"))
            : (bA ? TEXT("PLAYER A   /   R1   /   TURN B   /   ACT A") : TEXT("PLAYER B   /   R1   /   TURN B   /   ACT A"));
        if (!Exact(State.PlayerHeader(), Header))
        { return Finish(TEXT("Wrong viewer, round, turn owner or decision actor during Heroic Intervention or Blessings.")); }
        if (Step != EStep::ResultA && !NoReceipt(State))
        { return Finish(TEXT("Unexpected command before confirmation or across handoff.")); }

        const auto* Charger = Model(State, PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"), FVector(29.5, 57.46, 0), 180, 24);
        const auto* Hero = Model(State, PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5);
        const auto* Lord = Model(State, PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24);
        if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 || !Charger || !Hero || !Lord ||
            !Charger->Rectangle || !Lord->Rectangle || Exact(Charger->Id, Hero->Id) ||
            Exact(Charger->Id, Lord->Id) || Exact(Hero->Id, Lord->Id))
        { return Finish(TEXT("Expected the original three models, wounds, positions and facings.")); }

        // Only compare request IDs, model aliases and revisions within one viewer's stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        {
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id};
        }
        if (!Exact(Before.Charger, Charger->Id) || !Exact(Before.Hero, Hero->Id) || !Exact(Before.Lord, Lord->Id))
        { return Finish(TEXT("A model identity changed.")); }
        // The free decline advances through Fight and B's turn-end Outmaneuver award.
        if (State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != (bAfter ? 4 : 0))
        { return Finish(TEXT("Expected only B to score 4 VP at turn end.")); }
        const FString Awards = Warhammer::LiveCore::TurnEndAwardsSummary(State);
        if (bAfter ? !Exact(Awards, TEXT("Recent turn-end awards\nB   +4 VP   /   R1   /   Outmanoeuvre")) : !Awards.IsEmpty())
        { return Finish(TEXT("Expected B's single public Outmanoeuvre award only after the decline.")); }
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.Phase, TEXT("battle / charge")) || !State.Options.IsEmpty() ||
            !Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")) ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision)
        { return Finish(TEXT("Expected the same unanswered end-of-Charge reaction.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoHeroic(State) ||
                Review.Begin(State) || Stale.Matches(State) || Stale.Confirm(*Session) || Requests.Posts || State.bBusy)
            { return Finish(TEXT("B should wait without access to A's review.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }
        return ReviewOnA(State);
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshedA, ResultA, ResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        FString Charger, Hero, Lord;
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

    bool ReviewOnA(const FLiveCoreState& State)
    {
        const auto Offer = State.HeroicIntervention;
        if (State.DecisionPresentation != Presentation::HeroicIntervention || !Offer ||
            State.CurrentDecline().Get() != Offer.Get() || Offer->bDiagnostic || Offer->BaseCost != 1 ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || !Exact(Offer->SessionId, Id) ||
            !Exact(Offer->ViewerId, PlayerA) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            !LiveCoreProtocol::CanDeclineHeroic(State) || !LiveCoreProtocol::ReviewableIntoTheFray(State))
        { return Finish(TEXT("A needs the current Heroic Intervention offer with 1 CP base cost and a free decline.")); }
        if (Step == EStep::OpenA)
        {
            GameId = Offer->GameId;
            if (Session->DeclineStratagem(*Offer) || Requests.Posts || State.bBusy ||
                !Review.Begin(State) || !Review.Matches(State))
            { return Finish(TEXT("Expected a local review and no direct Heroic Intervention submission.")); }
            Review.Cancel();
            if (Review.Matches(State) || Review.Confirm(*Session) || State.HeroicIntervention != Offer ||
                State.bBusy || Requests.Posts || !NoReceipt(State))
            { return Finish(TEXT("Cancellation changed the offer or left confirmation enabled.")); }
        }
        else if (!HeldOffer || HeldOffer == Offer || Stale.Matches(State) || Stale.Confirm(*Session) ||
            State.bBusy || Requests.Posts || !NoReceipt(State))
        { return Finish(TEXT("An earlier review survived handoff or refresh.")); }
        if (!Review.Begin(State) || !Review.Matches(State) || Review.MatchesIntoTheFray(State) ||
            State.bBusy || Requests.Posts || !NoReceipt(State))
        { return Finish(TEXT("A could not review the current free decline without sending it.")); }

        // Hold the old offer alive to exercise stale callbacks even when a handoff reuses a delivery number.
        HeldOffer = Offer;
        Stale = Review;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Review.Matches(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the offer or sent a command.")); }
            Review.Cancel();
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= DeliveryA)
        { return Finish(TEXT("Expected a fresh delivery of A's original request.")); }
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !Cleared(State) || Review.Matches(State) ||
            Review.Confirm(*Session) || Stale.Confirm(*Session) || Requests.Posts != 1 ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked decline dispatch with the previous controls cleared.")); }
        return false;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool NoHeroic(const FLiveCoreState& State)
    {
        return !State.HeroicIntervention && !State.CurrentDecline() && !LiveCoreProtocol::CanDeclineHeroic(State);
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return !State.BattleTurn && Warhammer::LiveCore::TurnEndAwardsSummary(State).IsEmpty() &&
            ClearedOffer(State) && NoHeroic(State) &&
            !State.Deployment && !State.Overwatch && !State.Counteroffensive;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !NoReceipt(State) ||
            Review.Matches(State) || Stale.Matches(State) || Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff retained a player's offer, review or receipt, or sent a command.")); }
        Review.Cancel();
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        // The history verifier independently checks the round and the recorded decline payload.
        if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            !Exact(State.Phase, TEXT("battle / command")) ||
            !Exact(State.RequestType, TEXT("select_faction_rule_battle_round_option")) ||
            !NoHeroic(State) || Review.Matches(State) || Stale.Matches(State) ||
            Stale.Confirm(*Session) || State.bBusy || Requests.Posts != 1)
        { return Finish(TEXT("Expected the new Command choice without a usable Heroic Intervention review.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
                State.DecisionPresentation != Presentation::FiniteOptions ||
                !State.Options.ContainsByPredicate([](const FLiveCoreOption& Choice)
                { return Choice.bAvailable && Exact(Choice.Id, TEXT("world_eaters:blessings:none")); }))
            { return Finish(TEXT("Expected one committed HTTP 200 decline and A's unanswered Blessings choice.")); }
            const auto* Pool = State.CurrentBlessings();
            if (!Pool || !Pool->Summary.Contains(TEXT("Round 2   /   2 affected units")) ||
                !Pool->Summary.Contains(TEXT("Base 8   /   Bloodshed 0   /   Idol 1")) ||
                Pool->Choices.Num() != State.Options.Num() || Pool->Choices.Num() < 2)
            { return Finish(TEXT("Expected the acting player's two-unit Blessings offer.")); }
            FString Heading, Dice, Detail;
            TArray<FString> Faces;
            if (!Pool->Summary.Split(TEXT("\nDice   "), &Heading, &Dice) ||
                !Dice.Split(TEXT("\n"), &Heading, &Detail) ||
                Heading.ParseIntoArrayWS(Faces) != 9 ||
                Faces.ContainsByPredicate([](const FString& S) { return S.Len() != 1 || S[0] < '1' || S[0] > '6'; }))
            { return Finish(TEXT("Expected nine supplied D6 faces.")); }
            for (int32 Index = 0; Index < State.Options.Num(); ++Index)
            {
                const auto& Item = State.Options[Index];
                const FString Label = State.FiniteOptionLabel(Index);
                const bool bNone = Exact(Item.Id, TEXT("world_eaters:blessings:none"));
                if (!Exact(Pool->Choices[Index].Id, Item.Id) ||
                    (bNone ? !Exact(Label, TEXT("No Blessing")) : !Label.Contains(TEXT("   /   "))))
                { return Finish(TEXT("Expected costs only on issued Blessings.")); }
            }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
            State.CurrentBlessings() || State.Blessings)
        { return Finish(TEXT("B should wait without A's Blessings controls or dice.")); }
        Test->AddInfo(TEXT("A declined once. All models, wounds and CP stayed fixed. B gained 4 VP. B waits for A's Blessings."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id, GameId;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCoreStratagemReview Review, Stale;
    TSharedPtr<const FLiveCoreHeroicOffer> HeldOffer;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroic494RealTest,
    "Warhammer.LiveCore.Charge.Heroic494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreHeroic494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, HeroicGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FHeroic494Check(this, Id));
    return true;
}
#endif
