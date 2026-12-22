#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "Misc/Parse.h"

namespace LiveCoreSnap494Integration
{
// prepare_p4_rapid_paid494.py --prepare-paid already paid for the target at decision 39.
// Open B first so that each player's request, revision and board have their own baseline.
class FRapidPlacement494Check final : public IAutomationLatentCommand
{
    using FDraft = Warhammer::LiveCore::FDeploymentDraft;
    enum class EStep { OpenB, ReviewA, ResultA, ResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
    };
    static constexpr TCHAR Endpoint[] = TEXT("http://127.0.0.1:19159");
    static constexpr TCHAR Vehicle[] = TEXT("army-alpha:strategic-reserve-unit");
    static constexpr TCHAR ScoutsB[] = TEXT("army-beta:scout-redeploy-unit");

public:
    FRapidPlacement494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Draft.OnSessionChanged(Session->GetState());
                Requests.CaptureReceipt(Session->GetState());
            });
            Session->OpenExistingSession(Endpoint, Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 180.0)
        { return Finish(TEXT("Rapid Ingress placement timed out. Retire this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::ReviewA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.RequestsSeen != ExpectedRequests ||
            Requests.Posts != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return Finish(TEXT("Expected only player reads and one placement POST.")); }
        if (!Warhammer::LiveCore::CanInspect(State) || !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() ||
            State.bCanReconcile || State.bDisplayDeclineSnapshot || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.Endpoint, Endpoint) ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            State.RequestId.IsEmpty() || Exact(State.RequestId, TEXT("hidden-request")) || !Blank())
        { return Finish(TEXT("Expected a fresh player projection of the prepared game with an empty draft.")); }
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 3 || State.PublicPoints->CommandB != 4 ||
            State.PublicPoints->VictoryA || State.PublicPoints->VictoryB ||
            State.MovementOrder || State.Melee || State.Shooting || State.Overwatch || State.Counteroffensive ||
            State.RequiresDeclineReview() || State.CurrentDecline() ||
            LiveCoreProtocol::CanReviewDecline(State) || LiveCoreProtocol::ReviewableRapidIngress(State))
        { return Finish(TEXT("Expected 3 CP for A, 4 CP for B, zero VP and no further reaction.")); }
        if (Step != EStep::ResultA && !NoReceipt(State))
        { return Finish(TEXT("A new player view must not inherit a command receipt.")); }

        auto& Before = bA ? BeforeA : BeforeB;
        if (bAfter) { return Result(State, Before, bA); }
        if (!Exact(State.Phase, TEXT("battle / movement")) || !Exact(State.RequestType, TEXT("submit_placement_proposal")) ||
            !Exact(State.PlayerHeader(), bA ? TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A") :
                TEXT("PLAYER B   /   R2   /   TURN B   /   ACT A")) ||
            !State.Options.IsEmpty() || !InitialBoard(State))
        { return Finish(TEXT("Expected A's required placement during B's second Movement with 13 models placed.")); }
        Before = {State.RequestId, State.ProjectionRevision, State.Models};
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment || State.RapidPlacement)
            { return Finish(TEXT("B must wait without A's placement controls.")); }
            return Handoff(State, PlayerA, EStep::ReviewA);
        }
        return Place(State);
    }

