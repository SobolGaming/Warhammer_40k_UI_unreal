#pragma once

#include "CoreMinimal.h"
#include "LiveCore/LiveCoreAttackOutcome.h"

namespace Warhammer::LiveCore { struct FDeploymentDraft; }
class IHttpRequest;

enum class ELiveCoreUnitLocation : uint8 { Battlefield, Reserve, Embarked };

struct FLiveCoreOfferedUnit
{
    ELiveCoreUnitLocation Location = ELiveCoreUnitLocation::Battlefield;
    TArray<FString> ModelIds;
    bool bRemainingCombat = false;
};

// Display only. Never use the numbers to enable a choice or construct a command.
struct FLiveCoreReserveFigures
{
    FString ViewerId;
    FString RequestId;
    FString OptionId;
    int64 Contribution = 0;
    int64 Current = 0;
    int64 After = 0;
    int64 Limit = 0;
};

// Read-only context for the stationary option with or without Ingress. Never used for submission or board focus.
struct FLiveCoreReserveMovement
{
    FString SessionId;
    FString RequestId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    FString UnitId;
    FString UnitName;
    FString ReserveKind;
    int32 ModelCount = 0;
    int32 IngressIndex = INDEX_NONE;
};

struct FLiveCoreOption
{
    FString Id;
    FString Label;
    bool bAvailable = true;
    // Present only when this exact finite option matches the viewer's public model map.
    TOptional<FLiveCoreOfferedUnit> OfferedUnit = {};
    // An issued pair must never fall back to a generic button if its binding is lost.
    bool bRequiresImpactPair = false;
    bool bRequiresFightPair = false;
    bool bRequiresScoutDefence = false;
    TOptional<FLiveCoreReserveFigures> ReserveFigures = {};
    bool bShowShootingUnitId = false;
    // Only a verified Shooting completion carries these IDs. This never gives it board focus.
    TArray<FString> SkippedShootingUnitIds = {};
    TSharedPtr<const FLiveCoreReserveMovement> ReserveMovement = {};
    bool bRequiresPunishment = false;
    bool bRequiresAbilityModes = false;
    bool bRequiresUnshakeable = false;
    bool bRequiresHeroicCharge = false;
    bool bRequiresScoutGroup = false;
    bool bRequiresCleanse = false;
    bool bRequiresResolveTarget = false;

    bool OffersDesperateEscape() const;
};

// Physical footprints are distinct from the features they contain.
// Only Core supplies logical grouping and objective associations.
struct FLiveCoreTerrainArea
{
    FString Id, LogicalId, Classification, TemplateId, ObjectiveId;
    FVector2D CenterInches = FVector2D::ZeroVector;
    double RotationDegrees = 0.0;
    TArray<FVector2D> PolygonInches;
};

struct FLiveCoreTerrain
{
    FString Id;
    TArray<FVector2D> PolygonInches;
    // Maximum supplied volume height. This is a visual summary, not collision geometry.
    double HeightInches = 0.0;
};

// One public rectangle or L-shaped ring per player, without cutouts. Display only.
struct FLiveCoreDeploymentZone
{
    FString Id;
    FString OwnerPlayerId;
    TArray<FVector2D> PolygonInches;
    FBox2D BoundsInches = FBox2D(ForceInit);
};

struct FLiveCoreDeploymentZones
{
    FString SessionId;
    FString ViewerPlayerId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    FLiveCoreDeploymentZone A;
    FLiveCoreDeploymentZone B;

    bool CanOutlineOn(const FBox2D& Board) const;
};

struct FLiveCoreObjective
{
    FString Id;
    FVector PositionInches = FVector::ZeroVector;
    double RadiusInches = 0.0;
    FString Role;

    bool HasDisplayData() const;
};

// Model-local dimensions of a centered support from the player projection.
struct FLiveCoreRectangle
{
    double LengthInches = 0.0;
    double WidthInches = 0.0;
    double RotationDegrees = 0.0;

    bool operator==(const FLiveCoreRectangle& Other) const
    {
        return LengthInches == Other.LengthInches && WidthInches == Other.WidthInches &&
            RotationDegrees == Other.RotationDegrees;
    }
};

// Full support dimensions in the model's local frame.
struct FLiveCoreEllipse
{
    double LengthInches = 0.0;
    double WidthInches = 0.0;
    double RotationDegrees = 0.0;

    bool operator==(const FLiveCoreEllipse& Other) const
    {
        return LengthInches == Other.LengthInches && WidthInches == Other.WidthInches &&
            RotationDegrees == Other.RotationDegrees;
    }
};

struct FLiveCoreWounds
{
    int32 Remaining;
    int32 Starting;
};

struct FLiveCoreModel
{
    FString Id;
    FString OwnerPlayerId;
    FVector PositionInches = FVector::ZeroVector;
    double RadiusInches = 0.0;
    double FacingDegrees = 0.0;
    TOptional<FLiveCoreRectangle> Rectangle;
    TOptional<FLiveCoreWounds> Wounds = {};
    // Current visible battlefield identity only. Never an original army selection or a command target.
    FString PlacedUnitId = {};
    TOptional<FLiveCoreEllipse> Ellipse = {};
    // Optional, viewer-scoped text for the verified placement. Never a lookup key.
    FString PlacedUnitName = {};
};

// Original pre-session selection identities, not inferred current formation or
// placement. Core owns the one-based physical bearer mapping and all legality.
struct FLiveCoreRosterBearer
{
    FString UnitSelectionId;
    FString ModelProfileId;
    int64 ModelIndex = 0;
    FString SourceId;
};

struct FLiveCoreRosterEnhancement
{
    FLiveCoreRosterBearer Bearer;
    FString EnhancementId;
};

struct FLiveCoreRosterAttachment
{
    FString SourceUnitSelectionId;
    FString BodyguardUnitSelectionId;
};

struct FLiveCoreRosterStartingCargo
{
    FString TransportUnitSelectionId;
    TArray<FString> EmbarkedUnitSelectionIds;
};

// A narrow, viewer-scoped selection/disclosure seam, not a roster editor or
// complete roster display. No arbitrary JSON/private config is retained.
struct FLiveCorePublicArmyRoster
{
    FString ArmyId;
    FString PlayerId;
    FString FactionId;
    TArray<FString> DetachmentIds;
    TArray<FString> UnitSelectionIds;
    TOptional<FLiveCoreRosterBearer> Warlord;
    TArray<FLiveCoreRosterEnhancement> Enhancements;
    // Null means undisclosed; visible empty arrays mean disclosed with no entries.
    bool bAttachmentsDisclosed = false;
    bool bStartingCargoDisclosed = false;
    TArray<FLiveCoreRosterAttachment> Attachments;
    TArray<FLiveCoreRosterStartingCargo> StartingCargo;
};

struct FLiveCoreDeploymentMember
{
    FString ModelId;
    double RadiusInches = 0.0;

    // Empty for unplaced models. A retry also binds the original pose,
    // which is supplied in the model map rather than in the proposal.
    FString PlacedPoseDigest = {};

    // Keep the exact projected start separate from the editable destination.
    FVector2D StartInches = FVector2D::ZeroVector;
    double StartFacingDegrees = 0.0;

    TOptional<FLiveCoreRectangle> Rectangle = {};
    TOptional<FLiveCoreEllipse> Ellipse = {};

    // Only attached deployment has a rules unit distinct from each physical unit.
    FString PhysicalUnitId = {};

    bool HasSupport() const
    {
        if (Ellipse.IsSet())
        {
            return !Rectangle.IsSet() && RadiusInches == 0.0 &&
                FMath::IsFinite(Ellipse->LengthInches) && Ellipse->LengthInches >= Ellipse->WidthInches &&
                FMath::IsFinite(Ellipse->WidthInches) && Ellipse->WidthInches > 0.0 &&
                Ellipse->RotationDegrees >= 0.0 && Ellipse->RotationDegrees < 360.0;
        }
        if (!Rectangle.IsSet()) { return FMath::IsFinite(RadiusInches) && RadiusInches > 0.0; }
        return RadiusInches == 0.0 && FMath::IsFinite(Rectangle->LengthInches) && Rectangle->LengthInches > 0.0 &&
            FMath::IsFinite(Rectangle->WidthInches) && Rectangle->WidthInches > 0.0 && FMath::IsFinite(Rectangle->RotationDegrees);
    }

    bool operator==(const FLiveCoreDeploymentMember& Other) const
    {
        return ModelId.Equals(Other.ModelId, ESearchCase::CaseSensitive) && RadiusInches == Other.RadiusInches &&
            PhysicalUnitId.Equals(Other.PhysicalUnitId, ESearchCase::CaseSensitive) &&
            Rectangle == Other.Rectangle && Ellipse == Other.Ellipse &&
            StartInches == Other.StartInches && StartFacingDegrees == Other.StartFacingDegrees &&
            PlacedPoseDigest.Equals(Other.PlacedPoseDigest, ESearchCase::CaseSensitive);
    }
};

struct FLiveCoreWaypoint
{
    FVector2D PositionInches = FVector2D::ZeroVector;
    double FacingDegrees = 0.0;
};

struct FLiveCoreDeploymentPose
{
    static constexpr int32 MaxWaypoints = 8; // Legacy editors other than ordinary ground paths.
    FString ModelId;
    FVector2D PositionInches = FVector2D::ZeroVector;
    double FacingDegrees = 0.0;
    TArray<FLiveCoreWaypoint> Waypoints = {}; // Ordered intermediate poses only.
};

enum class ELiveCoreGroundAction : uint8 { Deployment, Redeployment, ScoutMove, NormalMove, Advance, DeepStrike, StrategicReserves, TacticalDisembark, RapidDisembark, ScoutReserveSetup, ChargeMove, PileIn, Consolidate, OrderedRetreat, DesperateEscape, RangerMove, FlittingShadows, SwiftAsTheWind, FurySurge };
// A reviewed selection never changes the action or mode that Core originally issued.
// Stay is an explicit Fight movement answer with no destination. Cancel remains local.
enum class ELiveCorePlacementChoice : uint8 { Offered, Combat, Stay, DeclineCharge, DeepStrike, StrategicReserves };

// Round-two Strategic Reserves groups on Core 49.4. The proposal specifies one or two methods.
// Bind controls to a single delivery, but let recovery compare the underlying board.
struct FLiveCoreArrivalMethods
{
    uint64 ProjectionVersion;
    FString BoardDigest;
    bool bRequiresChoice;
};

// Identity is unique per projection, even after a handoff resets the delivery counter.
struct FLiveCoreChargeDecline
{
    uint64 ProjectionVersion;
};

struct FLiveCoreChargeDelivery
{
    uint64 ProjectionVersion;
};

struct FLiveCoreRapidPlacement;
struct FLiveCoreRapidCheckpoint;
struct FLiveCoreScoutDelivery;
struct FLiveCoreScoutCheckpoint;
namespace LiveCoreAttached495 { struct FCheckpoint; struct FReviewedPlacement; }
struct FLiveCoreOpeningRifle;
struct FLiveCoreRifleHistory;
struct FLiveCoreReturnView;

// Retained only within one authenticated viewer's history. Never a playable offer.
struct FLiveCoreOpeningHandHistory
{
    TMap<FString, FString> DrawSources;
    FString OwnerCards;
};

// Created only on a verified player A delivery. A refresh or handoff
// invalidates the old review even when the numeric revision stays the same.
struct FLiveCoreAttachedDelivery
{
    FString ProjectionHash;
    uint64 ProjectionVersion = 0;
    FString PublicBaseline;
};

