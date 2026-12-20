#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The preparation stops at A's first Command draw. Core chooses the cards and
// may automatically shuffle one before publishing the next decision.
class FTacticalDrawCheck final : public IAutomationLatentCommand
{
public:
    FTacticalDrawCheck(FAutomationTestBase* InTest, FString InId)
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
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Tactical draw timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }

        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the same Command game, 1 CP and 0 VP each, and only the intended submission.")); }
        if (bAfter)
        {
            if (!NextDecision(State, bA))
            { return Finish(TEXT("Expected a new decision or a hidden placeholder, without the old draw controls.")); }
            if (bA)
            {
                if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision <= RevisionA ||
                    Requests.ReceiptRevision != State.ProjectionRevision ||
                    State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                    !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
                { return Finish(TEXT("Expected one accepted, committed HTTP 200 draw and a matching fresh A projection.")); }
                const auto& Cards = State.TacticalCards;
                if (Cards.Num() != 2 || Cards[0].TrimStartAndEnd().IsEmpty() || Cards[1].TrimStartAndEnd().IsEmpty() ||
                    Cards[0].Equals(Cards[1], ESearchCase::IgnoreCase))
                { return Finish(TEXT("Expected two distinct active Tactical mission titles for A.")); }
                bNextActorIsA = OwnDecision(State);
                return Handoff(State, PlayerB, EStep::ResultB);
            }
            if (bNextActorIsA == OwnDecision(State))
            { return Finish(TEXT("Exactly one player should own the unanswered decision.")); }
            Test->AddInfo(TEXT("A drew two Tactical missions once."));
            return Finish(nullptr);
        }

        if (!Exact(State.RequestType, DrawType) || State.RequestId.IsEmpty() || !State.TacticalCards.IsEmpty())
        { return Finish(TEXT("Expected the first draw with no active Tactical cards.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.TacticalDraw || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's draw controls.")); }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        const auto& Draw = State.TacticalDraw;
        if (!Draw || Draw->Count != 2 || !Exact(Draw->RequestId, State.RequestId) ||
            Draw->Revision != State.ProjectionRevision || !FLiveCoreSnap494TestAccess::SameGame(*Session, Draw->GameId) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bAvailable || !Exact(State.Options[0].Id, TEXT("draw")) ||
            !Exact(State.FiniteOptionLabel(0), TEXT("Draw 2 Tactical missions")))
        { return Finish(TEXT("Expected A's single bound option to draw two Tactical missions.")); }
        if (Step == EStep::OpenA)
        {
            Game = Draw->GameId;
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || State.TacticalDraw || !State.TacticalCards.IsEmpty() || Requests.Posts)
            { return Finish(TEXT("Refresh retained the draw or sent a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA)
        { return Finish(TEXT("Refresh or handoff changed A's original draw request or revision.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        // Dispatch invalidates the current options. Copy the freshly issued ID first.
        const FString Selected = State.Options[0].Id;
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Selected);
        if (Requests.Posts != 1 || !State.bBusy || !ClearedOffer(State) || State.TacticalDraw ||
            !State.TacticalCards.IsEmpty() || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with the old draw cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA, ResultA, ResultB };
    static constexpr TCHAR DrawType[] = TEXT("draw_tactical_secondary_missions");

    bool Current(const FLiveCoreState& State, bool bA, bool bAfter) const
    {
        const auto& Points = State.PublicPoints;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            (Step != EStep::OpenA && !FLiveCoreSnap494TestAccess::SameGame(*Session, Game)) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / command")) ||
            !Exact(State.MissionSummary, bA ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down")) ||
            (!bA && !State.TacticalCards.IsEmpty()) || !Points || !Exact(Points->SessionId, Id) ||
            !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || Points->Revision != State.ProjectionRevision ||
            Points->ProjectionVersion != State.ProjectionVersion || Points->CommandA != 1 || Points->CommandB != 1 ||
            Points->VictoryA != 0 || Points->VictoryB != 0)
        { return false; }
        // A's receipt and action counter do not carry across handoff to B.
        return (bAfter && bA) || (!State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
            !State.bLastCommandCommitted && State.AcceptedActionCount == 0);
    }

    static bool OwnDecision(const FLiveCoreState& State)
    {
        return State.DecisionPresentation != Presentation::OtherActor && State.DecisionPresentation != Presentation::Hidden;
    }

    bool NextDecision(const FLiveCoreState& State, bool bA) const
    {
        // Each viewer has a separate revision counter and request namespace.
        if (State.ProjectionRevision <= (bA ? RevisionA : RevisionB) || State.TacticalDraw ||
            Exact(State.RequestType, DrawType) || State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
            { return Exact(Option.Id, TEXT("draw")); }))
        { return false; }
        if (State.DecisionPresentation == Presentation::Hidden)
        {
            return Exact(State.RequestType, TEXT("hidden_decision")) && State.RequestId.IsEmpty() && State.Options.IsEmpty();
        }
        return !State.RequestType.IsEmpty() && !Exact(State.RequestType, TEXT("hidden_decision")) &&
            !State.RequestId.IsEmpty() && !Exact(State.RequestId, TEXT("hidden-request")) &&
            !Exact(State.RequestId, bA ? RequestA : RequestB) && State.DecisionPresentation != Presentation::UnsupportedActor &&
            State.DecisionPresentation != Presentation::NoPending && State.DecisionPresentation != Presentation::GameComplete &&
            (State.DecisionPresentation != Presentation::OtherActor || State.Options.IsEmpty());
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || State.TacticalDraw || !State.TacticalCards.IsEmpty() ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount || Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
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
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FString Game, RequestA, RequestB;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryA = 0;
    bool bNextActorIsA = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDraw494RealTest,
    "Warhammer.LiveCore.Command.TacticalDraw494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreTacticalDraw494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, TacticalGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FTacticalDrawCheck(this, Id));
    return true;
}
#endif
