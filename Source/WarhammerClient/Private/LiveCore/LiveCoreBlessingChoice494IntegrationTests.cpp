#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Setup already submitted A's No Blessing. The history verifier checks the exact
// consumed indices, the recorded effect on B's Lord and round two in both views.
class FBlessingChoice494Check final : public IAutomationLatentCommand
{
public:
    FBlessingChoice494Check(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Blessing choice timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::MovementA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::MovementA;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0) || Requests.HistoryReads)
        { return Finish(TEXT("Expected one player command and one subsequent projection per viewer.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, bAfter ? TEXT("battle / movement") : TEXT("battle / command")) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_movement_unit") : TEXT("select_faction_rule_battle_round_option")) ||
            State.Overwatch || State.Counteroffensive || State.HeroicIntervention || State.Deployment || State.Shooting || State.Melee)
        { return Finish(TEXT("Expected only B's Command choice followed by A's Movement request in this game.")); }

        const int32 CommandPoints = bAfter ? 3 : 2;
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != CommandPoints || State.PublicPoints->CommandB != CommandPoints ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 4 || !CheckBoard(State))
        { return Finish(TEXT("Expected unchanged models, poses, wounds and VP, with 2 CP each before and 3 CP each after.")); }

        // Revisions and request aliases are compared only to this player's earlier view.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::WaitA || Step == EStep::OfferB)
        { Before = {State.RequestId, State.ProjectionRevision}; }
        if (bAfter && (State.ProjectionRevision <= Before.Revision || Exact(Before.Request, State.RequestId)))
        { return Finish(TEXT("Expected a new Movement request in this viewer's stream.")); }
        if (Step == EStep::ResultB)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                !Exact(State.LastOutcomeCode, TEXT("command_committed")) || State.AcceptedActionCount != 1 ||
                State.ProjectionVersion <= SubmittedVersion)
            { return Finish(TEXT("Expected one accepted and committed HTTP 200 response for B.")); }
        }
        else if (!NoReceipt(State)) { return Finish(TEXT("Unexpected receipt before submission or after handoff.")); }

        if (Step == EStep::WaitA || Step == EStep::ResultB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State))
            { return Finish(TEXT("A waiting viewer retained another player's choice or Blessings dice.")); }
            return bA ? Handoff(State, PlayerB, EStep::OfferB) : Handoff(State, PlayerA, EStep::MovementA);
        }
        if (Step == EStep::MovementA)
        {
            if (!CheckMovement(State))
            { return Finish(TEXT("Expected Movement for only A's Khârn and Lord of Skulls without B's Blessings.")); }
            Test->AddInfo(TEXT("B chose Unbridled Bloodlust once. A's two-unit Movement choice remains unanswered."));
            return Finish(nullptr);
        }

        FString SingleId;
        if (!CheckOffer(State, SingleId))
        { return Finish(TEXT("Expected B's nine dice on A's turn and one issued Unbridled Bloodlust with its pair.")); }
        if (Step == EStep::OfferB)
        {
            FirstOffer = State.Blessings;
            Step = EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained B's controls or sent a choice.")); }
            return false;
        }
        if (Step != EStep::RefreshB || !FirstOffer || State.ProjectionVersion <= FirstOffer->ProjectionVersion ||
            State.ProjectionRevision != BeforeB.Revision || !Exact(State.RequestId, BeforeB.Request))
        { return Finish(TEXT("Refresh must deliver the same unanswered B request at its original revision.")); }

        FirstOffer.Reset();
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::ResultB;
        Session->SelectOfferedOption(SingleId);
        if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts != 1 ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked submission of B's single Blessing.")); }
        return false;
    }