// A ground offer from the current player projection. ProposalDigest binds
// the full proposal without passing arbitrary JSON through the UI.
struct FLiveCoreDeploymentRequest
{
    static constexpr int32 MaxMembers = 5; // Legacy editors other than ordinary ground paths.
    static constexpr int32 AttachedMembers = 11;
    TSharedPtr<const FLiveCoreAttachedDelivery> AttachedDelivery;
    bool IsAttachedDeployment() const;
    bool IsOrdinaryPath() const
    {
        return Action == ELiveCoreGroundAction::NormalMove || Action == ELiveCoreGroundAction::Advance;
    }
    int32 MemberLimit() const
    {
        if (IsOrdinaryPath()) { return Members.Num(); }
        return IsAttachedDeployment() ? AttachedMembers : MaxMembers;
    }
    FString SessionId;
    int64 Revision = -1;
    FString PlayerId;
    FString ArmyId;
    FString UnitId;
    TArray<FLiveCoreDeploymentMember> Members; // Issued proposal order or, for battle paths, model map order.
    FString RequestId;
    FString GameId;
    FString RulesetHash;
    FString SourceRuleId;
    FString ProposalDigest;
    TSharedPtr<const FLiveCoreScoutDelivery> ScoutDelivery;

    ELiveCoreGroundAction Action = ELiveCoreGroundAction::Deployment;
    double ScoutDistanceInches = 0.0;
    // Only for a settled ordinary Advance. This is the issued bonus, not a movement budget.
    int32 AdvanceBonusInches = 0;
    FString AdvanceRollDigest;
    // Keep the issued Fall Back mode separate from the movement mode.
    FString FallBackMode;
    FString RetreatBoardDigest;
    // Single centered rectangle or ellipse in ordinary deployment or Normal Move.
    FString OrdinaryBoardDigest;
    // Local review identity only. The issued proposal retains the grant.
    FString FlittingGrantDigest;
    FString SwiftGrantDigest;
    FString BattleFocusBoardDigest;
    FString RangerBoardDigest;
    int32 RangerLimitInches = 0;
    // Review only. Core already holds the Surge target and distance in the proposal.
    FString FuryTargetId;
    FString FuryBoardDigest;
    int32 FuryLimitInches = 0;
    FString ChargeTargetId;
    FString SecondChargeTargetId;
    bool bTwoReachable = false;
    TSharedPtr<const FLiveCoreChargeDelivery> ChargeDelivery;

    FString ChargeTargetSummary() const
    {
        return SecondChargeTargetId.IsEmpty() ? ChargeTargetId :
            ChargeTargetId + TEXT("\nTarget   /   ") + SecondChargeTargetId;
    }

    TSharedPtr<const FLiveCoreChargeDecline> ChargeDecline;
    FString ChargeBoardDigest;
    double ChargeLimitInches = 0.0;
    FString PileInTargetId;
    FString PileInBoardDigest;
    double PileInLimitInches = 0.0;
    FString ConsolidateBoardDigest;
    double ConsolidateLimitInches = 0.0;
    bool bOngoingConsolidation = false;
    // Bind the same-viewer carrier, including its authoritative pose, to the reviewed draft.
    FString TransportUnitId;
    FString TransportDigest;
    bool bCombatDisembarkOffered = false;

    TSharedPtr<const FLiveCoreArrivalMethods> ArrivalMethods;
    // Only the reviewed out-of-turn placement shares this delivery with the session.
    TSharedPtr<const FLiveCoreRapidPlacement> RapidPlacement;

    bool RequiresArrivalChoice() const { return ArrivalMethods && ArrivalMethods->bRequiresChoice; }
    bool AllowsArrivalMethod(ELiveCorePlacementChoice Method) const
    {
        return RequiresArrivalChoice() && IsStrategicReserves() && (Method == ELiveCorePlacementChoice::DeepStrike ||
            Method == ELiveCorePlacementChoice::StrategicReserves);
    }
    bool AcceptsArrivalChoice(ELiveCorePlacementChoice Method) const
    {
        return ArrivalMethods && IsStrategicReserves() && (RequiresArrivalChoice()
            ? AllowsArrivalMethod(Method) : Method == ELiveCorePlacementChoice::Offered);
    }
    bool IsScoutReserveSetup() const { return Action == ELiveCoreGroundAction::ScoutReserveSetup; }
    bool IsScoutMove() const { return Action == ELiveCoreGroundAction::ScoutMove; }
    bool IsRangerMove() const { return Action == ELiveCoreGroundAction::RangerMove; }
    bool IsFurySurge() const { return Action == ELiveCoreGroundAction::FurySurge; }
    bool IsTriggeredPath() const { return IsRangerMove() || IsFurySurge(); }
    bool IsFlittingShadows() const { return Action == ELiveCoreGroundAction::FlittingShadows; }
    bool IsSwiftAsTheWind() const { return Action == ELiveCoreGroundAction::SwiftAsTheWind; }
    bool IsBattleFocusMove() const { return IsFlittingShadows() || IsSwiftAsTheWind(); }
    bool IsNormalMove() const { return Action == ELiveCoreGroundAction::NormalMove || IsBattleFocusMove(); }
    bool HasEllipticalMember() const
    {
        return Members.ContainsByPredicate([](const auto& Member) { return Member.Ellipse.IsSet(); });
    }
    bool IsEllipticalDeployment() const
    {
        return Action == ELiveCoreGroundAction::Deployment && Members.Num() == 1 && Members[0].Ellipse.IsSet();
    }
    bool IsRectangularDeployment() const
    {
        return Action == ELiveCoreGroundAction::Deployment && Members.Num() == 1 && Members[0].Rectangle.IsSet();
    }
    bool IsRectangularNormalMove() const
    {
        return IsNormalMove() && Members.Num() == 1 && Members[0].Rectangle.IsSet();
    }
    bool IsEllipticalNormalMove() const
    {
        return IsNormalMove() && Members.Num() == 1 && Members[0].Ellipse.IsSet();
    }
    bool IsRectangularAdvance() const
    {
        return IsAdvance() && Members.Num() == 1 && Members[0].Rectangle.IsSet();
    }
    bool IsEllipticalAdvance() const
    {
        return IsAdvance() && Members.Num() == 1 && Members[0].Ellipse.IsSet();
    }
    bool RequiresOrdinaryBoard() const
    {
        return IsRectangularNormalMove() || IsEllipticalNormalMove() || IsRectangularAdvance() ||
            IsEllipticalAdvance() || IsRectangularDeployment() || IsEllipticalDeployment();
    }
    bool IsOrderedRetreat() const { return Action == ELiveCoreGroundAction::OrderedRetreat; }
    bool IsDesperateEscape() const { return Action == ELiveCoreGroundAction::DesperateEscape; }
    bool IsFallBack() const { return IsOrderedRetreat() || IsDesperateEscape(); }
    const TCHAR* FallBackLabel() const;
    bool IsChargeMove() const { return Action == ELiveCoreGroundAction::ChargeMove; }
    bool IsPileIn() const { return Action == ELiveCoreGroundAction::PileIn; }
    bool IsConsolidate() const { return Action == ELiveCoreGroundAction::Consolidate; }
    bool IsFightMovement() const { return IsPileIn() || IsConsolidate(); }
    bool AllowsStay() const { return IsFightMovement(); }
    bool IsTargetedMove() const { return IsChargeMove() || IsPileIn() || IsFurySurge(); }
    bool RequiresSingleMover() const { return IsTargetedMove() || IsConsolidate() || IsFallBack(); }
    bool IsAdvance() const { return Action == ELiveCoreGroundAction::Advance; }
    bool IsDeepStrike() const { return Action == ELiveCoreGroundAction::DeepStrike; }
    bool IsStrategicReserves() const { return Action == ELiveCoreGroundAction::StrategicReserves; }
    bool IsReserveArrival() const { return IsDeepStrike() || IsStrategicReserves(); }
    const TCHAR* ReserveKind() const
    {
        if (IsStrategicReserves() || IsScoutReserveSetup()) { return TEXT("strategic_reserves"); }
        return IsDeepStrike() ? TEXT("deep_strike") : TEXT("");
    }
    bool IsTacticalDisembark() const { return Action == ELiveCoreGroundAction::TacticalDisembark; }
    bool AllowsCombatDisembark() const { return IsTacticalDisembark() && bCombatDisembarkOffered; }
    bool IsRapidDisembark() const { return Action == ELiveCoreGroundAction::RapidDisembark; }
    bool IsDisembark() const { return IsTacticalDisembark() || IsRapidDisembark(); }
    const TCHAR* DisembarkMode() const
    {
        if (IsRapidDisembark()) { return TEXT("rapid_disembark"); }
        return IsTacticalDisembark() ? TEXT("tactical_disembark") : TEXT("");
    }
    const TCHAR* TransportMovementStatus() const
    {
        if (IsRapidDisembark()) { return TEXT("normal_move"); }
        return IsTacticalDisembark() ? TEXT("not_moved") : TEXT("");
    }
    bool IsMovementPlacement() const { return IsReserveArrival() || IsDisembark(); }
    const TCHAR* MovementPlacementKind() const { return IsDisembark() ? TEXT("disembark") : ReserveKind(); }
    bool IsBattleMove() const { return IsNormalMove() || IsRangerMove() || IsAdvance() || RequiresSingleMover(); }
    // Core issues a path descriptor for Consolidate. This client only offers Stay.
    bool IsPathMove() const { return IsScoutMove() || (IsBattleMove() && !IsConsolidate()); }
    bool SupportsWaypoints() const
    {
        return IsPathMove() && !IsPileIn() && !IsFallBack() && !IsTriggeredPath() && !IsBattleFocusMove() &&
            !RequiresOrdinaryBoard();
    }
    bool SupportsWaypointIndex(int32 Index) const
    {
        // The witness array also contains the projected start and reviewed destination.
        return Index >= 0 && Index < MAX_int32 - 2 && SupportsWaypoints() &&
            (IsOrdinaryPath() || Index < FLiveCoreDeploymentPose::MaxWaypoints);
    }
    bool AcceptsWaypointCount(int32 Count) const
    {
        return Count == 0 || (Count > 0 && SupportsWaypointIndex(Count - 1));
    }
    const TCHAR* MovementMode() const
    {
        if (IsAdvance()) { return TEXT("advance"); }
        if (IsFallBack()) { return TEXT("fall_back"); }
        if (IsChargeMove()) { return TEXT("charge"); }
        if (IsConsolidate()) { return TEXT("consolidate"); }
        if (IsPileIn()) { return TEXT("pile_in"); }
        return (IsNormalMove() || IsTriggeredPath()) ? TEXT("normal") : TEXT("");
    }
    bool IsRedeployment() const { return Action == ELiveCoreGroundAction::Redeployment; }
    bool IsPrebattle() const { return IsRedeployment() || IsScoutMove() || IsScoutReserveSetup(); }
    bool RequiresPlacedStart() const { return IsRedeployment() || IsPathMove() || IsConsolidate(); }
    const TCHAR* PrebattleActionKind() const
    {
        if (IsScoutReserveSetup()) { return TEXT("scout_reserve_setup"); }
        return IsScoutMove() ? TEXT("scout_move") : TEXT("redeploy");
    }
    const TCHAR* SetupPlacementKind() const
    {
        if (IsScoutReserveSetup()) { return ReserveKind(); }
        return IsRedeployment() ? TEXT("redeploy") : TEXT("deployment");
    }
    const TCHAR* SetupStep() const
    {
        if (IsBattleMove() || IsMovementPlacement()) { return TEXT(""); }
        if (IsScoutMove() || IsScoutReserveSetup()) { return TEXT("resolve_prebattle_actions"); }
        return IsRedeployment() ? TEXT("redeploy_units") : TEXT("deploy_armies");
    }
    const TCHAR* ProposalKind() const
    {
        if (IsDisembark()) { return TEXT("disembark_placement"); }
        if (IsDeepStrike()) { return TEXT("deep_strike_placement"); }
        if (IsStrategicReserves()) { return TEXT("strategic_reserves_placement"); }
        if (IsFallBack()) { return TEXT("fall_back"); }
        if (IsChargeMove()) { return TEXT("charge_move"); }
        if (IsConsolidate()) { return TEXT("consolidate"); }
        if (IsPileIn()) { return TEXT("pile_in"); }
        if (IsTriggeredPath()) { return TEXT("surge_move"); }
        if (IsNormalMove()) { return TEXT("normal_move"); }
        if (IsAdvance()) { return TEXT("advance"); }
        if (IsScoutMove() || IsScoutReserveSetup()) { return PrebattleActionKind(); }
        return IsRedeployment() ? TEXT("redeploy_placement") : TEXT("deployment_placement");
    }

