#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/Parse.h"

// Check the retained command before the HTTP callback clears it. The session's
// receipt checks require the same command ID, operation, viewer and game.
bool FLiveCoreSnap494TestAccess::PendingPaidBravery(const FLiveCoreSession& Client, const FLiveCoreState& Reviewed)
{
    using LiveCoreSnap494Integration::Exact;
    using LiveCoreSnap494Integration::PlayerB;
    namespace Wire = Warhammer::Migration::E01;
    const auto& Pending = Client.PendingCommand;
    if (!Pending || !Pending->bInsaneBraveryUse || Pending->bInsaneBraveryDecline || Pending->bStratagemDecline ||
        Pending->Credential != FLiveCoreSession::ECredential::Player || !Exact(Pending->ViewerPlayerId, PlayerB) ||
        !Exact(Pending->Operation, TEXT("submit_parameterized_decision")) || Pending->Id.IsEmpty() ||
        Pending->ExpectedRevision != Reviewed.ProjectionRevision || !Reviewed.InsaneBravery ||
        !Exact(Pending->Body, LiveCoreProtocol::MakeInsaneBravery(Reviewed, *Reviewed.InsaneBravery, Pending->Id)))
    { return false; }

    Wire::FCommandEnvelope Sent;
    Wire::FReadError Error;
    return Wire::ReadCommandEnvelope(Pending->Body, Sent, Error, Wire::EWireProfile::Contract49) &&
        Exact(Sent.CommandId, Pending->Id) && Exact(Sent.SessionId, Reviewed.SessionId) &&
        Sent.ExpectedSessionRevision == Pending->ExpectedRevision && Sent.RequestId &&
        Exact(*Sent.RequestId, Reviewed.RequestId) && Sent.ResultId && Exact(*Sent.ResultId, Pending->Id + TEXT("-result")) &&
        Exact(Sent.SubmissionKind, TEXT("parameterized_payload"));
}

namespace LiveCoreSnap494Integration
{
// Each run starts at a separate unanswered offer from prepare_p5_bravery494.py.
enum class EBravery494Action { Decline, Spend };
class FInsaneBravery494Check final : public IAutomationLatentCommand
{
public:
    FInsaneBravery494Check(FAutomationTestBase* InTest, FString InId, EBravery494Action Action)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bPaid(Action == EBravery494Action::Spend) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(Endpoint, Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 180.0)
        { return Finish(TEXT("Insane Bravery timed out. Retire this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.RequestsSeen != ExpectedRequests ||
            Requests.Posts != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0))
        { return Finish(TEXT("Expected player reads and exactly one POST after confirmation.")); }

        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B") :
            TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B");
        if (!Warhammer::LiveCore::CanInspect(State) || !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() ||
            State.bCanReconcile || State.bDisplayDeclineSnapshot || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.Endpoint, Endpoint) ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            State.RequestId.IsEmpty() || !Exact(State.PlayerHeader(), Header) ||
            !Exact(State.Phase, bAfter ? TEXT("battle / movement") : TEXT("battle / command")) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_movement_unit") : TEXT("submit_stratagem_target_proposal")))
        { return Finish(TEXT("Expected B's Command proposal followed by B's first Movement decision.")); }
        if (!BoardMatches(State, bPaid && bAfter ? 1 : 2) || State.Deployment || State.Melee || State.Shooting || State.MovementOrder ||
            State.Overwatch || State.Counteroffensive || State.HeroicIntervention || State.RapidIngress ||
            LiveCoreProtocol::ReviewableStratagem(State) || LiveCoreProtocol::ReviewableIntoTheFray(State))
        { return Finish(TEXT("Expected the original vehicle, wounded Leader, zero VP and the exact public CP balances.")); }

        // A and B have separate request aliases and visible event counters.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenB || Step == EStep::WaitA) { Before = {State.RequestId, State.ProjectionRevision}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("The viewer's request and revision should change only after confirmation.")); }
        if (Step != EStep::ResultB && !NoReceipt(State))
        { return Finish(TEXT("Unexpected command receipt before confirmation or across handoff.")); }

        if (bA)
        {
            FLiveCoreStratagemReview Waiting;
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                !NoReview(State) || Waiting.Begin(State) || Waiting.BeginInsaneBravery(State) || Waiting.BeginIntoTheFray(State))
            { return Finish(TEXT("A must wait without B's controls.")); }
            if (!bAfter) { return Handoff(State, PlayerB, EStep::ReturnB); }
            Test->AddInfo(bPaid
                ? TEXT("BraveryPaid494 PASS paid=1 http=200 cp_a=2 cp_b=1 leader=2/5 movement_b=unanswered")
                : TEXT("Bravery494 PASS declined=1 http=200 cp_a=2 cp_b=2 leader=2/5 movement_b=unanswered"));
            return Finish(nullptr);
        }
        if (!bAfter) { return ReviewOnB(State); }
        if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
            State.ProjectionVersion <= SubmittedVersion || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
            !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
            State.AcceptedActionCount != 1)
        { return Finish(TEXT("Expected a single committed HTTP 200 command matching B's new view.")); }
        if (!NoReview(State) || !LeaderMovement(State))
        { return Finish(TEXT("B's Leader must be the sole unanswered Movement option.")); }
        return Handoff(State, PlayerA, EStep::ResultA);
    }

