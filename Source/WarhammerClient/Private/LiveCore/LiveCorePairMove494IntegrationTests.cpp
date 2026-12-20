#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
using Warhammer::LiveCore::FDeploymentDraft;

// Preparation commits both targets. Only B's reviewed ground path goes to Core here.
class FPairMoveCheck final : public IAutomationLatentCommand
{
public:
    FPairMoveCheck(FAutomationTestBase* InTest, FString InId)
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
        { return Finish(TEXT("Two-target Charge Move timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::ReturnA || Step == EStep::ResultA;
        const bool bMoved = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bMoved ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bMoved ? (bA ? 2 : 1) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / charge")) ||
            State.RequestId.IsEmpty() || State.ChargeTarget || State.ChargeRoll || !DraftEmpty() ||
            !State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 2 || State.PublicPoints->CommandB != 2)
        { return Finish(TEXT("Expected a fresh Charge view with 2 CP each and only the intended command.")); }
        if (Step != EStep::ResultB && (State.bLastCommandHasOutcome || State.bLastCommandAccepted ||
            State.bLastCommandCommitted || State.AcceptedActionCount != 0))
        { return Finish(TEXT("Unexpected command before confirmation or across handoff.")); }

        const auto* Charger = Model(State, PlayerB, TEXT("vehicles-b:khorne-lord-of-skulls"),
            FVector(bMoved ? 26.25 : 29.5, 57.46, 0), 180, 24);
        const auto* Hero = Model(State, PlayerA, TEXT("vehicles-a:kharn-the-betrayer"), FVector(21.1, 54, 0), 0, 5);
        const auto* Lord = Model(State, PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24);
        if (State.Models.Num() != 3 || State.UnplacedModelCount != 0 || !Charger || !Hero || !Lord ||
            !Charger->Rectangle || !Lord->Rectangle || Exact(Charger->Id, Hero->Id) ||
            Exact(Charger->Id, Lord->Id) || Exact(Hero->Id, Lord->Id))
        { return Finish(TEXT("Unexpected model inventory, health, location or facing.")); }

        // Model and decision identities belong to each viewer's projection stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::FirstB)
        {
            Before = {State.RequestId, State.ProjectionRevision, Charger->Id, Hero->Id, Lord->Id,
                State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        if (!Exact(Before.Charger, Charger->Id) || !Exact(Before.Hero, Hero->Id) || !Exact(Before.Lord, Lord->Id) ||
            Before.VictoryA != State.PublicPoints->VictoryA || Before.VictoryB != State.PublicPoints->VictoryB)
        { return Finish(TEXT("A model identity or VP balance changed during the Charge Move.")); }
        if (bMoved) { return Result(State, Before, bA); }
        if (!Exact(State.RequestType, TEXT("submit_movement_proposal")) || !State.Options.IsEmpty() ||
            !Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision)
        { return Finish(TEXT("Expected the same unanswered movement request.")); }
        if (bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment)
            { return Finish(TEXT("A received B's Charge Move controls.")); }
            return Handoff(State, PlayerB, Step == EStep::OpenA ? EStep::FirstB : EStep::ReturnB);
        }
        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment)
        { return Finish(TEXT("Expected B's Charge Move editor.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsChargeMove() || !Offer.IsPathMove() || !Offer.HasPlacementContext() || Offer.Members.Num() != 1 ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Offer.SessionId, Id) ||
            !Exact(Offer.PlayerId, PlayerB) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || !Exact(Offer.UnitId, Charger->PlacedUnitId) ||
            !Offer.bTwoReachable || !Exact(Offer.ChargeTargetId, Hero->PlacedUnitId) ||
            !Exact(Offer.SecondChargeTargetId, Lord->PlacedUnitId) || !FMath::IsFinite(Offer.ChargeLimitInches) ||
            Offer.ChargeLimitInches < 4.0 || Offer.ChargeLimitInches > 12.0)
        { return Finish(TEXT("Expected B's vehicle, both committed targets in order and the issued Charge limit.")); }
        const auto& Member = Offer.Members[0];
        if (!Exact(Member.ModelId, Charger->Id) || !(Member.Rectangle == Charger->Rectangle) ||
            FVector(Member.StartInches, 0.0) != Charger->PositionInches || Member.StartFacingDegrees != Charger->FacingDegrees)
        { return Finish(TEXT("The path start or support differs from B's vehicle.")); }
        if (Step == EStep::FirstB)
        {
            Original = Offer;
            DeliveryB = State.ProjectionVersion;
            if (!Review(Offer)) { return Finish(TEXT("B could not review the straight Charge path.")); }
            Draft = FDeploymentDraft(); // The panel's local Cancel.
            if (!DraftEmpty() || Requests.Posts || State.bBusy || !State.Deployment ||
                !State.Deployment->Matches(Original) || !Review(Offer))
            { return Finish(TEXT("Cancel failed to clear the review or changed B's offer.")); }
            Step = EStep::RefreshedB;
            Session->Refresh();
            if (!State.bBusy || Requests.Posts || !Cleared(State) || !DraftEmpty())
            { return Finish(TEXT("Refresh retained the path review or sent a command.")); }
            return false;
        }
        if (!Offer.Matches(Original) || !Review(Offer))
        { return Finish(TEXT("Expected a fresh review of the unchanged two-target Charge Move.")); }
        if (Step == EStep::RefreshedB)
        {
            if (State.ProjectionVersion <= DeliveryB) { return Finish(TEXT("Refresh did not deliver a new view.")); }
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        // Dispatch invalidates the current editor synchronously. Keep the reviewed inputs by value.
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        DeliveryB = State.ProjectionVersion;
        Step = EStep::ResultB;
        if (!Session->SubmitDeployment(Reviewed, Poses, Choice) || Requests.Posts != 1 || !State.bBusy ||
            !Cleared(State) || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked Charge Move dispatch with the editor cleared.")); }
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

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        const FString& ModelId = Offer.Members[0].ModelId;
        return Draft.Review(Offer, {{ModelId, TEXT("26.25"), TEXT("57.46"), TEXT("180")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer && Draft.Offer->Matches(Offer) &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && Draft.Poses.Num() == 1 &&
            Exact(Draft.Poses[0].ModelId, ModelId) && Draft.Poses[0].PositionInches.Equals(FVector2D(26.25, 57.46), 1.e-9) &&
            Draft.Poses[0].FacingDegrees == 180.0 && Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
            Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && !State.Deployment && !State.ChargeTarget && !State.ChargeRoll && !State.Impact;
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !Cleared(State) || !DraftEmpty() ||
            State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 || Requests.Posts != (Next == EStep::ResultA ? 1 : 0))
        { return Finish(TEXT("Handoff retained the previous review, choices or receipt, or sent a command.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    // The two-view history check binds the two identically labelled choices to different enemies.
    static bool StratagemChoices(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3) { return false; }
        TSet<FString> Ids;
        for (const auto& Option : State.Options)
        {
            const bool bDecline = Exact(Option.Id, TEXT("decline_stratagem_window"));
            if (!Option.bAvailable || Option.Id.IsEmpty() || Ids.Contains(Option.Id) ||
                !Exact(Option.Label, bDecline ? TEXT("Decline Stratagem Window") : TEXT("Crushing Impact")))
            { return false; }
            Ids.Add(Option.Id);
        }
        return Ids.Contains(TEXT("decline_stratagem_window"));
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (!FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId) ||
            State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            !Exact(State.RequestType, TEXT("use_stratagem")) || State.Deployment)
        { return Finish(TEXT("Expected B's next unanswered stratagem request without the Charge Move editor.")); }
        if (!bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryB || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || !StratagemChoices(State))
            { return Finish(TEXT("Expected one committed HTTP 200 Charge Move and B's two Crushing Impact options and decline.")); }
            return Handoff(State, PlayerA, EStep::ResultA);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() || State.Impact)
        { return Finish(TEXT("A must wait without B's stratagem controls.")); }
        Test->AddInfo(TEXT("B moved 3.25 inches against both targets once. Both players retain 2 CP. Crushing Impact is unanswered."));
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
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    uint64 DeliveryB = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePairMove494RealTest,
    "Warhammer.LiveCore.Charge.PairMove494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePairMove494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, PairMoveGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FPairMoveCheck(this, Id));
    return true;
}
#endif
