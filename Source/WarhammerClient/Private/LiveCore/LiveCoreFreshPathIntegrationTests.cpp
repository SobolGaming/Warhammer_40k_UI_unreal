#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonValue.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreShootingReview.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"
#include "Migration/CoreBoundaryEvidence.h"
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

enum class EStop
{
    NormalMove, OpeningTurn, OpeningRound, Match, HoldFire, Matrix, Split, Resolve, SplitEnd, ReserveShot, ReserveCannon
};

bool FiresReserve(EStop Stop)
{
    return Stop == EStop::ReserveShot || Stop == EStop::ReserveCannon;
}

bool ChoosesTarget(EStop Stop)
{
    return Stop == EStop::Resolve || Stop == EStop::SplitEnd;
}

bool IncludesSplit(EStop Stop)
{
    return Stop == EStop::Split || ChoosesTarget(Stop);
}

bool CloseArrival(EStop Stop)
{
    return IncludesSplit(Stop) || FiresReserve(Stop);
}

bool IncludesReply(EStop Stop)
{
    return Stop == EStop::Matrix || IncludesSplit(Stop);
}

bool IncludesHold(EStop Stop)
{
    return Stop == EStop::HoldFire || IncludesReply(Stop) || FiresReserve(Stop);
}

constexpr const TCHAR* MovementAction = TEXT("select_movement_action");
constexpr const TCHAR* Placement = TEXT("submit_placement_proposal");
constexpr const TCHAR* Ingress = TEXT("ingress");
constexpr const TCHAR* Stationary = TEXT("remain_stationary");
constexpr int32 MatchActionCount = 75;
constexpr int32 HoldActionCount = 37;
constexpr int32 ReserveActionCount = HoldActionCount + 3; // One shooter, Normal and one declaration.
constexpr int32 MatrixActionCount = 44; // Through B's declaration, before choosing a target or keeping dice.
constexpr int32 ResolveActionCount = MatrixActionCount + 1;
constexpr const TCHAR* Reroll = TEXT("use_stratagem");
constexpr const TCHAR* Keep = TEXT("decline_stratagem_window");
constexpr const TCHAR* Allocate = TEXT("select_damage_allocation_model");
constexpr const TCHAR* ShootingType = TEXT("select_shooting_type");
constexpr const TCHAR* Declaration = TEXT("submit_shooting_declaration");
constexpr const TCHAR* ResolveTarget = TEXT("select_resolve_target_unit");

struct FMatchStep
{
    FStep Decision;
    int32 Round;
    const TCHAR* Owner;
    const TCHAR* Reserve = nullptr;
};