private:
    static constexpr TCHAR Endpoint[] = TEXT("http://127.0.0.1:19159");
    static constexpr TCHAR LeaderUnit[] = TEXT("army-beta:leader-unit");
    static constexpr TCHAR LeaderModel[] = TEXT("army-beta:leader-unit:core-character-leader:001");
    static constexpr TCHAR LeaderName[] = TEXT("CORE Character Leader");

    enum class EStep { OpenB, RefreshedB, WaitA, ReturnB, ResultB, ResultA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
    };

    static bool BoardMatches(const FLiveCoreState& State, int32 ExpectedCommandB)
    {
        const auto& Points = State.PublicPoints;
        if (!Points || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            !Exact(Points->SessionId, State.SessionId) || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != 2 || Points->CommandB != ExpectedCommandB || Points->VictoryA != 0 || Points->VictoryB != 0 ||
            State.Models.Num() != 2 || State.UnplacedModelCount) { return false; }
        const auto Has = [&](const TCHAR* Owner, const TCHAR* Unit, const TCHAR* Model,
            const FVector& Position, double Facing, int32 Remaining, int32 Starting)
        {
            return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                    Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing &&
                    Item.Wounds && Item.Wounds->Starting == Starting && Item.Wounds->Remaining == Remaining;
            });
        };
        return Has(PlayerA, TEXT("army-alpha:cannon-unit"), TEXT("army-alpha:cannon-unit:core-vehicle-monster:001"),
                FVector(2.5, 45, 0), 0, 12, 12) &&
            Has(PlayerB, LeaderUnit, LeaderModel, FVector(1, 17, 0), 180, 2, 5);
    }

    static bool LeaderMovement(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !Exact(State.Options[0].Id, LeaderUnit) || !State.HasAvailableOption(State.Options[0].Id) ||
            !Exact(State.FiniteOptionLabel(0), LeaderName)) { return false; }
        const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
        return Members.Num() == 1 && State.Models.IsValidIndex(Members[0]) &&
            Exact(State.Models[Members[0]].Id, LeaderModel) && Warhammer::LiveCore::FocusForModel(State, Members[0]) == 0;
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    bool NoReview(const FLiveCoreState& State) const
    {
        return !State.InsaneBravery && !State.CurrentDecline() && !State.RequiresDeclineReview() &&
            !LiveCoreProtocol::CanReviewDecline(State) && !LiveCoreProtocol::ReviewableInsaneBravery(State) &&
            !Review.Matches(State) && !Review.MatchesInsaneBravery(State);
    }

    bool ReviewOnB(const FLiveCoreState& State)
    {
        const auto Offer = State.InsaneBravery;
        if (!Offer || State.DecisionPresentation != Presentation::InsaneBravery || !State.RequiresDeclineReview() ||
            State.CurrentDecline().Get() != Offer.Get() || !LiveCoreProtocol::CanDeclineInsaneBravery(State) ||
            Offer->bDiagnostic || Offer->Binding || Offer->BaseCost != 1 || !State.Options.IsEmpty() ||
            !Exact(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Exact(Offer->ViewerId, PlayerB) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            !Exact(Offer->UnitId, LeaderUnit) || !Exact(Offer->ModelId, LeaderModel) ||
            !Exact(Offer->UnitName, LeaderName) || Offer->Wounds.Remaining != 2 || Offer->Wounds.Starting != 5)
        { return Finish(TEXT("Expected B's free Insane Bravery response with 1 CP base cost and the 2/5 Leader.")); }
        const auto* Target = LiveCoreProtocol::ReviewableInsaneBravery(State);
        if (bPaid && (!Offer->AutoPass || !Target || Target->Cost != 1 || !Exact(Target->UnitId, LeaderUnit)))
        { return Finish(TEXT("Expected the paid 1 CP response for B's Leader alongside the free decline.")); }
        const auto Local = [&]()
        {
            return Requests.RequestsSeen == ExpectedRequests && !Requests.Posts && !State.bBusy && NoReceipt(State) &&
                State.InsaneBravery == Offer && LiveCoreProtocol::CanDeclineInsaneBravery(State) &&
                LiveCoreProtocol::ReviewableInsaneBravery(State) == Target;
        };
        if (Step == EStep::OpenB)
        {
            if (Review.BeginIntoTheFray(State) || !Review.Begin(State) || !Review.Matches(State) ||
                Review.MatchesInsaneBravery(State) || Review.BeginInsaneBravery(State) || !Local())
            { return Finish(TEXT("The free review must stay local and cannot change to a paid review.")); }
            Review.Cancel();
            if (Review.Matches(State) || !Local()) { return Finish(TEXT("Cancel changed the pending offer.")); }
            if (bPaid)
            {
                if (!Review.BeginInsaneBravery(State) || !Review.MatchesInsaneBravery(State) ||
                    Review.Begin(State) || Review.BeginInsaneBravery(State) || !Local())
                { return Finish(TEXT("Expected a separate local review of B's paid response.")); }
                Review.Cancel();
                if (Review.Matches(State) || Review.MatchesInsaneBravery(State) || !Local())
                { return Finish(TEXT("Cancel changed B's paid offer or sent a request.")); }
            }
        }
        else
        {
            // Keep the old offer alive to test the review's delivery binding even across a reset delivery counter.
            if (!Held || Held == Offer || Review.Matches(State) || Review.MatchesInsaneBravery(State) || !Local())
            { return Finish(TEXT("A previous review survived refresh or handoff.")); }
            Review.Cancel();
        }
        const bool bBegan = bPaid ? Review.BeginInsaneBravery(State) : Review.Begin(State);
        if (!bBegan || !Review.Matches(State) || Review.MatchesInsaneBravery(State) != bPaid ||
            Review.MatchesIntoTheFray(State) || Review.MatchesRapidIngress(State) || !Local())
        { return Finish(TEXT("Expected a fresh local review without a command.")); }
        Held = Offer;
        if (Step == EStep::OpenB)
        {
            BeforeRefresh = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            ++ExpectedRequests;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoReview(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a review or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= BeforeRefresh)
            { return Finish(TEXT("Expected a new delivery of B's original request.")); }
            return Handoff(State, PlayerA, EStep::WaitA);
        }
        if (Step != EStep::ReturnB) { return Finish(TEXT("Unexpected confirmation step.")); }
        // Confirm invalidates the offer synchronously. Keep the original only for this dispatch check.
        const FLiveCoreState Reviewed = State;
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::ResultB;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !NoReview(State) ||
            Requests.Posts != 1 || Requests.RequestsSeen != ExpectedRequests + 1 || Requests.bUnexpected ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff() || !NoReceipt(State))
        { return Finish(TEXT("Expected one locked dispatch without remaining controls.")); }
        if (bPaid && !FLiveCoreSnap494TestAccess::PendingPaidBravery(*Session, Reviewed))
        { return Finish(TEXT("The retained player command does not match the reviewed paid Insane Bravery request.")); }
        Held.Reset();
        ExpectedRequests += 2; // One POST and B's receipt-bound projection GET.
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Viewer) || !NoReview(State) || !NoReceipt(State) || State.BattleTurn ||
            !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || State.bHasSession || !State.Phase.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion ||
            !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() || Requests.RequestsSeen != ExpectedRequests)
        { return Finish(TEXT("Handoff retained player data or made a request before Ready.")); }
        Step = Next;
        ExpectedRequests += 2; // The next player's metadata and projection.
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
    const bool bPaid;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    int32 ExpectedRequests = 2; // Open B's metadata and projection.
    EStep Step = EStep::OpenB;
    FBefore BeforeA, BeforeB;
    FLiveCoreStratagemReview Review;
    TSharedPtr<const FLiveCoreInsaneBraveryOffer> Held;
    uint64 BeforeRefresh = 0, SubmittedVersion = 0;
};

