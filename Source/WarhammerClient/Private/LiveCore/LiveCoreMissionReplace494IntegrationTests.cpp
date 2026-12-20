#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Setup already declined New Orders. Only answer the end-of-Command replacement.
class FMissionReplaceCheck final : public IAutomationLatentCommand
{
public:
    FMissionReplaceCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Mission replacement timed out. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }

        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB || Step == EStep::RestoreA;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the same game, 1 CP and 0 VP each, and only the intended command.")); }
        // Compare requests and revisions only within the same viewer's stream.
        if (bAfter && (State.MissionReplacement || Exact(State.RequestId, bA ? RequestA : RequestB) ||
            State.ProjectionRevision <= (bA ? RevisionA : RevisionB)))
        { return Finish(TEXT("Expected a new Movement request with the old replacement cleared.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.MissionReplacement ||
                !State.Options.IsEmpty() || !State.TacticalCards.IsEmpty())
            { return Finish(TEXT("B must wait with Fixed missions and without A's hand or controls.")); }
            if (bAfter) { return Handoff(State, PlayerA, EStep::RestoreA); }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        const auto& Cards = State.TacticalCards;
        if (Cards.Num() != 2 || Cards[0].TrimStartAndEnd().IsEmpty() || Cards[1].TrimStartAndEnd().IsEmpty() ||
            Cards[0].Equals(Cards[1], ESearchCase::IgnoreCase) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3)
        { return Finish(TEXT("Expected A's two active missions and three current choices.")); }
        if (Step == EStep::OpenA) { Hand = Cards; }
        else if (!Exact(Cards[0], Hand[0]) || !Exact(Cards[1], Hand[1]))
        { return Finish(TEXT("A's active Tactical missions changed.")); }
        if (bAfter)
        {
            if (!Movement(State)) { return Finish(TEXT("Expected A's Scouts and both reserve units in Movement.")); }
            if (Step == EStep::ResultA)
            {
                if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                    State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                    !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
                { return Finish(TEXT("Expected one accepted, committed HTTP 200 replacement decline.")); }
                MovementRequest = State.RequestId;
                return Handoff(State, PlayerB, EStep::ResultB);
            }
            if (!Exact(State.RequestId, MovementRequest) || State.ProjectionRevision != Requests.ReceiptRevision)
            { return Finish(TEXT("A's unanswered Movement choice changed during handoff.")); }
            Test->AddInfo(TEXT("A kept both missions into Movement."));
            return Finish(nullptr);
        }

        FString Keep;
        if (!Replacement(State, Keep))
        { return Finish(TEXT("Expected Keep both missions and a 1 CP replacement for each active card.")); }
        if (Step == EStep::OpenA)
        {
            Game = State.MissionReplacement->GameId;
            RequestA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the hand or choices, or sent a command.")); }
            return false;
        }
        if (!Exact(State.RequestId, RequestA) || State.ProjectionRevision != RevisionA)
        { return Finish(TEXT("Refresh or handoff changed A's replacement request or revision.")); }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= DeliveryA) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerB, EStep::WaitB);
        }

        DeliveryA = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Keep);
        if (Requests.Posts != 1 || !State.bBusy || !Cleared(State) || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked dispatch with the hand and choices cleared.")); }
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
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.TacticalDraw || State.NewOrders ||
            !Exact(State.MissionSummary, bA ? TEXT("tactical") : TEXT("fixed: assassination, bring_it_down")) ||
            !Exact(State.Phase, bAfter ? TEXT("battle / movement") : TEXT("battle / command")) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_movement_unit") : TEXT("replace_tactical_secondary_mission")) ||
            State.RequestId.IsEmpty() || Exact(State.RequestId, TEXT("hidden-request")) ||
            State.Models.Num() != 10 || State.UnplacedModelCount != 4 || State.SessionRevision != State.ProjectionRevision ||
            !Points || !Exact(Points->SessionId, Id) || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != 1 || Points->CommandB != 1 || Points->VictoryA != 0 || Points->VictoryB != 0)
        { return false; }
        return Step == EStep::ResultA || (!State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
            !State.bLastCommandCommitted && State.AcceptedActionCount == 0);
    }

    bool Replacement(const FLiveCoreState& State, FString& Keep) const
    {
        const auto& Offer = State.MissionReplacement;
        if (!Offer || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Exact(Offer->RequestId, State.RequestId) || !Exact(Offer->Viewer, State.ViewerPlayerId) ||
            Offer->Revision != State.ProjectionRevision || Offer->OptionIds.Num() != 3 || Offer->Titles.Num() != 3)
        { return false; }
        TArray<FString> Remaining = Hand;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Option = State.Options[Index];
            const auto& Title = Offer->Titles[Index];
            const FString Label = State.FiniteOptionLabel(Index);
            if (!Exact(Offer->OptionIds[Index], Option.Id) ||
                (Exact(Title, TEXT("Beacon")) ? Option.bAvailable :
                    !Option.bAvailable && !Exact(Title, TEXT("Burden of Trust")))) { return false; }
            if (Exact(Option.Id, TEXT("decline_tactical_secondary_replacement")))
            {
                if (!Title.IsEmpty() || !Exact(Label, TEXT("Keep both missions"))) { return false; }
                Keep = Option.Id;
                continue;
            }
            const int32 Card = Remaining.IndexOfByPredicate([&Title](const FString& Name) { return Exact(Name, Title); });
            const FString CardId = Title.ToLower().Replace(TEXT("'"), TEXT("")).Replace(TEXT(" "), TEXT("-"));
            FString Target = Option.Id;
            if (Card == INDEX_NONE || !Target.RemoveFromStart(TEXT("replace:"), ESearchCase::CaseSensitive) || !Exact(Target, CardId) ||
                !Exact(Label, FString::Printf(TEXT("Replace %s (1 CP)"), *Title))) { return false; }
            Remaining.RemoveAt(Card);
        }
        return Remaining.IsEmpty() && !Keep.IsEmpty();
    }

    static bool Movement(const FLiveCoreState& State)
    {
        using Location = ELiveCoreUnitLocation;
        const auto HasUnit = [&State](const TCHAR* UnitId, Location Where, int32 Count)
        {
            return State.Options.ContainsByPredicate([&](const FLiveCoreOption& Option)
            {
                return Option.bAvailable && Exact(Option.Id, UnitId) && Option.OfferedUnit &&
                    Option.OfferedUnit->Location == Where && Option.OfferedUnit->ModelIds.Num() == Count;
            });
        };
        return HasUnit(TEXT("army-alpha:scout-redeploy-unit"), Location::Battlefield, 5) &&
            HasUnit(TEXT("army-alpha:deep-strike-unit"), Location::Reserve, 3) &&
            HasUnit(TEXT("army-alpha:strategic-reserve-unit"), Location::Reserve, 1);
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.MissionReplacement && !State.NewOrders &&
            !State.TacticalDraw && State.TacticalCards.IsEmpty();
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
    FString Game, RequestA, RequestB, MovementRequest;
    TArray<FString> Hand;
    int64 RevisionA = -1, RevisionB = -1;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMissionReplace494RealTest,
    "Warhammer.LiveCore.Command.MissionReplace494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMissionReplace494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ReplaceGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FMissionReplaceCheck(this, Id));
    return true;
}
#endif