// This is a fixed test script. Never advance past a missing or different offer.
TArray<FMatchStep> RemainingTurns(EStop Stop)
{
    TArray<FMatchStep> Result;
    for (int32 Round = 2; Round <= 5; ++Round)
    {
        const auto AddA = [&](const TCHAR* Request, const TCHAR* Option)
        { Result.Add(FMatchStep{{A, Request, Option}, Round, A}); };
        if (Round == 2)
        {
            for (const TCHAR* Unit : {Strategic, DeepStrike})
            {
                AddA(UnitChoice, Unit);
                Result.Add(FMatchStep{{A, MovementAction, Ingress}, Round, A, Unit});
                Result.Add(FMatchStep{{A, Placement, nullptr}, Round, A, Unit});
            }
        }
        AddA(UnitChoice, ScoutsA);
        AddA(MovementAction, Stationary);
        if (Round > 2)
        {
            AddA(UnitChoice, DeepStrike);
            AddA(MovementAction, Stationary);
            AddA(UnitChoice, Strategic);
            AddA(MovementAction, Stationary);
        }
        Result.Add(FMatchStep{{B, Reaction, nullptr}, Round, A});
        if (IncludesHold(Stop))
        {
            AddA(ShootingChoice, ScoutsA);
            AddA(ShootingType, TEXT("normal"));
            AddA(Declaration, nullptr);
            if (Stop == EStop::HoldFire)
            {
                AddA(ShootingChoice, nullptr); // Inspect the remaining shooters without selecting one.
                return Result;
            }
            if (FiresReserve(Stop))
            {
                AddA(ShootingChoice, Stop == EStop::ReserveCannon ? Strategic : DeepStrike);
                AddA(ShootingType, TEXT("normal"));
                AddA(Declaration, nullptr);
                AddA(Reroll, nullptr); // Inspect only. Neither re-roll option is submitted.
                return Result;
            }
            AddA(ShootingChoice, CompleteShooting);
            // Repeat B's stationary move and A's decline. This time B fires.
            for (const auto& Step : Reply494)
            {
                if (FCString::Strcmp(Step.Request, ShootingChoice) == 0) { break; }
                Result.Add(FMatchStep{Step, Round, B});
            }
            Result.Add(FMatchStep{{B, ShootingChoice, ScoutsB}, Round, B});
            Result.Add(FMatchStep{{B, ShootingType, TEXT("normal")}, Round, B});
            Result.Add(FMatchStep{{B, Declaration, nullptr}, Round, B});
            if (IncludesSplit(Stop))
            {
                Result.Add(FMatchStep{{B, ResolveTarget, nullptr}, Round, B});
                if (Stop == EStop::Resolve)
                { Result.Add(FMatchStep{{B, Reroll, nullptr}, Round, B}); } // Inspect only.
            }
            return Result;
        }
        AddA(ShootingChoice, CompleteShooting);
        for (const auto& Step : Reply494) { Result.Add(FMatchStep{Step, Round, B}); }
    }
    return Result;
}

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
        !State.BattleTurn && !State.HeroicCharge && !State.HeroicChargeRoll && !State.Blessings && !State.ResolveTargets &&
        !State.ShootingDie && !State.CurrentShootingDie() &&
        !State.ShootingAllocation && !State.CurrentShootingAllocation() && !State.FinalResult && FinalResultSummary(State).IsEmpty() &&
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
          bCore494(InStop != EStop::NormalMove)
    {
        if (Stop == EStop::Match || IncludesHold(Stop)) { Later = RemainingTurns(Stop); }
    }

    virtual bool Update() override
    {
        if (!Session)
        {
            if ((Stop == EStop::Match && RoundActionCount + Later.Num() != MatchActionCount) ||
                (Stop == EStop::HoldFire && RoundActionCount + Later.Num() != HoldActionCount + 1) ||
                (FiresReserve(Stop) && RoundActionCount + Later.Num() != ReserveActionCount + 1) ||
                (Stop == EStop::Matrix && RoundActionCount + Later.Num() != MatrixActionCount) ||
                ((Stop == EStop::Split || Stop == EStop::SplitEnd) && RoundActionCount + Later.Num() != ResolveActionCount) ||
                (Stop == EStop::Resolve && RoundActionCount + Later.Num() != ResolveActionCount + 1))
            { Test->AddError(TEXT("Unexpected match script length.")); return true; }
            Session = FLiveCoreSession::Create();
            Session->CreateAndStart(Endpoint);
            return false;
        }
        // The local development host takes longer to commit as the match grows.
        // Bound all 75 choices and readbacks together. Keep the per-command budget separate.
        constexpr double FullMatchSeconds = 30.0 * 60.0;
        const double Budget = Stop == EStop::Match ? FullMatchSeconds :
            (IncludesReply(Stop) || FiresReserve(Stop)) ? 12.0 * 60.0 : (bCore494 ? 420.0 : 240.0);
        if (FPlatformTime::Seconds() - Started > Budget)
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
        if (!Same(State.SessionId, Id) || !BoardMatches(State) || Arrival.Offer || !Arrival.Poses.IsEmpty())
        { return Finish(TEXT("Unexpected game, model state or stale arrival review.")); }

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
        else if (bRefreshingRifles)
        {
            if (!Held || State.ProjectionVersion <= Held->ProjectionVersion || State.AcceptedActionCount != LocalCount ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                !Same(State.LastOutcomeCode, TEXT("command_committed")) || State.ProjectionRevision != ReceiptRevision)
            { return Finish(TEXT("Expected a fresh read with the same Normal shooting receipt.")); }
        }
        else if (State.AcceptedActionCount != 0 || (Handoffs > 0 && (State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted || !State.LastOutcomeCode.IsEmpty())) ||
            !FormerSurfacesHidden(State))
        { return Finish(TEXT("A new viewer inherited a receipt, action count or inspectable selection.")); }

        // The final command requires one more metadata GET to confirm the completed projection.
        // A live refresh reads only the projection. Handoff, completed refresh and reopen also read metadata.
        const int32 Deliveries = Completed + Handoffs + Readbacks;
        const int32 LiveRefreshes = IncludesHold(Stop) ? Readbacks : 0;
        if (Requests.Posts != Completed || Requests.ProjectionsAfterPost != Deliveries ||
            Requests.RequestsSeen != 2 * Deliveries - LiveRefreshes + (Completed == MatchActionCount ? 1 : 0))
        { return Finish(TEXT("Unexpected number of commands or refreshed projections.")); }
        const bool bOwnMissionChosen = Completed >= (Same(Viewer, A) ? 1 : 2);
        if (bOwnMissionChosen ? !Same(State.MissionSummary, TEXT("fixed: assassination, bring_it_down"))
                              : !State.MissionSummary.IsEmpty())
        { return Finish(TEXT("Unexpected mission disclosure for this viewer.")); }

        const int32 LaterIndex = Completed - RoundActionCount;
        if (Stop == EStop::Match && Completed == MatchActionCount) { return CheckFinal(State); }
        const FMatchStep* Current = Later.IsValidIndex(LaterIndex) ? &Later[LaterIndex] : nullptr;
        FMatchStep Resolution{};
        // If Core advanced without an offer, check the remaining unit on both
        // views and stop. Never substitute Hold fire or proceed to a later shot.
        const bool bReserve = FiresReserve(Stop) && Completed >= HoldActionCount;
        const bool bNoDeclaration = bReserve && Completed == ReserveActionCount - 1 &&
            (Same(State.RequestType, ShootingChoice) || !HeldOptions.IsEmpty());
        if (bNoDeclaration)
        {
            Resolution = FMatchStep{{A, ShootingChoice, nullptr}, 2, A};
            Current = &Resolution;
        }
        const bool bResolving = Stop == EStop::Matrix && Completed >= MatrixActionCount;
        const bool bSplitEnding = Stop == EStop::SplitEnd && Completed >= ResolveActionCount;
        if (bSplitEnding)
        {
            if (!SplitStep(State, Resolution))
            { return Finish(TEXT("Expected a current roll, allocation or round-three Movement after split fire.")); }
            Current = &Resolution;
        }
        if (bResolving)
        {
            if (!RifleStep(State, Resolution))
            { return Finish(TEXT("Unexpected choice after B fired one Normal rifle.")); }
            Current = &Resolution;
        }
        if (bCore494 && Completed >= ActionCount)
        {
            if (!TurnProjection(State, Current))
            { return Finish(TEXT("Unexpected turn, phase, points, model condition or controls.")); }
            if (ChoosesTarget(Stop) && HeldTargets && !RetiredTargetsLocked())
            { return Finish(TEXT("A button from an earlier target offer remained actionable.")); }
            if (Stop == EStop::HoldFire && Completed == HoldActionCount) { return FinishHold(State); }
            if (bReserve && Current && !Same(Current->Decision.Request, Declaration))
            {
                if (!ReservePrompt(State, Current->Decision))
                { return Finish(TEXT("Expected A's unchanged reserve Shooting choice and B's waiting view.")); }
                if (Same(Viewer, B)) { return HandOff(A); }
                if (LocalCount) { return HandOff(B); }
                if (bNoDeclaration)
                { return Finish(TEXT("Core returned to the other shooter after Normal. Check both histories for automatic completion. No shot tested.")); }
                if (Completed == ReserveActionCount)
                {
                    Test->AddInfo(FString::Printf(TEXT("%s PASS committed=40 copies=1 placed=14 cp_each=3 vp_each=0 reroll_unanswered=1"),
                        Stop == EStop::ReserveCannon ? TEXT("ReserveCannon494") : TEXT("ReserveShot494")));
                    return Finish(nullptr);
                }
            }
            if (IncludesSplit(Stop) && Completed == MatrixActionCount)
            {
                if (!CheckTargets(State))
                { return Finish(TEXT("Expected only B to have two current target choices and matching board focus.")); }
                if (Same(Viewer, A)) { return HandOff(B); }
                if (!HeldTargets)
                {
                    HeldTargets = State.ResolveTargets;
                    return HandOff(A);
                }
                if (Stop == EStop::Split)
                {
                    Test->AddInfo(TEXT("A held fire with two eligible rifles. B split two rifles between Scouts and Deep Strike. ")
                        TEXT("Both viewers saw 14 undamaged models, 4 CP and 0 VP each. B's target choice is unanswered."));
                    return Finish(nullptr);
                }
            }
            if (Stop == EStop::Resolve && Completed == ResolveActionCount) { return FinishResolve(State); }
            if ((bResolving || bSplitEnding) && Current->Round == 3) { return FinishMatrix(State); }
            // When the same actor continues, inspect the waiting view before returning to submit.
            if (bSplitEnding && LocalCount && Same(Viewer, Current->Decision.Player))
            { return HandOff(Same(Viewer, A) ? B : A); }
            if (Completed == TurnActionCount && Stop == EStop::OpeningTurn) { return FinishTurn(State); }
            if (Completed == RoundActionCount && Stop == EStop::OpeningRound) { return FinishRound(State); }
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

        const auto& Next = Current ? Current->Decision : Completed < ActionCount ? Steps[Completed] :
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
        if (Same(Next.Request, Declaration))
        {
            const bool bReply = Same(Viewer, B);
            if (!(bReserve ? ReviewReserve(State) : ReviewRifles(State, bReply)))
            { return Finish(TEXT("Expected a current shooting offer and a matching local review.")); }
            if (Readbacks == (bReply || bReserve ? 1 : 0))
            {
                bRefreshingRifles = true;
                ++Readbacks;
                Session->Refresh();
                if (!State.bBusy || !ControlsCleared(State) || Session->CanBeginPlayerHandoff() || Requests.Posts != Completed)
                { return Finish(TEXT("Refreshing the declaration left controls active or sent a command.")); }
                return false;
            }
            if (bRefreshingRifles)
            {
                bRefreshingRifles = false;
                return HandOff(bReply ? A : B);
            }
            if (Handoffs != (bReserve ? 24 : bReply ? 23 : 18) || LocalCount != 0)
            { return Finish(TEXT("Expected the same declaration after the other player waited.")); }
        }
        if (!Later.IsEmpty())
        {
            auto& Answered = Same(Viewer, A) ? AnsweredA : AnsweredB;
            if (Answered.Contains(State.RequestId))
            { return Finish(TEXT("This player has already submitted for this request.")); }
            Answered.Add(State.RequestId);
        }
        if (Same(Next.Request, UnitChoice) &&
            !(Current && Same(Viewer, A) ? LaterUnits(State, LaterIndex) : CheckUnits(State, Next.Option)))
        { return Finish(TEXT("Unexpected Movement units or reserve membership for this player.")); }
        if (Same(Next.Request, ShootingChoice) && !(Current && Same(Viewer, A)
            ? SkipPlacedUnits(State) : ShootingChoices(State, Same(Viewer, A) ? ScoutsA : ScoutsB)))
        { return Finish(TEXT("Expected this player's units and the option to skip exactly those offered.")); }
        if (IncludesHold(Stop) && Current && Same(Next.Request, ShootingChoice) && !Same(Next.Option, CompleteShooting))
        {
            Held.Reset();
            ShooterRequest = State.RequestId;
        }
        Before = State.ProjectionRevision;
        PreviousRequest = State.RequestId;
        ReceiptStatus = 0;
        ReceiptRevision = -1;
        bAwaitingResult = true;
        if (Next.Option)
        {
            int32 Index = Choice(State, Next.Option);
            if (Current && Current->Reserve && Same(Next.Option, Ingress) && Same(Current->Reserve, DeepStrike))
            {
                // The public contract also permits distinct method IDs. Use the issued Deep Strike choice.
                const int32 Deep = Choice(State, TEXT("ingress:deep_strike"));
                if (Deep != INDEX_NONE && Index != INDEX_NONE) { return Finish(TEXT("Ambiguous Ingress choices.")); }
                if (Deep != INDEX_NONE) { Index = Deep; }
            }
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
            if (Same(Next.Option, Stationary) && (Current || Same(Viewer, B)))
            {
                if (State.Options[Index].ReserveMovement || !State.ReserveMovementSummary().IsEmpty() ||
                    !Same(State.FiniteOptionLabel(Index), TEXT("Remain Stationary")))
                { return Finish(TEXT("Expected a placed unit to stay without any reserve details.")); }
            }
            else if (Same(Next.Option, Stationary))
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
        else if (Same(Next.Request, ResolveTarget))
        {
            // Keep this delivery alive while dispatch synchronously retires its controls.
            HeldTargets = State.ResolveTargets;
            if (!ChoosesTarget(Stop) || !HeldTargets || !Session->SubmitResolveTarget(*HeldTargets, 0) ||
                !RetiredTargetsLocked() || Session->CanRefresh() || !TargetFocusCleared(State))
            { return Finish(TEXT("Expected one locked Deep Strike selection and no second target command.")); }
        }
        else if (Same(Next.Request, Declaration))
        {
            if (!RifleReview.Confirm(*Session) || RifleReview.Holding() || RifleReview.Matches(Held) || Session->CanRefresh())
            { return Finish(TEXT("Expected one locked shooting declaration confirmation.")); }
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
        else if (Same(Next.Request, Placement))
        {
            if (!Current || !Current->Reserve || !SubmitArrival(State, Current->Reserve))
            { return Finish(TEXT("Expected a reviewed placement for the selected reserve group.")); }
        }
        else if (!SubmitGroup(State, Same(Next.Request, TEXT("submit_movement_proposal"))))
        { return Finish(TEXT("Expected one matching five-Scout ground submission.")); }
        if (!State.bBusy || !ControlsCleared(State) || Session->CanBeginPlayerHandoff() ||
            (bCore494 && (Requests.Posts != Completed + 1 || Requests.bUnexpected)))
        { return Finish(TEXT("Dispatch did not retire the previous controls.")); }
        return false;
    }

private:
    bool PointsMatch(const FLiveCoreState& State, int32 CP) const
    {
        const auto& Points = State.PublicPoints;
        return Points && Same(Points->SessionId, Id) && Same(Points->ViewerPlayerId, Viewer) &&
            Points->Revision == State.ProjectionRevision && Points->ProjectionVersion == State.ProjectionVersion &&
            Points->CommandA == CP && Points->CommandB == CP && Points->VictoryA == 0 && Points->VictoryB == 0;
    }

    bool TurnProjection(const FLiveCoreState& State, const FMatchStep* Current) const
    {
        const int32 Round = Current ? Current->Round : (Completed == RoundActionCount ? 2 : 1);
        const bool bTurnB = Current ? Same(Current->Owner, B) :
            Completed >= TurnActionCount && Completed < RoundActionCount;
        const bool bDeclaration = Current && Same(Current->Decision.Request, Declaration);
        const bool bShooting = Current ? bDeclaration || Same(Current->Decision.Request, ShootingChoice) ||
            Same(Current->Decision.Request, ShootingType) || Same(Current->Decision.Request, Reroll) ||
            Same(Current->Decision.Request, Allocate) || Same(Current->Decision.Request, ResolveTarget) :
            Completed == TurnActionCount - 1 || Completed == RoundActionCount - 1;
        const bool bReaction = Current ? Same(Current->Decision.Request, Reaction) :
            Completed == TurnActionCount - 2 || Completed == RoundActionCount - 2;
        const bool bArrival = Current && Same(Current->Decision.Request, Placement);
        const TCHAR* Owner = bTurnB ? B : A;
        const TCHAR* Actor = Current ? Current->Decision.Player : bReaction ? (bTurnB ? A : B) : Owner;
        // Deep Strike resolves first. Prior damage to that unit still retires Scout captions.
        const bool bOwnAllocation = Current && Same(Current->Decision.Request, Allocate) && Same(Viewer, Actor) &&
            (Stop != EStop::SplitEnd || !DeepPool.Lost);
        // Both defending units get save details until a casualty changes the board.
        const bool bOwnDie = !FiresReserve(Stop) && Current && Same(Current->Decision.Request, Reroll) && Same(Viewer, Actor) &&
            (Stop != EStop::SplitEnd || State.Models.Num() == 14);
        if (Stop == EStop::OpeningRound || !Later.IsEmpty())
        {
            const FString Header = FString::Printf(TEXT("PLAYER %s   /   R%d   /   TURN %s   /   ACT %s"),
                Same(Viewer, A) ? TEXT("A") : TEXT("B"), Round,
                Same(Owner, A) ? TEXT("A") : TEXT("B"), Same(Actor, A) ? TEXT("A") : TEXT("B"));
            if (!Same(State.PlayerHeader(), Header) || PublicPointsSummary(State).IsEmpty()) { return false; }
        }
        if (!Same(State.Phase, bShooting ? TEXT("battle / shooting") : TEXT("battle / movement")) ||
            State.RequestId.IsEmpty() || State.Deployment.IsSet() != bArrival || State.Counteroffensive || State.HeroicIntervention ||
            State.Shooting.IsValid() != (bDeclaration && Same(Viewer, Actor)) ||
            State.ShootingAllocation.IsValid() != bOwnAllocation ||
            State.CurrentShootingAllocation() != State.ShootingAllocation.Get() ||
            State.ShootingDie.IsValid() != bOwnDie || State.CurrentShootingDie() != State.ShootingDie.Get() ||
            State.Melee || State.WeaponGroups || State.bDisplayDeclineSnapshot ||
            State.Overwatch.IsValid() != (bReaction && Same(Viewer, Actor)) ||
            (bReaction && !Same(State.RequestType, Reaction)) ||
            !PointsMatch(State, 2 * Round - (bTurnB ? 0 : 1)) || State.FinalResult ||
            PlacedUnitRows(State).Num() != ExpectedUnitCount())
        { return false; }
        if (IncludesHold(Stop) && Current && bShooting &&
            ((Completed < MatrixActionCount && (State.Models.Num() != 14 || State.UnplacedModelCount)) ||
             State.ScoutAllocation || State.ScoutAttackRoll ||
             State.ScoutArmour || State.OverwatchArmour || State.AttackCount || State.AttackDice || State.AttackOutcome ||
             State.HitRoll || State.WoundRoll || State.SaveRoll || State.HitOutcome || State.WoundOutcome || State.SaveOutcome))
        { return false; }
        return Current || (State.Models.Num() == 10 && State.UnplacedModelCount == 4);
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

    static bool PlacedChoice(const FLiveCoreState& State, const FString& Unit, int32 Scouts = 5, int32 Deep = 3)
    {
        const int32 Index = Choice(State, *Unit);
        const int32 Count = Same(Unit, ScoutsA) ? Scouts : Same(Unit, DeepStrike) ? Deep : Same(Unit, Strategic) ? 1 : 0;
        if (Index == INDEX_NONE || Count == 0 || !State.Options[Index].SkippedShootingUnitIds.IsEmpty() ||
            FocusMembers(State, Index).Num() != Count) { return false; }
        for (int32 I = 0; I < State.Models.Num(); ++I)
        {
            if ((FocusForModel(State, I) == Index) != Same(State.Models[I].PlacedUnitId, Unit)) { return false; }
        }
        return true;
    }

    bool SkipPlacedUnits(const FLiveCoreState& State) const
    {
        const int32 End = Choice(State, CompleteShooting);
        if (End == INDEX_NONE || State.Options[End].OfferedUnit || !FocusMembers(State, End).IsEmpty()) { return false; }
        // Check every issued shooter, in Core's order. Do not infer eligibility from the board.
        const auto& Skipped = State.Options[End].SkippedShootingUnitIds;
        if (Skipped.Num() != State.Options.Num() - 1 || Skipped.IsEmpty()) { return false; }
        if (FiresReserve(Stop) && Completed == ReserveActionCount - 1)
        {
            if (Skipped.Num() != 1 || !Same(Skipped[0], Stop == EStop::ReserveCannon ? DeepStrike : Strategic)) { return false; }
        }
        else if (IncludesHold(Stop))
        {
            const bool bHeld = Completed == HoldActionCount;
            if (Skipped.Num() != (bHeld ? 2 : 3) || !Same(Skipped[0], DeepStrike) || !Same(Skipped.Last(), Strategic) ||
                (!bHeld && !Same(Skipped[1], ScoutsA))) { return false; }
        }
        else if (!PlacedChoice(State, ScoutsA)) { return false; }
        int32 Next = 0;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            if (Index == End) { continue; }
            const auto& Unit = State.Options[Index].Id;
            if (!Same(Skipped[Next++], Unit) || !PlacedChoice(State, Unit)) { return false; }
        }
        return Same(State.FiniteOptionLabel(End), FString::Printf(TEXT("End Shooting and skip %d unit%s\n%s"),
            Skipped.Num(), Skipped.Num() == 1 ? TEXT("") : TEXT("s"), *FString::Join(Skipped, TEXT("\n"))));
    }

    // A owns every prompt in this short branch. Read B between A's original
    // finite choices and the same unanswered choices on A's return.
    bool ReservePrompt(const FLiveCoreState& State, const FStep& Step)
    {
        const int32 FirstVisit = 18 + 2 * (Completed - HoldActionCount);
        if (!Same(State.RequestType, Step.Request) || !Same(Step.Player, A) || State.ResolveTargets ||
            AnsweredA.Num() + AnsweredB.Num() != Completed || Readbacks != (Completed == ReserveActionCount ? 2 : 1) ||
            !Session->CanRefresh() || !Session->CanBeginPlayerHandoff()) { return false; }
        if (Same(Viewer, B))
        {
            return Handoffs == FirstVisit + 1 && LocalCount == 0 && !HeldOptions.IsEmpty() &&
                State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty();
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || AnsweredA.Contains(State.RequestId) ||
            (Same(Step.Request, ShootingChoice) && !SkipPlacedUnits(State)) ||
            (Same(Step.Request, ShootingType) && (State.Options.Num() != 1 || Choice(State, TEXT("normal")) != 0)) ||
            (Same(Step.Request, Reroll) && (!TargetFocusCleared(State) || !RerollButtons(State, Choice(State, Keep)))))
        { return false; }
        if (LocalCount == 1)
        {
            if (Handoffs != FirstVisit || !RemainingRequest.IsEmpty() || !HeldOptions.IsEmpty()) { return false; }
            RemainingRequest = State.RequestId;
            RemainingRevision = State.ProjectionRevision;
            for (int32 Index = 0; Index < State.Options.Num(); ++Index)
            {
                if (!State.HasAvailableOption(State.Options[Index].Id) || State.FiniteOptionLabel(Index).IsEmpty()) { return false; }
                HeldOptions.Emplace(State.Options[Index].Id, State.FiniteOptionLabel(Index));
            }
            return true;
        }
        if (Handoffs != FirstVisit + 2 || LocalCount != 0 || !Same(RemainingRequest, State.RequestId) ||
            RemainingRevision != State.ProjectionRevision || HeldOptions.Num() != State.Options.Num()) { return false; }
        for (int32 Index = 0; Index < HeldOptions.Num(); ++Index)
        {
            if (!Same(HeldOptions[Index].Key, State.Options[Index].Id) ||
                !Same(HeldOptions[Index].Value, State.FiniteOptionLabel(Index))) { return false; }
        }
        RemainingRequest.Reset();
        HeldOptions.Reset();
        return true;
    }

    // Inspect the production encoder without dispatching a command. The HTTP
    // observer counts actual submissions. Core histories verify the accepted row.
    static bool ReserveEncoding(const FLiveCoreState& State, int32 Selected)
    {
        using namespace Warhammer::Migration::E01;
        const auto& Offer = *State.Shooting;
        const bool bHold = Selected == INDEX_NONE;
        const auto Intent = bHold ? ELiveCoreShootingChoice::HoldFire : ELiveCoreShootingChoice::Fire;
        TArray<int32> Indices;
        if (!bHold) { Indices.Add(Selected); }
        FCommandEnvelope Wire;
        FReadError Error;
        const auto Text = LiveCoreProtocol::MakeShootingCommand(State, Offer, TEXT("review-only"), Indices, Intent);
        if (!ReadCommandEnvelope(Text, Wire, Error, EWireProfile::Contract49) ||
            !Same(Wire.SessionId, Offer.SessionId) || Wire.ExpectedSessionRevision != Offer.Revision ||
            !Wire.RequestId || !Same(*Wire.RequestId, Offer.RequestId) || !Same(Wire.SubmissionKind, TEXT("parameterized_payload")))
        { return false; }
        const auto Body = Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
        if (!Body || !Body->TryGetArrayField(TEXT("declarations"), Rows) || !Rows || Rows->Num() != Indices.Num())
        { return false; }
        if (Body->Values.Num() != 10 || !Same(Body->GetStringField(TEXT("proposal_kind")), TEXT("shooting_declaration")) ||
            !Same(Body->GetStringField(TEXT("proposal_request_id")), Offer.RequestId) ||
            !Same(Body->GetStringField(TEXT("player_id")), Offer.ViewerId) || Body->GetNumberField(TEXT("battle_round")) != 2 ||
            !Same(Body->GetStringField(TEXT("unit_instance_id")), Offer.UnitId) ||
            !Same(Body->GetStringField(TEXT("source_decision_request_id")), Offer.SourceRequestId) ||
            !Same(Body->GetStringField(TEXT("source_decision_result_id")), Offer.SourceResultId) ||
            !Same(Body->GetStringField(TEXT("visibility_cache_key")), Offer.VisibilityKey) ||
            !Body->HasTypedField<EJson::Null>(TEXT("firing_deck_selection"))) { return false; }
        if (bHold) { return true; }
        if (!Offer.Weapons.IsValidIndex(Selected) || (*Rows)[0]->Type != EJson::Object) { return false; }
        const auto& Shot = Offer.Weapons[Selected];
        const auto Row = (*Rows)[0]->AsObject();
        return Row && Row->Values.Num() == 9 &&
            Same(Row->GetStringField(TEXT("attacker_model_instance_id")), Shot.AttackerModelId) &&
            Same(Row->GetStringField(TEXT("weapon_instance_id")), Shot.WeaponId) &&
            Same(Row->GetStringField(TEXT("wargear_id")), Shot.WargearId) &&
            Same(Row->GetStringField(TEXT("weapon_profile_id")), Shot.ProfileId) &&
            Same(Row->GetStringField(TEXT("target_unit_instance_id")), Offer.TargetUnitId) &&
            Same(Row->GetStringField(TEXT("shooting_type")), TEXT("normal")) &&
            Row->HasTypedField<EJson::Array>(TEXT("selected_weapon_ability_ids")) &&
            Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
            Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
            Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id"));
    }

    bool ReviewReserve(const FLiveCoreState& State)
    {
        const auto Offer = State.Shooting;
        const bool bCannon = Stop == EStop::ReserveCannon;
        const TCHAR* Unit = bCannon ? Strategic : DeepStrike;
        const FString Gear = bCannon ? TEXT("core-heavy-cannon") : TEXT("core-drop-carbine");
        const FVector Position = bCannon ? FVector(7, 57, 0) : FVector(1, 32, 0);
        if (!Offer || !Offer->bReserveShooter || !Offer->UsesBearerRows() || Offer->UsesScoutRifles() ||
            Offer->bOverwatchSnap || Offer->bRangerRifle || !Offer->UsesExplicitSelection() || Offer->UsesSplitFire() ||
            Offer->InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Offer->EligibleIndex != INDEX_NONE ||
            !Offer->OutOfRangeTargetIds.IsEmpty() || Offer->Weapons.Num() != (bCannon ? 1 : 3) ||
            !Offer->HasSupportedEligibleCount() || !Same(Offer->UnitId, Unit) || !Same(Offer->TargetUnitId, ScoutsB) ||
            !Same(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->SquadGameId) ||
            !Same(Offer->ViewerId, A) || Offer->Round != 2 || !Same(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            State.DecisionPresentation != Presentation::Shooting || !State.Options.IsEmpty() || State.ResolveTargets ||
            ShooterRequest.IsEmpty() || !Same(Offer->SourceRequestId, ShooterRequest) ||
            Offer->SourceResultId.IsEmpty() || Offer->VisibilityKey.IsEmpty() ||
            (Held && (Held == Offer || !Same(Held->RequestId, Offer->RequestId) || Held->Revision != Offer->Revision ||
                !Same(Held->SourceResultId, Offer->SourceResultId) || !Same(Held->VisibilityKey, Offer->VisibilityKey) ||
                Held->Weapons.Num() != Offer->Weapons.Num()))) { return false; }

        const int32 Seen = Requests.RequestsSeen;
        TSet<int32> Bearers;
        TSet<FString> Copies;
        TArray<int32> Selected;
        int32 Pick = INDEX_NONE;
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            const auto& Shot = Offer->Weapons[I];
            const FScoutRifleRow Row{Offer, I};
            const int32 Model = Row.BearerIndex(State);
            if (!State.Models.IsValidIndex(Model) || Bearers.Contains(Model) || !Row.Highlights(State, Model) ||
                !Same(State.Models[Model].Id, Shot.AttackerModelId) || !Same(State.Models[Model].PlacedUnitId, Unit) ||
                !Same(State.Models[Model].OwnerPlayerId, A) || Shot.WeaponId.IsEmpty() || Copies.Contains(Shot.WeaponId) ||
                !Same(Shot.WargearId, Gear) || !Same(Shot.ProfileId, Gear + TEXT(":standard")) ||
                !Same(Shot.WeaponName, bCannon ? TEXT("Core heavy cannon") : TEXT("Core drop carbine")) ||
                !Shot.SecondUnavailableReason.IsEmpty() ||
                (Held && (!Same(Held->Weapons[I].WeaponId, Shot.WeaponId) ||
                    !Same(Held->Weapons[I].AttackerModelId, Shot.AttackerModelId) ||
                    !Same(Held->Weapons[I].UnavailableReason, Shot.UnavailableReason)))) { return false; }
            Bearers.Add(Model);
            Copies.Add(Shot.WeaponId);
            if (Offer->ToggleSelection(Selected, I) != Shot.UnavailableReason.IsEmpty() ||
                (!Shot.UnavailableReason.IsEmpty() && (Selected.Contains(I) || RifleReview.Begin(Offer, {I})))) { return false; }
            if (State.Models[Model].PositionInches.Equals(Position, 1.e-6)) { Pick = I; }
        }
        constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
        if (!Selected.Contains(Pick) || Selected.Num() != Offer->EligibleCount ||
            !LiveCoreProtocol::MakeShootingCommand(State, *Offer, TEXT("review-only")).IsEmpty() ||
            RifleReview.Begin(Offer, {}) || RifleReview.Begin(Offer, Selected, Hold) ||
            !RifleReview.Begin(Offer, {}, Hold) || !RifleReview.Matches(Offer) || !RifleReview.Holding() ||
            !ReserveEncoding(State, INDEX_NONE)) { return false; }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (RifleReview.Includes(I)) { return false; }
        }
        RifleReview.Cancel();
        if (RifleReview.Holding() || RifleReview.Confirm(*Session) || !RifleReview.Begin(Offer, Selected) ||
            RifleReview.Holding() || !RifleReview.Matches(Offer)) { return false; }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (RifleReview.Includes(I) != Selected.Contains(I)) { return false; }
        }
        // Edit the reviewed volley down to exactly one explicitly reselected
        // copy. A stale review must fail even on redelivery of the same request.
        RifleReview.Cancel();
        if (RifleReview.Matches(Offer) || RifleReview.Confirm(*Session)) { return false; }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (Selected.Contains(I) && !Offer->ToggleSelection(Selected, I)) { return false; }
        }
        if (!Selected.IsEmpty() || !Offer->ToggleSelection(Selected, Pick) || Selected.Num() != 1 || Selected[0] != Pick)
        { return false; }
        if (Held)
        {
            if (!RifleReview.Begin(Held, Selected) || RifleReview.Matches(Offer) ||
                FScoutRifleRow{Held, Pick}.BearerIndex(State) != INDEX_NONE || RifleReview.Confirm(*Session)) { return false; }
            RifleReview.Cancel();
        }
        if (!RifleReview.Begin(Offer, Selected) || RifleReview.Holding() || !RifleReview.Matches(Offer) ||
            !ReserveEncoding(State, Pick)) { return false; }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (RifleReview.Includes(I) != (I == Pick)) { return false; }
        }
        Held = Offer;
        return !State.bBusy && Session->CanRefresh() && Session->CanBeginPlayerHandoff() &&
            Requests.RequestsSeen == Seen && Requests.Posts == Completed;
    }

    bool ReviewRifles(const FLiveCoreState& State, bool bReply)
    {
        const auto& Offer = State.Shooting;
        const TCHAR* Shooter = bReply ? ScoutsB : ScoutsA;
        const TCHAR* Target = bReply ? ScoutsA : ScoutsB;
        const bool bSplit = bReply && IncludesSplit(Stop);
        const int32 ExpectedEligible = CloseArrival(Stop) ? (bReply ? 5 : 2) : 4;
        if (!Offer || State.DecisionPresentation != Presentation::Shooting || !State.Options.IsEmpty() ||
            !Same(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->SquadGameId) ||
            !Same(Offer->RequestId, State.RequestId) || Offer->Revision != State.ProjectionRevision ||
            Offer->ProjectionVersion != State.ProjectionVersion || Offer->Round != 2 || !Same(Offer->ViewerId, Viewer) ||
            !Same(Offer->UnitId, Shooter) || !Same(Offer->TargetUnitId, Target) || ShooterRequest.IsEmpty() ||
            !Same(Offer->SourceRequestId, ShooterRequest) || Offer->SourceResultId.IsEmpty() || Offer->VisibilityKey.IsEmpty() ||
            Offer->InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Offer->bOverwatchSnap || Offer->bRangerRifle ||
            Offer->EligibleIndex != INDEX_NONE || Offer->EligibleCount != ExpectedEligible || Offer->Weapons.Num() != 5 ||
            Offer->UsesSplitFire() != bSplit || !Same(Offer->SecondTargetUnitId, bSplit ? DeepStrike : TEXT("")) ||
            (Held && (Offer == Held || !Same(Held->RequestId, Offer->RequestId) || Held->Revision != Offer->Revision ||
                !Same(Held->SourceResultId, Offer->SourceResultId) || !Same(Held->VisibilityKey, Offer->VisibilityKey))))
        { return false; }

        // Only enemies out of range for every rifle belong in the separate list.
        const auto& Excluded = Offer->OutOfRangeTargetIds;
        if (Excluded.Num() != (bSplit ? 1 : bReply ? 2 : 0) ||
            (bReply && !Excluded.ContainsByPredicate([](const FString& Unit) { return Same(Unit, Strategic); })) ||
            (bReply && !bSplit && !Excluded.ContainsByPredicate([](const FString& Unit) { return Same(Unit, DeepStrike); })))
        { return false; }
        int32 ScoutsRifle = INDEX_NONE, DeepRifle = INDEX_NONE;
        TArray<int32> Eligible, Single;
        TSet<int32> Bearers;
        TSet<FString> Copies;
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            const auto& Rifle = Offer->Weapons[I];
            const FScoutRifleRow Row{Offer, I};
            const int32 Model = Row.BearerIndex(State);
            if (!State.Models.IsValidIndex(Model) || Bearers.Contains(Model) || !Row.Highlights(State, Model) ||
                !Same(State.Models[Model].Id, Rifle.AttackerModelId) || !Same(State.Models[Model].PlacedUnitId, Shooter) ||
                Rifle.WeaponId.IsEmpty() || Copies.Contains(Rifle.WeaponId) || !Same(Rifle.WargearId, TEXT("core-bolt-rifle")) ||
                !Same(Rifle.ProfileId, TEXT("core-bolt-rifle:standard")) ||
                (Held && (!Same(Held->Weapons[I].WeaponId, Rifle.WeaponId) ||
                    !Same(Held->Weapons[I].AttackerModelId, Rifle.AttackerModelId)))) { return false; }
            Bearers.Add(Model);
            Copies.Add(Rifle.WeaponId);
            const auto& Position = State.Models[Model].PositionInches;
            // Check Core's diagnostics against the fixed fixture for each bearer.
            const bool bOutOfRange = Position.Equals(FVector(1, bReply ? 13.4 : 42.6, 0), 1.e-6);
            const bool bBlocked = CloseArrival(Stop) && !bOutOfRange &&
                FMath::IsNearlyEqual(Position.X, bReply ? 2.8 : 1.0, 1.e-6);
            const TCHAR* Reason = bOutOfRange ? TEXT("out_of_range") : bBlocked ? TEXT("not_visible") : TEXT("");
            if (!Same(Rifle.UnavailableReason, Reason) || !Rifle.SecondUnavailableReason.IsEmpty()) { return false; }
            if (bSplit)
            {
                TArray<FLiveCoreRifleTarget> Draft;
                const auto& Deep = Offer->SecondTargetUnitId;
                if (Offer->ToggleSelection(Eligible, I) || Offer->ToggleTarget(Draft, I, Strategic) ||
                    Offer->ToggleTarget(Draft, I, Offer->TargetUnitId) != Rifle.UnavailableReason.IsEmpty() ||
                    !Offer->ToggleTarget(Draft, I, Deep) || Draft.Num() != 1 || !Draft[0].Matches(I, Deep) ||
                    !Offer->ToggleTarget(Draft, I, Deep) || !Draft.IsEmpty()) { return false; }
                if (Position.Equals(FVector(1, 17, 0), 1.e-6)) { ScoutsRifle = I; }
                if (Position.Equals(FVector(1, 15.2, 0), 1.e-6)) { DeepRifle = I; }
                continue;
            }
            if (bReply && Position.Equals(FVector(1, 17, 0), 1.e-6) && !Offer->ToggleSelection(Single, I))
            { return false; }
            if (Offer->ToggleSelection(Eligible, I) != Rifle.UnavailableReason.IsEmpty()) { return false; }
        }
        const auto KeepReview = [&]()
        {
            Held = Offer;
            return !State.bBusy && Session->CanRefresh() && Session->CanBeginPlayerHandoff() && Requests.Posts == Completed;
        };
        if (bSplit) { return ReviewSplit(Offer, ScoutsRifle, DeepRifle) && KeepReview(); }
        if (Eligible.Num() != ExpectedEligible) { return false; }
        if (!Held)
        {
            if (!RifleReview.Begin(Offer, Eligible) || RifleReview.Holding() || !RifleReview.Matches(Offer)) { return false; }
            for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
            {
                if (RifleReview.Includes(I) != Eligible.Contains(I)) { return false; }
            }
            RifleReview.Cancel();
        }

        if (bReply)
        {
            if (Single.Num() != 1 || !Eligible.Contains(Single[0]) || !RifleReview.Begin(Offer, Single) ||
                !RifleReview.Matches(Offer) || RifleReview.Holding()) { return false; }
            for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
            {
                if (RifleReview.Includes(I) != (I == Single[0])) { return false; }
            }
            return KeepReview();
        }

        // An empty ordinary selection is never a request to hold fire.
        const auto BeginHold = [&]()
        {
            return RifleReview.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) &&
                RifleReview.Matches(Offer) && RifleReview.Holding();
        };
        if (RifleReview.Begin(Offer, {}) || !BeginHold()) { return false; }
        if (!Held)
        {
            RifleReview.Cancel();
            if (RifleReview.Matches(Offer) || RifleReview.Holding() || !BeginHold()) { return false; }
        }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (RifleReview.Includes(I)) { return false; }
        }
        return KeepReview();
    }

    bool ReviewSplit(const TSharedPtr<const FLiveCoreShootingOffer>& Offer, int32 ScoutsRifle, int32 DeepRifle)
    {
        if (ScoutsRifle == INDEX_NONE || DeepRifle == INDEX_NONE || ScoutsRifle == DeepRifle) { return false; }
        const auto& Scouts = Offer->TargetUnitId;
        const auto& Deep = Offer->SecondTargetUnitId;
        TArray<FLiveCoreRifleTarget> Selected;
        if (RifleReview.BeginTargets(Offer, Selected) || RifleReview.Begin(Offer, {ScoutsRifle}) ||
            !RifleReview.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) || !RifleReview.Holding())
        { return false; }
        RifleReview.Cancel();

        // Pick the second bearer first. Each physical rifle must retain its own enemy.
        if (!Offer->ToggleTarget(Selected, DeepRifle, Deep) || !Offer->ToggleTarget(Selected, ScoutsRifle, Scouts) ||
            Selected.Num() != 2) { return false; }
        // Exercise cancellation on the first delivery and a superseded review
        // after refresh and handoff, even though the same request is pending.
        if (!RifleReview.BeginTargets(Held ? Held : Offer, Selected)) { return false; }
        if (Held && (RifleReview.Matches(Offer) || RifleReview.Confirm(*Session))) { return false; }
        RifleReview.Cancel();
        if (RifleReview.Matches(Offer) || RifleReview.IncludesTarget(ScoutsRifle, Scouts) ||
            RifleReview.IncludesTarget(DeepRifle, Deep) || RifleReview.Confirm(*Session) ||
            !RifleReview.BeginTargets(Offer, Selected) || !RifleReview.Matches(Offer) || RifleReview.Holding())
        { return false; }
        for (int32 I = 0; I < Offer->Weapons.Num(); ++I)
        {
            if (RifleReview.IncludesTarget(I, Scouts) != (I == ScoutsRifle) ||
                RifleReview.IncludesTarget(I, Deep) != (I == DeepRifle) ||
                RifleReview.Includes(I) != (I == ScoutsRifle || I == DeepRifle)) { return false; }
        }
        return true;
    }

    bool FinishHold(const FLiveCoreState& State)
    {
        if (!Same(State.RequestType, ShootingChoice) || AnsweredA.Num() + AnsweredB.Num() != HoldActionCount ||
            !Session->CanRefresh() || !Session->CanBeginPlayerHandoff() || Readbacks != 1)
        { return Finish(TEXT("Expected an unanswered Shooting choice after 37 committed commands.")); }
        if (Same(Viewer, B))
        {
            if (Handoffs != 19 || State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's remaining Shooting choices.")); }
            return HandOff(A);
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || AnsweredA.Contains(State.RequestId) ||
            !SkipPlacedUnits(State))
        { return Finish(TEXT("Expected only the Deep Strike unit, vehicle and the option to skip those two.")); }
        if (Handoffs == 18 && LocalCount == 1)
        {
            RemainingRequest = State.RequestId;
            RemainingRevision = State.ProjectionRevision;
            return HandOff(B);
        }
        if (Handoffs != 20 || !Same(State.RequestId, RemainingRequest) || State.ProjectionRevision != RemainingRevision)
        { return Finish(TEXT("Handoff changed A's remaining Shooting decision.")); }
        Test->AddInfo(TEXT("Created a 49.4 game and committed 37 choices. A's Scouts held fire in round two. ")
            TEXT("Both viewers saw 14 undamaged models, 3 CP and 0 VP each. A's two remaining shooters are unanswered."));
        return Finish(nullptr);
    }

    // Simulate late presses on both buttons during dispatch and after handoff.
    bool RetiredTargetsLocked() const
    {
        const int32 Seen = Requests.RequestsSeen;
        return HeldTargets && Session->GetState().CurrentResolveTargets() != HeldTargets.Get() &&
            !Session->SubmitResolveTarget(*HeldTargets, 0) && !Session->SubmitResolveTarget(*HeldTargets, 1) &&
            Requests.RequestsSeen == Seen;
    }

    static bool TargetFocusCleared(const FLiveCoreState& State)
    {
        if (State.ResolveTargets || State.CurrentResolveTargets() || !FocusMembers(State, 0).IsEmpty() ||
            !FocusMembers(State, 1).IsEmpty() || State.Options.ContainsByPredicate([](const auto& Option)
            { return Option.bRequiresResolveTarget; })) { return false; }
        for (int32 I = 0; I < State.Models.Num(); ++I)
        {
            if (FocusForModel(State, I) != INDEX_NONE) { return false; }
        }
        return true;
    }

    bool CheckTargets(const FLiveCoreState& State) const
    {
        if (!Same(State.RequestType, ResolveTarget) || AnsweredA.Num() + AnsweredB.Num() != MatrixActionCount ||
            State.Models.Num() != 14 || State.UnplacedModelCount || Readbacks != 2 ||
            !Session->CanRefresh() || !Session->CanBeginPlayerHandoff()) { return false; }
        if (Same(Viewer, A))
        {
            return Handoffs == 24 && HeldTargets && State.DecisionPresentation == Presentation::OtherActor &&
                State.Options.IsEmpty() && TargetFocusCleared(State);
        }

        const auto Offer = State.ResolveTargets;
        if (!Offer || State.CurrentResolveTargets() != Offer.Get() || !Same(Offer->ViewerId, B) ||
            !Same(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Same(Offer->RequestId, State.RequestId) || !Same(Offer->ShooterId, ScoutsB) || Offer->SequenceId.IsEmpty() ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            AnsweredB.Contains(State.RequestId)) { return false; }

        // Returning to B delivers the same pending choice. The old button must stay retired.
        if (HeldTargets)
        {
            if (Handoffs != 25 || LocalCount != 0 || HeldTargets == Offer || HeldTargets->Revision != Offer->Revision ||
                !Same(HeldTargets->RequestId, Offer->RequestId) || !Same(HeldTargets->SequenceId, Offer->SequenceId))
            { return false; }
        }
        else if (Handoffs != 23 || LocalCount != 1) { return false; }

        for (int32 I = 0; I < 2; ++I)
        {
            const TCHAR* Unit = I == 0 ? DeepStrike : ScoutsA;
            const TCHAR* Name = I == 0 ? TEXT("CORE Deep Strike Unit") : TEXT("CORE Intercessor-like Infantry");
            const auto& Target = Offer->Targets[I];
            const auto& Option = State.Options[I];
            const auto Members = FocusMembers(State, I);
            if (!Same(Target.Id, Unit) || !Same(Target.Name, Name) || !Same(Target.OptionId, FString(TEXT("resolve-target:")) + Unit) ||
                !Same(Option.Id, Target.OptionId) || !Same(Option.Label, Name) || !Option.bRequiresResolveTarget ||
                !Option.bAvailable || !State.HasAvailableOption(Option.Id) || !Option.OfferedUnit ||
                !Same(State.FiniteOptionLabel(I), I == 0 ? Name : TEXT("CORE Intercessor-like Infantry (Scouts)")) ||
                Members.Num() != (I == 0 ? 3 : 5) || Target.ModelIds.Num() != Members.Num() ||
                Option.OfferedUnit->ModelIds.Num() != Members.Num()) { return false; }
            for (int32 J = 0; J < Members.Num(); ++J)
            {
                if (!State.Models.IsValidIndex(Members[J])) { return false; }
                const auto& Model = State.Models[Members[J]];
                if (!Same(Model.OwnerPlayerId, A) || !Same(Model.PlacedUnitId, Unit) || !Same(Model.PlacedUnitName, Name) ||
                    !Same(Model.Id, Target.ModelIds[J]) || !Same(Model.Id, Option.OfferedUnit->ModelIds[J])) { return false; }
            }
        }
        // The vehicle and all five friendly Scouts must remain outside both choices.
        for (int32 I = 0; I < State.Models.Num(); ++I)
        {
            const auto& Unit = State.Models[I].PlacedUnitId;
            const int32 Index = Same(Unit, DeepStrike) ? 0 : Same(Unit, ScoutsA) ? 1 : INDEX_NONE;
            if (FocusForModel(State, I) != Index) { return false; }
        }
        return !State.bBusy && Requests.Posts == Completed && State.CurrentResolveTargets() == Offer.Get();
    }

    using EDieStep = FLiveCoreShootingDie::EStep;

    static bool RerollButtons(const FLiveCoreState& State, int32 Pass)
    {
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            !State.Options.IsValidIndex(Pass)) { return false; }
        const auto& Free = State.Options[Pass];
        const auto& Paid = State.Options[1 - Pass];
        return Free.bAvailable && Paid.bAvailable && !Paid.Id.IsEmpty() && !Same(Free.Id, Paid.Id) &&
            State.HasAvailableOption(Free.Id) && State.HasAvailableOption(Paid.Id) &&
            Same(Free.Label, TEXT("Decline Stratagem Window")) && Same(Paid.Label, TEXT("Command Re-roll")) &&
            Same(State.FiniteOptionLabel(Pass), Free.Label) && Same(State.FiniteOptionLabel(1 - Pass), Paid.Label);
    }

    const FLiveCoreShootingDie* RerollChoices(const FLiveCoreState& State, EDieStep Step) const
    {
        const auto* Roll = State.CurrentShootingDie();
        const int32 Pass = Choice(State, Keep);
        if (!Roll || !Roll->Turn || Roll->Turn != State.BattleTurn || Roll->Step != Step ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Roll->GameId) || Roll->RollId.IsEmpty() ||
            Roll->Attack < 1 || Roll->Attack > 2 || Roll->Die < 1 || Roll->Die > 6 || Roll->Cost != 1 ||
            !RerollButtons(State, Pass) || Roll->DeclineIndex != Pass ||
            !Same(Roll->DeclineId, State.Options[Pass].Id) || !Same(Roll->RerollId, State.Options[1 - Pass].Id))
        { return nullptr; }

        const TCHAR* Name = Step == EDieStep::Hit ? TEXT("Hit") : Step == EDieStep::Wound ? TEXT("Wound") : TEXT("Armour");
        const TCHAR* Title = Step == EDieStep::Hit ? TEXT("Bolt rifle hit roll") :
            Step == EDieStep::Wound ? TEXT("Bolt rifle wound roll") : TEXT("Armour save");
        const FString Summary = FString::Printf(TEXT("Attack %d   /   %s die   /   %d\n\n")
            TEXT("Decline to keep this die for free. Command Re-roll costs 1 CP."), Roll->Attack, Name, Roll->Die);
        return Same(Roll->Title, Title) && Same(Roll->Summary, Summary) ? Roll : nullptr;
    }

    bool FinishResolve(const FLiveCoreState& State)
    {
        // Core selected the only rifle group. Check the new finite controls without answering the roll.
        if (!Same(State.RequestType, Reroll) || AnsweredA.Num() + AnsweredB.Num() != ResolveActionCount ||
            !HeldTargets || !FLiveCoreSnap494TestAccess::SameGame(*Session, HeldTargets->GameId) ||
            !TargetFocusCleared(State) ||
            State.Models.Num() != 14 || State.UnplacedModelCount || Readbacks != 2 || Requests.Posts != Completed ||
            !Session->CanRefresh() || !Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected a new re-roll choice after B's target selection.")); }
        if (Same(Viewer, A))
        {
            if (Handoffs != 26 || State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("A must wait without B's re-roll controls.")); }
            return HandOff(B);
        }
        const auto* Roll = RerollChoices(State, EDieStep::Hit);
        if (!Roll || Roll->Attack != 1 || AnsweredB.Contains(State.RequestId))
        { return Finish(TEXT("Expected B's first hit die with Command Re-roll and decline.")); }
        if (Handoffs == 25 && LocalCount == 1)
        {
            HeldDie = State.ShootingDie;
            RemainingRequest = State.RequestId;
            RemainingRevision = State.ProjectionRevision;
            return HandOff(A);
        }
        if (Handoffs != 27 || LocalCount != 0 || !Same(State.RequestId, RemainingRequest) ||
            State.ProjectionRevision != RemainingRevision || !HeldDie || HeldDie.Get() == Roll ||
            !Same(HeldDie->RollId, Roll->RollId) || !Same(HeldDie->RerollId, Roll->RerollId) || HeldDie->Die != Roll->Die)
        { return Finish(TEXT("Handoff changed B's unanswered re-roll choice.")); }
        Test->AddInfo(TEXT("B chose Deep Strike first after splitting fire. 45 player choices committed. ")
            TEXT("Both viewers saw 14 undamaged models, 4 CP and 0 VP each. B's first re-roll is unanswered."));
        return Finish(nullptr);
    }

    static bool AllocationChoices(const FLiveCoreState& State, const TCHAR* Unit, bool bCaptions)
    {
        const auto* Prompt = State.CurrentShootingAllocation();
        const bool bDeep = Same(Unit, DeepStrike);
        if ((!bDeep && !Same(Unit, ScoutsA)) || State.Options.Num() != (bDeep ? 3 : 5) || bCaptions != (Prompt != nullptr))
        { return false; }
        if (Prompt && (Prompt->ModelIds.Num() != State.Options.Num() || !Same(Prompt->UnitId, Unit) ||
            !Same(Prompt->Title, bDeep ? TEXT("Choose a Deep Strike model") : TEXT("Choose a defending Scout")) ||
            !Same(Prompt->UnitName, bDeep ? TEXT("CORE Deep Strike Unit") : TEXT("CORE Intercessor-like Infantry")) ||
            !Prompt->Summary.Contains(Prompt->UnitName, ESearchCase::CaseSensitive) || !Prompt->Summary.Contains(TEXT("inches"))))
        { return false; }
        TSet<FString> Labels;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Option = State.Options[Index];
            const auto* Model = FindModel(State.Models, Option.Id);
            if (!Option.bAvailable || !State.HasAvailableOption(Option.Id) || !Same(Option.Label, Option.Id) ||
                (Prompt && !Same(Prompt->ModelIds[Index], Option.Id)) ||
                !Model || !Model->Wounds || Model->Wounds->Remaining != 2 || Model->Wounds->Starting != 2 ||
                !Same(Model->OwnerPlayerId, A) || !Same(Model->PlacedUnitId, Unit)) { return false; }
            const FString Label = Prompt ? FString::Printf(TEXT("X %.2f   Y %.2f   /   Wounds 2 of 2"),
                Model->PositionInches.X, Model->PositionInches.Y) : Option.Id;
            if (!Same(State.FiniteOptionLabel(Index), Label) || Labels.Contains(Label)) { return false; }
            Labels.Add(Label);
        }
        return true;
    }

    // Check only the rolls Core actually offers. The die annotation never selects an option.
    bool RifleStep(const FLiveCoreState& State, FMatchStep& Out)
    {
        if (Completed != MatrixActionCount + ShooterRolls + Saves + Allocations ||
            AnsweredA.Num() + AnsweredB.Num() != Completed || Readbacks != 2 || State.ScoutAllocation ||
            State.ScoutAttackRoll || State.ScoutArmour || State.OverwatchArmour || State.WeaponGroups ||
            (!WaitingFor.IsEmpty() && !Same(WaitingFor, State.RequestType))) { return false; }
        if (Same(State.RequestType, UnitChoice))
        {
            Out = FMatchStep{{A, UnitChoice, nullptr}, 3, A};
            return ShooterRolls >= 2;
        }
        const bool bWaiting = State.DecisionPresentation == Presentation::OtherActor;
        const bool bDefender = Same(Viewer, A) != bWaiting;
        const bool bAllocate = Same(State.RequestType, Allocate);
        if (bSawMovement || (!bAllocate && !Same(State.RequestType, Reroll)) ||
            (bAllocate && !bDefender) || (bDefender && ShooterRolls < 3) || (!bDefender && Saves))
        { return false; }
        Out = FMatchStep{{bDefender ? A : B, bAllocate ? Allocate : Reroll, nullptr}, 2, B};
        if (bWaiting)
        {
            if (LocalCount == 0 || !WaitingFor.IsEmpty()) { return false; }
            WaitingFor = State.RequestType;
            return true;
        }
        WaitingFor.Reset();
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() < 2)
        { return false; }
        if (bAllocate)
        {
            if (Allocations >= Saves || !AllocationChoices(State, ScoutsA, true)) { return false; }
            // Use the first issued model. Keep its ID until the ordinary dispatch
            // copies the selected option and invalidates the projection.
            AllocationId = State.Options[0].Id;
            Out.Decision.Option = *AllocationId;
            Recipients.Add(AllocationId);
            ++Allocations;
            return true;
        }

        const EDieStep Step = bDefender ? EDieStep::Armour : ShooterRolls < 2 ? EDieStep::Hit : EDieStep::Wound;
        const auto* Roll = RerollChoices(State, Step);
        auto& Seen = bDefender ? SaveRollIds : ShooterRollIds;
        if (!Roll || Seen.Contains(Roll->RollId)) { return false; }
        Seen.Add(Roll->RollId);

        // The two hits are ordered. Subsequent batches can skip either attack.
        if (Step == EDieStep::Hit)
        {
            if (Roll->Attack != ShooterRolls + 1) { return false; }
        }
        else if (Step == EDieStep::Wound)
        {
            if (!WoundAttacks.IsEmpty() && Roll->Attack <= WoundAttacks.Last()) { return false; }
            WoundAttacks.Add(Roll->Attack);
        }
        else
        {
            if (Allocations || Roll->Attack <= LastSaveAttack || !WoundAttacks.Contains(Roll->Attack)) { return false; }
            LastSaveAttack = Roll->Attack;
        }
        if (bDefender ? ++Saves > ShooterRolls - 2 : ++ShooterRolls > 4) { return false; }
        Out.Decision.Option = Keep;
        return true;
    }

    struct FSplitPool
    {
        int32 ShooterDice = 0, Armour = 0, LastArmour = 0;
        int32 Lost = 0, Removed = 0;
        TArray<int32> WoundNumbers;
        TArray<FString> Selected;

        int32 Actions() const { return ShooterDice + Armour + Selected.Num(); }

        bool Complete() const
        {
            // A wounded recipient can absorb the second save without another prompt.
            return ShooterDice >= 2 && (Selected.Num() == Armour || (Armour == 2 && Selected.Num() == 1 && Lost > 0));
        }
    };

    bool SplitRoll(const FLiveCoreState& State, bool bDefender)
    {
        const auto* Roll = State.CurrentShootingDie();
        // Core picks the remaining target and its only group. If A never had
        // to act, B's next first hit still starts a new batch on the intact board.
        if (!bSecondPool && !bDefender && (DeepPool.Armour ||
            (DeepPool.ShooterDice >= 2 && Roll && Roll->Step == EDieStep::Hit && Roll->Attack == 1)))
        {
            if (!DeepPool.Complete()) { return false; }
            bSecondPool = true;
        }
        auto& Pool = bSecondPool ? ScoutPool : DeepPool;
        if (bDefender ? !Pool.Selected.IsEmpty() || Pool.Armour >= Pool.ShooterDice - 2 :
            Pool.Armour || Pool.ShooterDice >= 4)
        { return false; }
        const EDieStep Step = bDefender ? EDieStep::Armour : Pool.ShooterDice < 2 ? EDieStep::Hit : EDieStep::Wound;
        if (Roll)
        {
            auto& Seen = bDefender ? SaveRollIds : ShooterRollIds;
            if (!RerollChoices(State, Step) || Seen.Contains(Roll->RollId)) { return false; }
            Seen.Add(Roll->RollId);
            if (Step == EDieStep::Hit && Roll->Attack != Pool.ShooterDice + 1) { return false; }
            if (Step == EDieStep::Wound)
            {
                if (!Pool.WoundNumbers.IsEmpty() && Roll->Attack <= Pool.WoundNumbers.Last()) { return false; }
                Pool.WoundNumbers.Add(Roll->Attack);
            }
            if (Step == EDieStep::Armour)
            {
                if (Roll->Attack <= Pool.LastArmour || !Pool.WoundNumbers.Contains(Roll->Attack)) { return false; }
                Pool.LastArmour = Roll->Attack;
            }
        }
        // Generic windows expose the buttons alone. The histories check the actual dice and target.
        else if (!RerollButtons(State, Choice(State, Keep))) { return false; }
        if (bDefender) { ++Pool.Armour; }
        else { ++Pool.ShooterDice; }
        return true;
    }

    bool SplitStep(const FLiveCoreState& State, FMatchStep& Out)
    {
        if (Completed != ResolveActionCount + DeepPool.Actions() + ScoutPool.Actions() ||
            AnsweredA.Num() + AnsweredB.Num() != Completed || Readbacks != 2 ||
            !HeldTargets || !FLiveCoreSnap494TestAccess::SameGame(*Session, HeldTargets->GameId) ||
            State.ScoutAllocation || State.ScoutAttackRoll || State.ScoutArmour || State.OverwatchArmour ||
            State.ResolveTargets || !Session->CanRefresh() || !Session->CanBeginPlayerHandoff() ||
            (!WaitingFor.IsEmpty() && !Same(WaitingFor, State.RequestType))) { return false; }
        if (Same(State.RequestType, UnitChoice))
        {
            Out = FMatchStep{{A, UnitChoice, nullptr}, 3, A};
            return bSecondPool && DeepPool.Complete() && ScoutPool.Complete() && WaitingFor.IsEmpty();
        }
        const bool bWaiting = State.DecisionPresentation == Presentation::OtherActor;
        const bool bDefender = Same(Viewer, A) != bWaiting;
        const bool bAllocate = Same(State.RequestType, Allocate);
        if (bSawMovement || Completed >= ResolveActionCount + 16 || !TargetFocusCleared(State) ||
            (bAllocate ? !bDefender : !Same(State.RequestType, Reroll))) { return false; }
        Out = FMatchStep{{bDefender ? A : B, bAllocate ? Allocate : Reroll, nullptr}, 2, B};

        // Visit both projections for every prompt. If we first saw the actor,
        // compare only that viewer's original request and options on return.
        if (LocalCount)
        {
            if (SplitActor || !WaitingFor.IsEmpty() || !RemainingRequest.IsEmpty()) { return false; }
            SplitActor = Out.Decision.Player;
            WaitingFor = State.RequestType;
        }
        else if (!SplitActor || !Same(SplitActor, Out.Decision.Player)) { return false; }
        if (bWaiting)
        {
            return State.Options.IsEmpty();
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() < 2) { return false; }
        if (LocalCount)
        {
            RemainingRequest = State.RequestId;
            RemainingRevision = State.ProjectionRevision;
            HeldDie = State.ShootingDie;
            for (int32 Index = 0; Index < State.Options.Num(); ++Index)
            {
                if (!State.Options[Index].bAvailable) { return false; }
                HeldOptions.Emplace(State.Options[Index].Id, State.FiniteOptionLabel(Index));
            }
            return true;
        }
        if (!RemainingRequest.IsEmpty())
        {
            const auto* Roll = State.CurrentShootingDie();
            if (!Same(RemainingRequest, State.RequestId) || State.ProjectionRevision != RemainingRevision ||
                HeldOptions.Num() != State.Options.Num() || HeldDie.IsValid() != (Roll != nullptr) ||
                (HeldDie && (HeldDie.Get() == Roll || !Same(HeldDie->RollId, Roll->RollId) ||
                    HeldDie->Die != Roll->Die || HeldDie->Step != Roll->Step || HeldDie->Attack != Roll->Attack)))
            { return false; }
            for (int32 Index = 0; Index < HeldOptions.Num(); ++Index)
            {
                if (!Same(HeldOptions[Index].Key, State.Options[Index].Id) ||
                    !Same(HeldOptions[Index].Value, State.FiniteOptionLabel(Index))) { return false; }
            }
            HeldOptions.Reset();
            HeldDie.Reset();
            RemainingRequest.Reset();
        }
        SplitActor = nullptr;
        WaitingFor.Reset();
        if (!bAllocate)
        {
            Out.Decision.Option = Keep;
            return SplitRoll(State, bDefender);
        }
        auto& Pool = bSecondPool ? ScoutPool : DeepPool;
        if (Pool.Selected.Num() >= Pool.Armour || Pool.Lost ||
            !AllocationChoices(State, bSecondPool ? ScoutsA : DeepStrike, !DeepPool.Lost)) { return false; }
        AllocationId = State.Options[0].Id;
        Pool.Selected.Add(AllocationId);
        Out.Decision.Option = *AllocationId;
        return true;
    }

    bool FinishMatrix(const FLiveCoreState& State)
    {
        // Either player may submit the final Shooting choice. Visit both
        // projections and end on A, without answering the new request.
        if (!Session->CanRefresh() || !Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected a settled round-three Movement request.")); }
        if (Same(Viewer, B))
        {
            if (bSawMovement || State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                !ReserveUnitRows(State).IsEmpty())
            { return Finish(TEXT("Expected B to wait without A's round-three controls.")); }
            bSawMovement = true;
            return HandOff(A);
        }
        const int32 Scouts = 5 - (Stop == EStop::SplitEnd ? ScoutPool.Removed : State.UnplacedModelCount);
        const int32 Deep = 3 - DeepPool.Removed;
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3 ||
            AnsweredA.Contains(State.RequestId) || !ReserveUnitRows(State).IsEmpty() ||
            !PlacedChoice(State, ScoutsA, Scouts) || !PlacedChoice(State, DeepStrike, Scouts, Deep) ||
            !PlacedChoice(State, Strategic))
        { return Finish(TEXT("Expected A's three units and their surviving Movement members.")); }
        if (!bSawMovement)
        {
            RemainingRequest = State.RequestId;
            RemainingRevision = State.ProjectionRevision;
            return HandOff(B);
        }
        if (!RemainingRequest.IsEmpty() && (!Same(State.RequestId, RemainingRequest) ||
            State.ProjectionRevision != RemainingRevision))
        { return Finish(TEXT("Handoff changed A's unanswered Movement request.")); }
        if (Stop == EStop::SplitEnd)
        {
            const int32 Selected = DeepPool.Selected.Num() + ScoutPool.Selected.Num();
            Test->AddInfo(FString::Printf(TEXT("SplitEnd494 PASS deep_first=1 committed=%d declines=%d allocations=%d ")
                TEXT("deep_losses=%d scout_losses=%d deep_survivors=%d scout_survivors=%d ")
                TEXT("cp_each=5 vp_each=0 movement_unanswered=1 deep_saves=%d deep_allocations=%d"),
                Completed, Completed - ResolveActionCount - Selected, Selected, DeepPool.Lost, ScoutPool.Lost, Deep, Scouts,
                DeepPool.Armour, DeepPool.Selected.Num()));
            return Finish(nullptr);
        }
        Test->AddInfo(FString::Printf(TEXT("Checked die details for hit (%d), wound (%d) and armour save (%d) offers."),
            ShooterRolls - WoundAttacks.Num(), WoundAttacks.Num(), Saves));
        Test->AddInfo(FString::Printf(TEXT("A held fire and skipped both arrivals. B fired one of four eligible rifles ")
            TEXT("at A's Scouts. Kept %d dice and made %d allocations in %d committed choices. ")
            TEXT("Both players have 5 CP and 0 VP. A's round-three Movement is unanswered."),
            ShooterRolls + Saves, Allocations, Completed));
        return Finish(nullptr);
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

    enum class EFinalRead { OutcomeB, HandoffA, RefreshA, ReopenB, RefreshB };

    bool CheckFinal(const FLiveCoreState& State)
    {
        const bool bA = FinalRead == EFinalRead::HandoffA || FinalRead == EFinalRead::RefreshA;
        const auto& Result = State.FinalResult;
        const FString Summary = FinalResultSummary(State);
        if (State.DecisionPresentation != Presentation::GameComplete || !Same(State.Phase, TEXT("complete")) ||
            State.BattleTurn || !Same(State.PlayerHeader(), bA ? TEXT("PLAYER A") : TEXT("PLAYER B")) ||
            !State.RequestId.IsEmpty() || !State.RequestType.IsEmpty() || !State.Options.IsEmpty() ||
            State.Deployment || State.Overwatch || State.Counteroffensive || State.HeroicIntervention ||
            State.HeroicCharge || State.HeroicChargeRoll || State.Blessings || State.Shooting || State.Melee || State.WeaponGroups ||
            State.bDisplayDeclineSnapshot || !Session->CanRefresh() || !Session->CanBeginPlayerHandoff() ||
            State.Models.Num() != 14 || State.UnplacedModelCount != 0 || PlacedUnitRows(State).Num() != 4 ||
            !PointsMatch(State, 10) || !Result || !FLiveCoreSnap494TestAccess::SameGame(*Session, Result->GameId) ||
            Result->BattleRound != 5 || !Result->bDraw || Result->VictoryA != 0 || Result->VictoryB != 0 ||
            Result->RawVictoryA != 0 || Result->RawVictoryB != 0 || Result->ProjectionHash.IsEmpty() ||
            !Same(Summary, TEXT("Draw    /    Final VP    A 0    B 0")) || !Same(PublicPointsSummary(State), Summary))
        { return Finish(TEXT("Expected Core's round-five draw, 10 CP each and 14 read-only models.")); }

        // Compare hashes and visible revisions only within the same viewer.
        if (FinalRead == EFinalRead::OutcomeB)
        {
            if (Handoffs != 37 || LocalCount != 1 || !Same(Viewer, B) ||
                AnsweredA.Num() + AnsweredB.Num() != MatchActionCount)
            { return Finish(TEXT("Expected B's final committed Shooting completion.")); }
            FinalB = *Result;
            FinalRead = EFinalRead::HandoffA;
            return HandOff(A);
        }
        if (Handoffs != 38 || !Same(Viewer, bA ? A : B))
        { return Finish(TEXT("Unexpected viewer after completion.")); }
        if (FinalRead == EFinalRead::HandoffA) { FinalA = *Result; }
        const auto& Original = bA ? FinalA : FinalB;
        if (Result->Revision != Original.Revision || !Same(Result->ProjectionHash, Original.ProjectionHash))
        { return Finish(TEXT("A read changed this player's final checkpoint.")); }
        if (FinalRead == EFinalRead::HandoffA || FinalRead == EFinalRead::ReopenB)
        {
            FinalDelivery = State.ProjectionVersion;
            FinalRead = bA ? EFinalRead::RefreshA : EFinalRead::RefreshB;
            ++Readbacks;
            Session->Refresh();
            if (!State.bBusy || !ControlsCleared(State) || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Refresh retained a stale result or enabled a handoff.")); }
            return false;
        }
        if (State.ProjectionVersion <= FinalDelivery)
        { return Finish(TEXT("Expected a fresh delivery of the completed board.")); }
        if (FinalRead == EFinalRead::RefreshA)
        {
            // Reopen as B in a new client. Retain the HTTP observer's totals across both clients.
            Session->Shutdown();
            PreviousHover.Clear();
            PreviousRow.Reset();
            Viewer = B;
            FinalRead = EFinalRead::ReopenB;
            ++Readbacks;
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { ObserveChange(); });
            Session->OpenExistingSession(Endpoint, Id, Viewer);
            return false;
        }
        Test->AddInfo(TEXT("Created and finished a five-round 49.4 game in 75 committed player commands. ")
            TEXT("Both viewers confirmed a 0-0 draw and 14 undamaged models through handoff, refresh and reopen."));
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
        Arrival.OnSessionChanged(State);
        if (Held)
        {
            RifleReview.Cancel();
            bStale |= State.Shooting == Held || FScoutRifleRow{Held, 0}.BearerIndex(State) != INDEX_NONE;
        }
        if (State.bHandoffPending) { bStale |= !CurtainClear(State, Viewer) || !FormerSurfacesHidden(State); }
        else if (bRefreshingRifles && State.bBusy)
        {
            bStale |= !Same(State.ViewerPlayerId, Viewer) || !ControlsCleared(State);
        }
        else if (Completed == MatchActionCount && State.bBusy)
        {
            // A fresh open has no viewer until metadata is verified.
            const bool bOpening = FinalRead == EFinalRead::ReopenB && State.SessionId.IsEmpty() &&
                State.ViewerPlayerId.IsEmpty() && !State.bHasSession;
            bStale |= !ControlsCleared(State) || !State.MissionSummary.IsEmpty() ||
                (!bOpening && !Same(State.ViewerPlayerId, Viewer));
        }
        else if (!Same(State.ViewerPlayerId, Viewer) || (State.bBusy && !bAwaitingResult))
        {
            // Ready must keep the curtain up throughout both authenticated reads.
            bStale = true;
        }
        if (bAwaitingResult && State.bBusy)
        {
            bStale |= !ControlsCleared(State);
            // Keep the POST status even when the final projection triggers a metadata GET.
            if (State.bLastCommandHasOutcome && ReceiptRevision < 0)
            {
                ReceiptStatus = State.LastHttpStatus;
                ReceiptRevision = State.SessionRevision;
            }
        }
    }

    bool HandOff(const TCHAR* Target)
    {
        // Exercise cached inspection handles before clearing the board for the other player.
        const auto& Current = Session->GetState();
        PreviousHover.Clear();
        PreviousRow.Reset();
        if (!Current.Models.IsEmpty() &&
            (!PreviousHover.Update(Current, 0) || PreviousHover.Details(Current).IsEmpty()))
        { return Finish(TEXT("Could not inspect a placed model before handoff.")); }
        if (Same(Current.Phase, TEXT("battle / movement")) || Current.FinalResult)
        {
            const auto Rows = PlacedUnitRows(Current);
            if (Rows.Num() != ExpectedUnitCount() || InspectPlacedUnit(Current, Rows[0], INDEX_NONE) == INDEX_NONE)
            { return Finish(TEXT("Could not inspect the placed roster before handoff.")); }
            PreviousRow = Rows[0];
        }
        const int32 BeforeHandoff = Requests.RequestsSeen;
        Viewer = Target;
        if (!Session->BeginPlayerHandoff() || !CurtainClear(Session->GetState(), Target) ||
            (ChoosesTarget(Stop) && HeldTargets && !RetiredTargetsLocked()) ||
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

    int32 ExpectedUnitCount() const
    {
        return Expected.Num() == 14 ? 4 : Expected.Num() == 11 ? 3 : 2;
    }

    bool SplitHealthMatches(TArray<int32>& Health)
    {
        if (Health.Num() != 14 || (!FinalHealth.IsEmpty() && FinalHealth.Num() != Health.Num())) { return false; }
        // Compare the same ordered public members on every delivery. Only
        // the current recipient can change on the allocation's committed read.
        for (int32 Index = 0; Index < FinalHealth.Num(); ++Index)
        {
            const int32 Loss = FinalHealth[Index] - Health[Index];
            if (!Loss) { continue; }
            const auto& Want = Expected[Index];
            auto& Pool = bSecondPool ? ScoutPool : DeepPool;
            if (!bAwaitingResult || !Same(Want.Id, AllocationId) ||
                !Same(Want.PlacedUnitId, bSecondPool ? ScoutsA : DeepStrike) ||
                Loss < 0 || Loss > Pool.Armour - Pool.Selected.Num() + 1) { return false; }
            Pool.Lost += Loss;
            if (Pool.Lost > Pool.Armour) { return false; }
            if (Health[Index] == 0) { ++Pool.Removed; }
        }
        FinalHealth = MoveTemp(Health);
        AllocationId.Reset();
        return true;
    }

    bool BoardMatches(const FLiveCoreState& State)
    {
        if (Completed == ActionCount && (!State.PublicPoints || State.PublicPoints->CommandA != 1 ||
            State.PublicPoints->CommandB != 1)) { return false; }
        if (State.BoardBoundsInches.Min != FVector2D(0, 0) || State.BoardBoundsInches.Max != FVector2D(44, 60) ||
            State.Models.Num() + State.UnplacedModelCount != 14) { return false; }
        int32 Removed = 0, Lost = 0;
        TArray<int32> Health;
        const bool bCheckWounds = bCore494 && Completed + (bAwaitingResult ? 1 : 0) >= ActionCount;
        for (const auto& Want : Expected)
        {
            const auto* Model = FindModel(State.Models, Want.Id);
            const int32 Wounds = Same(Want.PlacedUnitId, Strategic) ? 12 : 2;
            const bool bRecipient = (Same(Want.PlacedUnitId, ScoutsA) &&
                (Recipients.Contains(Want.Id) || ScoutPool.Selected.Contains(Want.Id))) ||
                (Same(Want.PlacedUnitId, DeepStrike) && DeepPool.Selected.Contains(Want.Id));
            if (!Model && bRecipient)
            {
                ++Removed;
                Lost += Wounds;
                Health.Add(0);
                continue;
            }
            if (!Model || !Same(Model->OwnerPlayerId, Want.OwnerPlayerId) || Model->RadiusInches != Want.RadiusInches ||
                Model->FacingDegrees != Want.FacingDegrees || !Model->PositionInches.Equals(Want.PositionInches, 1.e-9) ||
                Model->Rectangle != Want.Rectangle || Model->Ellipse != Want.Ellipse ||
                (bCheckWounds && (!Model->Wounds || Model->Wounds->Starting != Wounds || Model->Wounds->Remaining < 1 ||
                    Model->Wounds->Remaining > Wounds || (!bRecipient && Model->Wounds->Remaining != Wounds))) ||
                ((bCheckWounds || Same(State.Phase, TEXT("battle / movement"))) && !Same(Model->PlacedUnitId, Want.PlacedUnitId)))
            { return false; }
            if (bCheckWounds)
            {
                Lost += Wounds - Model->Wounds->Remaining;
                Health.Add(Model->Wounds->Remaining);
            }
        }
        if (State.Models.Num() != Expected.Num() - Removed) { return false; }
        if (Stop == EStop::SplitEnd && Completed >= MatrixActionCount)
        {
            return SplitHealthMatches(Health) && Removed == ScoutPool.Removed + DeepPool.Removed &&
                Lost == ScoutPool.Lost + DeepPool.Lost;
        }
        if (Removed > 1 || Lost > Saves) { return false; }
        if (Stop == EStop::Matrix && Completed >= MatrixActionCount && Same(State.RequestType, UnitChoice))
        {
            if (!FinalHealth.IsEmpty() && FinalHealth != Health) { return false; }
            FinalHealth = MoveTemp(Health);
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

    bool ReserveMember(const FString& Member, const FString& Unit) const
    {
        return ReserveUnits.ContainsByPredicate([&](const auto& Pair)
        { return Same(Pair.Key, Member) && Same(Pair.Value, Unit); });
    }

    bool SubmitArrival(const FLiveCoreState& State, const TCHAR* Unit)
    {
        if (State.DecisionPresentation != Presentation::Deployment || !State.Options.IsEmpty() || !State.Deployment)
        { return false; }
        const auto& Offer = *State.Deployment;
        const bool bVehicle = Same(Unit, Strategic);
        if (!Same(Offer.SessionId, Id) || !Same(Offer.PlayerId, A) || !Same(Offer.UnitId, Unit) ||
            !Same(Offer.RequestId, State.RequestId) || Offer.Revision != Before || !Offer.HasPlacementContext() ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || Offer.ArrivalMethods ||
            !(bVehicle ? Offer.IsStrategicReserves() : Offer.IsDeepStrike()) ||
            Offer.Members.Num() != (bVehicle ? 1 : 3)) { return false; }

        const FVector2D Group[] = {{2, 56}, {2, 58}, {4, 58}};
        const FVector2D SplitGroup[] = {{1, 32}, {1, 34}, {1, 36}};
        const auto Target = [&](int32 Index)
        {
            if (bVehicle) { return FVector2D(7, 57); }
            return CloseArrival(Stop) ? SplitGroup[Index] : Group[Index];
        };
        TArray<FDeploymentRow> Rows;
        for (int32 I = 0; I < Offer.Members.Num(); ++I)
        {
            const auto& Member = Offer.Members[I];
            if (!Member.HasSupport() || !Member.PlacedPoseDigest.IsEmpty() || FindModel(Expected, Member.ModelId) ||
                !ReserveMember(Member.ModelId, Unit)) { return false; }
            const auto Point = Target(I);
            Rows.Add(FDeploymentRow{Member.ModelId, FString::SanitizeFloat(Point.X),
                FString::SanitizeFloat(Point.Y), TEXT("0")});
        }
        if (!Arrival.Review(Offer, MoveTemp(Rows)) || Arrival.Stage != FDeploymentDraft::EStage::Review ||
            !Arrival.Offer || !Arrival.Offer->Matches(Offer) || Arrival.PlacementChoice() != ELiveCorePlacementChoice::Offered ||
            Arrival.Poses.Num() != Offer.Members.Num() || Requests.Posts != Completed) { return false; }
        for (int32 I = 0; I < Offer.Members.Num(); ++I)
        {
            const auto& Member = Offer.Members[I];
            const auto& Pose = Arrival.Poses[I];
            if (!Same(Pose.ModelId, Member.ModelId) || Pose.PositionInches != Target(I) ||
                Pose.FacingDegrees != 0 || !Pose.Waypoints.IsEmpty()) { return false; }
            auto& Want = Expected.AddDefaulted_GetRef();
            Want.Id = Pose.ModelId;
            Want.OwnerPlayerId = A;
            Want.PlacedUnitId = Offer.UnitId;
            Want.PositionInches = FVector(Pose.PositionInches, 0);
            Want.FacingDegrees = Pose.FacingDegrees;
            Want.RadiusInches = Member.RadiusInches;
            Want.Rectangle = Member.Rectangle;
            Want.Ellipse = Member.Ellipse;
        }
        // Submit the frozen review once. Session callbacks can invalidate it during dispatch.
        const auto Reviewed = *Arrival.Offer;
        const auto Poses = Arrival.Poses;
        Arrival.Stage = FDeploymentDraft::EStage::Submitted;
        return Session->SubmitDeployment(Reviewed, Poses);
    }

    bool LaterUnits(const FLiveCoreState& State, int32 Start) const
    {
        const auto Reserves = ReserveUnitRows(State);
        int32 Count = 0, ReserveCount = 0;
        for (int32 I = Start; I < Later.Num(); ++I)
        {
            const auto& Step = Later[I].Decision;
            if (Same(Step.Request, Reaction)) { break; }
            if (!Same(Step.Request, UnitChoice)) { continue; }
            ++Count;
            const int32 Index = Choice(State, Step.Option);
            if (Index == INDEX_NONE) { return false; }
            if (Later[I].Round > 2 || Same(Step.Option, ScoutsA))
            {
                if (!PlacedChoice(State, Step.Option)) { return false; }
                continue;
            }
            ++ReserveCount;
            const auto* Row = Reserves.FindByPredicate([&](const FReserveUnitRow& Item)
            { return Same(Item.UnitId, Step.Option); });
            if (!Row || InspectReserveUnit(State, *Row) != Index || !FocusMembers(State, Index).IsEmpty() ||
                Row->ModelIds.Num() != (Same(Step.Option, Strategic) ? 1 : 3)) { return false; }
            for (const auto& Member : Row->ModelIds)
            {
                if (!ReserveMember(Member, Step.Option) || FindModel(State.Models, Member)) { return false; }
            }
        }
        return Count == State.Options.Num() && ReserveCount == Reserves.Num();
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
                else if (!ReserveMember(Member, UnitId)) { return false; }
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
    TArray<FMatchStep> Later;
    TSet<FString> AnsweredA, AnsweredB;
    FDeploymentDraft Arrival;
    FLiveCoreShootingReview RifleReview;
    TSharedPtr<const FLiveCoreShootingOffer> Held;
    TSharedPtr<const FLiveCoreResolveTargets> HeldTargets;
    TSharedPtr<const FLiveCoreShootingDie> HeldDie;
    FString ShooterRequest, RemainingRequest;
    int64 RemainingRevision = -1;
    bool bRefreshingRifles = false;
    FString WaitingFor, AllocationId;
    FSplitPool DeepPool, ScoutPool;
    bool bSecondPool = false;
    const TCHAR* SplitActor = nullptr;
    TArray<TPair<FString, FString>> HeldOptions;
    TSet<FString> Recipients;
    TSet<FString> ShooterRollIds, SaveRollIds;
    TArray<int32> WoundAttacks;
    int32 LastSaveAttack = 0;
    TArray<int32> FinalHealth;
    int32 ShooterRolls = 0, Saves = 0, Allocations = 0;
    bool bSawMovement = false;
    EFinalRead FinalRead = EFinalRead::OutcomeB;
    FLiveCoreFinalResult FinalA, FinalB;
    uint64 FinalDelivery = 0;
    int32 Readbacks = 0;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshMatch494RealTest,
    "Warhammer.LiveCore.Fresh.Match494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshMatch494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::Match));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshHold494RealTest,
    "Warhammer.LiveCore.Fresh.Hold494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshHold494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::HoldFire));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshMatrix494RealTest,
    "Warhammer.LiveCore.Fresh.Matrix494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshMatrix494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::Matrix));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshSplit494RealTest,
    "Warhammer.LiveCore.Fresh.Split494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshSplit494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::Split));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshResolve494RealTest,
    "Warhammer.LiveCore.Fresh.Resolve494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshResolve494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::Resolve));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshSplitEnd494RealTest,
    "Warhammer.LiveCore.Fresh.SplitEnd494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshSplitEnd494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::SplitEnd));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshReserveShot494RealTest,
    "Warhammer.LiveCore.Fresh.ReserveShot494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshReserveShot494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::ReserveShot));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFreshReserveCannon494RealTest,
    "Warhammer.LiveCore.Fresh.ReserveCannon494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFreshReserveCannon494RealTest::RunTest(const FString&)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreFreshPathIntegration::FFreshPathCheck(
        this, Valid, LiveCoreFreshPathIntegration::EStop::ReserveCannon));
    return true;
}
#endif
