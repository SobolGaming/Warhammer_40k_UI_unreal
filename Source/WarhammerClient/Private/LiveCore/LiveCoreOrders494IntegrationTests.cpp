#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Preparation resolves the drawn cards' setup. The end-of-Command replacement
// is a separate decision, even though it can target the same two cards.
class FNewOrdersCheck final : public IAutomationLatentCommand
{
public:
    FNewOrdersCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("New Orders timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }

        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB || Step == EStep::RestoreA;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the same Command game, 1 CP and 0 VP each, and only the intended submission.")); }
        // Each player sees a separate request identity and visible-event count.
        if (bAfter && (State.ProjectionRevision <= (bA ? RevisionA : RevisionB) ||
            Exact(State.RequestId, bA ? RequestA : RequestB)))
        { return Finish(TEXT("Expected a distinct end-of-Command replacement in this player's fresh view.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.NewOrders ||
                !State.Options.IsEmpty() || !State.TacticalCards.IsEmpty())
            { return Finish(TEXT("B must wait with Fixed missions and without A's hand or choices.")); }
            if (bAfter) { return Handoff(State, PlayerA, EStep::RestoreA); }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        const auto& Cards = State.TacticalCards;
        if (Cards.Num() != 2 || Cards[0].TrimStartAndEnd().IsEmpty() || Cards[1].TrimStartAndEnd().IsEmpty() ||
            Cards[0].Equals(Cards[1], ESearchCase::IgnoreCase))
        { return Finish(TEXT("Expected two distinct active Tactical mission titles for A.")); }
        if (Step == EStep::OpenA) { Hand = Cards; }
        else if (!Exact(Cards[0], Hand[0]) || !Exact(Cards[1], Hand[1]))
        { return Finish(TEXT("A's active Tactical missions changed.")); }

        if (bAfter)
        {
            if (!Replacement(State))
            { return Finish(TEXT("Expected A's unanswered replacement without New Orders controls.")); }
            if (Step == EStep::ResultA)
            {
                if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                    State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                    !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
                { return Finish(TEXT("Expected one accepted, committed HTTP 200 decline and a matching fresh A projection.")); }
                NextRequestA = State.RequestId;
                return Handoff(State, PlayerB, EStep::ResultB);
            }
            if (!Exact(State.RequestId, NextRequestA) || State.ProjectionRevision != Requests.ReceiptRevision)
            { return Finish(TEXT("A's pending replacement changed during handoff.")); }
            Test->AddInfo(TEXT("A declined New Orders once."));
            return Finish(nullptr);
        }

        FString Decline;
        if (!OrdersChoices(State, Decline))
        { return Finish(TEXT("Expected Keep both missions and a 1 CP New Orders choice for each active card.")); }
        const auto& Orders = State.NewOrders.GetValue();
        if (Step == EStep::OpenA)
        {
            Game = Orders.GameId;
            Window = Orders.WindowId;
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the hand or New Orders controls, or sent a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA || !Exact(Orders.WindowId, Window))
        { return Finish(TEXT("Refresh or handoff changed A's original window, request or revision.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        // Use the exact decline ID copied from A's freshly restored options.
        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Decline);
        if (Requests.Posts != 1 || !State.bBusy || !Cleared(State) || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with the hand and New Orders controls cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, ReturnA, ResultA, ResultB, RestoreA };

    bool Current(const FLiveCoreState& State, bool bA, bool bAfter) const
    {
        const auto& Points = State.PublicPoints;
        const int32 Reads = Step == EStep::ResultA ? 1 : Step == EStep::ResultB ? 2 : Step == EStep::RestoreA ? 3 : 0;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != Reads ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            (Step != EStep::OpenA && !FLiveCoreSnap494TestAccess::SameGame(*Session, Game)) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / command")) ||
            !Exact(State.MissionSummary, bA ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down")) ||
            State.TacticalDraw || State.Models.Num() != 10 || State.UnplacedModelCount != 4 ||
            State.RequestId.IsEmpty() || Exact(State.RequestId, TEXT("hidden-request")) ||
            !Exact(State.RequestType, bAfter ? TEXT("replace_tactical_secondary_mission") : TEXT("use_stratagem")) ||
            State.SessionRevision != State.ProjectionRevision || !Points || !Exact(Points->SessionId, Id) ||
            !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || Points->Revision != State.ProjectionRevision ||
            Points->ProjectionVersion != State.ProjectionVersion || Points->CommandA != 1 || Points->CommandB != 1 ||
            Points->VictoryA != 0 || Points->VictoryB != 0)
        { return false; }
        // A handoff clears the receipt even when returning to the player who submitted it.
        return Step == EStep::ResultA || (!State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
            !State.bLastCommandCommitted && State.AcceptedActionCount == 0);
    }

    // Check the card named by the issued option independently of its button label.
    static bool Targets(const FString& OptionId, const TCHAR* Prefix, const FString& Title)
    {
        const FString CardId = Title.ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT(" "), TEXT("-"));
        return OptionId.StartsWith(Prefix, ESearchCase::CaseSensitive) &&
            Exact(OptionId.RightChop(FCString::Strlen(Prefix)), CardId);
    }

    bool OrdersChoices(const FLiveCoreState& State, FString& Decline) const
    {
        const auto& Orders = State.NewOrders;
        if (!Orders || !FLiveCoreSnap494TestAccess::SameGame(*Session, Orders->GameId) ||
            !Exact(Orders->RequestId, State.RequestId) || !Exact(Orders->Viewer, State.ViewerPlayerId) ||
            Orders->Revision != State.ProjectionRevision || Orders->WindowId.TrimStartAndEnd().IsEmpty() ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3 ||
            Orders->OptionIds.Num() != 3 || Orders->Titles.Num() != 3)
        { return false; }
        TArray<FString> Remaining = Hand;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Option = State.Options[Index];
            const auto& Title = Orders->Titles[Index];
            const FString Label = State.FiniteOptionLabel(Index);
            if (!Exact(Orders->OptionIds[Index], Option.Id) ||
                (Exact(Title, TEXT("Beacon")) ? Option.bAvailable :
                    !Option.bAvailable && !Exact(Title, TEXT("Burden of Trust")))) { return false; }
            if (Exact(Option.Id, TEXT("decline_stratagem_window")))
            {
                if (!Title.IsEmpty() || !Exact(Label, TEXT("Keep both missions"))) { return false; }
                Decline = Option.Id;
                continue;
            }
            const int32 Card = Remaining.IndexOfByPredicate([&Title](const FString& Name) { return Exact(Name, Title); });
            if (Card == INDEX_NONE || !Targets(Option.Id, TEXT("use-stratagem:new-orders:target:"), Title) ||
                !Exact(Label, FString::Printf(TEXT("Replace %s (1 CP)"), *Title)))
            { return false; }
            Remaining.RemoveAt(Card);
        }
        return Remaining.IsEmpty() && !Decline.IsEmpty();
    }

    bool Replacement(const FLiveCoreState& State) const
    {
        if (State.NewOrders || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3)
        { return false; }
        TArray<FString> Remaining = Hand;
        bool bKeep = false;
        for (const auto& Option : State.Options)
        {
            if (Exact(Option.Id, TEXT("decline_tactical_secondary_replacement"))) { bKeep = Option.bAvailable; continue; }
            if (Exact(Option.Id, TEXT("replace:beacon")) ? Option.bAvailable :
                !Option.bAvailable && !Exact(Option.Id, TEXT("replace:burden-of-trust"))) { return false; }
            const int32 Card = Remaining.IndexOfByPredicate([&Option](const FString& Name)
            { return Targets(Option.Id, TEXT("replace:"), Name); });
            if (Card == INDEX_NONE) { return false; }
            Remaining.RemoveAt(Card);
        }
        return bKeep && Remaining.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.NewOrders && !State.TacticalDraw && State.TacticalCards.IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        const int32 Posts = Requests.Posts;
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount || Requests.Posts != Posts)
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
    FString Game, Window, RequestA, RequestB, NextRequestA;
    TArray<FString> Hand;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNewOrders494RealTest,
    "Warhammer.LiveCore.Command.NewOrders494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNewOrders494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, OrdersGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FNewOrdersCheck(this, Id));
    return true;
}
#endif
