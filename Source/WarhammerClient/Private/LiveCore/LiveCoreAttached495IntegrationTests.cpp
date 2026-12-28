#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/AllOf.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

// One fresh prepare_attached495.py game per test. Both routes visit A, B and A
// without a command. Only the placement test confirms and revisits both views.
namespace AttachedDeploymentIntegration
{
using LiveCoreSnap494Integration::Exact;
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;
constexpr const TCHAR* Endpoint = TEXT("http://127.0.0.1:19159");

class FAttachedSessionCheck final : public IAutomationLatentCommand
{
public:
    FAttachedSessionCheck(FAutomationTestBase* InTest, const FString& SessionId, bool bInPlace)
        : Test(InTest), Id(SessionId), Started(FPlatformTime::Seconds()), bPlace(bInPlace) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Requests.CaptureReceipt(Session->GetState());
                Draft.OnSessionChanged(Session->GetState());
            });
            Session->OpenExistingSession(Endpoint, Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 210.0)
        { return Finish(TEXT("Timed out checking the attached unit. Discard this game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Visit != 1;
        if (Requests.bUnexpected || Requests.Posts != (bSubmitted ? 1 : 0) || !DraftCleared() ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) ||
            !State.bHasPublicArmyRosters || State.PublicArmyRosters.Num() != 2 || State.MissionSummary.IsEmpty() ||
            !State.SetupPrompt(true, false) || State.ScoutUnitOffer || !State.Options.IsEmpty() ||
            !Session->CanBeginPlayerHandoff() || !Session->CanRefresh() || !SameDefender(State))
        { return Finish(TEXT("Expected a fresh player view, public rosters and B's unchanged defender.")); }

        if (State.Terrain.Num() != 30 || State.TerrainAreas.Num() != 16 || State.Objectives.Num() != 6)
        { return Finish(TEXT("Expected the full Layout 1 terrain and all six objectives.")); }
        for (const auto& Marker : State.Objectives)
        {
            if (!State.TerrainAreas.ContainsByPredicate([&Marker](const FLiveCoreTerrainArea& Area)
                { return Area.ObjectiveId.Equals(Marker.Id, ESearchCase::CaseSensitive) && Area.PolygonInches.Num() >= 3; }))
            { return Finish(TEXT("Missing the linked terrain polygon for an objective.")); }
        }

        // Receipt flags belong to the player who sent the command and expire on handoff.
        const bool bReceipt = bSubmitted && Visit == 0;
        if (State.bLastCommandHasOutcome != bReceipt || State.bLastCommandAccepted != bReceipt ||
            State.bLastCommandCommitted != bReceipt || State.AcceptedActionCount != (bReceipt ? 1 : 0) ||
            (bReceipt && !Exact(State.LastOutcomeCode, TEXT("command_committed"))))
        { return Finish(TEXT("Unexpected command outcome or receipt carried across players.")); }
        if (bSubmitted)
        {
            if (Requests.ReceiptStatus != 200 || (bA && Requests.ReceiptRevision != State.ProjectionRevision) ||
                !Placed(State))
            { return Finish(TEXT("Expected one HTTP 200 placement, three units and B's unanswered Command sequence.")); }
        }
        else if (!Exact(State.Phase, TEXT("setup / deploy_armies")) || State.Models.Num() != 1 || State.UnplacedModelCount != 11 ||
            (bA ? !Editor(State) : State.DecisionPresentation != ELiveCoreDecisionPresentation::AttachedDeployment ||
                !NoControls(State)))
        { return Finish(TEXT("Only A may edit the eleven off-board models.")); }

        auto& Prior = Revisions[bA ? 0 : 1];
        if (Prior >= 0 && State.ProjectionRevision != Prior)
        { return Finish(TEXT("This player's checkpoint changed without a command.")); }
        Prior = State.ProjectionRevision;
        if (!bSubmitted && Visit == 0)
        {
            // Interrupt one incomplete draft with Refresh, then another with handoff.
            auto Rows = Inputs(*State.Deployment);
            Rows.Last().Y.Reset();
            if (Draft.Review(*State.Deployment, MoveTemp(Rows)) || Draft.Rows.Num() != 11 ||
                Draft.Error.IsEmpty() || Draft.Offer || !Draft.Poses.IsEmpty())
            { return Finish(TEXT("An incomplete Leader pose must not produce a review.")); }
        }
        if (!bRefreshed)
        {
            bRefreshed = true;
            Session->Refresh();
            if (!State.bBusy || !NoControls(State) || !DraftCleared() || !BoardCleared(State))
            { return Finish(TEXT("Refresh retained the previous deployment.")); }
            return false;
        }
        if (++Visit == 3)
        {
            if (bPlace && !bSubmitted) { return Confirm(State); }
            Test->AddInfo(bSubmitted
                ? TEXT("AttachedPlace495 PASS posts=1 http=200 models=12 units=3 views=2 sequencing_b=unanswered")
                : TEXT("AttachedView495 PASS posts=0 unplaced=11 views=2"));
            return Finish(nullptr);
        }
        bRefreshed = false;
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !NoControls(State) || !DraftCleared() ||
            !BoardCleared(State) || !State.SessionId.IsEmpty() ||
            !State.ViewerPlayerId.IsEmpty() || !State.MissionSummary.IsEmpty() || State.SetupPrompt(true, false))
        { return Finish(TEXT("Player handoff did not conceal the previous view.")); }
        Session->ContinuePlayerHandoff();
        return false;
    }

