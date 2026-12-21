#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreVehicleAdvanceIntegration
{
using LiveCoreSnap494Integration::Exact;
using LiveCoreSnap494Integration::PlayerA;
using LiveCoreSnap494Integration::PlayerB;
using LiveCoreSnap494Integration::Presentation;
using Warhammer::LiveCore::FDeploymentDraft;

struct FRoute
{
    const TCHAR* Variable;
    const TCHAR* Prefix;
    const TCHAR* Unit;
    const TCHAR* Model;
    bool bOval;
    double StartX, EndX, Y;
};

constexpr FRoute RectRoute{
    TEXT("WH_P4RECTADV_DISPOSABLE_SESSION"), TEXT("session-p4rectadv-"),
    TEXT("vehicles-a:khorne-lord-of-skulls"), TEXT("vehicles-a:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001"),
    false, 10.0, 21.5, 57.4};
constexpr FRoute OvalRoute{
    TEXT("WH_P4OVALADV_DISPOSABLE_SESSION"), TEXT("session-p4ovaladv-"),
    TEXT("vehicles-a:forgefiend-1"), TEXT("vehicles-a:forgefiend-1:000002638:forgefiend:001"),
    true, 11.5, 17.5, 58.0};
constexpr TCHAR UnitB[] = TEXT("vehicles-b:khorne-lord-of-skulls");
constexpr TCHAR ModelB[] = TEXT("vehicles-b:khorne-lord-of-skulls:000002642:khorne-lord-of-skulls:001");

// prepare_p4_vehicle_advance.py leaves A's roll settled. Only the reviewed path is submitted here.
class FVehicleAdvanceCheck final : public IAutomationLatentCommand
{
public:
    FVehicleAdvanceCheck(FAutomationTestBase* InTest, FString InId, const FRoute& InRoute)
        : Test(InTest), Id(MoveTemp(InId)), Route(InRoute), Started(FPlatformTime::Seconds()) {}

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
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Vehicle Advance timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::OpenB && Step != EStep::ResultB && Step != EStep::RefreshResultB;
        const bool bMoved = Step >= EStep::ResultA;
        if (Requests.bUnexpected || Requests.Posts != (bMoved ? 1 : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / movement")) ||
            State.RequestId.IsEmpty() || State.SessionRevision != State.ProjectionRevision ||
            !Exact(State.RequestType, bMoved ? TEXT("select_movement_unit") : TEXT("submit_movement_proposal")) ||
            State.Shooting || State.Melee || State.Overwatch || State.RangerReaction || State.BattleFocus || !Empty(Draft))
        { return Finish(TEXT("Expected a current Movement view, a cleared draft and only the intended command.")); }
        if (!(bA && bMoved) && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected command outcome before confirmation or across handoff.")); }
        if ((Step == EStep::RefreshA || Step == EStep::RefreshResultA || Step == EStep::RefreshResultB) &&
            (State.ProjectionVersion <= Delivery || State.ProjectionRevision != RefreshRevision ||
             !Exact(State.RequestId, RefreshRequest)))
        { return Finish(TEXT("Refresh must deliver the same viewer's unchanged decision and revision.")); }

        const int32 Mover = VehicleIndex(State, true, bMoved);
        const int32 Other = VehicleIndex(State, false, bMoved);
        if (State.Models.Num() != 2 || State.UnplacedModelCount != 0 || Mover == INDEX_NONE || Other == INDEX_NONE)
        { return Finish(TEXT("Unexpected vehicle membership, support, position or facing.")); }
        const int32 ExpectedCP = bMoved ? 2 : 1;
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != ExpectedCP || State.PublicPoints->CommandB != ExpectedCP)
        { return Finish(TEXT("Expected 1 CP each before Advance and 2 CP each at B's Movement choice.")); }

        // Request aliases and visible-event revisions belong to separate player histories.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        {
            Before = {State.RequestId, State.ProjectionRevision, State.PublicPoints->VictoryA, State.PublicPoints->VictoryB};
        }
        if (State.PublicPoints->VictoryA != Before.VictoryA || State.PublicPoints->VictoryB != Before.VictoryB)
        { return Finish(TEXT("The public victory points changed during Advance.")); }
        if (bMoved) { return Result(State, Before, bA, Mover, Other); }
        if (!Exact(State.RequestId, Before.Request) || State.ProjectionRevision != Before.Revision || !State.Options.IsEmpty())
        { return Finish(TEXT("Expected the original unanswered Advance proposal.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment)
            { return Finish(TEXT("B received A's Advance controls.")); }
            return Handoff(PlayerA, EStep::ReturnA);
        }
        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment ||
            !MatchesMover(State, State.Models[Mover]))
        { return Finish(TEXT("Expected A's settled Advance, original support and direct path editor.")); }

        const auto& Offer = State.Deployment.GetValue();
        if (Step == EStep::OpenA) { Original = Offer; }
        if (!Offer.Matches(Original) || Offer.AdvanceBonusInches != Original.AdvanceBonusInches ||
            !Exact(Offer.AdvanceRollDigest, Original.AdvanceRollDigest))
        { return Finish(TEXT("Refresh or handoff changed A's proposal or settled Advance roll.")); }
        const FString X = FString::Printf(TEXT("%g"), Route.EndX);
        const FString Y = FString::Printf(TEXT("%g"), Route.Y);
        if (!Draft.Review(Offer, {{Offer.Members[0].ModelId, X, Y, TEXT("0")}}) || !Reviewed(Offer))
        { return Finish(TEXT("Could not review the direct vehicle Advance.")); }
        if (Step == EStep::OpenA)
        {
            // Exercise stale recovery locally. A matching bonus cannot substitute for the original roll.
            auto Stale = Draft;
            Stale.Stage = FDeploymentDraft::EStage::Submitted;
            Stale.Offer->AdvanceRollDigest += TEXT("-stale");
            Stale.OnSessionChanged(State);
            if (!Empty(Stale) || Requests.Posts) { return Finish(TEXT("A stale Advance draft survived recovery.")); }
            return Refresh(EStep::RefreshA);
        }
        if (Step == EStep::RefreshA) { return Handoff(PlayerB, EStep::OpenB); }

        Draft.Edit();
        if (Draft.Stage != FDeploymentDraft::EStage::Editing || Draft.Offer || !Draft.Poses.IsEmpty() ||
            Draft.Rows.Num() != 1 || !Exact(Draft.Rows[0].ModelId, Route.Model) || !Exact(Draft.Rows[0].X, X) ||
            !Exact(Draft.Rows[0].Y, Y) || !Exact(Draft.Rows[0].Facing, TEXT("0")) || !Draft.Rows[0].Waypoints.IsEmpty() ||
            !Draft.Review(Offer, Draft.Rows) || !Reviewed(Offer) || Requests.Posts || State.bBusy ||
            !Offer.Matches(Original) || VehicleIndex(State, true, false) == INDEX_NONE)
        { return Finish(TEXT("Editing must preserve A's destination, settled roll and original placed vehicle.")); }

        // Dispatch clears the current offer synchronously. Keep the final review by value.
        const auto ReviewedOffer = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Delivery = State.ProjectionVersion;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(ReviewedOffer, Poses) || Requests.Posts != 1 || !State.bBusy ||
            !Cleared(State) || Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked Advance dispatch with the editor cleared.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, ResultA, RefreshResultA, ResultB, RefreshResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        int32 VictoryA = INDEX_NONE, VictoryB = INDEX_NONE;
    };

    int32 VehicleIndex(const FLiveCoreState& State, bool bOwnerA, bool bMoved) const
    {
        const FVector Position = bOwnerA ? FVector(bMoved ? Route.EndX : Route.StartX, Route.Y, 0.0)
                                         : FVector(40.0, 57.4, 0.0);
        return State.Models.IndexOfByPredicate([&](const FLiveCoreModel& Model)
        {
            if (!Exact(Model.OwnerPlayerId, bOwnerA ? PlayerA : PlayerB) || !Exact(Model.Id, bOwnerA ? Route.Model : ModelB) ||
                !Exact(Model.PlacedUnitId, bOwnerA ? Route.Unit : UnitB) || !Model.PositionInches.Equals(Position, 1.e-9) ||
                Model.FacingDegrees != (bOwnerA ? 0.0 : 180.0) || Model.RadiusInches != 0.0) { return false; }
            if (bOwnerA && Route.bOval)
            {
                return !Model.Rectangle && Model.Ellipse && Model.Ellipse->RotationDegrees == 0.0 &&
                    FMath::IsNearlyEqual(Model.Ellipse->LengthInches, 120.0 / 25.4, 1.e-12) &&
                    FMath::IsNearlyEqual(Model.Ellipse->WidthInches, 92.0 / 25.4, 1.e-12);
            }
            return !Model.Ellipse && Model.Rectangle && Model.Rectangle->RotationDegrees == 0.0 &&
                Model.Rectangle->LengthInches == 7.5 && Model.Rectangle->WidthInches == 5.0;
        });
    }

    bool MatchesMover(const FLiveCoreState& State, const FLiveCoreModel& Mover) const
    {
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsAdvance() || Offer.IsNormalMove() || !Offer.IsPathMove() || !Offer.RequiresPlacedStart() ||
            Offer.IsEllipticalAdvance() != Route.bOval || Offer.IsRectangularAdvance() != !Route.bOval ||
            Offer.SupportsWaypoints() || Offer.AllowsStay() || !Offer.HasPlacementContext() || !Offer.RequiresOrdinaryBoard() ||
            !Exact(Offer.ProposalKind(), TEXT("advance")) || !Exact(Offer.MovementMode(), TEXT("advance")) ||
            Offer.AdvanceBonusInches < 1 || Offer.AdvanceBonusInches > 6 || Offer.AdvanceRollDigest.IsEmpty() ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Id, TEXT("session-") + Offer.GameId) ||
            !Exact(Offer.SessionId, Id) || !Exact(Offer.PlayerId, PlayerA) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || !Exact(Offer.ArmyId, TEXT("vehicles-a")) ||
            !Exact(Offer.UnitId, Mover.PlacedUnitId) || Offer.ProposalDigest.IsEmpty() ||
            Offer.OrdinaryBoardDigest.IsEmpty() || Offer.Members.Num() != 1) { return false; }
        const auto& Member = Offer.Members[0];
        return Exact(Member.ModelId, Mover.Id) && Member.HasSupport() && Member.Rectangle == Mover.Rectangle &&
            Member.Ellipse == Mover.Ellipse && !Member.PlacedPoseDigest.IsEmpty() &&
            FVector(Member.StartInches, 0.0) == Mover.PositionInches && Member.StartFacingDegrees == Mover.FacingDegrees;
    }

    bool Reviewed(const FLiveCoreDeploymentRequest& Offer) const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer && Draft.Offer->Matches(Offer) &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && Draft.Poses.Num() == 1 &&
            Exact(Draft.Poses[0].ModelId, Route.Model) && Draft.Poses[0].FacingDegrees == 0.0 &&
            Draft.Poses[0].PositionInches.Equals(FVector2D(Route.EndX, Route.Y), 1.e-9) && Draft.Poses[0].Waypoints.IsEmpty();
    }

    static bool Empty(const FDeploymentDraft& Value)
    {
        return Value.Stage == FDeploymentDraft::EStage::Editing && !Value.Offer && Value.Rows.IsEmpty() &&
            Value.Poses.IsEmpty() && Value.Error.IsEmpty() && Value.PlacementChoice() == ELiveCorePlacementChoice::Offered;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return LiveCoreSnap494Integration::ClearedOffer(State) && !State.Deployment && !State.Melee &&
            !State.Overwatch && !State.RangerReaction && !State.BattleFocus;
    }

    bool Refresh(EStep Next)
    {
        const auto& State = Session->GetState();
        RefreshRequest = State.RequestId;
        RefreshRevision = State.ProjectionRevision;
        Delivery = State.ProjectionVersion;
        Step = Next;
        Session->Refresh();
        if (!State.bBusy || !Cleared(State) || !Empty(Draft) || Session->CanBeginPlayerHandoff() ||
            Requests.Posts != (Step == EStep::RefreshA ? 0 : 1))
        { return Finish(TEXT("Refresh retained stale controls or submitted a command.")); }
        return false;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        const auto& State = Session->GetState();
        if (!LiveCoreSnap494Integration::PrivateHandoff(*Session, State, Target) || !Cleared(State) || !Empty(Draft) ||
            State.bBusy || State.bLastCommandHasOutcome || State.AcceptedActionCount || Warhammer::LiveCore::CanInspect(State) ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("The private handoff did not clear the previous player's view and draft.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA, int32 Mover, int32 Other)
    {
        const int32 Reads = Step == EStep::ResultA ? 1 : Step == EStep::RefreshResultA ? 2 : Step == EStep::ResultB ? 3 : 4;
        if (Requests.ProjectionsAfterPost != Reads || !FLiveCoreSnap494TestAccess::SameGame(*Session, Original.GameId) ||
            State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) || State.Deployment)
        { return Finish(TEXT("Expected a fresh Movement decision with the Advance editor cleared.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= Delivery || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one HTTP 200 accepted and committed Advance in A's view.")); }
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("A received B's Movement controls.")); }
            if (Step == EStep::ResultA) { return Refresh(EStep::RefreshResultA); }
            return Handoff(PlayerB, EStep::ResultB);
        }
        const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bAvailable || !Exact(State.Options[0].Id, UnitB) ||
            Members.Num() != 1 || Members[0] != Other || Warhammer::LiveCore::FocusForModel(State, Other) != 0 ||
            Warhammer::LiveCore::FocusForModel(State, Mover) != INDEX_NONE)
        { return Finish(TEXT("Expected only B's unchanged Lord of Skulls as the unanswered Movement choice.")); }
        if (Step == EStep::ResultB) { return Refresh(EStep::RefreshResultB); }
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
    FRoute Route;
    double Started;
    FLiveCoreSnap494TestAccess Requests;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
    FString RefreshRequest;
    int64 RefreshRevision = -1;
    uint64 Delivery = 0;
};

bool Run(FAutomationTestBase& Test, const FRoute& Route)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(Route.Variable);
    const FString Prefix = Route.Prefix;
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core493 ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { Test.AddError(TEXT("Prepare a fresh vehicle Advance on Core 49.3.0 at loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FVehicleAdvanceCheck(&Test, Id, Route));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectAdvanceRealTest,
    "Warhammer.LiveCore.Integration.RectAdvance", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRectAdvanceRealTest::RunTest(const FString& Parameters)
{
    return LiveCoreVehicleAdvanceIntegration::Run(*this, LiveCoreVehicleAdvanceIntegration::RectRoute);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalAdvanceRealTest,
    "Warhammer.LiveCore.Integration.OvalAdvance", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreOvalAdvanceRealTest::RunTest(const FString& Parameters)
{
    return LiveCoreVehicleAdvanceIntegration::Run(*this, LiveCoreVehicleAdvanceIntegration::OvalRoute);
}
#endif
