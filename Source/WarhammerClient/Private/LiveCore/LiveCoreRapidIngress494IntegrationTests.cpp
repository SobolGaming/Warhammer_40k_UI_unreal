#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreStratagemReview.h"

namespace LiveCoreSnap494Integration
{
// prepare_p4_rapid494.py already answered Overwatch. Only A's Rapid Ingress decline belongs here.
class FRapidIngress494Check final : public IAutomationLatentCommand
{
public:
    FRapidIngress494Check(FAutomationTestBase* InTest, FString InId)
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
        if (FPlatformTime::Seconds() - Started > 180.0)
        { return Finish(TEXT("Rapid Ingress timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected only the dedicated player's reads and one confirmed command.")); }
        if (!BoardIntact(State) || State.MovementOrder || State.Deployment || State.Melee || State.Shooting ||
            State.HeroicIntervention || State.Counteroffensive || State.Overwatch ||
            LiveCoreProtocol::ReviewableStratagem(State) || LiveCoreProtocol::ReviewableIntoTheFray(State))
        { return Finish(TEXT("Expected 13 placed models, one reserve, 4 CP and 0 VP each, with no paid action.")); }

        // Never use the other viewer's revision or request as a baseline.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB) { Before = {State.RequestId, State.ProjectionRevision}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("The request and visible revision should change only after the decline.")); }
        if (Step != EStep::ResultA && !NoReceipt(State))
        { return Finish(TEXT("Unexpected receipt before confirmation or across handoff.")); }
        if (bAfter) { return Result(State, bA); }
        if (!Exact(State.Phase, TEXT("battle / movement")) || !State.Options.IsEmpty() ||
            !Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")))
        { return Finish(TEXT("Expected an unanswered parameterized reaction at the end of Movement.")); }
        if (bA) { return ReviewOnA(State); }
        if (State.DecisionPresentation != Presentation::OtherActor || !NoReview(State) || Review.Begin(State) ||
            (State.BattleTurn && !Exact(State.PlayerHeader(), TEXT("PLAYER B   /   R2   /   TURN B   /   ACT A"))))
        { return Finish(TEXT("B must wait without A's reaction controls.")); }
        return Handoff(State, PlayerA, EStep::ReturnA);
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshedA, ResultA, ResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
    };

    static bool BoardIntact(const FLiveCoreState& State)
    {
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 4 || State.PublicPoints->CommandB != 4 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 ||
            State.Models.Num() != 13 || State.UnplacedModelCount != 1) { return false; }
        int32 ScoutsA = 0, ScoutsB = 0, Arrivals = 0;
        for (const auto& Model : State.Models)
        {
            if (!Model.Wounds || Model.Wounds->Starting != 2 || Model.Wounds->Remaining != 2) { return false; }
            if (Exact(Model.OwnerPlayerId, PlayerB) && Exact(Model.PlacedUnitId, TEXT("army-beta:scout-redeploy-unit")))
            { ++ScoutsB; }
            else if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")))
            { ++ScoutsA; }
            else if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:deep-strike-unit")))
            { ++Arrivals; }
            else { return false; }
        }
        return ScoutsA == 5 && ScoutsB == 5 && Arrivals == 3;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            !State.AcceptedActionCount && State.LastOutcomeCode.IsEmpty();
    }

    bool NoReview(const FLiveCoreState& State) const
    {
        return !State.RapidIngress && !State.CurrentDecline() && !LiveCoreProtocol::CanReviewDecline(State) &&
            !Review.Matches(State) && !Stale.Matches(State);
    }

