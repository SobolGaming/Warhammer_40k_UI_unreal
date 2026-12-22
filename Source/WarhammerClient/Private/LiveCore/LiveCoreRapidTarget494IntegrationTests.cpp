#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "Misc/Parse.h"

namespace LiveCoreSnap494Integration
{
// prepare_p4_rapid494.py --prepare stops after decision 38. Only A's paid target belongs here.
class FRapidTarget494Check final : public IAutomationLatentCommand
{
public:
    FRapidTarget494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(Endpoint, Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 180.0)
        { return Finish(TEXT("Rapid Ingress timed out. Discard the game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bPaid = ExpectedAfterPost > 0;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.RequestsSeen != ExpectedRequests ||
            Requests.Posts != (bPaid ? 1 : 0) || Requests.ProjectionsAfterPost != ExpectedAfterPost)
        { return Finish(TEXT("Expected only player reads and one POST on target confirmation.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() ||
            State.bCanReconcile || State.bDisplayDeclineSnapshot || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.Endpoint, Endpoint) ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            State.RequestId.IsEmpty() || !Exact(State.Phase, TEXT("battle / movement")) ||
            !Exact(State.RequestType, bPaid ? TEXT("submit_placement_proposal") : TEXT("submit_stratagem_target_proposal")))
        { return Finish(TEXT("Expected A's reaction followed by a separate placement during B's Movement.")); }
        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A") :
            TEXT("PLAYER B   /   R2   /   TURN B   /   ACT A");
        if (!Exact(State.PlayerHeader(), Header) || !State.Options.IsEmpty() || State.Deployment.IsSet() != (bPaid && bA) ||
            State.MovementOrder || State.Melee || State.Shooting || State.HeroicIntervention || State.InsaneBravery ||
            State.Counteroffensive || State.Overwatch || LiveCoreProtocol::ReviewableStratagem(State) ||
            LiveCoreProtocol::ReviewableIntoTheFray(State))
        { return Finish(TEXT("Only A's paid placement may have an editor.")); }

        // A and B have independent request aliases, event counters and board baselines.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Models}; }
        if (bPaid ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("The viewer's request and revision should change only after confirmation.")); }
        if (!BoardMatches(State, Before, bPaid))
        { return Finish(TEXT("Expected 13 unchanged models, one reserve, zero VP and only A's 1 CP spend.")); }
        if (Step != EStep::ResultA && Step != EStep::RecheckA && !NoReceipt(State))
        { return Finish(TEXT("Unexpected command receipt before payment or across handoff.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.RapidPlacement || !NoReview(State))
            { return Finish(TEXT("B must wait without A's controls, placement or receipt.")); }
            return Handoff(State, PlayerA, bPaid ? EStep::FinalA : EStep::ReturnA);
        }
        return bPaid ? PlacementOnA(State) : ReviewOnA(State);
    }

private:
    static constexpr TCHAR Endpoint[] = TEXT("http://127.0.0.1:19159");
    static constexpr TCHAR Vehicle[] = TEXT("army-alpha:strategic-reserve-unit");
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, ResultA, RecheckA, ResultB, FinalA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
    };

    static bool BoardMatches(const FLiveCoreState& State, const FBefore& Before, bool bPaid)
    {
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != (bPaid ? 3 : 4) || State.PublicPoints->CommandB != 4 ||
            State.PublicPoints->VictoryA || State.PublicPoints->VictoryB ||
            State.Models.Num() != 13 || State.UnplacedModelCount != 1) { return false; }
        int32 ScoutsA = 0, ScoutsB = 0, DeepStrike = 0;
        TSet<FString> Seen;
        for (const auto& Model : State.Models)
        {
            if (Model.Id.IsEmpty() || Seen.Contains(Model.Id) || !Model.Wounds ||
                Model.Wounds->Starting != 2 || Model.Wounds->Remaining != 2) { return false; }
            Seen.Add(Model.Id);
            const auto* Prior = Before.Models.FindByPredicate([&](const FLiveCoreModel& Row) { return Exact(Row.Id, Model.Id); });
            if (!Prior || !Exact(Prior->OwnerPlayerId, Model.OwnerPlayerId) || !Exact(Prior->PlacedUnitId, Model.PlacedUnitId) ||
                Prior->PositionInches != Model.PositionInches || Prior->FacingDegrees != Model.FacingDegrees) { return false; }
            if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")))
            { ++ScoutsA; }
            else if (Exact(Model.OwnerPlayerId, PlayerB) && Exact(Model.PlacedUnitId, TEXT("army-beta:scout-redeploy-unit")))
            { ++ScoutsB; }
            else if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:deep-strike-unit")))
            { ++DeepStrike; }
            else { return false; }
        }
        return ScoutsA == 5 && ScoutsB == 5 && DeepStrike == 3;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            !State.AcceptedActionCount && State.LastOutcomeCode.IsEmpty();
    }

    bool NoReview(const FLiveCoreState& State) const
    {
        FLiveCoreStratagemReview Fresh;
        return !State.RapidIngress && !State.CurrentDecline() && !LiveCoreProtocol::CanReviewDecline(State) &&
            !LiveCoreProtocol::ReviewableRapidIngress(State) && !Review.Matches(State) &&
            !Fresh.BeginRapidIngress(State) && !Fresh.Begin(State);
    }

    bool ReviewOnA(const FLiveCoreState& State)
    {
        const auto Offer = State.RapidIngress;
        const auto* Target = LiveCoreProtocol::ReviewableRapidIngress(State);
        if (State.DecisionPresentation != Presentation::RapidIngress || State.RapidPlacement || !Offer ||
            !Offer->Reserve || !Target || Target->Cost != 1 || !Exact(Target->UnitId, Vehicle) ||
            !LiveCoreProtocol::CanDeclineRapidIngress(State) || State.CurrentDecline().Get() != Offer.Get() ||
            Offer->Binding || Offer->bDiagnostic || Offer->BaseCost != 1 || !Exact(Offer->SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || !Exact(Offer->ViewerId, PlayerA) ||
            !Exact(Offer->RequestId, State.RequestId) || Offer->Revision != State.ProjectionRevision ||
            Offer->ProjectionVersion != State.ProjectionVersion)
        { return Finish(TEXT("Expected A's reserve vehicle at 1 CP and an independent free decline.")); }
        const auto Local = [&]()
        {
            return Requests.RequestsSeen == ExpectedRequests && !Requests.Posts && !State.bBusy && NoReceipt(State) &&
                State.RapidIngress == Offer && LiveCoreProtocol::ReviewableRapidIngress(State) == Target &&
                LiveCoreProtocol::CanDeclineRapidIngress(State);
        };
        if (Step == EStep::OpenA)
        {
            if (!Review.Begin(State) || !Review.Matches(State) || Review.MatchesRapidIngress(State) ||
                Review.BeginRapidIngress(State) || !Local())
            { return Finish(TEXT("Free review must stay local and separate from the paid response.")); }
            Review.Cancel();
            if (Review.Matches(State) || !Local() || !Review.BeginRapidIngress(State) ||
                !Review.MatchesRapidIngress(State) || Review.Begin(State) || !Local())
            { return Finish(TEXT("Expected a local review of just the paid target.")); }
            Review.Cancel();
            if (Review.Matches(State) || !Local()) { return Finish(TEXT("Cancel changed the paid offer.")); }
        }
        else
        {
            // Retain the old offer so expiry alone cannot hide a stale confirmation.
            if (!Held || Held == Offer || Review.Matches(State) || !Local() ||
                (Step == EStep::RefreshedA && State.ProjectionVersion <= Held->ProjectionVersion))
            { return Finish(TEXT("The old paid review survived refresh or handoff.")); }
            Review.Cancel();
        }
        if (!Review.BeginRapidIngress(State) || !Review.MatchesRapidIngress(State) || !Review.Matches(State) ||
            Review.MatchesIntoTheFray(State) || !Local())
        { return Finish(TEXT("Expected a new review of the current 1 CP target.")); }
        Held = Offer;
        if (Step == EStep::OpenA) { return RefreshA(State, EStep::RefreshedA); }
        if (Step == EStep::RefreshedA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step != EStep::ReturnA) { return Finish(TEXT("Unexpected target confirmation step.")); }
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !NoReview(State) ||
            State.RapidPlacement || State.Deployment || Requests.Posts != 1 || Requests.bUnexpected ||
            Requests.RequestsSeen != ExpectedRequests + 1 || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected a single locked target dispatch with no remaining controls.")); }
        ExpectedRequests += 2; // One POST and the receipt-bound projection GET.
        ExpectedAfterPost = 1;
        return false;
    }

    bool RefreshA(const FLiveCoreState& State, EStep Next)
    {
        Step = Next;
        ++ExpectedRequests;
        if (ExpectedAfterPost) { ++ExpectedAfterPost; }
        Session->Refresh();
        if (!State.bBusy || !ClearedOffer(State) || !NoReview(State) || State.RapidPlacement || State.Deployment ||
            Requests.RequestsSeen != ExpectedRequests || Requests.Posts != (ExpectedAfterPost ? 1 : 0))
        { return Finish(TEXT("Refresh retained controls or issued a command.")); }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Viewer) || !NoReview(State) || !NoReceipt(State) || State.BattleTurn ||
            State.RapidPlacement || State.Deployment || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) ||
            State.bHasSession || !State.Phase.IsEmpty() || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion || State.LastHttpStatus ||
            !State.Objectives.IsEmpty() || !State.TacticalCards.IsEmpty() || Requests.RequestsSeen != ExpectedRequests)
        { return Finish(TEXT("Handoff retained player data or made a request before Ready.")); }
        Step = Next;
        ExpectedRequests += 2; // Metadata and projection for the new viewer.
        if (ExpectedAfterPost) { ++ExpectedAfterPost; }
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool PlacementOnA(const FLiveCoreState& State)
    {
        // The session publishes this opaque checkpoint only after matching the paid request, window,
        // unit, model and receipt to the placement. The --paid verifier checks both histories independently.
        if (State.DecisionPresentation != Presentation::Deployment || !State.RapidPlacement || !State.Deployment ||
            State.Deployment->RapidPlacement != State.RapidPlacement || !State.Deployment->HasPlacementContext() ||
            !State.Deployment->IsStrategicReserves() || State.Deployment->ArrivalMethods ||
            !Exact(State.Deployment->UnitId, Vehicle) || State.Deployment->Members.Num() != 1 ||
            !Exact(State.Deployment->RequestId, State.RequestId) || State.Deployment->Revision != State.ProjectionRevision ||
            !NoReview(State) || Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision)
        { return Finish(TEXT("Expected A's single mandatory Rapid Ingress placement to remain unanswered.")); }
        if (Step != EStep::FinalA && (!State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
            State.AcceptedActionCount != 1))
        { return Finish(TEXT("Expected one committed HTTP 200 target and no placement command.")); }
        if (Step == EStep::ResultA)
        {
            if (!Held || State.ProjectionVersion <= Held->ProjectionVersion || !Exact(Held->RequestId, BeforeA.Request))
            { return Finish(TEXT("Expected the placement to follow the reviewed target.")); }
            Held.Reset();
            PlacementRequest = State.RequestId;
            PlacementDelivery = State.ProjectionVersion;
            return RefreshA(State, EStep::RecheckA);
        }
        if (!Exact(State.RequestId, PlacementRequest))
        { return Finish(TEXT("A's unanswered placement changed on refresh or handoff.")); }
        if (Step == EStep::RecheckA)
        {
            if (State.ProjectionVersion <= PlacementDelivery)
            { return Finish(TEXT("Expected a fresh delivery of A's unanswered placement.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (Step != EStep::FinalA) { return Finish(TEXT("Unexpected placement check.")); }
        Test->AddInfo(TEXT("RapidTarget494 PASS paid=1 http=200 cp_a=3 cp_b=4 placed=13 reserve=1 waiting_b=1 placement_a=unanswered"));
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
    int32 ExpectedRequests = 2; // A's opening metadata and projection.
    int32 ExpectedAfterPost = 0;
    FBefore BeforeA, BeforeB;
    FLiveCoreStratagemReview Review;
    TSharedPtr<const FLiveCoreRapidIngressOffer> Held;
    FString PlacementRequest;
    uint64 PlacementDelivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidTarget494RealTest,
    "Warhammer.LiveCore.Movement.RapidTarget494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRapidTarget494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RAPID494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-unreal-live-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        FParse::Param(FCommandLine::Get(), TEXT("DelayedSpectator")) ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4TURN494_DISPOSABLE_SESSION")).IsEmpty() ||
        Id.Len() != Prefix.Len() + 32 || !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { AddError(TEXT("Select Core 49.4.0 player mode and prepare one fresh Rapid Ingress game on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FRapidTarget494Check(this, Id));
    return true;
}
#endif
