#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The fixture has resolved round-start sequencing. Only A's mandatory pledge is submitted here.
// The separate player history verifier checks the recorded quantity, CP sources and mission payload.
class FPledge494Check final : public IAutomationLatentCommand
{
public:
    FPledge494Check(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Coterie pledge timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / command")) || State.CurrentDecline() || State.Deployment ||
            State.Melee || State.Shooting || State.TacticalDraw || State.NewOrders || State.MissionReplacement)
        { return Finish(TEXT("Expected this player's Command view and only the confirmed pledge to send a command.")); }

        const int32 CP = bAfter ? 1 : 0;
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != CP || State.PublicPoints->CommandB != CP ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0)
        { return Finish(TEXT("Expected 0 VP each throughout and 0 CP each before the pledge, then 1 CP each.")); }
        if (Step != EStep::ResultA && !NoReceipt(State))
        { return Finish(TEXT("Unexpected receipt before confirmation or across handoff.")); }

        // Keep request identities, revisions and objective snapshots in their own viewer's stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Objectives}; }
        if (!CheckBoard(State, Before))
        { return Finish(TEXT("Expected the same objectives and both Fulgrims at their original poses with 16 wounds.")); }
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.RequestType, TEXT("submit_faction_rule_battle_round_quantity")) ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision ||
            !State.Options.IsEmpty() || !State.FiniteOptionLabel(0).IsEmpty())
        { return Finish(TEXT("Expected the unanswered quantity request without finite choices.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoPledge(State) ||
                Review.Begin(State, TEXT("1")) || Requests.Posts || State.bBusy)
            { return Finish(TEXT("B must wait without A's pledge or access to a review.")); }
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
        TArray<FLiveCoreObjective> Objectives;
    };

    static constexpr TCHAR WarlordA[] = TEXT("court-a:fulgrim:000004077:fulgrim-epic-hero:001");

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before)
    {
        if (State.Objectives.IsEmpty() || State.Objectives.Num() != Before.Objectives.Num()) { return false; }
        for (const auto& Old : Before.Objectives)
        {
            if (!State.Objectives.ContainsByPredicate([&](const FLiveCoreObjective& Current)
            {
                return Exact(Old.Id, Current.Id) && Exact(Old.Role, Current.Role) &&
                    Old.PositionInches == Current.PositionInches && Old.RadiusInches == Current.RadiusInches;
            })) { return false; }
        }
        const auto HasWarlord = [&](const TCHAR* Owner, const TCHAR* Unit, const TCHAR* Model,
            const FVector& Position, double Facing)
        {
            return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                    Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing && Item.Wounds &&
                    Item.Wounds->Starting == 16 && Item.Wounds->Remaining == 16;
            });
        };
        return State.Models.Num() == 2 && State.UnplacedModelCount == 0 &&
            HasWarlord(PlayerA, TEXT("court-a:fulgrim"), WarlordA, FVector(4, 55.5, 0), 0) &&
            HasWarlord(PlayerB, TEXT("court-b:fulgrim"), TEXT("court-b:fulgrim:000004077:fulgrim-epic-hero:001"),
                FVector(40, 4.5, 0), 180);
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    bool NoPledge(const FLiveCoreState& State) const
    {
        return !State.CoteriePledge && !LiveCoreProtocol::CanReviewPledge(State) &&
            !Review.Matches(State) && !Stale.Matches(State);
    }

    bool ReviewOnA(const FLiveCoreState& State)
    {
        const auto Offer = State.CoteriePledge;
        if (State.DecisionPresentation != Presentation::CoteriePledge || !Offer ||
            !LiveCoreProtocol::CanReviewPledge(State) || !Exact(Offer->SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || !Exact(Offer->ViewerId, PlayerA) ||
            !Exact(Offer->RequestId, State.RequestId) || Offer->Revision != State.ProjectionRevision ||
            Offer->ProjectionVersion != State.ProjectionVersion || Offer->Round != 1 || !Exact(Offer->ModelId, WarlordA) ||
            !Exact(Offer->Label, TEXT("Pledge enemy units destroyed this battle round")))
        { return Finish(TEXT("Expected a current round-one Coterie pledge for A's Fulgrim.")); }

        if (Step == EStep::OpenA)
        {
            if (Review.Begin(State, TEXT("-1")) || Review.Begin(State, TEXT("1.5")) ||
                !Review.Begin(State, TEXT("0")) || !Review.Matches(State) || Review.GetQuantity() != 0 ||
                Requests.Posts || State.bBusy || !NoReceipt(State))
            { return Finish(TEXT("Expected a local review of zero and no review of negative or fractional amounts.")); }
            Review.Cancel();
            if (Review.Matches(State) || Review.Confirm(*Session) || State.CoteriePledge != Offer ||
                Requests.Posts || State.bBusy || !NoReceipt(State))
            { return Finish(TEXT("Cancel must leave A's pledge unanswered.")); }
        }
        else if (!HeldOffer || HeldOffer == Offer || Stale.Matches(State) || Stale.Confirm(*Session) ||
            Requests.Posts || State.bBusy || !NoReceipt(State))
        { return Finish(TEXT("A previous pledge review survived handoff or refresh.")); }
        if (!Review.Begin(State, TEXT("1")) || !Review.Matches(State) || Review.GetQuantity() != 1 ||
            Requests.Posts || State.bBusy || !NoReceipt(State))
        { return Finish(TEXT("Reviewing one enemy unit must leave the request pending.")); }

        // Keep the prior delivery alive. Handoff can reuse both a request ID and a delivery number.
        HeldOffer = Offer;
        Stale = Review;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoPledge(State) || Requests.Posts)
            { return Finish(TEXT("Refresh must retire the review without submitting it.")); }
            Review.Cancel();
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= DeliveryA)
        { return Finish(TEXT("Expected a fresh delivery of A's original pledge.")); }
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !NoPledge(State) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff() || Stale.Confirm(*Session) || Requests.Posts != 1)
        { return Finish(TEXT("Expected a single locked pledge dispatch with all review controls cleared.")); }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !NoPledge(State) || !NoReceipt(State) ||
            !State.Phase.IsEmpty() || !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 0 ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion != 0 ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff retained a player's state or sent a command.")); }
        Review.Cancel();
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            !Exact(State.RequestType, TEXT("select_primary_mission_choice")) || !NoPledge(State))
        { return Finish(TEXT("Expected a new primary mission request and no pledge controls.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one committed HTTP 200 pledge receipt matching A's refreshed view.")); }
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
                !State.Options[0].bAvailable || State.Options[0].Id.IsEmpty() ||
                !Exact(State.Options[0].Label, TEXT("Select court-b:fulgrim")) ||
                !Exact(State.FiniteOptionLabel(0), State.Options[0].Label))
            { return Finish(TEXT("Expected only B's Fulgrim as A's unanswered Punishment target.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
            !State.FiniteOptionLabel(0).IsEmpty())
        { return Finish(TEXT("B must wait without A's Punishment choice.")); }
        Test->AddInfo(TEXT("A confirmed a pledge of 1 once. Each player has 1 CP and 0 VP. Both Warlords and ")
            TEXT("objectives stayed unchanged. B waits for A's unanswered Punishment choice."));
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
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCorePledgeReview Review, Stale;
    TSharedPtr<const FLiveCorePledgeOffer> HeldOffer;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePledge494RealTest,
    "Warhammer.LiveCore.BattleRound.Pledge494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePledge494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, PledgeGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FPledge494Check(this, Id));
    return true;
}
#endif
