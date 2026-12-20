#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreSwiftIntegration
{
using Presentation = ELiveCoreDecisionPresentation;
using Warhammer::LiveCore::FDeploymentDraft;
using Warhammer::LiveCore::FDeploymentRow;

constexpr const TCHAR* Endpoint = TEXT("http://127.0.0.1:19159");
constexpr const TCHAR* Rangers = TEXT("rangers-a:rangers-1");

class FSwiftCheck final : public IAutomationLatentCommand
{
public:
    FSwiftCheck(FAutomationTestBase* InTest, FString InId)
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
                // Preserve each POST status before the projection GET completes.
                if ((Step == EStep::PathA || Step == EStep::ResultA) && State.bBusy && State.bLastCommandHasOutcome)
                {
                    auto& Receipt = Step == EStep::PathA ? GrantReceipt : MoveReceipt;
                    Receipt = {State.LastHttpStatus, State.SessionRevision};
                }
            });
            Session->OpenExistingSession(Endpoint, Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 300.0)
        { return Finish(TEXT("Swift as the Wind timed out. Discard the disposable game.")); }

        const auto& State = (ReaderB ? ReaderB : Session)->GetState();
        if (State.bBusy) { return false; }
        const bool bB = Step == EStep::OpenB || Step == EStep::PathB || Step == EStep::ResultB;
        const bool bMoved = Step == EStep::ResultA || Step == EStep::ResultB;
        const bool bPath = Step == EStep::PathA || Step == EStep::PathB || Step == EStep::RefreshPathA;
        const TCHAR* Decision = bMoved ? TEXT("submit_stratagem_target_proposal") :
            (bPath ? TEXT("submit_movement_proposal") : TEXT("select_movement_action_grant"));
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !Exact(State.SessionId, Id) || !Exact(State.ViewerPlayerId, bB ? TEXT("player-b") : TEXT("player-a")) ||
            State.ProjectionRevision != State.SessionRevision || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / movement")) || !Exact(State.RequestType, Decision) ||
            State.RangerReaction || State.FuryReaction || State.Shooting || State.Melee || State.Counteroffensive ||
            State.Overwatch.IsValid() != (bMoved && bB) || !DraftEmpty())
        { return Finish(TEXT("Expected a fresh Movement decision without stale controls or preview.")); }
        if (!State.PublicPoints || State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0)
        { return Finish(TEXT("Swift must leave both players at 1 CP and 0 VP.")); }

        // Compare each player's identifiers, revisions and board only within that viewer's history.
        auto& View = bB ? BeforeB : BeforeA;
        if (Step == EStep::OpenA || Step == EStep::OpenB)
        {
            View.Selection = State.RequestId;
            View.Revision = State.ProjectionRevision;
            View.Models = State.Models;
        }
        if (!BoardMatches(State, View, bMoved))
        { return Finish(TEXT("Unexpected change to model identity, support, position, facing or wounds.")); }
        if (bB || (!bPath && !bMoved))
        {
            if (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
                State.bLastCommandAccepted || State.bLastCommandCommitted)
            { return Finish(TEXT("Unexpected local command outcome.")); }
        }
        else
        {
            const auto& Receipt = bMoved ? MoveReceipt : GrantReceipt;
            if (Receipt.Status != 200 || Receipt.Revision <= (bMoved ? View.PathRevision : View.Revision) ||
                Receipt.Revision != State.ProjectionRevision || !State.bLastCommandHasOutcome ||
                !State.bLastCommandAccepted || !State.bLastCommandCommitted || State.AcceptedActionCount != (bMoved ? 2 : 1))
            { return Finish(TEXT("Expected a committed HTTP 200 receipt matching A's new projection.")); }
        }
        if (bMoved)
        {
            if (State.ProjectionRevision <= View.PathRevision || Exact(State.RequestId, View.Selection) ||
                Exact(State.RequestId, View.Path) || State.BattleFocus || State.Deployment || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected a new reaction after A's move.")); }
            if (!bB)
            {
                if (State.DecisionPresentation != Presentation::OtherActor)
                { return Finish(TEXT("A received B's response controls.")); }
                return Handoff(EStep::ResultB);
            }
            const auto Reaction = State.CurrentDecline();
            if (State.DecisionPresentation != Presentation::Overwatch || !Reaction ||
                !Exact(Reaction->SessionId, Id) || !Exact(Reaction->ViewerId, State.ViewerPlayerId) ||
                !Exact(Reaction->RequestId, State.RequestId) || Reaction->Revision != State.ProjectionRevision ||
                Reaction->ProjectionVersion != State.ProjectionVersion)
            { return Finish(TEXT("Expected B's current Fire Overwatch offer.")); }
            Test->AddInfo(TEXT("A chose Swift and moved five Rangers 0.25 inches along X. B's Fire Overwatch remains unanswered."));
            return Finish(nullptr);
        }
        if (bPath)
        {
            if (State.ProjectionRevision <= View.Revision || Exact(State.RequestId, View.Selection))
            { return Finish(TEXT("The grant did not advance to a distinct path request.")); }
            if (Step != EStep::RefreshPathA)
            {
                View.Path = State.RequestId;
                View.PathRevision = State.ProjectionRevision;
            }
        }
        if (bB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment || State.BattleFocus ||
                !State.Options.IsEmpty())
            { return Finish(TEXT("B received A's grant or path controls.")); }
            if (Step == EStep::OpenB) { return Handoff(EStep::ReturnA); }
            ReaderB->Shutdown();
            ReaderB.Reset();
            if (!Review(Original)) { return Finish(TEXT("Could not review five Swift paths.")); }
            Step = EStep::RefreshPathA;
            return Refresh();
        }
        if (!State.BattleFocus || State.BattleFocus->bPathPending != bPath || !Exact(State.BattleFocus->UnitId, Rangers))
        { return Finish(TEXT("Expected the acting Ranger unit.")); }
        if (!bPath) { return SelectSwift(State); }
        if (!PathMatches(State)) { return Finish(TEXT("Expected only the selected Swift grant and five direct paths.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (Step == EStep::PathA)
        {
            Original = Offer;
            // A separate read avoids resetting A's local two-action count with another handoff.
            Step = EStep::PathB;
            ReaderB = FLiveCoreSession::Create();
            ReaderB->OpenExistingSession(Endpoint, Id, TEXT("player-b"));
            return false;
        }
        if (State.ProjectionVersion <= Delivery || !Original.Matches(Offer) || !Review(Offer))
        { return Finish(TEXT("Refresh changed the path or prevented a new review.")); }
        Draft.Edit();
        if (Draft.Offer || !Draft.Poses.IsEmpty() || Draft.Rows.Num() != 5 || !Draft.Review(Offer, Draft.Rows) ||
            !Reviewed(Offer))
        { return Finish(TEXT("Editing lost a row or retained the old preview.")); }
        const auto ReviewedOffer = Draft.Offer.GetValue();
        const auto Poses = Draft.Poses;
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Step = EStep::ResultA;
        if (!Session->SubmitDeployment(ReviewedOffer, Poses) || !Dispatched())
        { return Finish(TEXT("Could not dispatch the five reviewed paths and clear the controls.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, PathA, PathB, RefreshPathA, ResultA, ResultB };
    struct FView
    {
        FString Selection, Path;
        int64 Revision = -1, PathRevision = -1;
        TArray<FLiveCoreModel> Models;
    };
    struct FReceipt { int32 Status = -1; int64 Revision = -1; };
    static bool Exact(const FString& A, const FString& B) { return A.Equals(B, ESearchCase::CaseSensitive); }

    bool SelectSwift(const FLiveCoreState& State)
    {
        const auto& Focus = State.BattleFocus.GetValue();
        if (Step == EStep::OpenA) { Initial = Focus; }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment || State.Options.Num() != 3 ||
            State.ProjectionRevision != BeforeA.Revision || !Exact(State.RequestId, BeforeA.Selection) ||
            Focus.SwiftDigest.IsEmpty() || Focus.ShadowsDigest.IsEmpty() || Focus.ActionRequest.IsEmpty() ||
            Focus.ActionResult.IsEmpty() || !Exact(Focus.SwiftDigest, Initial.SwiftDigest) ||
            !Exact(Focus.ShadowsDigest, Initial.ShadowsDigest) || !Exact(Focus.ActionRequest, Initial.ActionRequest) ||
            !Exact(Focus.ActionResult, Initial.ActionResult))
        { return Finish(TEXT("Expected the same Normal Move grant choices and source.")); }
        const TCHAR* Expected[] = {TEXT("decline_movement_action_grant"),
            TEXT("warhammer_40000_11th:aeldari:army_rule:flitting_shadows"),
            TEXT("warhammer_40000_11th:aeldari:army_rule:swift_as_the_wind")};
        const TCHAR* Labels[] = {TEXT("Decline Battle Focus"), TEXT("Flitting Shadows"), TEXT("Swift as the Wind")};
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            if (!State.Options[Index].bAvailable || !Exact(State.Options[Index].Id, Expected[Index]) ||
                !Exact(State.FiniteOptionLabel(Index), Labels[Index]))
            { return Finish(TEXT("Unexpected Battle Focus option or label.")); }
        }
        if (Step == EStep::OpenA)
        {
            Step = EStep::RefreshA;
            return Refresh();
        }
        if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Missing fresh delivery.")); }
            return Handoff(EStep::OpenB);
        }
        const FString Choice = State.Options[2].Id;
        Step = EStep::PathA;
        Session->SelectOfferedOption(Choice);
        if (!Dispatched()) { return Finish(TEXT("Grant dispatch retained A's controls.")); }
        return false;
    }

    static bool BoardMatches(const FLiveCoreState& State, const FView& View, bool bMoved)
    {
        if (State.Models.Num() != 6 || View.Models.Num() != 6 || State.UnplacedModelCount != 0) { return false; }
        TArray<FVector> Positions{FVector(3.5, 58, 0), FVector(1, 58, 0), FVector(1, 56, 0),
            FVector(1, 54, 0), FVector(1, 52, 0)};
        for (const auto& Start : View.Models)
        {
            const auto* Now = State.Models.FindByPredicate([&](const auto& Model) { return Exact(Model.Id, Start.Id); });
            if (!Now || Start.Id.IsEmpty() || !Exact(Now->OwnerPlayerId, Start.OwnerPlayerId) ||
                !Exact(Now->PlacedUnitId, Start.PlacedUnitId) || Now->FacingDegrees != Start.FacingDegrees ||
                Now->RadiusInches != Start.RadiusInches || Now->Rectangle || !(Now->Ellipse == Start.Ellipse) ||
                !Now->Wounds || !Start.Wounds || Now->Wounds->Remaining != Start.Wounds->Remaining ||
                Now->Wounds->Starting != Start.Wounds->Starting) { return false; }
            if (Exact(Start.OwnerPlayerId, TEXT("player-a")))
            {
                if (!Exact(Start.PlacedUnitId, Rangers) || Start.RadiusInches <= 0 || Start.Ellipse ||
                    Start.FacingDegrees != 0 || Positions.RemoveSingle(Start.PositionInches) != 1 ||
                    Now->PositionInches != Start.PositionInches + FVector(bMoved ? 0.25 : 0.0, 0, 0))
                { return false; }
            }
            else if (!Exact(Start.OwnerPlayerId, TEXT("player-b")) ||
                !Exact(Start.PlacedUnitId, TEXT("vehicles-b:forgefiend-1")) ||
                !Exact(Start.Id, TEXT("vehicles-b:forgefiend-1:000002638:forgefiend:001")) || !Start.Ellipse ||
                Start.FacingDegrees != 180 || Start.PositionInches != FVector(41, 58, 0) ||
                Now->PositionInches != Start.PositionInches)
            { return false; }
        }
        return Positions.IsEmpty();
    }

    bool PathMatches(const FLiveCoreState& State) const
    {
        if (!State.Deployment || State.DecisionPresentation != Presentation::Deployment || !State.Options.IsEmpty())
        { return false; }
        const auto& Offer = State.Deployment.GetValue();
        const auto& Focus = State.BattleFocus.GetValue();
        return Exact(Focus.ActionRequest, Initial.ActionRequest) && Exact(Focus.ActionResult, Initial.ActionResult) &&
            Focus.ShadowsDigest.IsEmpty() && Exact(Focus.SwiftDigest, Initial.SwiftDigest) &&
            Offer.IsSwiftAsTheWind() && !Offer.IsFlittingShadows() && Offer.IsNormalMove() && Offer.IsPathMove() &&
            !Offer.SupportsWaypoints() && !Offer.AllowsStay() && Offer.HasPlacementContext() && Offer.Members.Num() == 5 &&
            Exact(Offer.MovementMode(), TEXT("normal")) && Exact(Offer.ProposalKind(), TEXT("normal_move")) &&
            Exact(Offer.SessionId, Id) && Exact(Offer.SessionId, TEXT("session-") + Offer.GameId) &&
            Exact(Offer.PlayerId, State.ViewerPlayerId) && Exact(Offer.RequestId, State.RequestId) &&
            Offer.Revision == State.ProjectionRevision && Exact(Offer.UnitId, Rangers) && !Offer.ProposalDigest.IsEmpty() &&
            !Offer.BattleFocusBoardDigest.IsEmpty() && Exact(Offer.SwiftGrantDigest, Initial.SwiftDigest) &&
            Offer.FlittingGrantDigest.IsEmpty();
    }

    bool Review(const FLiveCoreDeploymentRequest& Offer)
    {
        TArray<FDeploymentRow> Rows;
        for (const auto& Member : Offer.Members)
        {
            const auto* Model = BeforeA.Models.FindByPredicate([&](const auto& M) { return Exact(M.Id, Member.ModelId); });
            if (!Model || !Exact(Model->PlacedUnitId, Rangers) || !Exact(Model->OwnerPlayerId, Offer.PlayerId) ||
                Member.RadiusInches != Model->RadiusInches || Member.StartFacingDegrees != Model->FacingDegrees ||
                FVector(Member.StartInches, 0.0) != Model->PositionInches ||
                Rows.ContainsByPredicate([&](const auto& Row) { return Exact(Row.ModelId, Member.ModelId); }))
            { return false; }
            Rows.Add(FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.2f"), Member.StartInches.X + 0.25),
                FString::Printf(TEXT("%.2f"), Member.StartInches.Y), TEXT("0")});
        }
        return Draft.Review(Offer, MoveTemp(Rows)) && Reviewed(Offer);
    }

    bool Reviewed(const FLiveCoreDeploymentRequest& Offer) const
    {
        if (!Draft.Offer || !Draft.Offer->Matches(Offer) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            Draft.Poses.Num() != 5) { return false; }
        for (int32 Index = 0; Index < Draft.Poses.Num(); ++Index)
        {
            const auto& Pose = Draft.Poses[Index];
            const auto& Member = Offer.Members[Index];
            if (!Exact(Pose.ModelId, Member.ModelId) || Pose.FacingDegrees != Member.StartFacingDegrees ||
                !Pose.Waypoints.IsEmpty() || Pose.PositionInches != Member.StartInches + FVector2D(0.25, 0.0))
            { return false; }
        }
        return true;
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Deployment && !State.BattleFocus &&
            !State.Overwatch && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() &&
            !State.PublicPoints;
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
        if (!Dispatched() || !DraftEmpty()) { return Finish(TEXT("Refresh retained a choice or review.")); }
        return false;
    }

    bool Handoff(EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& State = Session->GetState();
        if (!State.bHandoffPending || !Exact(State.HandoffTargetPlayerId, Next == EStep::ReturnA ? TEXT("player-a") : TEXT("player-b")) ||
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
        if (ReaderB) { ReaderB->Shutdown(); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session, ReaderB;
    EStep Step = EStep::OpenA;
    FView BeforeA, BeforeB;
    FReceipt GrantReceipt, MoveReceipt;
    uint64 Delivery = 0;
    FLiveCoreBattleFocus Initial;
    FLiveCoreDeploymentRequest Original;
    FDeploymentDraft Draft;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSwiftRealTest,
    "Warhammer.LiveCore.Shooting.SwiftSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSwiftRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4SWIFT_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4swift-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Swift as the Wind game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSwiftIntegration::FSwiftCheck(this, Id));
    return true;
}
#endif