private:
    static bool BoardCleared(const FLiveCoreState& State)
    {
        return !State.bHasPublicArmyRosters && State.Models.IsEmpty() && State.Terrain.IsEmpty() &&
            State.TerrainAreas.IsEmpty() && State.Objectives.IsEmpty();
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.Deployment && !State.AttachedDeployment && State.RequestId.IsEmpty() &&
            State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.OpeningButtonOffer();
    }

    bool DraftCleared() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
            !Draft.Offer && Draft.Poses.IsEmpty() && Draft.Error.IsEmpty();
    }

    bool SameDefender(const FLiveCoreState& State)
    {
        const auto* Model = State.Models.FindByPredicate([](const FLiveCoreModel& Item)
        { return Exact(Item.OwnerPlayerId, TEXT("player-b")); });
        if (!Model || Model->Id.IsEmpty() || Model->PlacedUnitId.IsEmpty() || Model->Rectangle || Model->Ellipse ||
            !Model->PositionInches.Equals(FVector(40.8, 2.4, 0), 1.e-9) || Model->FacingDegrees != 0.0 ||
            !FMath::IsNearlyEqual(Model->RadiusInches, 50.0 / 25.4, 1.e-9)) { return false; }
        if (DefenderId.IsEmpty()) { DefenderId = Model->Id; DefenderUnit = Model->PlacedUnitId; }
        return Exact(Model->Id, DefenderId) && Exact(Model->PlacedUnitId, DefenderUnit);
    }

    static bool Editor(const FLiveCoreState& State)
    {
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment ||
            !State.AttachedDeployment || State.AttachedDeployment->LeaderCount != 1 ||
            State.AttachedDeployment->BodyguardCount != 10 || !Exact(State.RequestType, TEXT("submit_deployment_placement")))
        { return false; }
        const auto& Offer = *State.Deployment;
        if (!Offer.IsAttachedDeployment() || !Offer.HasPlacementContext() || Offer.Members.Num() != 11 ||
            Offer.AttachedDelivery->ProjectionVersion != State.ProjectionVersion || Offer.Revision != State.ProjectionRevision ||
            !Exact(State.RequestId, Offer.RequestId) || !Exact(State.ViewerPlayerId, Offer.PlayerId)) { return false; }
        for (int32 Index = 0; Index < 10; ++Index)
        {
            const auto& Guard = Offer.Members[Index];
            if (Guard.Ellipse || !FMath::IsNearlyEqual(Guard.RadiusInches, 25.0 / 25.4 / 2, 1.e-9) ||
                !Exact(Guard.PhysicalUnitId, Offer.Members[0].PhysicalUnitId)) { return false; }
        }
        const auto& Leader = Offer.Members.Last();
        return !Exact(Leader.PhysicalUnitId, Offer.Members[0].PhysicalUnitId) && Leader.Ellipse &&
            FMath::IsNearlyEqual(Leader.Ellipse->LengthInches, 60.0 / 25.4, 1.e-9) &&
            FMath::IsNearlyEqual(Leader.Ellipse->WidthInches, 35.5 / 25.4, 1.e-9);
    }

    static TArray<FDeploymentRow> Inputs(const FLiveCoreDeploymentRequest& Offer)
    {
        const TCHAR* X[] = {TEXT("27"), TEXT("28.1"), TEXT("29.2"), TEXT("30.3"), TEXT("31.4")};
        TArray<FDeploymentRow> Rows;
        for (int32 Index = 0; Index < 10; ++Index)
        {
            Rows.Add(FDeploymentRow{Offer.Members[Index].ModelId, X[Index % 5], Index < 5 ? TEXT("55") : TEXT("56.06"), TEXT("0")});
        }
        Rows.Add(FDeploymentRow{Offer.Members.Last().ModelId, TEXT("25"), TEXT("55"), TEXT("0")});
        return Rows;
    }

    bool Confirm(const FLiveCoreState& State)
    {
        const auto& Current = *State.Deployment;
        auto Rows = Inputs(Current);
        Warhammer::LiveCore::FDeploymentAim Aim;
        Rows.Last().X.Reset();
        if (!Aim.Arm(State, 10) || !Aim.Apply(State, FVector2D(25, 55), Rows) ||
            !Draft.Review(Current, MoveTemp(Rows)) || Draft.Poses.Num() != 11)
        { return Finish(TEXT("Could not pick the Leader's position and review all eleven poses.")); }
        Draft.Edit();
        if (!Draft.Review(Current, Draft.Rows) || !Draft.Offer || !Draft.Offer->Matches(Current) ||
            Draft.Poses.Num() != 11 || Requests.Posts != 0)
        { return Finish(TEXT("Review and edit must preserve the input without sending a command.")); }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            const FVector2D Expected = Index == 10 ? FVector2D(25, 55) :
                FVector2D(27.0 + 1.1 * (Index % 5), Index < 5 ? 55.0 : 56.06);
            if (!Exact(Pose.ModelId, Current.Members[Index].ModelId) || !Pose.PositionInches.Equals(Expected, 1.e-9) ||
                Pose.FacingDegrees != 0.0 || !Pose.Waypoints.IsEmpty())
            { return Finish(TEXT("An edited pose differs from the requested two rows and Leader.")); }
        }
        const auto Offer = *Draft.Offer;
        Members = Offer.Members;
        Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        if (!Session->SubmitDeployment(Offer, Poses) || Requests.Posts != 1 || !State.bBusy ||
            !NoControls(State) || !DraftCleared())
        { return Finish(TEXT("Placement did not dispatch once and retire the review.")); }
        bSubmitted = true;
        bRefreshed = false;
        Visit = 0;
        Revisions[0] = Revisions[1] = -1;
        return false;
    }

    bool Placed(const FLiveCoreState& State) const
    {
        const auto Prompt = State.SetupPrompt(true, false);
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::AttachedPlaced || !NoControls(State) ||
            !Prompt || !FString(Prompt->Detail).Contains(TEXT("Player B")) || !FString(Prompt->Detail).Contains(TEXT("Command")) ||
            !Exact(State.Phase, TEXT("battle / command")) || State.Models.Num() != 12 || State.UnplacedModelCount != 0 ||
            Warhammer::LiveCore::PlacedUnitRows(State).Num() != 3) { return false; }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto& Member = Members[Index];
            const auto* Model = State.Models.FindByPredicate([&Pose](const FLiveCoreModel& Item)
            { return Exact(Item.Id, Pose.ModelId); });
            if (!Model || !Exact(Model->OwnerPlayerId, TEXT("player-a")) || !Exact(Model->PlacedUnitId, Member.PhysicalUnitId) ||
                !Model->PositionInches.Equals(FVector(Pose.PositionInches, 0), 1.e-9) || Model->FacingDegrees != Pose.FacingDegrees ||
                Model->Rectangle || !(Model->Ellipse == Member.Ellipse) ||
                !FMath::IsNearlyEqual(Model->RadiusInches, Member.RadiusInches, 1.e-9)) { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->OnChanged.Unbind();
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bPlace;
    bool bSubmitted = false;
    FLiveCoreSnap494TestAccess Requests;
    FDeploymentDraft Draft;
    FString DefenderId, DefenderUnit;
    TArray<FLiveCoreDeploymentMember> Members;
    TArray<FLiveCoreDeploymentPose> Poses;
    TSharedPtr<FLiveCoreSession> Session;
    int64 Revisions[2] = {-1, -1};
    int32 Visit = 0;
    bool bRefreshed = false;
};

bool Run(FAutomationTestBase& Test, bool bPlace)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_ATTACHED495_SESSION"));
    const FString Prefix = TEXT("session-attached495-");
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core495 ||
        !FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL")).Equals(Endpoint, ESearchCase::CaseSensitive) ||
        !Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !Algo::AllOf(Id.Mid(Prefix.Len()), [](TCHAR C) { return FChar::IsHexDigit(C); }))
    { Test.AddError(TEXT("Use a dedicated local attached deployment game on Core 49.5.0.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FAttachedSessionCheck(&Test, Id, bPlace));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedView495Test,
    "Warhammer.LiveCore.Setup.AttachedView495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedView495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedPlace495Test,
    "Warhammer.LiveCore.Setup.AttachedPlace495", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreAttachedPlace495Test::RunTest(const FString&)
{
    return AttachedDeploymentIntegration::Run(*this, true);
}
#endif