    const TCHAR* DecisionType() const
    {
        if (IsMovementPlacement()) { return TEXT("submit_placement_proposal"); }
        if (IsBattleMove()) { return TEXT("submit_movement_proposal"); }
        if (IsScoutReserveSetup()) { return TEXT("submit_scout_reserve_setup"); }
        if (IsScoutMove()) { return TEXT("submit_scout_move"); }
        return IsRedeployment() ? TEXT("submit_redeploy_placement") : TEXT("submit_deployment_placement");
    }
    bool HasPlacementContext() const;
    bool Matches(const FLiveCoreDeploymentRequest& Other) const;
};

// A projection-only annotation on an already issued finite decision.
struct FLiveCoreFightStratagem
{
    FString UnitId;
    int32 Cost = 0;
    bool bClarity = false;
    bool bResilience = false;
    FString AttackerUnitId;
};

// A public offer or a subsequent, independent selection. Never a path editor.
struct FLiveCoreFuryReaction
{
    FString UnitId;
    FString OpponentId;
    int32 Cost = 0;
    int32 DistanceInches = 0;
};

// Issued allowance for the current decision only. This never authorizes a path.
struct FLiveCoreRangerReaction
{
    FString UnitId;
    int32 DistanceInches = 0;
    bool bPathPending = false;
};

// The selected grant is descriptive. A path still requires a supported editor.
struct FLiveCoreBattleFocus
{
    FString UnitId;
    FString ActionRequest, ActionResult;
    FString ShadowsDigest, SwiftDigest;
    bool bPathPending = false;
};

struct FLiveCoreFightStart
{
    FString Ability, UnitId, TargetId;
    FString RequestDigest, SelectId;
    FString SecondTargetId, SecondSelectId, DeclineId, Window;
    FString GameId, Viewer, RequestId;
    int64 Revision = INDEX_NONE;
    int32 Modifier = 0;
};

struct FLiveCoreImpact
{
    FString SecondTargetId;
    FString OptionId;
    FString SecondOptionId;
    FString Viewer;
    FString GameId;
    FString RequestId;
    int64 Revision = INDEX_NONE;
    FString UnitId;
    FString TargetId;
    FString ModelId;
    int32 Cost = 0;
};

struct FLiveCoreChargeTarget
{
    FString UnitId;
    FString TargetId;
    FString OptionId;
    int32 Roll = 0;
    double Limit = 0;
    double Distance = 0;

    // Only set for the ordinary two-enemy choice with all four issued options.
    FString SecondTargetId;
    FString SecondOptionId;
    FString BothOptionId;
    double SecondDistance = 0;
    FString GameId;
    FString RequestId;
    FString Viewer;
    int64 Revision = INDEX_NONE;
};

struct FLiveCoreRollOffer
{
    FString UnitId;
    FString RerollOption;
    FString RequestDigest;
    int32 First = 0;
    int32 Second = 0;
    int32 Total = 0;
    int32 Cost = 0;
    int32 Sides = 0;
};

// Model IDs and position labels use the issued option order.
struct FLiveCoreScoutAllocation
{
    // A replacement can land on the original face. Zero means the die was kept.
    int32 OriginalDie = 0;
    int32 Die = 0;
    FString GameId;
    FString RequestId;
    int64 Revision = -1;
    TArray<FString> ModelIds;
    TArray<FString> Labels;
    bool bInPhase = false;
};

// Scout hit, wound and armour offers are bound to a specific current roll.
struct FLiveCoreScoutRoll
{
    int32 Die = 0;
    int32 Cost = 0;
    FString TargetId;
    FString DeclineId;
    FString RerollId;
    FString GameId;
    FString RequestId;
    int64 Revision = -1;
    int32 Attack = 0;
    bool bWound = false;
};

// IDs and faces are indexed by position in the roll, independent of option order.
struct FLiveCoreAttackDice
{
    FString RequestDigest;
    FString UnitId;
    FString OptionIds[2];
    int32 Faces[2] = {};
};

enum class ELiveCoreInPhaseSquad { None, Normal, Assault };

struct FLiveCoreWeaponGroups
{
    FString ShooterId;
    FString TargetId;
    bool bOverwatchSnap = false;
    FString SnapGameId;
    ELiveCoreInPhaseSquad InPhaseSquad = ELiveCoreInPhaseSquad::None;
    FString SquadGameId;
    bool IsInPhaseSquad() const { return InPhaseSquad != ELiveCoreInPhaseSquad::None; }
    bool IsAssault() const { return InPhaseSquad == ELiveCoreInPhaseSquad::Assault; }
    FString RequestId;
    int64 Revision = -1;
    TArray<FString> OptionIds;
    FString SessionId, ViewerId;
    uint64 ProjectionVersion = 0;
    TArray<FString> OptionLabels;
};

struct FLiveCoreShot
{
    FString AttackerModelId;
    FString WeaponId;
    FString ProfileId;
    FString WargearId;
    FString WeaponName;
    FString UnavailableReason;
    // In a split offer the reasons are independent for the two targets.
    FString SecondUnavailableReason;
};

struct FLiveCoreRifleTarget
{
    int32 WeaponIndex = INDEX_NONE;
    FString TargetId;

    bool Matches(int32 Index, const FString& UnitId) const
    { return WeaponIndex == Index && TargetId.Equals(UnitId, ESearchCase::CaseSensitive); }
};

struct FLiveCoreMeleeProfile
{
    FString ProfileId;
    FString WeaponName;
    int32 Attacks = 0;
};

struct FLiveCoreMeleeOffer
{
    FString SessionId;
    FString ViewerId;
    FString RequestId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    int64 Round = 0;
    FString UnitId;
    FString AttackerModelId;
    FString TargetUnitId;
    FString TargetModelId;
    FString SourceRequestId;
    FString SourceResultId;
    FString WeaponId;
    FString WargearId;
    TArray<FLiveCoreMeleeProfile> Profiles;
};

// An empty selection alone is never a decision.
enum class ELiveCoreShootingChoice : uint8 { Fire, HoldFire };

struct FLiveCoreShootingOffer
{
    static constexpr int32 MaxEligibleWeapons = 3;
    FString SessionId;
    FString ViewerId;
    FString RequestId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    int64 Round = 0;
    FString UnitId;
    FString AttackerModelId;
    FString TargetUnitId;
    FString TargetModelId;
    FString SourceRequestId;
    FString SourceResultId;
    FString VisibilityKey;
    // Scout and reserve declarations bind one physical bearer on every row.
    bool bRangerRifle = false;
    bool bOverwatchSnap = false;
    bool bReserveShooter = false;
    // The paired Fixed opening uses one target and explicit rifle selection.
    bool bOpeningScoutDeclaration = false;
    TSharedPtr<const FLiveCoreScoutDelivery> Opening;
    using EInPhaseSquad = ELiveCoreInPhaseSquad;
    EInPhaseSquad InPhaseSquad = EInPhaseSquad::None;
    FString SnapGameId;
    FString SquadGameId;
    TArray<FLiveCoreShot> Weapons;
    // Only B's second-round Normal reply can expose two targets in the editor.
    FString SecondTargetUnitId;
    struct FPlacedMember
    {
        FString Id, UnitId;
        FVector Position;
        double Facing;
    };
    TArray<FPlacedMember> SightBoard;
    // Targets for which every issued rifle carries Core's out_of_range code.
    // A partial exclusion stays on the individual rifle in Weapons.
    TArray<FString> OutOfRangeTargetIds;
    // Only the original single-choice workflow may infer a selection.
    int32 EligibleIndex = INDEX_NONE;
    int32 EligibleCount = 0;

    bool IsInPhaseSquad() const { return InPhaseSquad != EInPhaseSquad::None; }
    bool IsAssault() const { return InPhaseSquad == EInPhaseSquad::Assault; }
    bool UsesBearerRows() const { return bOverwatchSnap || IsInPhaseSquad(); }
    bool UsesScoutRifles() const { return UsesBearerRows() && !bReserveShooter; }
    int32 EligibleLimit() const
    {
        if (bReserveShooter) { return Weapons.Num(); }
        if (bOverwatchSnap || IsAssault()) { return 4; }
        return IsInPhaseSquad() ? 5 : MaxEligibleWeapons;
    }
    bool UsesExplicitSelection() const { return UsesBearerRows() || EligibleCount > 1; }
    bool UsesSplitFire() const { return !SecondTargetUnitId.IsEmpty(); }
    bool CanTarget(int32 WeaponIndex, const FString& TargetId) const;
    bool ToggleTarget(TArray<FLiveCoreRifleTarget>& Selected, int32 WeaponIndex, const FString& TargetId) const;
    bool ToggleSelection(TArray<int32>& Selected, int32 Index) const
    {
        if (UsesSplitFire() || !UsesExplicitSelection() || !HasSupportedEligibleCount() || !Weapons.IsValidIndex(Index) ||
            !Weapons[Index].UnavailableReason.IsEmpty()) { return false; }
        if (!Selected.Remove(Index)) { Selected.Add(Index); }
        return true;
    }
    bool HasSupportedEligibleCount() const
    {
        // A Normal declaration can offer one explicit toggle.
        // Snap and Assault still require four available rifles.
        const int32 Minimum = bOverwatchSnap || IsAssault() ? 4 : 1;
        return EligibleCount >= Minimum && EligibleCount <= EligibleLimit();
    }
    const TCHAR* ShootingType() const { return bOverwatchSnap ? TEXT("snap") : IsAssault() ? TEXT("assault") : TEXT("normal"); }

    // A needs all five eligible copies and may select any nonempty subset.
    bool AllowsOpeningSubset() const;
    // Only B after A's verified volley and Deep Strike activation.
    bool AllowsReturnSubset() const;
    bool AllowsSelection(ELiveCoreShootingChoice Intent, int32 Count,
        const TArray<FLiveCoreRifleTarget>& Targets = {}) const;

    FString WeaponLabel(int32 Index) const
    {
        if (!Weapons.IsValidIndex(Index)) { return {}; }
        const auto& Shot = Weapons[Index];
        if (bRangerRifle || UsesBearerRows())
        { return FString::Printf(TEXT("%s\n%d. %s"), *Shot.AttackerModelId, Index + 1, *Shot.WeaponName); }
        return EligibleCount > 1 ? FString::Printf(TEXT("%d. %s"), Index + 1, *Shot.WeaponName) : Shot.WeaponName;
    }
};