private:
    enum class EStep { WaitA, OfferB, RefreshB, ResultB, MovementA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
    };

    static bool CheckBoard(const FLiveCoreState& State)
    {
        const auto HasModel = [&](const TCHAR* Owner, const TCHAR* Unit, const TCHAR* Model,
            const FVector& Position, double Facing, int32 Wounds)
        {
            return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                    Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing && Item.Wounds &&
                    Item.Wounds->Starting == Wounds && Item.Wounds->Remaining == Wounds;
            });
        };
        return State.Models.Num() == 3 && State.UnplacedModelCount == 0 &&
            HasModel(PlayerA, TEXT("vehicles-a:kharn-the-betrayer"),
                TEXT("vehicles-a:kharn-the-betrayer:000002622:kharn-the-betrayer-epic-hero:001"), FVector(21.1, 54, 0), 0, 5) &&
            HasModel(PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"),
                TEXT("vehicles-a:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001"), FVector(18.25, 57.46, 0), 0, 24) &&
            HasModel(PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"),
                TEXT("vehicles-b:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001"), FVector(29.5, 57.46, 0), 180, 24);
    }

    bool CheckOffer(const FLiveCoreState& State, FString& SingleId) const
    {
        const auto* Pool = State.CurrentBlessings();
        FString Header, Dice, Tail, Sources;
        TArray<FString> Faces;
        if (State.DecisionPresentation != Presentation::FiniteOptions || !Pool || Pool == FirstOffer.Get() ||
            !Exact(Pool->ViewerId, PlayerB) || !Exact(Pool->RequestId, State.RequestId) ||
            Pool->Choices.Num() != State.Options.Num() || State.Options.Num() < 2 ||
            !Pool->Summary.Split(TEXT("\nDice   "), &Header, &Tail, ESearchCase::CaseSensitive) ||
            !Exact(Header, TEXT("Player A's turn   /   Player B chooses\nRound 2   /   1 affected unit")) ||
            !Tail.Split(TEXT("\n"), &Dice, &Sources) || Dice.ParseIntoArrayWS(Faces) != 9 ||
            Faces.ContainsByPredicate([](const FString& S) { return S.Len() != 1 || S[0] < '1' || S[0] > '6'; }) ||
            !Sources.StartsWith(TEXT("Base 8   /   Bloodshed 0   /   Idol 1\n"), ESearchCase::CaseSensitive) ||
            (FirstOffer && (!Exact(FirstOffer->Summary, Pool->Summary) || FirstOffer->Choices.Num() != Pool->Choices.Num())))
        { return false; }

        bool bHasNone = false;
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const auto& Item = State.Options[I];
            const auto& Choice = Pool->Choices[I];
            if (!Item.bAvailable || Item.Id.IsEmpty() || Item.Label.IsEmpty() || Choice.WithDice.IsEmpty() ||
                !Exact(Item.Id, Choice.Id) || !Exact(Item.Label, Choice.Label) || !Exact(State.FiniteOptionLabel(I), Choice.WithDice))
            { return false; }
            if (FirstOffer)
            {
                const auto& Old = FirstOffer->Choices[I];
                if (!Exact(Old.Id, Item.Id) || !Exact(Old.Label, Item.Label) || !Exact(Old.WithDice, Choice.WithDice))
                { return false; }
            }
            if (Exact(Item.Id, TEXT("world_eaters:blessings:none")))
            {
                if (bHasNone || !Exact(Item.Label, TEXT("No Blessing")) || !Exact(Item.Label, Choice.WithDice)) { return false; }
                bHasNone = true;
            }
            // A combined choice may contain the same name. Only use the exact single issued ID.
            if (!Exact(Item.Id, TEXT("world_eaters:blessings:unbridled_bloodlust"))) { continue; }
            FString Label, Cost;
            TArray<FString> Pair;
            if (!SingleId.IsEmpty() || !Exact(Item.Label, TEXT("Unbridled Bloodlust")) ||
                !Choice.WithDice.Split(TEXT("   /   "), &Label, &Cost) || !Exact(Label, Item.Label) ||
                Cost.ParseIntoArrayWS(Pair) != 2 || !Exact(Pair[0], Pair[1]) || !Exact(Cost, FString::Join(Pair, TEXT(" "))) ||
                !Faces.RemoveSingle(Pair[0]) || !Faces.RemoveSingle(Pair[1]))
            { return false; }
            SingleId = Item.Id;
        }
        return bHasNone && !SingleId.IsEmpty();
    }

    static bool CheckMovement(const FLiveCoreState& State)
    {
        if (State.Blessings || State.CurrentBlessings() || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 2) { return false; }
        const auto Offered = [&](const TCHAR* Unit, const TCHAR* Label)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Item)
            { return Item.bAvailable && Exact(Item.Id, Unit) && Exact(Item.Label, Label); });
            if (Index == INDEX_NONE || !Exact(State.FiniteOptionLabel(Index), Label)) { return false; }
            const auto Members = Warhammer::LiveCore::FocusMembers(State, Index);
            return Members.Num() == 1 && State.Models.IsValidIndex(Members[0]) && Exact(State.Models[Members[0]].PlacedUnitId, Unit) &&
                Warhammer::LiveCore::FocusForModel(State, Members[0]) == Index;
        };
        return Offered(TEXT("vehicles-a:kharn-the-betrayer"), TEXT("Khârn The Betrayer")) &&
            Offered(TEXT("vehicles-a:khorne-lord-of-skulls"), TEXT("Khorne Lord of Skulls"));
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.Blessings && !State.CurrentBlessings() && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !NoControls(State) || !NoReceipt(State) ||
            !State.Phase.IsEmpty() || !State.TacticalCards.IsEmpty() || Requests.Posts != (Next == EStep::MovementA ? 1 : 0))
        { return Finish(TEXT("Handoff retained a player's controls or receipt, or submitted a choice.")); }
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
    EStep Step = EStep::WaitA;
    FBefore BeforeA, BeforeB;
    TSharedPtr<const FLiveCoreBlessings> FirstOffer;
    uint64 SubmittedVersion = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBlessingChoice494RealTest,
    "Warhammer.LiveCore.Command.BlessingChoice494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBlessingChoice494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, BlessingChoiceGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBlessingChoice494Check(this, Id));
    return true;
}
#endif
