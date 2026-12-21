#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"

namespace LiveCoreFreshPathIntegration
{
using namespace Warhammer::LiveCore;
using Presentation = ELiveCoreDecisionPresentation;

constexpr const TCHAR* A = TEXT("player-a");
constexpr const TCHAR* B = TEXT("player-b");
constexpr const TCHAR* ScoutsA = TEXT("army-alpha:scout-redeploy-unit");
constexpr const TCHAR* ScoutsB = TEXT("army-beta:scout-redeploy-unit");
constexpr const TCHAR* Fixed = TEXT("fixed:assassination:bring_it_down");
constexpr const TCHAR* UnitChoice = TEXT("select_movement_unit");
constexpr const TCHAR* DeepStrike = TEXT("army-alpha:deep-strike-unit");
constexpr const TCHAR* Strategic = TEXT("army-alpha:strategic-reserve-unit");
constexpr const TCHAR* Reaction = TEXT("submit_stratagem_target_proposal");
constexpr const TCHAR* ShootingChoice = TEXT("select_shooting_unit");
constexpr const TCHAR* CompleteShooting = TEXT("complete_shooting_phase");

// Both profiles start with the same decisions in a client-created game.
// A null option requires a typed submission for the current proposal.
struct FStep
{
    const TCHAR* Player;
    const TCHAR* Request;
    const TCHAR* Option;
};

constexpr FStep Steps[] = {
    {A, TEXT("select_secondary_missions"), Fixed},
    {B, TEXT("select_secondary_missions"), Fixed},
    {A, TEXT("select_reserve_declaration"), TEXT("declare_strategic_reserves:army-alpha:strategic-reserve-unit")},
    {A, TEXT("select_reserve_declaration"), TEXT("declare_deep_strike:army-alpha:deep-strike-unit")},
    {B, TEXT("select_deployment_unit"), TEXT("deploy:army-beta:scout-redeploy-unit")},
    {B, TEXT("submit_deployment_placement"), nullptr},
    {A, TEXT("select_deployment_unit"), TEXT("deploy:army-alpha:scout-redeploy-unit")},
    {A, TEXT("submit_deployment_placement"), nullptr},
    {A, TEXT("select_redeploy_unit"), TEXT("complete_redeploys")},
    {B, TEXT("select_redeploy_unit"), TEXT("complete_redeploys")},
    {A, TEXT("select_prebattle_action"), TEXT("complete_prebattle_actions")},
    {B, TEXT("select_prebattle_action"), TEXT("complete_prebattle_actions")},
    {A, UnitChoice, ScoutsA},
    {A, TEXT("select_movement_action"), TEXT("normal_move")},
    {A, TEXT("submit_movement_proposal"), nullptr},
};
constexpr int32 ActionCount = static_cast<int32>(UE_ARRAY_COUNT(Steps));

// Only the opt-in 49.4 tests continue past the Normal Move.
constexpr FStep Turn494[] = {
    {A, UnitChoice, DeepStrike},
    {A, TEXT("select_movement_action"), TEXT("remain_stationary")},
    {A, UnitChoice, Strategic},
    {A, TEXT("select_movement_action"), TEXT("remain_stationary")},
    {B, Reaction, nullptr},
    {A, ShootingChoice, CompleteShooting},
};
constexpr int32 TurnActionCount = ActionCount + static_cast<int32>(UE_ARRAY_COUNT(Turn494));

constexpr FStep Reply494[] = {
    {B, UnitChoice, ScoutsB},
    {B, TEXT("select_movement_action"), TEXT("remain_stationary")},
    {A, Reaction, nullptr},
    {B, ShootingChoice, CompleteShooting},
};
constexpr int32 RoundActionCount = TurnActionCount + static_cast<int32>(UE_ARRAY_COUNT(Reply494));
static_assert(TurnActionCount == 21 && RoundActionCount == 25);

enum class EStop { NormalMove, OpeningTurn, OpeningRound };

bool Same(const FString& Actual, const FString& Expected)
{
    return Actual.Equals(Expected, ESearchCase::CaseSensitive);
}

const FLiveCoreModel* FindModel(const TArray<FLiveCoreModel>& Models, const FString& Id)
{
    return Models.FindByPredicate([&](const auto& Model) { return Same(Model.Id, Id); });
}

int32 Choice(const FLiveCoreState& State, const TCHAR* Id)
{
    return State.Options.IndexOfByPredicate([Id](const auto& Option)
        { return Option.bAvailable && Same(Option.Id, Id); });
}

bool ControlsCleared(const FLiveCoreState& State)
{
    return State.DecisionPresentation == Presentation::Unavailable && State.RequestId.IsEmpty() &&
        State.RequestType.IsEmpty() && State.Options.IsEmpty() && !State.Deployment && !State.PublicPoints &&
        !State.Overwatch && !State.Counteroffensive && !State.HeroicIntervention && !State.Shooting && !State.Melee &&
        !State.BattleTurn && !State.HeroicCharge && !State.HeroicChargeRoll && !State.Blessings &&
        !State.DeploymentZones && !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty() &&
        !CanInspect(State) && PlacedUnitRows(State).IsEmpty();
}

bool CurtainClear(const FLiveCoreState& State, const TCHAR* Target)
{
    return State.bHandoffPending && Same(State.HandoffTargetPlayerId, Target) && ControlsCleared(State) &&
        !State.bHasSession && !State.bUnknown && !State.bCanReconcile && !State.bDisplayDeclineSnapshot &&
        State.SessionId.IsEmpty() && State.ViewerPlayerId.IsEmpty() && Same(State.PlayerHeader(), TEXT("LOCAL PLAY")) &&
        State.MissionSummary.IsEmpty() && State.TacticalCards.IsEmpty() && State.Phase.IsEmpty() &&
        !State.BoardBoundsInches.bIsValid && State.Terrain.IsEmpty() && State.Objectives.IsEmpty() &&
        State.Models.IsEmpty() && State.UnplacedModelCount == 0 && !State.bLastCommandHasOutcome &&
        !State.bLastCommandCommitted && !State.bLastCommandAccepted && State.LastOutcomeCode.IsEmpty() &&
        State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() && State.AcceptedActionCount == 0 &&
        State.ProjectionVersion == 0 && State.SessionRevision == -1 && State.ProjectionRevision == -1;
}

class FFreshPathCheck final : public IAutomationLatentCommand
{
public:
    FFreshPathCheck(FAutomationTestBase* InTest, FString InEndpoint, EStop InStop = EStop::NormalMove)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Started(FPlatformTime::Seconds()), Stop(InStop),
          bCore494(InStop != EStop::NormalMove) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->CreateAndStart(Endpoint);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > (bCore494 ? 420.0 : 240.0))
        { return Finish(TEXT("Timed out. Discard the disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (bStale || Requests.bUnexpected) { return Finish(TEXT("Unexpected request or stale presentation.")); }
        if (State.bBusy) { return false; }
        if (!CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Same(State.ViewerPlayerId, Viewer))
        { return Finish(TEXT("Expected a verified, current player projection.")); }

        if (Id.IsEmpty())
        {
            Id = State.SessionId;
            // Only the profile-independent HTTP observer is used. Start counting
            // after creation and administrator start, before any player command.
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { ObserveChange(); });
        }
        if (bCore494 && (!Id.StartsWith(TEXT("session-unreal-live-"), ESearchCase::CaseSensitive) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-"))))))
        { return Finish(TEXT("Expected the original client-created game.")); }
        if (!Same(State.SessionId, Id) || !BoardMatches(State))
        { return Finish(TEXT("The projected game, Scout poses or board inventory changed unexpectedly.")); }

        if (bAwaitingResult)
        {
            if (ReceiptStatus != 200 || ReceiptRevision <= Before || ReceiptRevision != State.ProjectionRevision ||
                Same(State.RequestId, PreviousRequest) ||
                (bCore494 && !Same(State.LastOutcomeCode, TEXT("command_committed"))) ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != LocalCount + 1 || Requests.Posts != Completed + 1)
            { return Finish(TEXT("Expected one committed command and its refreshed same-viewer revision.")); }
            ++Completed;
            ++LocalCount;
            bAwaitingResult = false;
        }
        else if (State.AcceptedActionCount != 0 || (Handoffs > 0 && (State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted || !State.LastOutcomeCode.IsEmpty())) ||
            !FormerSurfacesHidden(State))
        { return Finish(TEXT("A new viewer inherited a receipt, action count or inspectable selection.")); }

        // One POST and projection per command, one metadata and projection read per handoff.
        if (Requests.Posts != Completed || Requests.ProjectionsAfterPost != Completed + Handoffs ||
            Requests.RequestsSeen != 2 * (Completed + Handoffs))
        { return Finish(TEXT("Unexpected number of commands or refreshed projections.")); }
        const bool bOwnMissionChosen = Completed >= (Same(Viewer, A) ? 1 : 2);
        if (bOwnMissionChosen ? !Same(State.MissionSummary, TEXT("fixed: assassination, bring_it_down"))
                              : !State.MissionSummary.IsEmpty())
        { return Finish(TEXT("Unexpected mission disclosure for this viewer.")); }

        if (bCore494 && Completed >= ActionCount)
        {
            if (!TurnProjection(State))
            { return Finish(TEXT("Unexpected phase, points, Scout condition or controls after the Normal Move.")); }
            if (Completed == TurnActionCount && Stop == EStop::OpeningTurn) { return FinishTurn(State); }
            if (Completed == RoundActionCount) { return FinishRound(State); }
        }
        else if (Completed == ActionCount)
        {
            if (!Same(State.Phase, TEXT("battle / movement")) || !Same(State.RequestType, UnitChoice) ||
                State.RequestId.IsEmpty() || State.Deployment || State.Models.Num() != 10 || State.UnplacedModelCount != 4)
            { return Finish(TEXT("Expected Movement to remain at the next unit choice.")); }
            if (Same(Viewer, A))
            {
                if (!CheckUnits(State, DeepStrike)) { return Finish(TEXT("Expected only A's original two reserve groups.")); }
                return HandOff(B);
            }
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                PlacedUnitRows(State).Num() != 2)
            { return Finish(TEXT("B must see both squads while waiting for A without A's controls.")); }
            return Finish(nullptr);
        }

        const auto& Next = Completed < ActionCount ? Steps[Completed] :
            Completed < TurnActionCount ? Turn494[Completed - ActionCount] : Reply494[Completed - TurnActionCount];
        if (!Same(Viewer, Next.Player))
        {
            const bool bSecret = Same(Next.Request, TEXT("select_secondary_missions")) ||
                Same(Next.Request, TEXT("select_reserve_declaration"));
            if (!State.Options.IsEmpty() || State.Deployment || State.Overwatch || State.Shooting ||
                State.DecisionPresentation != (bSecret ? Presentation::Hidden : Presentation::OtherActor) ||
                !Same(State.RequestType, bSecret ? TEXT("hidden_decision") : Next.Request) ||
                State.RequestId.IsEmpty() != bSecret)
            { return Finish(TEXT("Outgoing viewer has an incorrect waiting state or opposing controls.")); }
            return HandOff(Next.Player);
        }
        if (!Same(State.RequestType, Next.Request) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Core did not offer the next expected decision.")); }
        if (Same(Next.Request, UnitChoice) && !CheckUnits(State, Next.Option))
        { return Finish(TEXT("Unexpected Movement units or reserve membership for this player.")); }
        if (Same(Next.Request, ShootingChoice) && !ShootingChoices(State, Same(Viewer, A) ? ScoutsA : ScoutsB))
        { return Finish(TEXT("Expected this player's Scouts and the option to skip exactly that unit.")); }
        Before = State.ProjectionRevision;
        PreviousRequest = State.RequestId;
        ReceiptStatus = 0;
        ReceiptRevision = -1;
        bAwaitingResult = true;
        if (Next.Option)
        {
            const int32 Index = Choice(State, Next.Option);
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment || Index == INDEX_NONE)
            { return Finish(TEXT("Missing current finite option.")); }
            if (Same(Next.Request, TEXT("select_reserve_declaration")))
            {
                const auto& Figures = State.Options[Index].ReserveFigures;
                if (!Figures || Figures->Current != ReservedPoints || Figures->After > Figures->Limit ||
                    (Completed == 2 ? Figures->Contribution <= 0 : Figures->Contribution != 0) ||
                    !State.FiniteOptionLabel(Index).Contains(TEXT(" pts after")))
                { return Finish(TEXT("Expected the offered reserve contribution and updated total before submission.")); }
                ReservedPoints = Figures->After;
            }
            if (Same(Next.Option, TEXT("remain_stationary")) && Same(Viewer, B))
            {
                if (State.Options[Index].ReserveMovement || !State.ReserveMovementSummary().IsEmpty() ||
                    !Same(State.FiniteOptionLabel(Index), TEXT("Remain Stationary")))
                { return Finish(TEXT("Expected B's placed Scouts to stay without A's reserve details.")); }
            }
            else if (Same(Next.Option, TEXT("remain_stationary")))
            {
                const bool bDeep = Completed == ActionCount + 1;
                const auto& Unit = State.Options[Index].ReserveMovement;
                if (!Unit || !Same(Unit->UnitId, bDeep ? DeepStrike : Strategic) ||
                    !Same(Unit->ReserveKind, bDeep ? TEXT("deep_strike") : TEXT("strategic_reserves")) ||
                    Unit->ModelCount != (bDeep ? 3 : 1) || State.ReserveMovementSummary().IsEmpty())
                { return Finish(TEXT("Missing reserve summary for the issued stationary choice.")); }
            }
            const FString Issued = State.Options[Index].Id;
            Session->SelectOfferedOption(Issued);
        }
        else if (Same(Next.Request, Reaction))
        {
            const auto Offer = State.Overwatch;
            if (!Offer || State.CurrentDecline() != Offer || Offer->bDiagnostic || !State.Options.IsEmpty() ||
                !Same(Offer->SessionId, Id) || !Same(Offer->ViewerId, Next.Player) || !Same(Offer->RequestId, State.RequestId) ||
                Offer->Revision != Before || Offer->ProjectionVersion != State.ProjectionVersion ||
                !Session->DeclineStratagem(*Offer))
            { return Finish(TEXT("Expected the reacting player's current Fire Overwatch decline.")); }
        }
        else if (!SubmitGroup(State, Same(Next.Request, TEXT("submit_movement_proposal"))))
        { return Finish(TEXT("Expected one matching five-Scout ground submission.")); }
        if (!State.bBusy || !ControlsCleared(State) || Session->CanBeginPlayerHandoff() ||
            (bCore494 && (Requests.Posts != Completed + 1 || Requests.bUnexpected)))
        { return Finish(TEXT("Dispatch did not retire the previous controls.")); }
        return false;
    }

private:
    bool TurnProjection(const FLiveCoreState& State) const
    {
        const bool bRoundTwo = Completed == RoundActionCount;
        const bool bTurnB = Completed >= TurnActionCount && !bRoundTwo;
        const bool bEndingShooting = Completed == TurnActionCount - 1 || Completed == RoundActionCount - 1;
        const bool bReaction = Completed == TurnActionCount - 2 || Completed == RoundActionCount - 2;
        const TCHAR* Owner = bTurnB ? B : A;
        const TCHAR* Actor = bReaction ? (bTurnB ? A : B) : Owner;
        const int32 CP = bRoundTwo ? 3 : (bTurnB ? 2 : 1);
        if (Stop == EStop::OpeningRound)
        {
            const FString Header = FString::Printf(TEXT("PLAYER %s   /   R%d   /   TURN %s   /   ACT %s"),
                Same(Viewer, A) ? TEXT("A") : TEXT("B"), bRoundTwo ? 2 : 1,
                Same(Owner, A) ? TEXT("A") : TEXT("B"), Same(Actor, A) ? TEXT("A") : TEXT("B"));
            if (!Same(State.PlayerHeader(), Header) || PublicPointsSummary(State).IsEmpty()) { return false; }
        }
        const auto& Points = State.PublicPoints;
        if (!Same(State.Phase, bEndingShooting ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
            State.RequestId.IsEmpty() || State.Deployment || State.Counteroffensive || State.HeroicIntervention ||
            State.Shooting || State.Melee || State.WeaponGroups || State.bDisplayDeclineSnapshot ||
            State.Overwatch.IsValid() != (bReaction && Same(Viewer, Actor)) ||
            (bReaction && !Same(State.RequestType, Reaction)) ||
            !Points || !Same(Points->SessionId, Id) || !Same(Points->ViewerPlayerId, Viewer) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != CP || Points->CommandB != CP || Points->VictoryA != 0 || Points->VictoryB != 0 ||
            State.Models.Num() != 10 || State.UnplacedModelCount != 4 || PlacedUnitRows(State).Num() != 2)
        { return false; }
        for (const auto& Model : State.Models)
        {
            if (!Model.Wounds || Model.Wounds->Starting != 2 || Model.Wounds->Remaining != 2 ||
                !Same(Model.PlacedUnitId, Same(Model.OwnerPlayerId, A) ? ScoutsA : ScoutsB)) { return false; }
        }
        return true;
    }

    static bool ScoutChoice(const FLiveCoreState& State, const TCHAR* Unit)
    {
        const int32 Index = Choice(State, Unit);
        if (State.DecisionPresentation != Presentation::FiniteOptions || Index == INDEX_NONE ||
            !State.Options[Index].SkippedShootingUnitIds.IsEmpty() || FocusMembers(State, Index).Num() != 5)
        { return false; }
        for (int32 I = 0; I < State.Models.Num(); ++I)
        {
            const bool bScout = Same(State.Models[I].PlacedUnitId, Unit);
            if (FocusForModel(State, I) != (bScout ? Index : INDEX_NONE)) { return false; }
        }
        return true;
    }

    static bool ShootingChoices(const FLiveCoreState& State, const TCHAR* Unit)
    {
        const int32 Index = Choice(State, CompleteShooting);
        if (State.Options.Num() != 2 || Index == INDEX_NONE || !ScoutChoice(State, Unit)) { return false; }
        const auto& End = State.Options[Index];
        return !End.OfferedUnit && FocusMembers(State, Index).IsEmpty() &&
            End.SkippedShootingUnitIds.Num() == 1 && Same(End.SkippedShootingUnitIds[0], Unit) &&
            Same(State.FiniteOptionLabel(Index), FString(TEXT("End Shooting and skip 1 unit\n")) + Unit);
    }

    bool FinishTurn(const FLiveCoreState& State)
    {
        if (!Same(State.RequestType, UnitChoice)) { return Finish(TEXT("Expected B's first Movement decision.")); }
        if (Same(Viewer, A))
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("A must wait without B's controls after ending Shooting.")); }
            return HandOff(B);
        }
        if (!CheckUnits(State, ScoutsB))
        { return Finish(TEXT("Expected only B's five Scouts at the unanswered Movement choice.")); }
        Test->AddInfo(TEXT("Created one 49.4 game. B declined Fire Overwatch and A skipped the Scouts. ")
            TEXT("Both players have 2 CP and 0 VP. B's Movement choice remains unanswered."));
        return Finish(nullptr);
    }

