#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

// The fixture has already committed both targets. Only the reviewed no-move answer is sent here.
class FPairDeclineCheck final : public IAutomationLatentCommand
{
public:
    FPairDeclineCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Draft.OnSessionChanged(Current);
                Requests.CaptureReceipt(Current);
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Two-target Charge Move decline timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ReturnA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            State.ChargeRoll || State.ChargeTarget || State.Impact || State.FightStart || !DraftEmpty() ||
            !State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected a current player view with 2 CP each and only the intended command.")); }
        if (Step != EStep::ResultB && !NoReceipt(State))
        { return Finish(TEXT("Unexpected command before confirmation or across handoff.")); }

        const auto* Charger = Model(State, PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"), FVector(29.5, 57.46, 0), 180, 24);
        const auto* Hero = Model(State, PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5);
        const auto* Lord = Model(State, PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24);
        if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 || !Charger || !Hero || !Lord ||
            !Charger->Rectangle || !Lord->Rectangle || Exact(Charger->Id, Hero->Id) ||
            Exact(Charger->Id, Lord->Id) || Exact(Hero->Id, Lord->Id))
        { return Finish(TEXT("Expected the original three models, wounds, positions and facings.")); }

        // Request IDs and visible revisions are local to each player's stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        {
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id,
                State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        if (!Exact(Before.Charger, Charger->Id) || !Exact(Before.Hero, Hero->Id) || !Exact(Before.Lord, Lord->Id) ||
            Before.VictoryA != State.PublicPoints->VictoryA || Before.VictoryB != State.PublicPoints->VictoryB)
        { return Finish(TEXT("A model identity or VP balance changed.")); }
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.Phase, TEXT("battle / charge")) || !State.Options.IsEmpty() ||
            !Exact(State.RequestType, TEXT("submit_movement_proposal")) ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision)
        { return Finish(TEXT("Expected the same unanswered Charge Move.")); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment)
            { return Finish(TEXT("A received B's Charge Move controls.")); }
            return Handoff(State, PlayerB, Step == EStep::OpenA ? EStep::FirstB : EStep::ReturnB);
        }
        if (!State.Deployment || !LiveCoreProtocol::CanDeclineChargeMove(State, *State.Deployment))
        { return Finish(TEXT("Expected B's optional Charge Move.")); }
        const auto& Offer = *State.Deployment;
        const FString Targets = Offer.ChargeTargetSummary();
        if (!Offer.IsChargeMove() || !Offer.IsPathMove() || !Offer.HasPlacementContext() || Offer.Members.Num() != 1 ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Offer.SessionId, Id) ||
            !Exact(Offer.PlayerId, PlayerB) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || !Exact(Offer.UnitId, Charger->PlacedUnitId) ||
            !Offer.bTwoReachable || !Offer.ChargeDelivery || Offer.ChargeDelivery->ProjectionVersion != State.ProjectionVersion ||
            !Exact(Offer.ChargeTargetId, Hero->PlacedUnitId) || !Exact(Offer.SecondChargeTargetId, Lord->PlacedUnitId) ||
            !Targets.StartsWith(Hero->PlacedUnitId, ESearchCase::CaseSensitive) ||
            !Targets.EndsWith(Lord->PlacedUnitId, ESearchCase::CaseSensitive) ||
            !FMath::IsFinite(Offer.ChargeLimitInches) || Offer.ChargeLimitInches < 4.0 || Offer.ChargeLimitInches > 12.0)
        { return Finish(TEXT("Expected B's charger, both committed targets in order and the issued limit.")); }
        const auto& Member = Offer.Members[0];
        if (!Exact(Member.ModelId, Charger->Id) || !(Member.Rectangle == Charger->Rectangle) ||
            FVector(Member.StartInches, 0.0) != Charger->PositionInches || Member.StartFacingDegrees != Charger->FacingDegrees)
        { return Finish(TEXT("B's path start or support changed.")); }
        return ReviewAndDecline(State, Offer);
    }