struct FLiveCoreStratagemBinding;
struct FLiveCoreStratagemTarget
{
    FString UnitId;
    int32 Cost = 0;
};

struct FLiveCoreDeclineOffer
{
    FString SessionId;
    FString ViewerId;
    FString RequestId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    // Only the 49.3 profile issues diagnostic controls.
    bool bDiagnostic = true;
    TSharedPtr<const FLiveCoreStratagemBinding> Binding = nullptr;
    // The 49.5 opening supports a free response only. Never bind a target.
    TSharedPtr<const FLiveCoreScoutDelivery> Opening = nullptr;
};

struct FLiveCoreBraveryBinding;
struct FLiveCoreInsaneBraveryOffer : FLiveCoreDeclineOffer
{
    FString GameId, UnitId, ModelId, UnitName;
    FLiveCoreWounds Wounds{};
    int32 BaseCost = 0;
    // Keep the paid proposal separate from the free decline and generic reaction bindings.
    TSharedPtr<const FLiveCoreBraveryBinding> AutoPass;
};

struct FLiveCoreRapidBinding;
struct FLiveCoreRapidIngressOffer : FLiveCoreDeclineOffer
{
    FString GameId;
    int32 BaseCost = 0;
    TSharedPtr<const FLiveCoreRapidBinding> Reserve;
};

struct FLiveCoreFrayBinding;
struct FLiveCoreHeroicOffer : FLiveCoreDeclineOffer
{
    FString GameId;
    int32 BaseCost = 0;
    // The free decline is independent of this optional, viewer-scoped proposal.
    TSharedPtr<const FLiveCoreFrayBinding> IntoTheFray;
};

// A target-order decision names units, with no rifle or attack-pool binding.
struct FLiveCoreResolveTargets
{
    struct FTarget
    {
        FString Id, OptionId, Name;
        TArray<FString> ModelIds;
    };
    FString SessionId, GameId, ViewerId, RequestId, SequenceId, ShooterId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    FTarget Targets[2];
    TArray<FLiveCoreShootingOffer::FPlacedMember> Board;
};

