#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreFurySurgeIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FDeploymentDraft;

constexpr const TCHAR* Endpoint = TEXT("http://127.0.0.1:19159");
constexpr const TCHAR* Rangers = TEXT("rangers-a:rangers-1");
constexpr const TCHAR* Vehicle = TEXT("vehicles-b:forgefiend-1");
constexpr const TCHAR* Forgefiend = TEXT("vehicles-b:forgefiend-1:000002638:forgefiend:001");

class FFurySurgeCheck final : public IAutomationLatentCommand
{
public:
    FFurySurgeCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                Draft.OnSessionChanged(State);
                // Capture the POST receipt before the following projection GET replaces its status.
                if ((Step == EStep::PathB || Step == EStep::ResultB) && State.bBusy && State.bLastCommandHasOutcome)
                {
                    auto& Receipt = Step == EStep::PathB ? TargetReceipt : MoveReceipt;
                    Receipt = {State.LastHttpStatus, State.SessionRevision};
                }
            });
            Session->OpenExistingSession(Endpoint, Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 300.0)
        { return Finish(TEXT("Surge timed out. Discard the disposable game.")); }

        const auto& State = (ReaderA ? ReaderA : Session)->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::OpenA || Step == EStep::PathA || Step == EStep::ResultA;
        const bool bMoved = Step == EStep::ResultB || Step == EStep::ResultA;
        const bool bPath = Step == EStep::PathB || Step == EStep::PathA || Step == EStep::RefreshPathB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bA ? TEXT("player-a") : TEXT("player-b")) ||
            State.ProjectionRevision != State.SessionRevision || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, bMoved ? TEXT("battle / movement") : TEXT("battle / shooting")) || !State.PublicPoints ||
            State.RangerReaction || State.BattleFocus || State.Shooting || State.Melee || State.CurrentDecline() || !DraftEmpty())
        { return Finish(TEXT("Expected a current Surge or Movement decision and no stale review or controls.")); }
        const auto& Points = State.PublicPoints.GetValue();
        // Core grants both players a command point on the way to B's Movement phase.
        if (Points.CommandA != (bMoved ? 2 : 1) || Points.CommandB != (bMoved ? 1 : 0) ||
            Points.VictoryA != 0 || Points.VictoryB != 0)
        { return Finish(TEXT("Unexpected point balances during Surge or at B's turn.")); }

        // Each player has a separate revision sequence and separate aliases.
        auto& View = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        {
            View.Selection = State.RequestId;
            View.Revision = State.ProjectionRevision;
            View.Models = State.Models;
        }
        if (!BoardMatches(State, View, bMoved ? Distance : 0))
        { return Finish(TEXT("Unexpected change to a model's identity, pose, support or wounds.")); }
        if (bA || (!bMoved && !bPath))
        {
            if (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
                State.bLastCommandAccepted || State.bLastCommandCommitted)
            { return Finish(TEXT("Unexpected local command outcome.")); }
        }
        else
        {
            const auto& Receipt = bMoved ? MoveReceipt : TargetReceipt;
            if (Receipt.Status != 200 || Receipt.Revision <= (bMoved ? View.PathRevision : View.Revision) ||
                Receipt.Revision != State.ProjectionRevision || !State.bLastCommandHasOutcome ||
                !State.bLastCommandAccepted || !State.bLastCommandCommitted || State.AcceptedActionCount != (bMoved ? 2 : 1))
            { return Finish(TEXT("Expected a new committed HTTP 200 receipt and matching B projection.")); }
        }

        if (bMoved)
        {
            if (State.ProjectionRevision <= View.PathRevision || Exact(State.RequestId, View.Selection) ||
                Exact(State.RequestId, View.Path) || State.Deployment || State.FuryReaction || !NextDecision(State, bA))
            { return Finish(TEXT("Expected only B's unanswered Forgefiend Movement choice after Surge.")); }
            if (!bA) { return Handoff(EStep::ResultA); }
            Test->AddInfo(FString::Printf(TEXT("B committed the target and a %d-inch Surge. B's Forgefiend Movement choice remains unanswered."), Distance));
            return Finish(nullptr);
        }
        if (!Exact(State.RequestType, bPath ? TEXT("submit_movement_proposal") : TEXT("select_triggered_movement")))
        { return Finish(TEXT("Expected Core's target choice or movement proposal.")); }
        if (bPath)
        {
            if (State.ProjectionRevision <= View.Revision || Exact(State.RequestId, View.Selection))
            { return Finish(TEXT("The Surge target did not advance to a fresh path request.")); }
            if (Step != EStep::RefreshPathB)
            {
                View.Path = State.RequestId;
                View.PathRevision = State.ProjectionRevision;
            }
        }
        if (bA)
        {
            if (!Waiting(State)) { return Finish(TEXT("A received B's Surge controls.")); }
            if (Step == EStep::OpenA) { return Handoff(EStep::OpenB); }
            ReaderA->Shutdown();
            ReaderA.Reset();
            if (!Review(Original)) { return Finish(TEXT("Could not review the one-oval Surge.")); }
            Step = EStep::RefreshPathB;
            return Refresh();
        }
        if (!bPath) { return SelectTarget(State); }
        if (!PathMatches(State)) { return Finish(TEXT("Expected one oval with the selected target and issued allowance.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (Step == EStep::PathB)
        {
            Original = Offer;
            // Check the non-actor's public view without resetting B's two-action counter by a handoff.
            Step = EStep::PathA;
            ReaderA = FLiveCoreSession::Create();
            ReaderA->OpenExistingSession(Endpoint, Id, TEXT("player-a"));
            return false;
        }
        if (State.ProjectionVersion <= Delivery || !Offer.Matches(Original) || !Review(Offer))
        { return Finish(TEXT("Path refresh changed B's offer or prevented a fresh review.")); }
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ResultB;
        if (!Session->SubmitDeployment(Reviewed, Poses) || !Dispatched())
        { return Finish(TEXT("Could not dispatch the reviewed Surge and clear its controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, OpenB, RefreshB, PathB, PathA, RefreshPathB, ResultB, ResultA };
    struct FView
    {
        FString Selection, Path;
        int64 Revision = -1;
        int64 PathRevision = -1;
        TArray<FLiveCoreModel> Models;
    };
    struct FReceipt
    {
        int32 Status = -1;
        int64 Revision = -1;
    };

    static bool Exact(const FString& Left, const FString& Right) { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    static bool Waiting(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() &&
            !State.Deployment && !State.FuryReaction;
    }

    static bool NextDecision(const FLiveCoreState& State, bool bA)
    {
        if (!Exact(State.RequestType, TEXT("select_movement_unit"))) { return false; }
        if (bA) { return Waiting(State); }
        return State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 1 &&
            Issued(State, TEXT("Forgefiend"), Vehicle);
    }

    static const FLiveCoreOption* Issued(const FLiveCoreState& State, const TCHAR* Label, const TCHAR* OptionId)
    {
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Option = State.Options[Index];
            if (Option.bAvailable && Exact(Option.Id, OptionId) && Exact(State.FiniteOptionLabel(Index), Label))
            { return &Option; }
        }
        return nullptr;
    }

    bool SelectTarget(const FLiveCoreState& State)
    {
        const auto* Target = Issued(State, TEXT("Choose target"), TEXT("surge:vehicles-b:forgefiend-1:target:rangers-a:rangers-1"));
        const auto* Decline = Issued(State, TEXT("Decline Surge"), TEXT("decline_triggered_movement"));
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment || State.Options.Num() != 2 ||
            !Target || !Decline || !State.FuryReaction || State.FuryReaction->Cost != 0 ||
            !Exact(State.FuryReaction->UnitId, Vehicle) || !Exact(State.FuryReaction->OpponentId, Rangers) ||
            State.FuryReaction->DistanceInches < 1 || State.FuryReaction->DistanceInches > 6)
        { return Finish(TEXT("Expected B's paid Surge target and decline with the issued D6 distance.")); }
        if (Step == EStep::OpenB)
        {
            Choose = Target->Id;
            Skip = Decline->Id;
            Distance = State.FuryReaction->DistanceInches;
            Step = EStep::RefreshB;
            return Refresh();
        }
        if (State.ProjectionVersion <= Delivery || State.ProjectionRevision != BeforeB.Revision ||
            !Exact(State.RequestId, BeforeB.Selection) || !Exact(Target->Id, Choose) ||
            !Exact(Decline->Id, Skip) || State.FuryReaction->DistanceInches != Distance)
        { return Finish(TEXT("The Surge choices or distance changed on refresh.")); }
        Step = EStep::PathB;
        Session->SelectOfferedOption(Choose);
        if (!Dispatched()) { return Finish(TEXT("Target dispatch retained B's controls.")); }
        return false;
    }

    static bool BoardMatches(const FLiveCoreState& State, const FView& View, int32 Moved)
    {
        if (State.Models.Num() != 6 || View.Models.Num() != 6 || State.UnplacedModelCount != 0) { return false; }
        TArray<FVector> Positions{FVector(3.75, 58, 0), FVector(1.25, 58, 0), FVector(1.25, 56, 0),
            FVector(1.25, 54, 0), FVector(1.25, 52, 0)};
        for (const auto& Start : View.Models)
        {
            const auto* Now = State.Models.FindByPredicate([&](const auto& Entry) { return Exact(Entry.Id, Start.Id); });
            if (!Now || Start.Id.IsEmpty() || !Exact(Now->OwnerPlayerId, Start.OwnerPlayerId) ||
                !Exact(Now->PlacedUnitId, Start.PlacedUnitId) || Now->FacingDegrees != Start.FacingDegrees ||
                Now->RadiusInches != Start.RadiusInches || Now->Rectangle || !(Now->Ellipse == Start.Ellipse) ||
                !Now->Wounds || !Start.Wounds || Now->Wounds->Remaining != Start.Wounds->Remaining ||
                Now->Wounds->Starting != Start.Wounds->Starting) { return false; }
            if (Exact(Start.OwnerPlayerId, TEXT("player-a")))
            {
                if (!Exact(Start.PlacedUnitId, Rangers) || Start.RadiusInches <= 0 || Start.Ellipse ||
                    Start.FacingDegrees != 0 || Positions.RemoveSingle(Start.PositionInches) != 1 ||
                    Now->PositionInches != Start.PositionInches) { return false; }
            }
            else if (!Exact(Start.OwnerPlayerId, TEXT("player-b")) || !Exact(Start.PlacedUnitId, Vehicle) ||
                !Exact(Start.Id, Forgefiend) || !Start.Ellipse || Start.RadiusInches != 0 ||
                !FMath::IsNearlyEqual(Start.Ellipse->LengthInches, 120.0 / 25.4, 1.e-12) ||
                !FMath::IsNearlyEqual(Start.Ellipse->WidthInches, 92.0 / 25.4, 1.e-12) ||
                Start.Ellipse->RotationDegrees != 0 || Start.FacingDegrees != 180 ||
                Start.PositionInches != FVector(41, 58, 0) || Now->PositionInches != FVector(41 - Moved, 58, 0))
            { return false; }
        }
        return Positions.IsEmpty();
    }

    bool PathMatches(const FLiveCoreState& State) const
    {
        if (!State.Deployment || State.DecisionPresentation != Presentation::Deployment ||
            State.FuryReaction || !State.Options.IsEmpty()) { return false; }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsFurySurge() || !Offer.IsPathMove() || Offer.SupportsWaypoints() || Offer.AllowsStay() ||
            !Offer.HasPlacementContext() || Offer.Members.Num() != 1 || Offer.ProposalDigest.IsEmpty() ||
            !Exact(Offer.ProposalKind(), TEXT("surge_move")) || !Exact(Offer.MovementMode(), TEXT("normal")) ||
            !Exact(Offer.SessionId, Id) || !Exact(Offer.SessionId, TEXT("session-") + Offer.GameId) ||
            !Exact(Offer.PlayerId, State.ViewerPlayerId) || !Exact(Offer.ArmyId, TEXT("vehicles-b")) ||
            !Exact(Offer.RequestId, State.RequestId) || Offer.Revision != State.ProjectionRevision ||
            !Exact(Offer.UnitId, Vehicle) || Offer.FuryBoardDigest.IsEmpty() ||
            !Exact(Offer.FuryTargetId, Rangers) || Offer.FuryLimitInches != Distance) { return false; }
        const auto& Member = Offer.Members[0];
        const auto* Model = State.Models.FindByPredicate([&](const auto& Entry) { return Exact(Entry.Id, Member.ModelId); });
        return Model && Exact(Model->Id, Forgefiend) && Member.Ellipse == Model->Ellipse && Member.HasSupport() &&
            !Member.PlacedPoseDigest.IsEmpty() && FVector(Member.StartInches, 0.0) == Model->PositionInches &&
            Member.StartFacingDegrees == Model->FacingDegrees;
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        const auto& Member = Offer.Members[0];
        const int32 X = 41 - Offer.FuryLimitInches;
        return Draft.Review(Offer, {{Member.ModelId, FString::FromInt(X), TEXT("58"), TEXT("180")}}) &&
            Draft.Stage == FDeploymentDraft::EStage::Review && Draft.Offer && Draft.Offer->Matches(Offer) &&
            Draft.Poses.Num() == 1 && Exact(Draft.Poses[0].ModelId, Member.ModelId) &&
            Draft.Poses[0].PositionInches == FVector2D(X, 58) && Draft.Poses[0].FacingDegrees == 180 &&
            Draft.Poses[0].Waypoints.IsEmpty();
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Deployment && !State.FuryReaction &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.PublicPoints;
    }

    bool Dispatched() const
    {
        const auto& State = Session->GetState();
        return State.bBusy && Cleared(State) && !Session->CanBeginPlayerHandoff();
    }

    bool Refresh()
    {
        Delivery = Session->GetState().ProjectionVersion;
        Session->Refresh();
        if (!Dispatched() || !DraftEmpty()) { return Finish(TEXT("Refresh retained the choice or review.")); }
        return false;
    }

    bool Handoff(EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& State = Session->GetState();
        if (!State.bHandoffPending || !Exact(State.HandoffTargetPlayerId, Next == EStep::OpenB ? TEXT("player-b") : TEXT("player-a")) ||
            !Cleared(State) || !DraftEmpty() || Warhammer::LiveCore::CanInspect(State) || !State.Models.IsEmpty() ||
            !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
            !State.MissionSummary.IsEmpty() || State.AcceptedActionCount || State.bLastCommandHasOutcome)
        { return Finish(TEXT("The handoff retained the prior player's data.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        if (ReaderA) { ReaderA->Shutdown(); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session, ReaderA;
    EStep Step = EStep::OpenA;
    FView BeforeA, BeforeB;
    FReceipt TargetReceipt, MoveReceipt;
    FString Choose, Skip;
    int32 Distance = 0;
    uint64 Delivery = 0;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFurySurgeRealTest,
    "Warhammer.LiveCore.Shooting.FurySurgeSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFurySurgeRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4SURGEPATH_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4surgepath-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Forgefiend Surge on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFurySurgeIntegration::FFurySurgeCheck(this, Id));
    return true;
}
#endif