    bool ReviewOnA(const FLiveCoreState& State)
    {
        const auto Offer = State.RapidIngress;
        if (!Exact(State.PlayerHeader(), TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A")) ||
            State.DecisionPresentation != Presentation::RapidIngress || !Offer ||
            State.CurrentDecline().Get() != Offer.Get() || !LiveCoreProtocol::CanDeclineRapidIngress(State) ||
            Offer->Binding || Offer->bDiagnostic || Offer->BaseCost != 1 ||
            !Exact(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Exact(Offer->ViewerId, PlayerA) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion)
        { return Finish(TEXT("Expected A's current Rapid Ingress offer with a free decline and 1 CP base cost.")); }
        const int32 Reads = Requests.RequestsSeen;
        const auto Local = [&]()
        {
            return Reads == Requests.RequestsSeen && !State.bBusy && !Requests.Posts && NoReceipt(State) &&
                State.RapidIngress == Offer && LiveCoreProtocol::CanDeclineRapidIngress(State);
        };
        if (Step == EStep::OpenA)
        {
            if (!Review.Begin(State) || !Review.Matches(State) || !Local())
            { return Finish(TEXT("Review must leave the offer unanswered.")); }
            Review.Cancel();
            if (Review.Matches(State) || !Local()) { return Finish(TEXT("Cancel changed the offer.")); }
        }
        else if (!Held || Held == Offer || Stale.Matches(State) || !Local())
        { return Finish(TEXT("The old review survived handoff or refresh.")); }
        if (!Review.Begin(State) || !Review.Matches(State) || Review.MatchesIntoTheFray(State) || !Local())
        { return Finish(TEXT("Expected a fresh local review of the free response.")); }

        // Hold the previous offer alive so expiry alone cannot make a stale review pass this check.
        Held = Offer;
        Stale = Review;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoReview(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a review or sent a command.")); }
            Review.Cancel();
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= DeliveryA)
        { return Finish(TEXT("Expected a fresh delivery of A's original offer.")); }
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !NoReview(State) ||
            Requests.Posts != 1 || Requests.bUnexpected || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked decline dispatch with no remaining controls.")); }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        const int32 Reads = Requests.RequestsSeen;
        if (!PrivateHandoff(*Session, State, Viewer) || !NoReview(State) || !NoReceipt(State) || State.BattleTurn ||
            !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || State.bHasSession || !State.Phase.IsEmpty() ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion ||
            State.LastHttpStatus || !State.Objectives.IsEmpty() || Requests.RequestsSeen != Reads)
        { return Finish(TEXT("Handoff retained player data or sent a request before Ready.")); }
        Review.Cancel();
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        if (!NoReview(State) || !Exact(State.Phase, TEXT("battle / shooting")) ||
            !Exact(State.RequestType, TEXT("select_shooting_unit")) ||
            !Exact(State.PlayerHeader(), bA ? TEXT("PLAYER A   /   R2   /   TURN B   /   ACT B") :
                TEXT("PLAYER B   /   R2   /   TURN B   /   ACT B")))
        { return Finish(TEXT("Expected B's Shooting choice after Rapid Ingress.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1 || State.DecisionPresentation != Presentation::OtherActor ||
                !State.Options.IsEmpty())
            { return Finish(TEXT("Expected one committed HTTP 200 decline and A waiting without B's options.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        const FString Unit = TEXT("army-beta:scout-redeploy-unit");
        const int32 Scout = State.Options.IndexOfByPredicate([&](const auto& Option) { return Exact(Option.Id, Unit); });
        const int32 End = State.Options.IndexOfByPredicate([](const auto& Option)
            { return Exact(Option.Id, TEXT("complete_shooting_phase")); });
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            Scout == INDEX_NONE || End == INDEX_NONE || !State.HasAvailableOption(Unit) ||
            !State.HasAvailableOption(State.Options[End].Id) || !State.Options[Scout].SkippedShootingUnitIds.IsEmpty() ||
            Warhammer::LiveCore::FocusMembers(State, Scout).Num() != 5 ||
            !Warhammer::LiveCore::FocusMembers(State, End).IsEmpty() ||
            State.Options[End].SkippedShootingUnitIds.Num() != 1 || !Exact(State.Options[End].SkippedShootingUnitIds[0], Unit))
        { return Finish(TEXT("Expected B's five Scouts and End Shooting as the only unanswered choices.")); }
        Test->AddInfo(TEXT("A declined Rapid Ingress once. 13 models remain placed, 4 CP and 0 VP each. B's Shooting is unanswered."));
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
    FLiveCoreStratagemReview Review, Stale;
    TSharedPtr<const FLiveCoreRapidIngressOffer> Held;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidIngress494RealTest,
    "Warhammer.LiveCore.Movement.RapidIngress494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRapidIngress494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    // This fixture uses the standard Unreal game ID, unlike the prefixed Snap fixtures.
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RAPID494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-unreal-live-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        Id.Len() != Prefix.Len() + 32 || !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { AddError(TEXT("Select Core 49.4.0 and prepare a fresh Rapid Ingress game on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FRapidIngress494Check(this, Id));
    return true;
}
#endif