private:
    static bool InitialBoard(const FLiveCoreState& State)
    {
        if (State.Models.Num() != 13 || State.UnplacedModelCount != 1) { return false; }
        int32 ScoutsOnA = 0, ScoutsOnB = 0, Deep = 0;
        TSet<FString> Seen;
        for (const auto& Model : State.Models)
        {
            if (Model.Id.IsEmpty() || Seen.Contains(Model.Id) || !Model.Wounds ||
                Model.Wounds->Starting != 2 || Model.Wounds->Remaining != 2) { return false; }
            Seen.Add(Model.Id);
            if (Exact(Model.OwnerPlayerId, PlayerB) && Exact(Model.PlacedUnitId, ScoutsB)) { ++ScoutsOnB; }
            else if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:scout-redeploy-unit")))
            { ++ScoutsOnA; }
            else if (Exact(Model.OwnerPlayerId, PlayerA) && Exact(Model.PlacedUnitId, TEXT("army-alpha:deep-strike-unit")))
            { ++Deep; }
            else { return false; }
        }
        return ScoutsOnA == 5 && ScoutsOnB == 5 && Deep == 3;
    }

    bool Blank() const
    {
        return Draft.Stage == FDraft::EStage::Editing && !Draft.Offer && Draft.Rows.IsEmpty() &&
            Draft.Poses.IsEmpty() && Draft.Error.IsEmpty() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered;
    }

    bool Place(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != Presentation::Deployment || !State.RapidPlacement || !State.Deployment)
        { return Finish(TEXT("A needs the paid Rapid Ingress editor.")); }
        const auto& Offer = *State.Deployment;
        if (Offer.RapidPlacement != State.RapidPlacement || !Offer.HasPlacementContext() || !Offer.IsStrategicReserves() ||
            Offer.ArrivalMethods || Offer.RequiresPlacedStart() || Offer.SupportsWaypoints() || Offer.Members.Num() != 1 ||
            !Exact(Offer.UnitId, Vehicle) || !Exact(Offer.PlayerId, PlayerA) || !Exact(Offer.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision)
        { return Finish(TEXT("Expected the single issued Strategic Reserves placement without path or method choices.")); }
        const auto& Member = Offer.Members[0];
        if (Member.ModelId.IsEmpty() || !Member.HasSupport() || Member.Rectangle || Member.Ellipse ||
            !Member.PlacedPoseDigest.IsEmpty() || State.Models.ContainsByPredicate([&](const FLiveCoreModel& Row)
            { return Exact(Row.Id, Member.ModelId); }))
        { return Finish(TEXT("The reserve vehicle must still be unplaced.")); }

        const Warhammer::LiveCore::FDeploymentRow Row{Member.ModelId, TEXT("7"), TEXT("57"), TEXT("0")};
        if (!Draft.Review(Offer, {Row}) || Draft.Stage != FDraft::EStage::Review || !Draft.Offer ||
            !Draft.Offer->Matches(Offer) || Draft.PlacementChoice() != ELiveCorePlacementChoice::Offered ||
            Draft.Poses.Num() != 1 || !Exact(Draft.Poses[0].ModelId, Member.ModelId) ||
            Draft.Poses[0].PositionInches != FVector2D(7, 57) || Draft.Poses[0].FacingDegrees != 0 ||
            !Draft.Poses[0].Waypoints.IsEmpty() || Requests.RequestsSeen != ExpectedRequests || Requests.Posts || State.bBusy)
        { return Finish(TEXT("Review must freeze only the vehicle pose locally.")); }

        // Use the HUD's frozen copies. The session clears the draft synchronously on dispatch.
        const auto Reviewed = *Draft.Offer;
        const auto Poses = Draft.Poses;
        const auto Choice = Draft.PlacementChoice();
        VehicleId = Member.ModelId;
        Radius = Member.RadiusInches;
        DeliveryA = State.ProjectionVersion;
        Draft.Stage = FDraft::EStage::Submitted;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(Reviewed, Poses, Choice) || !State.bBusy || !ClearedOffer(State) ||
            State.RapidPlacement || State.Deployment || !Blank() || Session->CanBeginPlayerHandoff() ||
            Session->CanRefresh() || Requests.bUnexpected || Requests.Posts != 1 ||
            Requests.RequestsSeen != ExpectedRequests + 1)
        { return Finish(TEXT("Expected one locked placement dispatch and no remaining editor.")); }
        ExpectedRequests += 2; // Placement POST and A's receipt-bound projection.
        return false;
    }

    bool Arrived(const FLiveCoreState& State, const FBefore& Before) const
    {
        if (State.Models.Num() != 14 || State.UnplacedModelCount) { return false; }
        for (const auto& Prior : Before.Models)
        {
            const auto* Now = State.Models.FindByPredicate([&](const FLiveCoreModel& Row) { return Exact(Row.Id, Prior.Id); });
            if (!Now || !Exact(Now->OwnerPlayerId, Prior.OwnerPlayerId) || !Exact(Now->PlacedUnitId, Prior.PlacedUnitId) ||
                Now->PositionInches != Prior.PositionInches || Now->FacingDegrees != Prior.FacingDegrees ||
                Now->RadiusInches != Prior.RadiusInches || !(Now->Rectangle == Prior.Rectangle) || !(Now->Ellipse == Prior.Ellipse) ||
                !Now->Wounds || Now->Wounds->Starting != 2 || Now->Wounds->Remaining != 2) { return false; }
        }
        const auto* New = State.Models.FindByPredicate([&](const FLiveCoreModel& Row) { return Exact(Row.Id, VehicleId); });
        return New && Exact(New->OwnerPlayerId, PlayerA) && Exact(New->PlacedUnitId, Vehicle) &&
            New->PositionInches == FVector(7, 57, 0) && New->FacingDegrees == 0 && New->RadiusInches == Radius &&
            !New->Rectangle && !New->Ellipse && New->Wounds && New->Wounds->Starting == 12 && New->Wounds->Remaining == 12;
    }

    bool Result(const FLiveCoreState& State, const FBefore& Before, bool bA)
    {
        if (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request) ||
            State.Deployment || State.RapidPlacement || !Exact(State.Phase, TEXT("battle / shooting")) ||
            !Exact(State.RequestType, TEXT("select_shooting_unit")) ||
            !Exact(State.PlayerHeader(), bA ? TEXT("PLAYER A   /   R2   /   TURN B   /   ACT B") :
                TEXT("PLAYER B   /   R2   /   TURN B   /   ACT B")))
        { return Finish(TEXT("Expected B's unanswered Shooting unit choice after the placement.")); }
        if (!Arrived(State, Before))
        { return Finish(TEXT("Expected the reviewed vehicle at (7,57,0) facing 0 and 13 unchanged models.")); }
        if (bA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= DeliveryA || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 ||
                !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected one committed HTTP 200 placement and A waiting without B's choices.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        const int32 Scout = State.Options.IndexOfByPredicate([](const auto& Option) { return Exact(Option.Id, ScoutsB); });
        const int32 End = State.Options.IndexOfByPredicate([](const auto& Option)
            { return Exact(Option.Id, TEXT("complete_shooting_phase")); });
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            Scout == INDEX_NONE || End == INDEX_NONE || !State.HasAvailableOption(ScoutsB) ||
            !State.HasAvailableOption(State.Options[End].Id) || !State.Options[Scout].SkippedShootingUnitIds.IsEmpty() ||
            Warhammer::LiveCore::FocusMembers(State, Scout).Num() != 5 || !Warhammer::LiveCore::FocusMembers(State, End).IsEmpty() ||
            State.Options[End].SkippedShootingUnitIds.Num() != 1 || !Exact(State.Options[End].SkippedShootingUnitIds[0], ScoutsB))
        { return Finish(TEXT("Expected only B's five Scouts and End Shooting. Neither choice was submitted.")); }
        Test->AddInfo(TEXT("RapidPlacement494 PASS posts=1 http=200 cp_a=3 cp_b=4 placed=14 reserve=0 pose=7,57,0,0 shooting_b=unanswered"));
        return Finish(nullptr);
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            !State.AcceptedActionCount && State.LastOutcomeCode.IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Viewer) || State.BattleTurn || State.Deployment || State.RapidPlacement ||
            State.RapidIngress || State.UnplacedModelCount || !NoReceipt(State) || !Blank() ||
            !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || State.bHasSession || !State.Phase.IsEmpty() ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion ||
            State.LastHttpStatus || !State.Objectives.IsEmpty() || !State.TacticalCards.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || Requests.RequestsSeen != ExpectedRequests)
        { return Finish(TEXT("The curtain must clear the outgoing view without sending a request before Ready.")); }
        Step = Next;
        ExpectedRequests += 2; // The next viewer's metadata and projection.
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
    EStep Step = EStep::OpenB;
    int32 ExpectedRequests = 2;
    FBefore BeforeA, BeforeB;
    FDraft Draft;
    FString VehicleId;
    double Radius = 0;
    uint64 DeliveryA = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidPlacement494RealTest,
    "Warhammer.LiveCore.Movement.RapidPlacement494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreRapidPlacement494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RAPIDPAID494_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-unreal-live-");
    FGuid Suffix;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        FParse::Param(FCommandLine::Get(), TEXT("DelayedSpectator")) ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4TURN494_DISPOSABLE_SESSION")).IsEmpty() ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4RAPID494_DISPOSABLE_SESSION")).IsEmpty() ||
        Id.Len() != Prefix.Len() + 32 || !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Exact(Id, Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower()))
    { AddError(TEXT("Select Core 49.4.0 player mode and prepare a fresh paid Rapid Ingress game on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FRapidPlacement494Check(this, Id));
    return true;
}
#endif
