#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The fixture has already submitted B's Daemonic Speed. Only A's paid response is sent here.
class FUnshake494Check final : public IAutomationLatentCommand
{
public:
    FUnshake494Check(FAutomationTestBase* InTest, FString InEndpoint, FString InId)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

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
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Unshakeable Opponents timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return Finish(TEXT("Expected player reads, one confirmed command and one subsequent projection per viewer.")); }

        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A") :
            TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A");
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.PlayerHeader(), Header) || !Exact(State.Phase, bAfter ? TEXT("battle / movement") : TEXT("battle / command")) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_movement_unit") : TEXT("use_stratagem")) ||
            State.CoteriePledge || State.Punishment || State.AbilityModes || State.CurrentDecline() || State.Blessings ||
            State.Deployment || State.Melee || State.Shooting || State.TacticalDraw || State.NewOrders || State.MissionReplacement)
        { return Finish(TEXT("Expected A's Command stratagem followed by A's Movement selection in round one.")); }

        // Each viewer has independent request aliases, revisions and objective snapshots.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Objectives}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("The request and viewer revision should change only after confirmation.")); }
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != (bAfter ? 1 : 2) || State.PublicPoints->CommandB != 2 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 || !CheckBoard(State, Before))
        { return Finish(TEXT("Expected untouched Warlords, objectives and 0 VP with only A spending 1 of 2 CP.")); }
        if (Step != EStep::ResultA && !NoReceipt(State))
        { return Finish(TEXT("Unexpected command receipt before confirmation or across handoff.")); }

        if (!bA)
        {
            FLiveCoreUnshakeableReview Waiting;
            if (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State) || !HeldOffer ||
                Waiting.Begin(State, HeldOffer->UseId) || Waiting.Begin(State, HeldOffer->DeclineId))
            { return Finish(TEXT("B must wait without A's controls or a usable review.")); }
            if (Step == EStep::WaitB) { return Handoff(State, PlayerA, EStep::ReturnA); }
            Test->AddInfo(TEXT("A spent 1 CP once on Unshakeable Opponents for A's Fulgrim. B kept 2 CP. ")
                TEXT("Both Warlords still have 16 wounds. A's Movement unit choice remains unanswered."));
            return Finish(nullptr);
        }
        if (Step == EStep::ResultA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= SubmittedVersion || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one committed HTTP 200 receipt matching A's refreshed view.")); }
            if (!CheckMovement(State))
            { return Finish(TEXT("Only A's Fulgrim should be offered for Movement, with no surviving review.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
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

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before)
    {
        if (Before.Objectives.IsEmpty() || State.Objectives.Num() != Before.Objectives.Num()) { return false; }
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
            HasWarlord(PlayerA, TEXT("court-a:fulgrim"), TEXT("court-a:fulgrim:000004077:fulgrim-epic-hero:001"),
                FVector(4, 55.5, 0), 0) &&
            HasWarlord(PlayerB, TEXT("court-b:fulgrim"), TEXT("court-b:fulgrim:000004077:fulgrim-epic-hero:001"),
                FVector(40, 4.5, 0), 180);
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    bool NoControls(const FLiveCoreState& State) const
    {
        return !State.Unshakeable && !State.CurrentUnshakeable() && !Review.IsCurrent(State) &&
            State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty() && State.FiniteOptionLabel(1).IsEmpty();
    }

    bool CheckMovement(const FLiveCoreState& State) const
    {
        if (State.Unshakeable || State.CurrentUnshakeable() || Review.IsCurrent(State) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.HasAvailableOption(State.Options[0].Id) || !Exact(State.Options[0].Id, TEXT("court-a:fulgrim")) ||
            !Exact(State.Options[0].Label, TEXT("Fulgrim")) || !Exact(State.FiniteOptionLabel(0), TEXT("Fulgrim")))
        { return false; }
        const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
        return Members.Num() == 1 && State.Models.IsValidIndex(Members[0]) &&
            Exact(State.Models[Members[0]].PlacedUnitId, State.Options[0].Id) &&
            Warhammer::LiveCore::FocusForModel(State, Members[0]) == 0;
    }

    bool ReviewOnA(const FLiveCoreState& State)
    {
        if (!FLiveCoreSnap494TestAccess::UnshakeableOffer(*Session))
        { return Finish(TEXT("Expected a free decline and a 1 CP review targeting A's Fulgrim.")); }
        const auto Offer = State.Unshakeable;
        const int32 RequestsBeforeReview = Requests.RequestsSeen;
        const auto StillLocal = [&]()
        {
            return !State.bBusy && NoReceipt(State) && !Requests.Posts && Requests.RequestsSeen == RequestsBeforeReview &&
                State.Unshakeable == Offer && FLiveCoreSnap494TestAccess::UnshakeableOffer(*Session);
        };
        if (Step == EStep::OpenA)
        {
            for (const auto& Option : State.Options)
            {
                if (!Review.Begin(State, Option.Id) || !Review.IsCurrent(State) || !StillLocal())
                { return Finish(TEXT("Review of either response must be local.")); }
                Review.Cancel();
                if (Review.IsCurrent(State) || Review.Confirm(*Session) || !StillLocal())
                { return Finish(TEXT("Cancel must leave both issued responses unanswered.")); }
            }
        }
        else
        {
            if (!HeldOffer || HeldOffer == Offer || Review.IsCurrent(State) || Review.Confirm(*Session) || !StillLocal())
            { return Finish(TEXT("A previous paid review survived handoff or refresh.")); }
            Review.Cancel();
        }
        if (!Review.Begin(State, Offer->UseId) || !Review.IsCurrent(State) || !StillLocal())
        { return Finish(TEXT("A could not review the current paid option without submitting.")); }

        // Hold the old review and offer across reads. A handoff can reuse a delivery number.
        HeldOffer = Offer;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            BeforeRefresh = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a review or sent a command.")); }
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= BeforeRefresh)
        { return Finish(TEXT("Expected a fresh delivery of A's original request.")); }

        // Compare the pending envelope to the option issued on this delivery, before the GET replaces it.
        const FString Issued = Offer->UseId;
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !NoControls(State) ||
            Requests.Posts != 1 || Requests.bUnexpected || Session->CanRefresh() || Session->CanBeginPlayerHandoff() ||
            !FLiveCoreSnap494TestAccess::PendingUnshakeable(*Session, Id, BeforeA.Revision, BeforeA.Request, Issued))
        { return Finish(TEXT("Expected one locked finite submission of A's reviewed option.")); }
        return false;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        const int32 Before = Requests.RequestsSeen;
        if (!PrivateHandoff(*Session, State, Viewer) || !NoControls(State) || !NoReceipt(State) ||
            State.BattleTurn || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || State.bHasSession ||
            !State.Phase.IsEmpty() || !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 0 ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion != 0 ||
            Requests.RequestsSeen != Before)
        { return Finish(TEXT("Handoff retained player data or made a request before Ready.")); }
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
    FString Endpoint, Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCoreUnshakeableReview Review;
    TSharedPtr<const FLiveCoreUnshakeable> HeldOffer;
    uint64 BeforeRefresh = 0, SubmittedVersion = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreUnshake494RealTest,
    "Warhammer.LiveCore.Command.Unshake494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreUnshake494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, UnshakeGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FUnshake494Check(this, TEXT("http://127.0.0.1:19159"), Id));
    return true;
}
#endif
