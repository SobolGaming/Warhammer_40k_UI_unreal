#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreStratagemReview.h"

namespace LiveCoreSnap494Integration
{
// B declined the two-target Charge Move during setup. Confirm only A's Into the Fray response.
class FHeroicPaid494Check final : public IAutomationLatentCommand
{
public:
    FHeroicPaid494Check(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Into the Fray timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / charge")) ||
            (Step != EStep::OpenA && !FLiveCoreSnap494TestAccess::SameGame(*Session, GameId)) ||
            State.Deployment || State.ChargeRoll || State.ChargeOutcome || State.ChargeTarget || State.Impact ||
            State.FightStart || State.FightStratagem || State.AttackDice ||
            State.Melee || State.Shooting || State.Overwatch || State.Counteroffensive ||
            LiveCoreProtocol::ReviewableStratagem(State) || !State.PublicPoints ||
            Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != (bAfter ? 0 : 2) || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected a current Charge view with 2 CP each before payment and only B's 2 CP afterward.")); }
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
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id,
                State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        if (!Exact(Before.Charger, Charger->Id) || !Exact(Before.Hero, Hero->Id) || !Exact(Before.Lord, Lord->Id) ||
            Before.VictoryA != State.PublicPoints->VictoryA || Before.VictoryB != State.PublicPoints->VictoryB)
        { return Finish(TEXT("A model identity or VP balance changed.")); }
        if (bAfter) { return Result(State, Before, bA); }
        if (!State.Options.IsEmpty() || !Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")) ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision)
        { return Finish(TEXT("Expected the same unanswered end-of-Charge reaction.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoHeroic(State) ||
                Review.Begin(State) || Review.BeginIntoTheFray(State) || Stale.Matches(State) ||
                Stale.MatchesIntoTheFray(State) || Requests.Posts || State.bBusy)
            { return Finish(TEXT("B should wait without access to A's review.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }
        return ReviewOnA(State, Hero->PlacedUnitId);
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshedA, ResultA, ResultB };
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

    bool ReviewOnA(const FLiveCoreState& State, const FString& HeroUnitId)
    {
        const auto Offer = State.HeroicIntervention;
        const auto* Target = LiveCoreProtocol::ReviewableIntoTheFray(State);
        if (State.DecisionPresentation != Presentation::HeroicIntervention || !Offer ||
            State.CurrentDecline().Get() != Offer.Get() || Offer->bDiagnostic || Offer->BaseCost != 1 ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || !Exact(Offer->SessionId, Id) ||
            !Exact(Offer->ViewerId, PlayerA) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            !LiveCoreProtocol::CanDeclineHeroic(State) || !Target || Target->Cost != 2 || !Exact(Target->UnitId, HeroUnitId))
        { return Finish(TEXT("Expected a free decline and Into the Fray for Khârn at 2 CP including the 1 CP base cost.")); }
        if (Step == EStep::OpenA)
        {
            GameId = Offer->GameId;
            if (!Review.Begin(State) || Review.BeginIntoTheFray(State) || !Review.Matches(State) ||
                Review.MatchesIntoTheFray(State) || State.bBusy || Requests.Posts || !NoReceipt(State))
            { return Finish(TEXT("The free review must stay separate from Into the Fray.")); }
            Review.Cancel();
            if (!Review.BeginIntoTheFray(State) || Review.Begin(State) || !Review.MatchesIntoTheFray(State) ||
                !Review.Matches(State) || State.bBusy || Requests.Posts || !NoReceipt(State))
            { return Finish(TEXT("Expected a local paid review that cannot switch to decline.")); }
            Review.Cancel();
            if (Review.Matches(State) || Review.MatchesIntoTheFray(State) || Review.Confirm(*Session) ||
                State.HeroicIntervention != Offer || State.bBusy || Requests.Posts || !NoReceipt(State) ||
                !LiveCoreProtocol::CanDeclineHeroic(State) || !LiveCoreProtocol::ReviewableIntoTheFray(State))
            { return Finish(TEXT("Cancel must leave both responses available and nothing submitted.")); }
        }
        else if (!HeldOffer || HeldOffer == Offer || Stale.Matches(State) || Stale.MatchesIntoTheFray(State) ||
            Stale.Confirm(*Session) || State.bBusy || Requests.Posts || !NoReceipt(State))
        { return Finish(TEXT("An earlier review survived handoff or refresh.")); }
        if (!Review.BeginIntoTheFray(State) || !Review.MatchesIntoTheFray(State) || !Review.Matches(State) ||
            State.bBusy || Requests.Posts || !NoReceipt(State))
        { return Finish(TEXT("A could not review the current paid response without sending it.")); }

        // Hold the old offer alive to exercise stale callbacks even when a handoff reuses a delivery number.
        HeldOffer = Offer;
        Stale = Review;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Review.Matches(State) || Review.MatchesIntoTheFray(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the offer or sent a command.")); }
            Review.Cancel();
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= DeliveryA)
        { return Finish(TEXT("Expected a fresh delivery of A's original request.")); }
        DeliveryA = State.ProjectionVersion;
        PaidUnit = Target->UnitId;
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !Cleared(State) || Review.Matches(State) ||
            Review.MatchesIntoTheFray(State) || Stale.MatchesIntoTheFray(State) || Requests.Posts != 1 ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked Into the Fray dispatch with the previous controls cleared.")); }
        return false;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool NoHeroic(const FLiveCoreState& State)
    {
        return !State.HeroicIntervention && !State.CurrentDecline() && !LiveCoreProtocol::CanDeclineHeroic(State) &&
            !LiveCoreProtocol::ReviewableIntoTheFray(State);
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && NoHeroic(State) && !State.Deployment && !State.Overwatch && !State.Counteroffensive;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !NoReceipt(State) ||
            Review.Matches(State) || Review.MatchesIntoTheFray(State) || Stale.Matches(State) ||
            Stale.MatchesIntoTheFray(State) || !State.Phase.IsEmpty() || !State.LastOutcomeCode.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 0 ||
            State.ProjectionRevision != -1 || State.SessionRevision != -1 || State.ProjectionVersion != 0 ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff retained a player's offer, review or receipt, or sent a command.")); }
        Review.Cancel();
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        // Order 50 interrupts B's Charge. A's next choice is finite, with no completion option.
        if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            !Exact(State.RequestType, TEXT("select_charging_unit")) || !NoHeroic(State) ||
            Review.Matches(State) || Review.MatchesIntoTheFray(State) || Stale.Matches(State) ||
            Stale.MatchesIntoTheFray(State))
        { return Finish(TEXT("Expected an unanswered charging unit choice with both Heroic responses retired.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one committed HTTP 200 response and a fresh view for A.")); }
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
                !State.Options[0].bAvailable || !Exact(State.Options[0].Id, PaidUnit) ||
                State.FiniteOptionLabel(0).TrimStartAndEnd().IsEmpty())
            { return Finish(TEXT("Expected only the reviewed Khârn as A's unanswered charging unit.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
        { return Finish(TEXT("B must wait without A's charging unit control.")); }
        Test->AddInfo(TEXT("A spent 2 CP once on Into the Fray. B kept 2 CP. Models, wounds and VP stayed fixed. ")
            TEXT("B waits for A's unanswered Khârn choice."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id, GameId, PaidUnit;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicPaid494RealTest,
    "Warhammer.LiveCore.Charge.HeroicPaid494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreHeroicPaid494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, HeroicPaidGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FHeroicPaid494Check(this, Id));
    return true;
}
#endif