static bool ReadBravery494Game(FAutomationTestBase& Test, EBravery494Action Action, FString& Id)
{
    const FString DeclineId = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5BRAVERY494_DISPOSABLE_SESSION"));
    const FString PaidId = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5BRAVERYPAID494_DISPOSABLE_SESSION"));
    Id = Action == EBravery494Action::Spend ? PaidId : DeclineId;
    const FString Prefix = TEXT("session-p5bravery494-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        FParse::Param(FCommandLine::Get(), TEXT("DelayedSpectator")) || Exact(DeclineId, PaidId) ||
        Id.Len() != Prefix.Len() + 32 || !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { Test.AddError(TEXT("Use Core 49.4.0 player mode and separate disposable Insane Bravery games on port 19159.")); return false; }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBravery494RealTest,
    "Warhammer.LiveCore.Command.Bravery494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBravery494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadBravery494Game(*this, EBravery494Action::Decline, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FInsaneBravery494Check(this, Id, EBravery494Action::Decline));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBraveryPaid494RealTest,
    "Warhammer.LiveCore.Command.BraveryPaid494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBraveryPaid494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadBravery494Game(*this, EBravery494Action::Spend, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FInsaneBravery494Check(this, Id, EBravery494Action::Spend));
    return true;
}
#endif