// One issued ground option in a paid interruption. TargetId is a candidate only.
struct FLiveCoreHeroicCharge
{
    FString SessionId, GameId, ViewerId, RequestId, RequestDigest;
    FString UnitId, TargetId, ModelId, TargetModelId, Label;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreCounterOffer : FLiveCoreDeclineOffer
{
    FString EligibleUnitId;
    int32 Cost = 0;
};

// The public round-start request names the Warlord. No roster alias is synthesized.
struct FLiveCorePledgeOffer
{
    FString SessionId, GameId, ViewerId, RequestId;
    FString ModelId, UnitId, Label;
    int64 Round = 0;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
};

// One public fallback target from this delivery. Only the issued option ID is submitted.
struct FLiveCorePunishment
{
    FString SessionId, GameId, ViewerId, RequestId, OptionId;
    FString TargetId, ModelId, Summary;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
};

// An issued Command-start choice for one physical model. The actor need not own the turn.
struct FLiveCoreAbilityModes
{
    FString SessionId, GameId, ViewerId, RequestId, ActivePlayerId;
    FString UnitId, RulesUnitId, ModelId, Summary;
    FString PlacedUnitId;
    int64 Round = 0;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    bool bPlaced = false;
    struct FChoice
    {
        FString Id, Label, RuleId, Semantic, Description;
    };
    TArray<FChoice> Choices;
};

// One finite Command window. Core has already bound the paid option to a unit.
struct FLiveCoreUnshakeable
{
    FString SessionId, GameId, ViewerId, RequestId;
    FString TargetId, TargetName, ModelId, PlacedUnitId, UseId, DeclineId, Summary;
    // Nonempty only for a verified window outside the opening one-model review.
    TArray<FString> OtherOptionIds, OtherOptionLabels;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    int32 Cost = 0;
    int32 UseIndex = INDEX_NONE;
};

struct FLiveCoreMissionChoice
{
    FString GameId;
    FString RequestId;
    FString Viewer;
    int64 Revision = -1;
    // Aligned with the offered options. The free decline has no target title.
    TArray<FString> OptionIds;
    TArray<FString> Titles;
};

struct FLiveCoreNewOrders : FLiveCoreMissionChoice
{
    FString WindowId;
};

// Display-only copy of one verified round-start offer. Commands still use Options.
struct FLiveCoreBlessings
{
    FString SessionId, ViewerId, RequestId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    FString Summary;
    struct FChoice
    {
        FString Id, Label, WithDice;
    };
    TArray<FChoice> Choices;
};

struct FLiveCoreTacticalDraw
{
    int32 Count = 0;
    FString GameId;
    FString RequestId;
    FString Viewer;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
};

// Presentation of the authenticated projection only; never a second legality path.
enum class ELiveCoreDecisionPresentation : uint8
{
    Unavailable,
    NoPending,
    GameComplete,
    Hidden,
    ParameterizedUnsupported,
    OtherActor,
    UnsupportedActor,
    FiniteOptions,
    UnsupportedBattleFocus,
    UnsupportedFuryReaction,
    UnsupportedRangerReaction,
    UnsupportedSnapGroups,
    UnsupportedNormalGroups,
    UnsupportedResolveTargets,
    UnsupportedScoutAllocation,
    UnsupportedOverwatchArmour,
    UnsupportedScoutArmour,
    UnsupportedChargeTargets,
    UnsupportedImpactTargets,
    UnsupportedFightTargets,
    UnsupportedScoutAttackRoll,
    UnsupportedTacticalDraw,
    UnsupportedNewOrders,
    UnsupportedMissionReplacement,
    UnsupportedPunishment,
    UnsupportedAbilityModes,
    UnsupportedUnshakeable,
    UnsupportedHeroicCharge,
    UnsupportedScoringOrder,
    Overwatch,
    Counteroffensive,
    InsaneBravery,
    RapidIngress,
    HeroicIntervention,
    CoteriePledge,
    Shooting,
    Melee,
    Deployment,
    BattleFormationsComplete,
    AttachedDeployment,
    AttachedPlaced,
    AttachedForm,
    AttachedMovement,
    AttachedAction,
    AttachedOverwatch,
    AttachedShootingWindow,
    AttachedShootingUnit,
    AttachedShootingType,
    AttachedWarpSurge,
    AttachedBindingShadow,
    AttachedDefenderCommand,
    AttachedBeforeShock,
    AttachedAfterAbilities,
    AttachedDefenderMovement,
    AttachedDefenderAction,
    AttachedDefenderOverwatch,
    AttachedDefenderShooting,
    AttachedRoundTwoOrder,
    AttachedRoundTwoForm,
    AttachedRoundTwoMovement,
    ScoutDeployed,
    FirstADeployed,
    DeploymentComplete,
    RedeploymentComplete,
    PrebattleComplete,
    FixedMovementComplete,
    FixedShooting,
    FixedShootingComplete,
    ScoutTypePending,
    ScoutDeclarationPending,
    ScoutDeclarationLimited,
    ScoutGroupsPending,
    ScoutHitPending,
    ScoutWoundPending,
    ScoutArmourPending,
    ScoutAllocationPending,
    ScoutTargetReplacementPending,
    ScoutGroupsRemaining,
    DeepShooterPending,
    DeepTypePending,
    DeepTypeUnverified,
    ScoutMovementPending,
    ScoutOverwatchPending,
    ScoutShootingBPending,
    ReturnTypePending,
    ReturnDeclarationPending,
    ReturnGroupsPending,
    ReturnHitPending,
    ScoutReturnComplete,
    ScoutShootingAPending,
    ScoutBraveryPending,
    ScoutCoherencyPending,
    OpeningNewOrders,
    OpeningTemptingTarget,
    OpeningPrivateChoice,
    OpeningHiddenChoice,
    OpeningReplacement,
    OpeningCommandComplete,
    OpeningPlacementPending,
    OpeningFirstUnitPlaced,
    OpeningAlphaPlacementPending,
    OpeningAlphaPlaced
};

// A named, explicitly disclosed award. No transaction IDs, payloads or metadata.
struct FLiveCoreTurnEndAward
{
    enum class EMission : uint8 { Outmanoeuvre, BringItDown };
    EMission Mission;
    int32 Round;
    int32 Amount;
    bool bPlayerA;
};

// One authenticated display snapshot. Both balances remain Core's explicit totals.
struct FLiveCorePublicPoints
{
    FString SessionId;
    FString ViewerPlayerId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    int32 CommandA = INDEX_NONE;
    int32 CommandB = INDEX_NONE;
    int32 VictoryA = INDEX_NONE;
    int32 VictoryB = INDEX_NONE;
    TArray<FLiveCoreTurnEndAward> TurnEndAwards;
};

namespace LiveCoreProtocol
{
// The viewer's terminal projection has no score result of its own.
struct FCompletedView
{
    FString SessionId;
    FString GameId;
    FString ViewerPlayerId;
    FString ProjectionHash;
    int64 Revision = -1;
    int64 BattleRound = -1;
    uint64 ProjectionVersion = 0;
};
}

// Only Core's public final score rows and outcome. Ledger balances can be uncapped.
struct FLiveCoreFinalResult : LiveCoreProtocol::FCompletedView
{
    // Audit balances must match this player's projection before presentation.
    int32 RawVictoryA = INDEX_NONE;
    int32 RawVictoryB = INDEX_NONE;
    int32 VictoryA = INDEX_NONE;
    int32 VictoryB = INDEX_NONE;
    bool bDraw = false;
    TArray<FString> WinnerPlayerIds;
    bool HasPublicOutcome() const;
};

// Opaque read-only snapshot for the player header. No command consumes it.
struct FLiveCoreBattleTurn;
struct FLiveCoreMovementOrder
{
    TSharedPtr<const FLiveCoreBattleTurn> Turn;
    FString OverwatchId, IngressId;
};
struct FLiveCoreCleanse;
struct FLiveCoreOpeningOffer;
struct FLiveCoreSetup496;
struct FLiveCoreOpeningChoices;

// Display only. The finite options and their submission route remain Core's.
struct FLiveCoreShootingDie
{
    enum class EStep { Hit, Wound, Armour };
    EStep Step = EStep::Hit;
    int32 Die = 0, Attack = 0, Cost = 0;
    int32 DeclineIndex = INDEX_NONE;
    FString GameId, RollId, DeclineId, RerollId;
    FString Title, Summary;
    TSharedPtr<const FLiveCoreBattleTurn> Turn;
    TArray<FLiveCoreShootingOffer::FPlacedMember> Board;
};

// Optional captions for the current defender's issued model choices.
struct FLiveCoreShootingAllocation
{
    FString GameId, UnitId, UnitName, Title, Summary;
    TArray<FString> ModelIds, Labels;
    TSharedPtr<const FLiveCoreBattleTurn> Turn;
    TArray<FLiveCoreShootingOffer::FPlacedMember> Board;
};

struct FLiveCoreActionPrompt
{
    const TCHAR* Title;
    const TCHAR* Detail;
};

// Only the authenticated actor receives this display summary. It has no submission fields.
struct FLiveCoreAttachedDeployment
{
    int32 LeaderCount = 0;
    int32 BodyguardCount = 0;
};

enum class ELiveCoreAttachedEffect : uint8 { None, Commander, Shadow };

// A new delivery gets a new identity even when Core repeats the same options.
struct FLiveCoreAttachedOrder
{
    FString CommanderId, ShadowId;
    uint64 ProjectionVersion = 0;
};

// Only B receives a delivery. Keep these separate from generic finite buttons.
struct FLiveCoreAttachedForms
{
    struct FChoice { FString Id, Label; };
    TArray<FChoice> Choices;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreAttachedUnit
{
    FString UnitId;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreAttachedHold
{
    FString UnitId, OptionId;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreAttachedEnd
{
    FString UnitId, OptionId;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreAttachedDecline
{
    FString UnitId, WindowId;
    uint64 ProjectionVersion = 0;
};

// Only the free option is exposed, bound to this Charge delivery.
struct FLiveCoreAttachedWarp
{
    FString WindowId, PassId;
    uint64 ProjectionVersion = 0;
};

// This is B's own free Fight response, independent of the Charge delivery.
struct FLiveCoreAttachedBinding
{
    FString WindowId, PassId;
    uint64 ProjectionVersion = 0;
};

// Death Denied can recur in the same phase. One verified offer, one click.
struct FLiveCoreAttachedDeath
{
    FString WindowId, PassId;
    uint64 ProjectionVersion = 0;
    int32 OfferNumber = 0;
};

struct FLiveCoreAttachedNormal
{
    FString UnitId, OptionId;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreAttachedShooter
{
    FString UnitId;
    uint64 ProjectionVersion = 0;
};

enum class ELiveCoreDraughtChoice : uint8 { None, Pass, Use };

struct FLiveCoreAttachedDraught
{
    FString UnitId, WindowId, PassId, UseId;
    uint64 ProjectionVersion = 0;
};

struct FLiveCoreState
{
    bool bBusy = false;
    bool bHasSession = false;
    bool bUnknown = false;
    bool bCanReconcile = false;
    // Display only the last rendered board during the decline probe and its known schema error.
    bool bDisplayDeclineSnapshot = false;
    // The former viewer's entire snapshot is absent until the next player is ready.
    bool bHandoffPending = false;
    FString HandoffTargetPlayerId;
    bool bLastCommandHasOutcome = false;
    bool bLastCommandAccepted = false;
    bool bLastCommandCommitted = false;
    FString Endpoint;
    FString Status = TEXT("Disconnected. Connect to the approved development Core.");
    FString Error;
    // Known recorded command rejection, retained independently of transient read errors.
    FString RecordedCommandError;
    FString SessionId;
    FString Phase;
    FString ViewerPlayerId = TEXT("player-a");
    FString RequestId;
    FString RequestType;
    ELiveCoreDecisionPresentation DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
    FString MissionSummary;
    TSharedPtr<const FLiveCoreAttachedDeployment> AttachedDeployment;
    TSharedPtr<const FLiveCoreAttachedOrder> AttachedOrder;
    TSharedPtr<const FLiveCoreAttachedForms> AttachedForms;
    TSharedPtr<const FLiveCoreAttachedUnit> AttachedUnit;
    TSharedPtr<const FLiveCoreAttachedHold> AttachedHold;
    TSharedPtr<const FLiveCoreAttachedDecline> AttachedDecline;
    TSharedPtr<const FLiveCoreAttachedDraught> AttachedDraught;
    TSharedPtr<const FLiveCoreAttachedShooter> AttachedShooter;
    TSharedPtr<const FLiveCoreAttachedNormal> AttachedNormal;
    TSharedPtr<const FLiveCoreAttachedWarp> AttachedWarp;
    TSharedPtr<const FLiveCoreAttachedBinding> AttachedBinding;
    TSharedPtr<const FLiveCoreAttachedUnit> AttachedDefenderUnit;
    TSharedPtr<const FLiveCoreAttachedHold> AttachedDefenderHold;
    TSharedPtr<const FLiveCoreAttachedDecline> AttachedDefenderDecline;
    TSharedPtr<const FLiveCoreAttachedEnd> AttachedDefenderEnd;
    TSharedPtr<const FLiveCoreAttachedDeath> AttachedDeath;
    TSharedPtr<const FLiveCoreOpeningChoices> OpeningChoices;
    TArray<FString> TacticalCards;
    FString OpeningTacticalOwner; // Public card owner on a verified opening hand.
    FString OpeningTacticalSummary() const;
    FString TemptingObjective496(bool bFollowing = false) const;
    FString BeaconUnit496() const;
    TSharedPtr<const FLiveCoreBlessings> Blessings;
    TOptional<FLiveCoreTacticalDraw> TacticalDraw;
    TOptional<FLiveCoreNewOrders> NewOrders;
    TOptional<FLiveCoreMissionChoice> MissionReplacement;
    TOptional<FLiveCoreFinalResult> FinalResult;
    TOptional<FLiveCorePublicPoints> PublicPoints;
    TSharedPtr<const FLiveCoreBattleTurn> BattleTurn;
    TSharedPtr<const FLiveCoreCleanse> Cleanse;
    TSharedPtr<const FLiveCoreOpeningOffer> SecondaryOffer;
    TSharedPtr<const FLiveCoreSetup496> Setup496;
    TSharedPtr<const FLiveCoreOpeningOffer> ReserveOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> ScoutUnitOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> RedeployOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> PrebattleOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> FixedMovementOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> FixedShootingOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> ScoutCoherencyOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> OpeningDrawOffer;
    TSharedPtr<const FLiveCoreOpeningOffer> OpeningKeepOffer;
    bool bOpeningDeployment = false; // Also retire public tokens while a 49.5 opening read is pending.
    FString PlayerHeader() const;
    FString LastOutcomeCode;
    // Current player's returned visible-event count; also the minimum acceptable
    // projection in that viewer namespace. Administrator start is separate.
    int64 SessionRevision = -1;
    // These identify only a successfully parsed/applied DTO snapshot, never a receipt.
    int64 ProjectionRevision = -1;
    uint64 ProjectionVersion = 0;
    int32 LastHttpStatus = 0;
    int32 AcceptedActionCount = 0;
    FBox2D BoardBoundsInches = FBox2D(ForceInit);
    // Replace on every snapshot. Old Slate callbacks cannot submit a refreshed offer.
    TSharedPtr<const FLiveCoreDeclineOffer> Overwatch;
    TSharedPtr<const FLiveCoreCounterOffer> Counteroffensive;
    TSharedPtr<const FLiveCoreInsaneBraveryOffer> InsaneBravery;
    TSharedPtr<const FLiveCoreRapidIngressOffer> RapidIngress;
    TSharedPtr<const FLiveCoreRapidPlacement> RapidPlacement;
    TSharedPtr<const FLiveCoreHeroicOffer> HeroicIntervention;
    TSharedPtr<const FLiveCoreResolveTargets> ResolveTargets;
    const FLiveCoreResolveTargets* CurrentResolveTargets() const;
    TSharedPtr<const FLiveCoreHeroicCharge> HeroicCharge;
    const FLiveCoreHeroicCharge* CurrentHeroicCharge() const;
    TOptional<FLiveCoreHeroicChargeRoll> HeroicChargeRoll;
    bool RequiresDeclineReview() const
    {
        return InsaneBravery || RapidIngress || HeroicIntervention;
    }
    TSharedPtr<const FLiveCoreDeclineOffer> CurrentDecline() const
    {
        if (InsaneBravery)
        {
            if (!Overwatch && !Counteroffensive && !HeroicIntervention && !RapidIngress &&
                DecisionPresentation == ELiveCoreDecisionPresentation::InsaneBravery) { return InsaneBravery; }
            return {};
        }
        if (RapidIngress)
        {
            if (!Overwatch && !Counteroffensive && !HeroicIntervention &&
                DecisionPresentation == ELiveCoreDecisionPresentation::RapidIngress) { return RapidIngress; }
            return {};
        }
        if (HeroicIntervention)
        {
            if (!Overwatch && !Counteroffensive && DecisionPresentation == ELiveCoreDecisionPresentation::HeroicIntervention)
            { return HeroicIntervention; }
            return {};
        }
        if (DecisionPresentation == ELiveCoreDecisionPresentation::Overwatch && !Counteroffensive) { return Overwatch; }
        if (DecisionPresentation == ELiveCoreDecisionPresentation::Counteroffensive && !Overwatch) { return Counteroffensive; }
        return {};
    }
    TSharedPtr<const FLiveCorePledgeOffer> CoteriePledge;
    TSharedPtr<const FLiveCorePunishment> Punishment;
    const FLiveCorePunishment* CurrentPunishment() const;
    TSharedPtr<const FLiveCoreAbilityModes> AbilityModes;
    const FLiveCoreAbilityModes* CurrentAbilityModes() const;
    TSharedPtr<const FLiveCoreUnshakeable> Unshakeable;
    TSharedPtr<const FLiveCoreUnshakeable> OtherUnshakeable;
    const FLiveCoreUnshakeable* CurrentUnshakeable() const;
    TSharedPtr<const FLiveCoreShootingOffer> Shooting;
    TSharedPtr<const FLiveCoreMeleeOffer> Melee;
    TOptional<FLiveCoreRollOffer> AttackCount;
    TOptional<FLiveCoreRollOffer> ChargeRoll;
    TOptional<FLiveCoreRollOffer> HitRoll;
    TOptional<FLiveCoreRollOffer> WoundRoll;
    TOptional<FLiveCoreRollOffer> SaveRoll;
    TOptional<FLiveCoreScoutAllocation> ScoutAllocation;
    TOptional<FLiveCoreScoutRoll> OverwatchArmour;
    TOptional<FLiveCoreScoutRoll> ScoutArmour;
    TOptional<FLiveCoreScoutRoll> ScoutAttackRoll;
    TSharedPtr<const FLiveCoreShootingDie> ShootingDie;
    const FLiveCoreShootingDie* CurrentShootingDie() const;
    TSharedPtr<const FLiveCoreShootingAllocation> ShootingAllocation;
    const FLiveCoreShootingAllocation* CurrentShootingAllocation() const;
    TOptional<LiveCoreAttackOutcome::FSaveResult> SaveOutcome;
    TOptional<LiveCoreAttackOutcome::FWoundResult> WoundOutcome;
    TOptional<LiveCoreAttackOutcome::FHitResult> HitOutcome;
    TOptional<FLiveCoreChargeTarget> ChargeTarget;
    TOptional<FLiveCoreImpact> Impact;
    TOptional<FLiveCoreBattleFocus> BattleFocus;
    TOptional<FLiveCoreFuryReaction> FuryReaction;
    TOptional<FLiveCoreRangerReaction> RangerReaction;
    TOptional<FLiveCoreFightStart> FightStart;
    TOptional<FLiveCoreFightStratagem> FightStratagem;
    TOptional<FLiveCoreAttackDice> AttackDice;
    TOptional<LiveCoreAttackOutcome::FResult> AttackOutcome;
    TOptional<LiveCoreAttackOutcome::FChargeResult> ChargeOutcome;
    TOptional<LiveCoreAttackOutcome::FShockResult> ShockOutcome;
    TOptional<FLiveCoreWeaponGroups> WeaponGroups;
    // Only the current actor's die. Keep the original attack number issued by Core.
    TOptional<int32> OpeningScoutHit;
    TOptional<int32> OpeningScoutWound;
    TOptional<int32> OpeningScoutSave;
    int32 OpeningScoutAttack = 0;
    // Declaration-time sight can still name fallen defenders. Never draw them as live tokens.
    TArray<FString> OpeningDestroyedScoutIds;
    // Set only when the public cards confirm the Command test result.
    TOptional<bool> OpeningScoutsBattleShocked;
    FString OpeningScoutShockSummary() const;
    // B's return fire may remove an A token without changing B's survivors.
    TArray<FString> OpeningDestroyedAlphaScoutIds;
    int32 OpeningScoutGroupCount = 0;
    FString OpeningScoutPrompt;
    // Read-only summary of B's issued matrix. No copy or decision aliases.
    int32 OpeningReturnRifles = 0;
    TArray<FString> OpeningReturnTargets;
    TSharedPtr<const FLiveCoreMovementOrder> MovementOrder;
    const FLiveCoreMovementOrder* CurrentMovementOrder() const;
    bool bEndTurnScoring = false;
#if WITH_DEV_AUTOMATION_TESTS
    TArray<FString> GuardChoices496() const;
#endif
    TOptional<FLiveCoreActionPrompt> SetupPrompt(bool bCanHandOff, bool bSuggestZones) const;
    FString ReserveMovementSummary() const;
    const FLiveCoreBlessings* CurrentBlessings() const;
    bool HasOpeningScoutDie() const { return OpeningScoutHit || OpeningScoutWound || OpeningScoutSave; }
    bool HasOpeningScoutEnd() const;
    bool HasOpeningScoutEndB() const;
    bool HasOpeningReturnType() const;
    bool HasOpeningReturnGroups() const;
    bool HasOpeningSubsetGroups() const;
    bool HasOpeningScoutEndA() const;
    bool HasOpeningDeepType() const;
    bool HasOpeningScoutMovement() const;
    TSharedPtr<const FLiveCoreOpeningOffer> OpeningButtonOffer() const
    {
        if (Setup496)
        {
            if (FixedMovementOffer) { return FixedMovementOffer; }
            if (FixedShootingOffer) { return FixedShootingOffer; }
            if (OpeningDrawOffer) { return OpeningDrawOffer; }
            if (OpeningKeepOffer) { return OpeningKeepOffer; }
            if (PrebattleOffer) { return PrebattleOffer; }
            if (RedeployOffer) { return RedeployOffer; }
            return ScoutUnitOffer ? ScoutUnitOffer : ReserveOffer ? ReserveOffer : SecondaryOffer;
        }
        if (ScoutCoherencyOffer) { return ScoutCoherencyOffer; }
        if (HasOpeningScoutMovement()) { return FixedMovementOffer; }
        return HasOpeningScoutDie() || HasOpeningScoutEnd() || HasOpeningScoutEndB() || HasOpeningScoutEndA() ||
            HasOpeningReturnType() || HasOpeningReturnGroups() || HasOpeningSubsetGroups() || HasOpeningDeepType() ?
            FixedShootingOffer : nullptr;
    }
    bool HasAvailableOption(const FString& OptionId) const;
    FString FiniteOptionLabel(int32 Index) const;
    TArray<FLiveCoreOption> Options;
    TOptional<FLiveCoreDeploymentRequest> Deployment;
    TArray<FLiveCoreTerrain> Terrain;
    TArray<FLiveCoreTerrainArea> TerrainAreas;
    TArray<FLiveCoreObjective> Objectives;
    TOptional<FLiveCoreDeploymentZones> DeploymentZones;
    // Only actual placed models with supplied poses; undeployed/reserve models stay absent.
    TArray<FLiveCoreModel> Models;
    // Count only explicitly non-placed rows in this player's projection. No hidden membership inference.
    int32 UnplacedModelCount = 0;
    // Optional public inventory in the selected v14 GameView. Absence is unavailable,
    // distinct from a supported empty inventory. Only the player projection feeds it.
    bool bHasPublicArmyRosters = false;
    TArray<FLiveCorePublicArmyRoster> PublicArmyRosters;
};

namespace LiveCoreProtocol
{
// Core493 is retained solely for historical projection fixtures. No launch or
// session metadata can select it. A live session trusts exactly one runtime.
enum class ECoreProfile : uint8 { Invalid, Core493, Core494, Core495, Core496 };
constexpr ECoreProfile DefaultCoreProfile = ECoreProfile::Core494;
ECoreProfile ParseCoreProfile(const TCHAR* CommandLine);

struct FMetadata
{
    FString SessionId;
    FString GameId;
    int64 Revision = -1;
    TOptional<FLiveCoreFinalResult> FinalResult;
    TSharedPtr<FLiveCoreScoutCheckpoint> FirstBattle;
    TSharedPtr<LiveCoreAttached495::FCheckpoint> Attached;
    TSharedPtr<const FLiveCoreSetup496> Setup496 = {};
};

struct FReturnedViolation
{
    FString Code;
    FString Message;
    TOptional<FString> Field;
};

// Only the issued next decision identifies which public stop to verify.
enum class EScoutStop : uint8
{
    None, MovementB, Bravery, Coherency, MovementA,
    // Only a verified last Shooting receipt can start this sequence.
    SelectScoutsB, HoldScoutsB, OverwatchA, ShootingB,
    ReturnTypeB, ReturnDeclarationB, ReturnGroupsB, ReturnHitB,
    ReturnArmourA, ReturnAllocateA, ReturnRemainingB, ReturnLastB, ReturnReplacementB,
    ReturnMovementA, ReturnBraveryA, ReturnCoherencyA,
    // RoundTwoA is read-only on reopen or after Normal Shooting without attacks.
    RoundTwoA,
    // B's verified skip starts at SelectScoutsA. A verified return volley
    // can join at HoldScoutsA after A selects the survivors. A rejection
    // returns to SelectVehicleA. From B's second Movement onward, Finish
    // retains this route while the placed-board reader checks each receipt.
    SelectScoutsA, HoldScoutsA, SelectDeepA, HoldDeepA, SelectVehicleA, IngressA, PlaceVehicleA,
    OverwatchB, ShootingA, Finish
};

struct FOutcome
{
    bool bError = false;
    FString GameId;
    // Error envelopes have no commit flags; a received error alone is not rollback proof.
    bool bRequiresReconciliation = false;
    bool bAccepted = false;
    bool bCommitted = false;
    FString Code;
    FString Message;
    // Viewer-scoped returned status, not necessarily a new cause of this rejection.
    FString ReturnedLifecycleMessage;
    FString ReturnedViolationCode;
    TArray<FReturnedViolation> ReturnedViolations;
    TOptional<LiveCoreAttackOutcome::FRange> EventRange;
    // Used by the actor's 49.4 arrival and 49.5 Scout checkpoints.
    FString PlacementRequest, PlacementHash, PlacementCursor;
    FString FailedArrivalResult;
    bool bOpeningOverwatch = false;
    bool bOpeningDeclaration = false;
    bool bOpeningRifleAdvance = false;
    bool bOpeningTargetReplacement = false;
    bool bOpeningArmour = false;
    EScoutStop ScoutStop = EScoutStop::None;
    FString AfterDrawDecision;
    FString ReturnedPlacementStatus;
    int64 Revision = -1;
    // A terminal player command supplies the result for the matching final projection.
    TOptional<FLiveCoreFinalResult> FinalResult = {};
    FString FinalMetadataDigest = {};
    TSharedPtr<const FLiveCoreSetup496> Setup496 = {};
    FString SetupFromCursor = {};
};

bool ValidateEndpoint(const FString& Input, FString& OutEndpoint, FString& OutError);
// User-entered identifiers are used as one literal URL path segment, never normalized.
bool ValidateSessionId(const FString& Input, FString& OutError);
bool ReadCreatedSession(const FString& Text, FMetadata& OutMetadata, FString& OutError,
    ECoreProfile Profile = DefaultCoreProfile);
// Reopening is bound to the explicitly expected development player.
bool ReadExistingSession(const FString& Text, const FString& ExpectedSessionId, FMetadata& OutMetadata, FString& OutError,
    const FString& ExpectedViewerPlayerId = TEXT("player-a"),
    ECoreProfile Profile = DefaultCoreProfile);
bool ReadProjection(const FString& Text, const FString& SessionId, FLiveCoreState& OutState, FString& OutError,
    const FString& ExpectedViewerPlayerId = TEXT("player-a"), const FString& ExpectedGameId = FString(),
    LiveCoreAttackOutcome::FRead* History = nullptr, TOptional<FCompletedView>* OutCompletedView = nullptr,
    ECoreProfile Profile = DefaultCoreProfile, const FLiveCoreRapidCheckpoint* Ingress = nullptr,
    FLiveCoreScoutCheckpoint* Scout = nullptr, LiveCoreAttached495::FCheckpoint* Attached = nullptr,
    const FLiveCoreSetup496* PriorSetup = nullptr, const FLiveCoreSetup496* OpponentSetup = nullptr);
// An unpaired complete view is unavailable. Publish only after matching player metadata.
bool BindFinalResult(FLiveCoreState& Candidate, const FCompletedView& View,
    const FLiveCoreFinalResult& Result, FString& OutError);
// Clear local decision controls while a fresh projection or command outcome is unavailable.
// The separately retained command envelope and authoritative revision are unchanged.
void InvalidateDecisionPresentation(FLiveCoreState& State);
// Also clear points, roster disclosure and the unplaced count while a new/uncertain snapshot is pending.
// The applied projection identity remains at the last validated snapshot.
// The 49.5 preview also retires its five final models while refreshing.
void InvalidateProjectionPresentation(FLiveCoreState& State);
bool ReadOutcome(const FString& Text, int32 HttpStatus, const FString& CommandId,
    const FString& SessionId, int64 ExpectedRevision, bool bAdministrator,
    const FString& Operation, FOutcome& OutOutcome, FString& OutError,
    const FString& ExpectedViewerPlayerId = TEXT("player-a"), bool bHitDecline = false,
    ECoreProfile Profile = DefaultCoreProfile, const FLiveCoreRapidPlacement* Ingress = nullptr,
    const FLiveCoreScoutDelivery* Scout = nullptr, LiveCoreAttached495::FCheckpoint* Attached = nullptr);
// Applies a validated known receipt without advancing the applied projection identity.
// Check a parsed movement receipt against the retained viewer's command before clearing it.
bool MatchesMovementReceipt(const FOutcome& Outcome, int32 HttpStatus, const FString& GameId, int64 ExpectedRevision);
bool ApplyKnownCommandOutcome(const FOutcome& Outcome, int32 HttpStatus, bool bPlayerAction, FLiveCoreState& State);
FString MakeStartCommand(const FString& SessionId, const FString& CommandId);
FString MakeFiniteCommand(const FString& SessionId, const FString& CommandId,
    int64 Revision, const FString& RequestId, const FString& OptionId);
FString MakeMeleeCommand(const FLiveCoreState& State, const FLiveCoreMeleeOffer& Offer, const FString& CommandId, int32 Index);
FString MakeShootingCommand(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FString& CommandId,
    const TArray<int32>& Selected, ELiveCoreShootingChoice Choice = ELiveCoreShootingChoice::Fire,
    const TArray<FLiveCoreRifleTarget>& Targets = {});
FString MakeShootingCommand(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, const FString& CommandId);
bool CanReviewPledge(const FLiveCoreState& State);
bool ParsePledgeQuantity(const FString& Text, int64& OutQuantity);
bool CanDeclineInsaneBravery(const FLiveCoreState& State);
const FLiveCoreStratagemTarget* ReviewableInsaneBravery(const FLiveCoreState& State);
FString MakeInsaneBravery(const FLiveCoreState& State, const FLiveCoreInsaneBraveryOffer& Offer, const FString& CommandId);
bool CanDeclineRapidIngress(const FLiveCoreState& State);
const FLiveCoreStratagemTarget* ReviewableRapidIngress(const FLiveCoreState& State);
FString MakeRapidIngress(const FLiveCoreState& State, const FLiveCoreRapidIngressOffer& Offer, const FString& CommandId);
bool CanReviewDecline(const FLiveCoreState& State);
bool CanDeclineHeroic(const FLiveCoreState& State);
const FLiveCoreStratagemTarget* ReviewableIntoTheFray(const FLiveCoreState& State);
FString MakeIntoTheFray(const FLiveCoreState& State, const FLiveCoreHeroicOffer& Offer, const FString& CommandId);
FString MakeStratagemDecline(const FLiveCoreState& State, const FLiveCoreDeclineOffer& Offer, const FString& CommandId);
const FLiveCoreStratagemTarget* ReviewableStratagem(const FLiveCoreState& State);
FString MakeStratagemUse(const FLiveCoreState& State, const FLiveCoreDeclineOffer& Offer, const FString& CommandId);
bool CanDeclineChargeMove(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer);
FString MakeChargeMoveDecline(const FLiveCoreState& State, const FLiveCoreDeploymentRequest& Offer, const FString& CommandId);
FString MakeDeploymentCommand(const FLiveCoreDeploymentRequest& Offer, const FString& CommandId,
    const TArray<FLiveCoreDeploymentPose>& Poses, ELiveCorePlacementChoice Choice = ELiveCorePlacementChoice::Offered);
}

class FLiveCoreSession;

// One local review, with no payload. Each new preview starts on the original Layout B.
class FLiveCoreWarlordReview
{
public:
    enum class ELayout : uint8 { B, C };
    FLiveCoreWarlordReview() = default;
    FLiveCoreWarlordReview(const FLiveCoreWarlordReview&) = delete;
    FLiveCoreWarlordReview& operator=(const FLiveCoreWarlordReview&) = delete;
    bool Begin(FLiveCoreSession& Session, const FString& Endpoint);
    bool IsOpen() const { return Reviewed.IsValid(); }
    const FString& GetEndpoint() const { return ReviewedEndpoint; }
    ELayout GetLayout() const { return Layout; }
    bool SelectLayout(ELayout Choice);
    void Cancel() { Reviewed.Reset(); ReviewedEndpoint.Reset(); Layout = ELayout::B; }
    // True consumes the current review and begins creation. Acceptance still requires Core.
    bool Confirm(FLiveCoreSession& Current);
    void Confirm();

private:
    bool Matches(const FLiveCoreSession& Current) const;
    ELayout Layout = ELayout::B;
    TWeakPtr<FLiveCoreSession> Reviewed;
    FString ReviewedEndpoint;
    uint64 ReviewedGeneration = 0;
};

class FLiveCoreUnshakeableReview
{
public:
    bool Begin(const FLiveCoreState& State, const FString& OptionId);
    bool IsCurrent(const FLiveCoreState& State) const;
    int32 SelectedIndex() const { return Index; }
    void Cancel() { Reviewed.Reset(); Index = INDEX_NONE; }
    bool Confirm(FLiveCoreSession& Session);

private:
    TWeakPtr<const FLiveCoreUnshakeable> Reviewed;
    int32 Index = INDEX_NONE;
};

// The same request can be delivered twice. Only the reviewed delivery can be confirmed.
class FLiveCorePledgeReview
{
public:
    bool Begin(const FLiveCoreState& State, const FString& Text);
    bool Matches(const FLiveCoreState& State) const;
    int64 GetQuantity() const { return Quantity; }
    void Cancel() { Reviewed.Reset(); Quantity = -1; }
    bool Confirm(FLiveCoreSession& Session);

private:
    TWeakPtr<const FLiveCorePledgeOffer> Reviewed;
    int64 Quantity = -1;
};

// All methods, delegates and state access belong to the game thread. The HTTP completion
// delegate explicitly requests that thread; weak callbacks cannot keep a torn-down mode alive.
class FLiveCoreSession : public TSharedFromThis<FLiveCoreSession>
{
public:
    static TSharedRef<FLiveCoreSession> Create();
    explicit FLiveCoreSession(const TCHAR* CommandLine);
    ~FLiveCoreSession();
    void InitializeEndpoint(const FString& Endpoint);
    void NewSession();
    void CreateAndStart(const FString& Endpoint);
    bool CanCreateWarlords() const;
    void CreateWarlordsAndStart(const FString& Endpoint);
    // Attach a fresh client to a known active or completed session using player-scoped GETs only.
    // Existing callers open as A. The fixed A/B selection chooses a credential, never wire authority.
    void OpenExistingSession(const FString& Endpoint, const FString& SessionId,
        const FString& ViewerPlayerId = TEXT("player-a"));
    // Local only. A control expires even when the same session and viewer are reopened.
    TOptional<uint64> ReturnToStartBinding() const;
    bool ReturnToStart(uint64 Binding);
    // No HTTP or state mutation in Core: first clear the old viewer's display,
    // then wait for an explicit Ready action before authenticated player reads.
    bool CanBeginPlayerHandoff() const;
    bool BeginPlayerHandoff();
    void ContinuePlayerHandoff();
    // Roll declines, models, units and shooting options can recur. Require the
    // immutable offer from the button that the player actually clicked.
    bool SubmitAttachedForm(const TSharedPtr<const FLiveCoreAttachedForms>& Offer, int32 Choice);
    bool SubmitAttachedUnit(const TSharedPtr<const FLiveCoreAttachedUnit>& Offer);
    bool SubmitAttachedHold(const TSharedPtr<const FLiveCoreAttachedHold>& Offer);
    bool SubmitAttachedDecline(const TSharedPtr<const FLiveCoreAttachedDecline>& Offer);
    bool SubmitAttachedShooter(const TSharedPtr<const FLiveCoreAttachedShooter>& Offer);
    bool SubmitAttachedNormal(const TSharedPtr<const FLiveCoreAttachedNormal>& Offer);
    bool SubmitAttachedWarp(const TSharedPtr<const FLiveCoreAttachedWarp>& Offer);
    bool SubmitAttachedBinding(const TSharedPtr<const FLiveCoreAttachedBinding>& Offer);
    bool SubmitAttachedDefenderEnd(const TSharedPtr<const FLiveCoreAttachedEnd>& Offer);
    bool SubmitAttachedDefenderDecline(const TSharedPtr<const FLiveCoreAttachedDecline>& Offer);
    bool SubmitAttachedDefenderHold(const TSharedPtr<const FLiveCoreAttachedHold>& Offer);
    bool SubmitAttachedDefenderUnit(const TSharedPtr<const FLiveCoreAttachedUnit>& Offer);
    bool SubmitAttachedDeath(const TSharedPtr<const FLiveCoreAttachedDeath>& Offer);
    bool SubmitAttachedDraught(const TSharedPtr<const FLiveCoreAttachedDraught>& Offer, ELiveCoreDraughtChoice Choice);
    bool SubmitAttachedOrder(const TSharedPtr<const FLiveCoreAttachedOrder>& Offer, ELiveCoreAttachedEffect First);
    void SelectOfferedOption(const FString& OptionId, TSharedPtr<const FLiveCoreOpeningOffer> ButtonOffer = {});
    void SubmitOption(const FString& OptionId, TSharedPtr<const FLiveCoreOpeningOffer> ButtonOffer = {})
    { SelectOfferedOption(OptionId, MoveTemp(ButtonOffer)); }
    bool SubmitHeroicCharge(const FLiveCoreHeroicCharge& Offer);
    bool SubmitResolveTarget(const FLiveCoreResolveTargets& Offer, int32 OptionIndex);
    bool SubmitMelee(const FLiveCoreMeleeOffer& Offer, int32 Index);
    bool SubmitShooting(const FLiveCoreShootingOffer& Offer);
    bool SubmitShooting(const FLiveCoreShootingOffer& Offer, const TArray<int32>& Selected,
        ELiveCoreShootingChoice Choice = ELiveCoreShootingChoice::Fire,
        const TArray<FLiveCoreRifleTarget>& Targets = {});
    bool DeclineStratagem(const FLiveCoreDeclineOffer& Offer);
    // Only explicit confirmation of the complete reviewed offer may submit a placement.
    bool SubmitDeployment(const FLiveCoreDeploymentRequest& Offer, const TArray<FLiveCoreDeploymentPose>& Poses,
        ELiveCorePlacementChoice Choice = ELiveCorePlacementChoice::Offered);
    bool CanRefresh() const;
    void Refresh();
    // Explicit user action only: resends the retained command bytes, ID and original role.
    // Session creation has no retry identity and cannot use this reconciliation path.
    void ReconcileUnknown();
    void Shutdown();
    const FLiveCoreState& GetState() const { return State; }
    FSimpleDelegate OnChanged;

private:
    friend class FLiveCoreWarlordReview;
    friend class FLiveCoreUnshakeableReview;
    bool SubmitUnshakeable(const FLiveCoreUnshakeable& Offer, int32 Index);
    friend class FLiveCorePledgeReview;
    bool SubmitPledge(const FLiveCorePledgeOffer& Offer, int64 Quantity);
    friend class FLiveCoreStratagemReview;
    bool SubmitStratagemDecline(const FLiveCoreDeclineOffer& Offer, bool bReviewedDecline);
    bool SubmitInsaneBravery(const FLiveCoreInsaneBraveryOffer& Offer);
    bool SubmitIntoTheFray(const FLiveCoreHeroicOffer& Offer);
    bool SubmitRapidIngress(const FLiveCoreRapidIngressOffer& Offer);
    bool SubmitStratagemUse(const FLiveCoreDeclineOffer& Offer);
    friend struct Warhammer::LiveCore::FDeploymentDraft;
    bool SubmitChargeMoveDecline(const FLiveCoreDeploymentRequest& Offer);
    enum class ECredential { Administrator, Player };
    struct FPendingCommand
    {
        FString Body;
        FString Id;
        FString Operation;
        int64 ExpectedRevision = -1;
        ECredential Credential = ECredential::Player;
        FString ViewerPlayerId = TEXT("player-a");
        // Retain the exact reviewed scope separately from the immutable HTTP body.
        TOptional<FLiveCoreDeploymentRequest> Deployment;
        TOptional<FLiveCoreDeploymentPose> RapidPose;
        TSharedPtr<const LiveCoreAttached495::FReviewedPlacement> Attached;
        FString AttachedFormId;
        FString AttachedUnitId;
        FString AttachedHoldId;
        FString AttachedDeclineWindow;
        FString AttachedShooterId;
        FString AttachedNormalId;
        FString AttachedWarpId;
        FString AttachedBindingId;
        TSharedPtr<const FLiveCoreAttachedUnit> AttachedDefenderUnit;
        TSharedPtr<const FLiveCoreAttachedHold> AttachedDefenderHold;
        TSharedPtr<const FLiveCoreAttachedDecline> AttachedDefenderDecline;
        TSharedPtr<const FLiveCoreAttachedEnd> AttachedDefenderEnd;
        TSharedPtr<const FLiveCoreAttachedDeath> AttachedDeath;
        ELiveCoreDraughtChoice DraughtChoice = ELiveCoreDraughtChoice::None;
        ELiveCoreAttachedEffect FirstEffect = ELiveCoreAttachedEffect::None;
        TSharedPtr<const FLiveCoreAttachedOrder> RoundTwoOrder;
        TSharedPtr<const FLiveCoreAttachedForms> RoundTwoForm;
        bool bArrivalMethods = false;
        bool bPairMove = false;
        bool bVehicleAdvance = false;
        bool bChargeMoveDecline = false;
        FString InvalidDeploymentResponse;
        bool bReplayedInvalidPlacement = false;
        FString ReserveRequestId;
        FString SecondaryOption;
        FString ReserveOption;
        FString SetupUnitId;
        bool bCompleteSetupPass = false;
        bool bBattleDecision = false;
        // At most one observation per later public turn during explicit recovery.
        TArray<TSharedPtr<const FLiveCoreSetup496>> ObservedPasses;
        FString SetupCursor;
        FString SetupBattleOption;
        TSharedPtr<const FLiveCoreScoutDelivery> Scout;
        TArray<FLiveCoreDeploymentPose> ScoutPoses;
        bool bCoteriePledge = false;
        bool bPunishment = false;
        bool bCleanse = false;
        bool bAbilityModes = false;
        bool bUnshakeable = false;
        bool bIntoTheFray = false;
        bool bInsaneBraveryDecline = false;
        bool bInsaneBraveryUse = false;
        TSharedPtr<const FLiveCoreRapidIngressOffer> RapidTarget;
        bool bRapidIngressDecline = false;
        bool bHeroicDecline = false;
        bool bHeroicCharge = false;
        bool bStratagemDecline = false;
        bool bCounterUse = false;
        bool bOverwatchUse = false;
        bool bOverwatchSnap = false;
        bool bNormalSquad = false;
        bool bAssaultSquad = false;
        bool bChargeTargets = false;
        bool bImpactTargets = false;
        bool bFightTargets = false;
        bool bScoutAllocation = false;
        bool bOverwatchSave = false;
        bool bTacticalDraw = false;
        bool bNewOrders = false;
        bool bMissionReplacement = false;
        TOptional<LiveCoreAttackOutcome::FChoice> RollChoice;
    };
    using FReadReply = TFunction<void(int32, const FString&)>;
    // Separate from the replaceable viewer snapshot, including during handoff and reconciliation.
    const LiveCoreProtocol::ECoreProfile Profile;
    const bool bPlayerMode;
    FLiveCoreState State;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;
    TOptional<FPendingCommand> PendingCommand;
    // A committed outcome requires a matching GET. Never replay an accepted or recorded attempt.
    TSharedPtr<const FLiveCoreRapidCheckpoint> ExpectedRapidPlacement;
    uint64 Generation = 0;
    bool bStopped = false;
    FString AdministratorToken;
    FString PlayerToken;
    FString CreatingGameId;
    FString VerifiedGameId; // Private session binding across viewer changes.
    FString SetupCreatedAt; // Core 49.6 session IDs are reusable after a host restart.
    FString VerifiedOpeningChoices; // Digest of both public choices, only after reveal.
    // Retain only viewer-specific checkpoints. Never retain a playable offer across a handoff.
    TMap<FString, TSharedPtr<const FLiveCoreSetup496>> SetupViews;
    // Only the bounded setup sequence, never full projections or a battle history.
    struct FRetiredCheckpoint
    {
        FString Cursor, Hash;
        int64 Revision;
        FString MaskedDigest;
        FRetiredCheckpoint(const FString& InCursor, const FString& InHash,
            int64 InRevision = INDEX_NONE, const FString& InDigest = FString())
            : Cursor(InCursor), Hash(InHash), Revision(InRevision), MaskedDigest(InDigest) {}
        bool operator==(const FRetiredCheckpoint& Other) const
        {
            return Cursor.Equals(Other.Cursor, ESearchCase::CaseSensitive) &&
                Hash.Equals(Other.Hash, ESearchCase::CaseSensitive);
        }
    };
    TArray<FRetiredCheckpoint> PreviousSetupCheckpoints;
    bool RetiredSetupCheckpoint(const FLiveCoreSetup496& View, bool bPlayerRead = false) const;
    TSharedPtr<const FLiveCoreSetup496> PendingSetup;
    // A retry may not restore a turn that Core has already reported as over.
    TMap<FString, TSharedPtr<const FLiveCoreSetup496>> InterruptedSetup;
    bool FollowsInterruptedSetup(const FLiveCoreSetup496& Next) const;
    void RememberInterruptedSetup();
    // Same-session viewer only. Keep no draft, models, receipt or credential across handoff.
    TMap<FString, FString> PendingPlacementViews;
    // A handoff keeps the verified checkpoint and the size of any selection
    // that led to a pending hold. Never retain a playable copy of the offer.
    struct FMovementView
    {
        int64 Revision;
        FString Request, ProjectionHash, Ruleset, Digest;
        int32 MovementUnitCount = 0;
        FString HiddenRemainder, ReplacementTitle, RetainedCards;
        FLiveCoreOpeningHandHistory Hand;
        FString FailedArrival, FailedArrivalResult;
        TArray<FString> MovementInventory = {};
        // Only A's own view can authenticate the remaining option aliases.
        FString RemainingRifles;
        // Pin the actor's controls and the first unanswered follow-up.
        bool bPinnedRifleDecision = false;
        bool bWaitingAutomaticHit = false;
        TSharedPtr<const FLiveCoreOpeningRifle> Rifle = {};
        // B's consumed first request, only at B's verified second allocation.
        FString FirstAllocationRequest = {};
        TSharedPtr<const FLiveCoreRifleHistory> RifleHistory = {};
        bool bWaitingScoutEnd = false;
        bool bWaitingDeepType = false;
        LiveCoreProtocol::EScoutStop WaitingScoutMovement = LiveCoreProtocol::EScoutStop::None;
        uint64 ScoutArrivalFailures = 0;
        // A new alias alone cannot advance a waiting player on the repeated turns.
        FString WaitingFinishStep = {};
        // Only the same viewer can compare these with the later declaration.
        FString ReturnSelection = {}, ReturnResult = {};
        // A may have observed the groups before B chose one.
        TSharedPtr<const FLiveCoreReturnView> ReturnView = {};
        // Observing the opponent's request never proves this viewer submitted it.
        TSet<FString> RetiredObservations = {};
    };
    TMap<FString, FMovementView> MovementViews;
    // Private to this session. A handoff hides the old viewer's state but
    // must not allow their consumed request or Ingress result to be replayed on return.
    // Retire a request once per viewer. Only a witnessed New Orders
    // request can also be referenced as such by that viewer's use history.
    enum class ERetiredRequest : uint8 { Other, NewOrders };
    TMap<FString, TMap<FString, ERetiredRequest>> AcceptedSetupRequests;
    bool AlreadyAcceptedSetup(const FString& RequestId) const;
    bool IsRetiredSetupRequest(const FString& RequestId) const;
    TSharedPtr<FLiveCoreScoutCheckpoint> AcceptedScout;
    // Only public data must match across viewers. Each player has separate
    // authority and must never receive an alias already issued to the other.
    bool bAttachedSession = false;
    TSharedPtr<const LiveCoreAttached495::FCheckpoint> AttachedReceipt;
    TSharedPtr<LiveCoreAttached495::FCheckpoint> PendingAttached;
    TMap<FString, TSharedPtr<const LiveCoreAttached495::FCheckpoint>> AttachedViews;
    bool ConflictsWithOtherViewer(const LiveCoreAttached495::FCheckpoint& Incoming) const;
    TSharedPtr<const LiveCoreAttached495::FCheckpoint> CurrentFreeShootingView() const;
    FString ExpectedViewerPlayerId = TEXT("player-a");
    // Only the fact of completion carries across players. Never carry another viewer's result.
    bool bCompletedSession = false;
    TOptional<FLiveCoreFinalResult> PendingFinalResult;
    struct FPendingFinalView
    {
        FLiveCoreState Candidate;
        LiveCoreProtocol::FCompletedView View;
    };
    TUniquePtr<FPendingFinalView> PendingFinalView;
    FString HandoffSessionId;
    FString HandoffEndpoint;
    // Only the target viewer's metadata/projection may establish this minimum.
    int64 HandoffMinimumRevision = -1;
#if WITH_DEV_AUTOMATION_TESTS
    friend class FLiveCoreAttached495RetryTest;
    friend class FLiveCoreAttached495PlacementTest;
    friend class FLiveCoreAttached495OrderTest;
    friend class FLiveCoreAttached495FormCommandTest;
    friend class FLiveCoreAttached495UnitCommandTest;
    friend class FLiveCoreAttached495HoldCommandTest;
    friend class FLiveCoreAttached495DeclineCommandTest;
    friend class FLiveCoreAttached495DraughtCommandTest;
    friend class FLiveCorePaidBravery494Test;
    friend class FLiveCoreRapidTarget494Test;
    friend class FLiveCoreRapidPlacement494Test;
    friend class FLiveCoreReturnPanelTest;
    friend class FLiveCoreWarlordPanelTest;
#if WITH_WARHAMMER_CQTEST
    friend struct DefenderSlate495;
#if WITH_E02_AUTOMATION_DRIVER
    friend class FSessionFormPilot;
#endif
#endif
    friend struct FLiveCoreSessionCreationTestAccess;
    friend struct FLiveCoreSessionIntegrationTestAccess;
    friend struct FLiveCoreChargeDeclineTestAccess;
    friend struct FLiveCoreOpenBTestAccess;
    friend struct FLiveCoreCounterTestAccess;
    friend struct FLiveCoreOverwatchTestAccess;
    friend struct FLiveCoreSnap494TestAccess;
    // A focused test can count/block requests before HTTP or credentials are touched.
    TFunction<void(const FString&, const FString&, bool, bool)> RequestAttemptForTests;
    // Opt in to holding one synthetic in-flight request without exposing its body or credentials.
    TOptional<FReadReply> BlockedReplyForTests;
    // Nonblocking real-integration observation: verb/path, mutation and admin flags only.
    // No credential/body or response content is exposed to the observer.
    TFunction<void(const FString&, const FString&, bool, bool)> RequestObserverForTests;
#endif
    void Changed();
    void Fail(const FString& Message);
    void MarkUnknown(const FString& Message, bool bCreation, bool bInvalidDeployment = false, bool bDeclineSchemaError = false);
    void Request(const FString& Verb, const FString& Path, ECredential Credential,
        const FString& Body, bool bMutation, FReadReply&& OnReply, bool bOptionalHistory = false);
    enum class ECreatePreset { Canonical, TwoWarlordsB, TwoWarlordsC };
    bool CanCreateSession() const;
    void BeginCreation(const FString& Endpoint, ECreatePreset Preset);
    void PostCreation(ECreatePreset Preset);
    void HandleCreateReply(int32 Status, const FString& Response);
    void FetchPlayerMetadata(const FString& SessionId);
    void PublishProjection(FLiveCoreState&& Candidate, bool bMissingShock = false, bool bMissingHeroicRoll = false);
    void HandleExistingReply(int32 Status, const FString& Response, const FString& ExpectedSessionId);
    bool SubmitDefenderMovement(const TSharedPtr<const FLiveCoreAttachedUnit>& Unit,
        const TSharedPtr<const FLiveCoreAttachedHold>& Hold);
    void BeginPlayerCommand(FPendingCommand&& Command);
    void SendPendingCommand();
    void HandleCommandReply(int32 Status, const FString& Text);
    void FetchProjection(TOptional<LiveCoreAttackOutcome::FRead> History = {});
    void HandleProjectionReply(int32 Status, const FString& Text, TOptional<LiveCoreAttackOutcome::FRead> History = {});
    void FetchRollOutcome(FLiveCoreState&& Candidate, LiveCoreAttackOutcome::FRead&& History);
    void OpenPlayerSession(const FString& Endpoint, const FString& SessionId, const FString& ViewerPlayerId);
    bool IsCurrentReply(uint64 ExpectedGeneration, const TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>& Request) const;
};
