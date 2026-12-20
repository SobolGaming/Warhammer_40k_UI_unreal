#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Start after the committed two-target Charge Move. Only B's free decline goes to Core.
class FImpactPairCheck final : public IAutomationLatentCommand
{
public:
    FImpactPairCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Two-target Crushing Impact timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ReturnA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            State.Deployment || State.ChargeTarget || State.ChargeRoll || State.Overwatch || State.Counteroffensive ||
            State.Shooting || State.Melee || !State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected a current projection with 2 CP each and only the intended command.")); }
        if (Step != EStep::ResultB && (State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted || State.AcceptedActionCount != 0))
        { return Finish(TEXT("Unexpected command before the decline or across handoff.")); }

        const auto* Charger = Model(State, PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"), FVector(26.25, 57.46, 0), 180, 24);
        const auto* Hero = Model(State, PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5);
        const auto* Lord = Model(State, PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24);
        if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 || !Charger || !Hero || !Lord ||
            !Charger->Rectangle || !Lord->Rectangle || Exact(Charger->Id, Hero->Id) ||
            Exact(Charger->Id, Lord->Id) || Exact(Hero->Id, Lord->Id))
        { return Finish(TEXT("Expected the three unwounded models at their post-Charge positions.")); }

        // Compare each player's identities, visible revision and VP only with that player's baseline.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        {
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id,
                State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        if (!Exact(Before.Charger, Charger->Id) || !Exact(Before.Hero, Hero->Id) || !Exact(Before.Lord, Lord->Id) ||
            Before.VictoryA != State.PublicPoints->VictoryA || Before.VictoryB != State.PublicPoints->VictoryB)
        { return Finish(TEXT("A model identity or VP balance changed during Crushing Impact.")); }
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.Phase, TEXT("battle / charge")) || !Exact(State.RequestType, TEXT("use_stratagem")) ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision || State.FightStart)
        { return Finish(TEXT("Expected the same unanswered Charge stratagem window.")); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Impact || !State.Options.IsEmpty())
            { return Finish(TEXT("A received B's Crushing Impact details or controls.")); }
            return Handoff(State, PlayerB, Step == EStep::OpenA ? EStep::FirstB : EStep::ReturnB);
        }

        FString DeclineId;
        if (!PairChoices(State, *Charger, *Hero, *Lord, DeclineId))
        { return Finish(TEXT("Expected two distinct 1 CP Crushing Impact choices and the free decline for B.")); }
        const auto& Offer = State.Impact.GetValue();
        if (Step == EStep::FirstB)
        {
            Original = Offer;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the offer or submitted a command.")); }
            return false;
        }
        if (!Exact(Offer.GameId, Original.GameId) || !Exact(Offer.RequestId, Original.RequestId) ||
            !Exact(Offer.Viewer, Original.Viewer) || Offer.Revision != Original.Revision || Offer.Cost != Original.Cost ||
            !Exact(Offer.UnitId, Original.UnitId) || !Exact(Offer.ModelId, Original.ModelId) ||
            !Exact(Offer.TargetId, Original.TargetId) || !Exact(Offer.SecondTargetId, Original.SecondTargetId) ||
            !Exact(Offer.OptionId, Original.OptionId) || !Exact(Offer.SecondOptionId, Original.SecondOptionId))
        { return Finish(TEXT("B's Crushing Impact offer changed before the decline.")); }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        DeliveryB = State.ProjectionVersion;
        Step = EStep::ResultB;
        Session->SelectOfferedOption(DeclineId);
        if (Requests.Posts != 1 || !State.bBusy || !Cleared(State) || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked decline with the old Crushing Impact controls cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, FirstB, RefreshedB, ReturnA, ReturnB, ResultB, ResultA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        FString Charger, Hero, Lord;
        int32 VictoryA = INDEX_NONE, VictoryB = INDEX_NONE;
    };

    static const FLiveCoreModel* Model(const FLiveCoreState& State, const TCHAR* Owner, const TCHAR* Unit,
        const FVector& Position, double Facing, int32 Wounds)
    {
        return State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
        {
            return !Item.Id.IsEmpty() && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing &&
                Item.Wounds && Item.Wounds->Starting == Wounds && Item.Wounds->Remaining == Wounds;
        });
    }

    bool PairChoices(const FLiveCoreState& State, const FLiveCoreModel& Charger, const FLiveCoreModel& Hero,
        const FLiveCoreModel& Lord, FString& DeclineId) const
    {
        if (!State.Impact || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3)
        { return false; }
        const auto& Offer = State.Impact.GetValue();
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Offer.Viewer, PlayerB) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision || Offer.Cost != 1 ||
            !Exact(Offer.UnitId, Charger.PlacedUnitId) || !Exact(Offer.ModelId, Charger.Id) ||
            !Exact(Offer.TargetId, Hero.PlacedUnitId) || !Exact(Offer.SecondTargetId, Lord.PlacedUnitId) ||
            Exact(Offer.OptionId, Offer.SecondOptionId))
        { return false; }

        // The paid wire labels are identical. Match by issued ID, independent of array order.
        const auto Paid = [&State](const FString& OptionId, const TCHAR* Display)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const FLiveCoreOption& Item)
            { return Item.bAvailable && Exact(Item.Id, OptionId) && Exact(Item.Label, TEXT("Crushing Impact")); });
            return !OptionId.IsEmpty() && Index != INDEX_NONE && Exact(State.FiniteOptionLabel(Index), Display);
        };
        const int32 Decline = State.Options.IndexOfByPredicate([](const FLiveCoreOption& Item)
        {
            return Item.bAvailable && Exact(Item.Id, TEXT("decline_stratagem_window")) &&
                Exact(Item.Label, TEXT("Decline Stratagem Window"));
        });
        if (Decline == INDEX_NONE || !Exact(State.FiniteOptionLabel(Decline), TEXT("Decline (free)"))) { return false; }
        DeclineId = State.Options[Decline].Id;
        return !Exact(DeclineId, Offer.OptionId) && !Exact(DeclineId, Offer.SecondOptionId) &&
            Paid(Offer.OptionId, TEXT("Enemy 1 (1 CP)")) && Paid(Offer.SecondOptionId, TEXT("Enemy 2 (1 CP)"));
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.Impact && !State.Deployment && !State.ChargeTarget && !State.ChargeRoll && !State.FightStart;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted || State.AcceptedActionCount != 0 ||
            Requests.Posts != (Next == EStep::ResultA ? 1 : 0))
        { return Finish(TEXT("Handoff retained an outgoing choice or receipt, or changed the submission count.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    // The public history verifier checks the recorded decline and Terror of Khorne payloads.
    static bool FightChoices(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3) { return false; }
        const auto Find = [&State](const TCHAR* Label)
        {
            return State.Options.FindByPredicate([Label](const FLiveCoreOption& Option)
            { return Option.bAvailable && !Option.Id.IsEmpty() && Exact(Option.Label, Label); });
        };
        const auto* Hero = Find(TEXT("Select vehicles-a:kharn-the-betrayer"));
        const auto* Lord = Find(TEXT("Select vehicles-a:khorne-lord-of-skulls"));
        const auto* Skip = Find(TEXT("Do not use this ability"));
        return Hero && Lord && Skip && !Exact(Hero->Id, Lord->Id) && !Exact(Hero->Id, Skip->Id) && !Exact(Lord->Id, Skip->Id);
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (!Exact(State.Phase, TEXT("battle / fight")) || State.ProjectionRevision <= Before.Revision ||
            Exact(State.RequestId, Before.Request) || !Exact(State.RequestType, TEXT("select_faction_rule_fight_phase_start_option")) ||
            State.Impact)
        { return Finish(TEXT("Expected the next unanswered Fight request with no Crushing Impact controls.")); }
        if (!bA)
        {
            if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId) || Requests.ReceiptStatus != 200 ||
                Requests.ReceiptRevision != State.ProjectionRevision || State.ProjectionVersion <= DeliveryB ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 1 || !FightChoices(State))
            { return Finish(TEXT("Expected one committed HTTP 200 decline and B's unanswered Fight choices.")); }
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() || State.FightStart)
        { return Finish(TEXT("A must wait without B's Fight choices.")); }
        Test->AddInfo(TEXT("B declined Crushing Impact once. Both players retain 2 CP. Terror of Khorne is unanswered."));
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
    FLiveCoreImpact Original;
    uint64 DeliveryB = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreImpactPair494RealTest,
    "Warhammer.LiveCore.Charge.ImpactPair494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreImpactPair494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, ImpactPairGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FImpactPairCheck(this, Id));
    return true;
}
#endif
