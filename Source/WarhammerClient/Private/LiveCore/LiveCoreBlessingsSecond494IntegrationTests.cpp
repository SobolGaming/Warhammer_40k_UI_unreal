#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The fixture stops after Heroic Intervention. Python also verifies A owns the turn
// throughout both offers, and checks the recorded selection and rolls in both histories.
class FBlessingsSecond494Check final : public IAutomationLatentCommand
{
public:
    FBlessingsSecond494Check(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Blessings timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bAfter = Step >= EStep::ResultA;
        const bool bA = Step != EStep::WaitB && Step != EStep::OfferB && Step != EStep::RefreshB && Step != EStep::ReturnB;
        if (bAfter) { ++ReadsAfterPost; }
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != ReadsAfterPost ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / command")) ||
            !Exact(State.RequestType, TEXT("select_faction_rule_battle_round_option")) || State.RequestId.IsEmpty() ||
            State.CurrentDecline() || State.Deployment || State.Shooting || State.Melee ||
            Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() || !State.PublicPoints ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 4)
        { return Finish(TEXT("Expected the current Command view, 2 CP each, A at 0 VP and B at 4 VP.")); }

        auto& Viewer = bA ? A : B;
        if (!Viewer.CheckBoard(State) || !Viewer.CheckRequest(State, Step == EStep::ResultA || Step == EStep::OfferB))
        { return Finish(TEXT("A model, wound or viewer-scoped request changed unexpectedly.")); }
        if (Step == EStep::ResultA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 1 || State.ProjectionVersion <= A.Offer->ProjectionVersion)
            { return Finish(TEXT("Expected one committed HTTP 200 response for A.")); }
        }
        else if (!NoReceipt(State)) { return Finish(TEXT("Unexpected receipt before submission or after handoff.")); }

        if (Step == EStep::WaitB || Step == EStep::ResultA || Step == EStep::WaitA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State))
            { return Finish(TEXT("The waiting viewer retained Blessings dice or controls.")); }
            if (Step == EStep::WaitB) { return Handoff(State, PlayerA, EStep::ReturnA); }
            return Handoff(State, PlayerB, Step == EStep::ResultA ? EStep::OfferB : EStep::ReturnB);
        }
        FString NoneId;
        if (!CheckOffer(State, bA, Viewer.Offer, NoneId))
        { return Finish(TEXT("Expected the actor's round-two pool, nine dice and matching issued choices.")); }
        Viewer.Offer = State.Blessings;
        switch (Step)
        {
        case EStep::OpenA: return Handoff(State, PlayerB, EStep::WaitB);
        case EStep::ReturnA:
        case EStep::OfferB:
            Step = bA ? EStep::RefreshA : EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts != (bAfter ? 1 : 0))
            { return Finish(TEXT("Refresh retained controls or submitted a choice.")); }
            return false;
        case EStep::RefreshA:
            Step = EStep::ResultA;
            Session->SelectOfferedOption(NoneId);
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts != 1 ||
                Session->CanRefresh() || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Expected one locked No Blessing submission.")); }
            return false;
        case EStep::RefreshB: return Handoff(State, PlayerA, EStep::WaitA);
        case EStep::ReturnB:
            Test->AddInfo(TEXT("A chose No Blessing once. B's one-unit offer remains unanswered."));
            return Finish(nullptr);
        default: return Finish(TEXT("Unexpected Blessings actor."));
        }
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshA, ResultA, OfferB, RefreshB, WaitA, ReturnB };

    // Never compare aliases or visible-event counts between viewers.
    struct FViewer
    {
        FString Request;
        int64 Revision = -1;
        TArray<FString> ModelIds;
        TSharedPtr<const FLiveCoreBlessings> Offer;

        bool CheckRequest(const FLiveCoreState& State, bool bAdvance)
        {
            if (Revision >= 0 && !bAdvance)
            { return Revision == State.ProjectionRevision && Exact(Request, State.RequestId); }
            if (bAdvance && (Revision < 0 || State.ProjectionRevision <= Revision || Exact(Request, State.RequestId)))
            { return false; }
            Revision = State.ProjectionRevision;
            Request = State.RequestId;
            return true;
        }

        bool CheckBoard(const FLiveCoreState& State)
        {
            TArray<FString> Current;
            const auto Check = [&](const TCHAR* Owner, const TCHAR* Unit, FVector Position, double Facing, int32 Wounds)
            {
                const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
                {
                    return !Item.Id.IsEmpty() && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                        Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing && Item.Wounds &&
                        Item.Wounds->Starting == Wounds && Item.Wounds->Remaining == Wounds;
                });
                if (!Model || Current.Contains(Model->Id)) { return false; }
                Current.Add(Model->Id);
                return true;
            };
            if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 ||
                !Check(PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5) ||
                !Check(PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24) ||
                !Check(PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"), FVector(29.5, 57.46, 0), 180, 24))
            { return false; }
            if (ModelIds.IsEmpty()) { ModelIds = Current; }
            for (int32 I = 0; I < Current.Num(); ++I) { if (!Exact(Current[I], ModelIds[I])) { return false; } }
            return true;
        }
    };

    bool CheckOffer(const FLiveCoreState& State, bool bA, const TSharedPtr<const FLiveCoreBlessings>& Previous,
        FString& NoneId) const
    {
        const auto* Pool = State.CurrentBlessings();
        FString Header, Dice, Tail, Sources;
        const TCHAR* Targets = bA ? TEXT("Round 2   /   2 affected units") : TEXT("Player A's turn   /   Player B chooses\nRound 2   /   1 affected unit");
        TArray<FString> Faces;
        if (State.DecisionPresentation != Presentation::FiniteOptions || !Pool || Pool == Previous.Get() ||
            !Exact(Pool->ViewerId, State.ViewerPlayerId) || !Exact(Pool->RequestId, State.RequestId) ||
            Pool->Choices.Num() != State.Options.Num() || State.Options.Num() < 2 ||
            !Pool->Summary.Split(TEXT("\nDice   "), &Header, &Tail, ESearchCase::CaseSensitive) ||
            !Exact(Header, Targets) ||
            !Tail.Split(TEXT("\n"), &Dice, &Sources) || Dice.ParseIntoArrayWS(Faces) != 9 ||
            Faces.ContainsByPredicate([](const FString& S) { return S.Len() != 1 || S[0] < '1' || S[0] > '6'; }) ||
            !Sources.StartsWith(TEXT("Base 8   /   Bloodshed 0   /   Idol 1\n"), ESearchCase::CaseSensitive) ||
            (Previous && (!Exact(Previous->Summary, Pool->Summary) || Previous->Choices.Num() != Pool->Choices.Num())))
        { return false; }
        // A handoff can reset the delivery number. Exercise stale annotations only on a copy.
        const bool bRefresh = Step == EStep::RefreshA || Step == EStep::RefreshB;
        if (bRefresh || Step == EStep::OfferB)
        {
            if (bRefresh && (!Previous || Pool->ProjectionVersion <= Previous->ProjectionVersion)) { return false; }
            FLiveCoreState Stale = State;
            Stale.Blessings = bRefresh ? Previous : A.Offer;
            if (Stale.CurrentBlessings()) { return false; }
            for (int32 I = 0; I < Stale.Options.Num(); ++I)
            { if (!Exact(Stale.FiniteOptionLabel(I), Stale.Options[I].Label)) { return false; } }
        }
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const auto& Item = State.Options[I];
            const auto& Choice = Pool->Choices[I];
            if (!Item.bAvailable || !Exact(Choice.Id, Item.Id) || !Exact(Choice.Label, Item.Label) ||
                !Exact(State.FiniteOptionLabel(I), Choice.WithDice) ||
                (Previous && (!Exact(Previous->Choices[I].Id, Item.Id) || !Exact(Previous->Choices[I].WithDice, Choice.WithDice))))
            { return false; }
            if (Exact(Item.Id, TEXT("world_eaters:blessings:none")))
            {
                if (!NoneId.IsEmpty() || !Exact(Choice.WithDice, TEXT("No Blessing")) || !Exact(Item.Label, Choice.WithDice))
                { return false; }
                NoneId = Item.Id;
                continue;
            }
            TArray<FString> Names, Costs, Remaining = Faces;
            Choice.WithDice.ParseIntoArrayLines(Costs);
            for (const auto& Line : Costs)
            {
                FString Name, Cost;
                TArray<FString> SpentFaces;
                if (!Line.Split(TEXT("   /   "), &Name, &Cost) || Name.IsEmpty() || !Cost.ParseIntoArrayWS(SpentFaces))
                { return false; }
                for (const auto& Die : SpentFaces) { if (!Remaining.RemoveSingle(Die)) { return false; } }
                Names.Add(Name);
            }
            if (Names.IsEmpty() || !Exact(FString::Join(Names, TEXT(", ")), Item.Label)) { return false; }
        }
        return !NoneId.IsEmpty();
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.Blessings && !State.CurrentBlessings() && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !NoControls(State) || !NoReceipt(State) ||
            Requests.Posts != (Next >= EStep::ResultA ? 1 : 0))
        { return Finish(TEXT("Handoff retained an offer or receipt, or submitted a choice.")); }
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
    int32 ReadsAfterPost = 0;
    EStep Step = EStep::OpenA;
    FViewer A, B;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBlessingsSecond494RealTest,
    "Warhammer.LiveCore.Command.BlessingsSecond494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBlessingsSecond494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, TEXT("WH_P5BLESSINGS494_DISPOSABLE_SESSION"), Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FBlessingsSecond494Check(this, Id));
    return true;
}
#endif