    bool FinishRound(const FLiveCoreState& State)
    {
        if (!Same(State.RequestType, UnitChoice)) { return Finish(TEXT("Expected A's round-two Movement decision.")); }
        const auto Reserves = ReserveUnitRows(State);
        if (Same(Viewer, B))
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                !Reserves.IsEmpty() || !State.ReserveMovementSummary().IsEmpty())
            { return Finish(TEXT("B must wait without A's Movement controls or reserve rows.")); }
            return HandOff(A);
        }
        if (Handoffs != 14 || !CheckUnits(State, ScoutsA) || Reserves.Num() != 2)
        { return Finish(TEXT("Expected A's five Scouts and both original reserve groups after the final handoff.")); }
        for (const auto& Row : Reserves)
        {
            if (InspectReserveUnit(State, Row) == INDEX_NONE)
            { return Finish(TEXT("A reserve row was detached from the current Movement offer.")); }
        }
        Test->AddInfo(TEXT("Created one 49.4 game. Both players declined Fire Overwatch and skipped their Scouts. ")
            TEXT("25 player commands committed. Both players have 3 CP and 0 VP. A's round-two Movement is unanswered."));
        return Finish(nullptr);
    }

    bool FormerSurfacesHidden(const FLiveCoreState& State) const
    {
        return PreviousHover.Details(State).IsEmpty() &&
            (!PreviousRow || InspectPlacedUnit(State, *PreviousRow, INDEX_NONE) == INDEX_NONE);
    }

    void ObserveChange()
    {
        const auto& State = Session->GetState();
        if (State.bHandoffPending) { bStale |= !CurtainClear(State, Viewer) || !FormerSurfacesHidden(State); }
        else if (!Same(State.ViewerPlayerId, Viewer) || (State.bBusy && !bAwaitingResult))
        {
            // Ready must keep the curtain up throughout both authenticated reads.
            bStale = true;
        }
        if (bAwaitingResult && State.bBusy)
        {
            bStale |= !ControlsCleared(State);
            // Capture the actual POST receipt before its automatic projection GET finishes.
            if (State.bLastCommandHasOutcome)
            {
                ReceiptStatus = State.LastHttpStatus;
                ReceiptRevision = State.SessionRevision;
            }
        }
    }

    bool HandOff(const TCHAR* Target)
    {
        // Exercise real cached presentation handles when a board is available,
        // including the final switch with all ten Scouts in view.
        const auto& Current = Session->GetState();
        PreviousHover.Clear();
        PreviousRow.Reset();
        if (!Current.Models.IsEmpty() &&
            (!PreviousHover.Update(Current, 0) || PreviousHover.Details(Current).IsEmpty()))
        { return Finish(TEXT("Could not inspect a placed Scout before handoff.")); }
        if (Same(Current.Phase, TEXT("battle / movement")))
        {
            const auto Rows = PlacedUnitRows(Current);
            if (Rows.Num() != 2 || InspectPlacedUnit(Current, Rows[0], INDEX_NONE) == INDEX_NONE)
            { return Finish(TEXT("Could not inspect the Scout roster before handoff.")); }
            PreviousRow = Rows[0];
        }
        const int32 BeforeHandoff = Requests.RequestsSeen;
        Viewer = Target;
        if (!Session->BeginPlayerHandoff() || !CurtainClear(Session->GetState(), Target) ||
            !FormerSurfacesHidden(Session->GetState()) || Session->GetState().bBusy ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff() || Requests.RequestsSeen != BeforeHandoff)
        { return Finish(TEXT("The privacy curtain retained a viewer surface or allowed interaction.")); }
        PreviousRequest.Reset();
        Before = -1;
        ReceiptRevision = -1;
        ++Handoffs;
        LocalCount = 0;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool BoardMatches(const FLiveCoreState& State) const
    {
        if (Completed == ActionCount && (!State.PublicPoints || State.PublicPoints->CommandA != 1 ||
            State.PublicPoints->CommandB != 1)) { return false; }
        if (State.BoardBoundsInches.Min != FVector2D(0, 0) || State.BoardBoundsInches.Max != FVector2D(44, 60) ||
            State.Models.Num() != Expected.Num() || State.UnplacedModelCount != 14 - Expected.Num()) { return false; }
        for (const auto& Want : Expected)
        {
            const auto* Model = FindModel(State.Models, Want.Id);
            if (!Model || !Same(Model->OwnerPlayerId, Want.OwnerPlayerId) || Model->RadiusInches != Want.RadiusInches ||
                Model->FacingDegrees != Want.FacingDegrees || !Model->PositionInches.Equals(Want.PositionInches, 1.e-9) ||
                (Same(State.Phase, TEXT("battle / movement")) && !Same(Model->PlacedUnitId, Want.PlacedUnitId)))
            { return false; }
        }
        return true;
    }

    bool SubmitGroup(const FLiveCoreState& State, bool bMove)
    {
        if (State.DecisionPresentation != Presentation::Deployment || !State.Options.IsEmpty() || !State.Deployment)
        { return false; }
        const auto Offer = State.Deployment.GetValue();
        const bool bA = Same(Viewer, A);
        if (!Same(Offer.SessionId, Id) || !Same(Offer.RequestId, State.RequestId) || Offer.Revision != Before ||
            !Same(Offer.PlayerId, Viewer) || !Same(Offer.UnitId, bA ? ScoutsA : ScoutsB) || Offer.Members.Num() != 5 ||
            Offer.Action != (bMove ? ELiveCoreGroundAction::NormalMove : ELiveCoreGroundAction::Deployment) ||
            (bMove && (!bA || !Same(State.Phase, TEXT("battle / movement"))))) { return false; }

        const FVector2D Alpha[] = {{2, 50}, {2, 51.8}, {2, 53.6}, {3.8, 50}, {3.8, 51.8}};
        const FVector2D Beta[] = {{3, 3}, {3, 4.8}, {3, 6.6}, {4.8, 3}, {4.8, 4.8}};
        // Match the standard near-edge formation in prepare_p5_ow_use494.py.
        const FVector2D Alpha494[] = {{1, 43}, {1, 44.8}, {1, 46.6}, {2.8, 43}, {2.8, 44.8}};
        const FVector2D Beta494[] = {{1, 17}, {1, 15.2}, {1, 13.4}, {2.8, 17}, {2.8, 15.2}};
        const FVector2D* Formation = bCore494 ? (bA ? Alpha494 : Beta494) : (bA ? Alpha : Beta);
        const FVector2D Offset = bCore494 ? FVector2D(0, -4) : FVector2D(4, 0);
        TArray<FLiveCoreDeploymentPose> Poses;
        TSet<FString> Seen;
        for (const auto& Member : Offer.Members)
        {
            if (Member.ModelId.IsEmpty() || Seen.Contains(Member.ModelId) || Member.RadiusInches <= 0) { return false; }
            Seen.Add(Member.ModelId);
            if (bMove)
            {
                const auto* Start = FindModel(State.Models, Member.ModelId);
                if (!Start || !Same(Start->OwnerPlayerId, A) || !Same(Start->PlacedUnitId, ScoutsA) ||
                    Start->PositionInches != FVector(Member.StartInches, 0) || Start->FacingDegrees != Member.StartFacingDegrees ||
                    Start->RadiusInches != Member.RadiusInches) { return false; }
                Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, Member.StartInches + Offset, Member.StartFacingDegrees});
            }
            else
            {
                if (FindModel(Expected, Member.ModelId)) { return false; }
                const FVector2D Point = Formation[Poses.Num()];
                Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, Point, bA ? 0.0 : 180.0});
                auto& Want = Expected.AddDefaulted_GetRef();
                Want.Id = Member.ModelId;
                Want.OwnerPlayerId = Viewer;
                Want.PlacedUnitId = Offer.UnitId;
                Want.PositionInches = FVector(Point, 0);
                Want.FacingDegrees = Poses.Last().FacingDegrees;
                Want.RadiusInches = Member.RadiusInches;
            }
        }
        if (bMove)
        {
            for (auto& Want : Expected)
            {
                if (Same(Want.OwnerPlayerId, A)) { Want.PositionInches += FVector(Offset, 0); }
            }
        }
        return Session->SubmitDeployment(Offer, Poses);
    }

    bool CheckUnits(const FLiveCoreState& State, const TCHAR* NextUnit)
    {
        if (Same(NextUnit, ScoutsB))
        {
            return Same(Viewer, B) && State.Options.Num() == 1 && ScoutChoice(State, ScoutsB) &&
                ReserveUnitRows(State).IsEmpty();
        }
        const bool bAfter = !Same(NextUnit, ScoutsA);
        const bool bLast = Same(NextUnit, Strategic);
        const int32 Count = bLast ? 1 : (bAfter ? 2 : 3);
        if (!Same(State.Phase, TEXT("battle / movement")) || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != Count || State.Models.Num() != 10 || State.UnplacedModelCount != 4 ||
            PlacedUnitRows(State).Num() != 2) { return false; }
        const int32 Squad = Choice(State, ScoutsA);
        if (bAfter ? Squad != INDEX_NONE : FocusMembers(State, Squad).Num() != 5) { return false; }
        for (int32 Index = 0; Index < State.Models.Num(); ++Index)
        {
            if (FocusForModel(State, Index) != (Same(State.Models[Index].OwnerPlayerId, A) ? Squad : INDEX_NONE))
            { return false; }
        }
        TSet<FString> Seen;
        for (const TCHAR* UnitId : {DeepStrike, Strategic})
        {
            if (bLast && Same(UnitId, DeepStrike)) { continue; }
            const int32 Index = Choice(State, UnitId);
            if (Index == INDEX_NONE || !FocusMembers(State, Index).IsEmpty()) { return false; }
            const auto& Unit = State.Options[Index].OfferedUnit;
            if (!Unit || Unit->Location != ELiveCoreUnitLocation::Reserve ||
                Unit->ModelIds.Num() != (Same(UnitId, DeepStrike) ? 3 : 1)) { return false; }
            for (const FString& Member : Unit->ModelIds)
            {
                if (Member.IsEmpty() || Seen.Contains(Member) || FindModel(State.Models, Member)) { return false; }
                Seen.Add(Member);
                // Capture only A's first offer. Compare all later offers, including round two.
                if (Completed < ActionCount) { ReserveUnits.Emplace(Member, UnitId); }
                else if (!ReserveUnits.ContainsByPredicate([&](const auto& Pair)
                    { return Same(Pair.Key, Member) && Same(Pair.Value, UnitId); })) { return false; }
            }
        }
        return Seen.Num() == (bLast ? 1 : 4) && ReserveUnits.Num() == 4;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(FString::Printf(TEXT("After %d player actions. %s"), Completed, Error)); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Endpoint, Id, PreviousRequest;
    double Started;
    const EStop Stop;
    const bool bCore494;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    const TCHAR* Viewer = A;
    int32 Completed = 0, Handoffs = 0, LocalCount = 0, ReceiptStatus = 0;
    int64 Before = -1, ReceiptRevision = -1, ReservedPoints = 0;
    bool bAwaitingResult = false, bStale = false;
    TArray<FLiveCoreModel> Expected;
    TArray<TPair<FString, FString>> ReserveUnits;
    FBoardHover PreviousHover;
    TOptional<FPlacedUnitRow> PreviousRow;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshPathRealTest,
    "Warhammer.LiveCore.Deployment.FreshPathSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshPathRealTest::RunTest(const FString& Parameters)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core493 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.3.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(this, Valid));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshTurn494RealTest,
    "Warhammer.LiveCore.Setup.FreshTurn494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshTurn494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::OpeningTurn));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshRound494RealTest,
    "Warhammer.LiveCore.Setup.FreshRound494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshRound494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::OpeningRound));
    return true;
}
#endif