private:
    enum class EStep { OpenA, FirstB, ReturnA, ReturnB, RefreshedB, ResultB, ResultA };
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

    bool ReviewAndDecline(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer)
    {
        const TArray<FDeploymentRow> Rows = {{Offer.Members[0].ModelId, TEXT("26.25"), TEXT("57.46"), TEXT("180")}};
        auto Review = [&]()
        {
            return Draft.ReviewChargeDecline(State, Rows) && Draft.Stage == FDeploymentDraft::EStage::Review &&
                Draft.PlacementChoice() == ELiveCorePlacementChoice::DeclineCharge && Draft.Poses.IsEmpty() &&
                Draft.Offer && Draft.Offer->Matches(Offer) && LiveCoreProtocol::CanDeclineChargeMove(State, *Draft.Offer) &&
                !State.bBusy && NoReceipt(State) && Requests.Posts == 0;
        };
        if (Step == EStep::FirstB)
        {
            GameId = Offer.GameId;
            if (!Review()) { return Finish(TEXT("B could not review declining without a path.")); }
            Draft = FDeploymentDraft(); // The panel's Cancel.
            if (!DraftEmpty() || !Draft.Review(Offer, Rows) || Draft.Poses.Num() != 1 ||
                Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered || Draft.ReviewChargeDecline(State, Rows))
            { return Finish(TEXT("Cancel did not restore the independent path editor.")); }
            Draft.Edit();
            if (!Review()) { return Finish(TEXT("Editing the path did not allow a fresh no-move review.")); }
            Stale = Draft; // Keep a test-only copy of the old confirmation, separate from the panel.
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        // Reopening can reuse a delivery number. An identical request still needs a new review.
        if (!Stale.Offer || !Stale.Offer->Matches(Offer) || Offer.ChargeDelivery == Stale.Offer->ChargeDelivery ||
            LiveCoreProtocol::CanDeclineChargeMove(State, *Stale.Offer) || Stale.ConfirmChargeDecline(*Session) ||
            State.bBusy || Requests.Posts || !NoReceipt(State))
        { return Finish(TEXT("Handoff or refresh changed the offer or left the old decline usable.")); }
        if (!Review()) { return Finish(TEXT("The current offer could not be reviewed again.")); }
        if (Step == EStep::ReturnB)
        {
            Stale = Draft;
            DeliveryB = State.ProjectionVersion;
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !DraftEmpty() || Requests.Posts)
            { return Finish(TEXT("Refresh retained the review or sent a command.")); }
            return false;
        }
        if (Step != EStep::RefreshedB || State.ProjectionVersion <= DeliveryB)
        { return Finish(TEXT("Expected a new delivery after B refreshed.")); }
        DeliveryB = State.ProjectionVersion;
        Stale = FDeploymentDraft();
        Step = EStep::ResultB;
        if (!Draft.ConfirmChargeDecline(*Session) || !State.bBusy || Requests.Posts != 1 ||
            !Cleared(State) || !DraftEmpty() || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked decline dispatch with the previous editor cleared.")); }
        return false;
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
            Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer && Draft.Error.IsEmpty();
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.Deployment && !State.ChargeTarget && !State.ChargeRoll && !State.Impact;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !DraftEmpty() || !NoReceipt(State) ||
            Requests.Posts != (Next == EStep::ResultA ? 1 : 0))
        { return Finish(TEXT("Handoff retained the review, choices or receipt, or sent a command.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, GameId) || State.Deployment ||
            State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            !Exact(State.Phase, TEXT("battle / charge")) ||
            !Exact(State.RequestType, TEXT("submit_stratagem_target_proposal")))
        { return Finish(TEXT("Expected a fresh stratagem target request with no remaining Charge Move controls.")); }
        if (!bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryB || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
                State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected B to wait for A after one committed HTTP 200 decline.")); }
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        // The two public histories identify the reaction. Do not answer it here.
        const auto* Target = LiveCoreProtocol::ReviewableIntoTheFray(State);
        if (State.DecisionPresentation != Presentation::HeroicIntervention || !LiveCoreProtocol::CanDeclineHeroic(State) ||
            !Target || Target->Cost != 2 || !Exact(Target->UnitId, TEXT("vehicles-a:kharn-the-betrayer")) ||
            LiveCoreProtocol::ReviewableStratagem(State) || !NoReceipt(State))
        { return Finish(TEXT("Expected A's unanswered Heroic Intervention with a free decline and a 2 CP proposal.")); }
        Test->AddInfo(TEXT("B declined once. All three models, wounds, CP and VP stayed fixed. A's reaction awaits input."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id, GameId;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FDeploymentDraft Draft, Stale;
    uint64 DeliveryB = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairDecline494RealTest,
    "Warhammer.LiveCore.Charge.PairDecline494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairDecline494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    // WH_P4PAIRDECLINE494_DISPOSABLE_SESSION uses the same fixture prefix as PairMoveGame.
    if (!ReadGame(*this, PairDeclineGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FPairDeclineCheck(this, Id));
    return true;
}
#endif
