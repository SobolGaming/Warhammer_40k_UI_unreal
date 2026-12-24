#pragma once

#include "CoreMinimal.h"

struct FLiveCoreModel;
struct FLiveCoreState;
struct FLiveCoreShootingOffer;

namespace Warhammer::LiveCore
{
inline constexpr double CmPerInch = 2.54;
inline constexpr double TokenHeightCm = 1.4;
inline constexpr double ObjectiveHeightCm = 0.7;

// Core +Y runs up-table. Share exactly the same display transform for paint and hit testing.
inline FVector DisplayPoint(const FVector& Inches, const FVector2D& Centre)
{
    return FVector((Inches.X - Centre.X) * CmPerInch,
        -(Inches.Y - Centre.Y) * CmPerInch, Inches.Z * CmPerInch);
}

// Local +X is the support length. DisplayPoint reflects Y, reversing the yaw.
inline FRotator SupportRotation(double FacingDegrees, double RotationDegrees)
{
    return FRotator(0.0, -(FacingDegrees + RotationDegrees), 0.0);
}

inline FVector SupportSizeCm(double LengthInches, double WidthInches)
{
    return FVector(LengthInches * CmPerInch, WidthInches * CmPerInch, TokenHeightCm);
}

// The same fixed player colours identify deployment zones and placed models.
inline const FLinearColor PlayerAColour(0.12f, 0.88f, 1.00f);
inline const FLinearColor PlayerBColour(1.00f, 0.36f, 0.10f);

struct FModelOwnerCue
{
    const TCHAR* Label = TEXT("Unavailable");
    FLinearColor Colour = FLinearColor(0.52f, 0.52f, 0.52f);
    int32 StripeCount = 0;

    FLinearColor Tint(bool bSelected) const
    {
        return bSelected ? FLinearColor(0.16f, 1.0f, 0.28f) : Colour;
    }
    void AppendStripes(const FLiveCoreModel& Model, const FVector& TokenCentreCm, TArray<FTransform>& Out) const;
};
FModelOwnerCue ModelOwnerCue(const FLiveCoreState& State, int32 Index);

bool CanInspect(const FLiveCoreState& State);
FString FinalResultSummary(const FLiveCoreState& State);
FString FinalResultDetails(const FLiveCoreState& State);
FString PublicPointsSummary(const FLiveCoreState& State);
FString TurnEndAwardsSummary(const FLiveCoreState& State);
bool ShowDeclineSnapshot(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// Return a local index into this projection only. The display token has no rules significance.
int32 PickModel(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction, int32* HitCount = nullptr);

// Repeated primary clicks cycle by default. A hover never enters this state.
class FModelPickCycle
{
public:
    int32 Pick(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction,
        bool bCycleOverlappingBases = true);
    void Reset();

private:
    FString Session, Viewer;
    uint64 Version = 0;
    int64 Revision = INDEX_NONE;
    TArray<FString> LastIds;
    int32 Position = INDEX_NONE;
};
// Only used for hover when the pointer misses all model tokens.
int32 PickObjective(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction);
// These indices are local to the current projection. A reserve or cargo choice
// never borrows a placed model (including its transport) for focus.
int32 FocusForModel(const FLiveCoreState& State, int32 ModelIndex);
TArray<int32> FocusMembers(const FLiveCoreState& State, int32 OptionIndex);
// Local indices and ordered model identities for one delivery of the visible board.
// Physical model groups do not join to original public army selections.
struct FPlacedUnitRow
{
    FString OwnerPlayerId;
    FString UnitId;
    FString Label;
    FString SessionId;
    FString ViewerPlayerId;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    TArray<int32> Members;
    TArray<FString> ModelIds;
};
TArray<FPlacedUnitRow> PlacedUnitRows(const FLiveCoreState& State);
int32 InspectPlacedUnit(const FLiveCoreState& State, const FPlacedUnitRow& Row, int32 SelectedModel);

// An inventory row belongs to one immutable declaration. Do not retain the old
// viewer's offer or treat the weapon's inventory position as a board index.
struct FScoutRifleRow
{
    TWeakPtr<const FLiveCoreShootingOffer> Offer;
    int32 WeaponIndex = INDEX_NONE;

    int32 BearerIndex(const FLiveCoreState& State) const;
    bool Highlights(const FLiveCoreState& State, int32 SelectedModel) const
    {
        return SelectedModel != INDEX_NONE && BearerIndex(State) == SelectedModel;
    }
};

// An offered reserve has a current option and member IDs, never a token index.
struct FReserveUnitRow
{
    FString SessionId;
    FString ViewerPlayerId;
    FString RequestId;
    FString UnitId;
    FString OptionId;
    FString Label;
    int64 Revision = -1;
    uint64 ProjectionVersion = 0;
    int32 OptionIndex = INDEX_NONE;
    TArray<FString> ModelIds;
};
TArray<FReserveUnitRow> ReserveUnitRows(const FLiveCoreState& State);
// Returns the current option index for local focus, or INDEX_NONE on a stale row.
int32 InspectReserveUnit(const FLiveCoreState& State, const FReserveUnitRow& Row);

// One transient hit on the current board. No action focus, selection or command.
class FBoardHover
{
public:
    // A model always takes priority. Return true only when the readout needs to change.
    bool Update(const FLiveCoreState& State, int32 ModelHit, int32 ObjectiveHit = INDEX_NONE, int32 ModelHits = 1);
    bool Clear();
    bool IsCurrent(const FLiveCoreState& State) const;
    FString Details(const FLiveCoreState& State, bool bCycleOverlappingBases = true) const;

private:
    int32 Index = INDEX_NONE;
    uint64 Delivery = 0;
    int64 Revision = -1;
    FString SessionId;
    FString ViewerId;
    bool bObjective = false;
    int32 HitCount = 0;
    FString EntityId;
    FString OwnerId;
    FString ObjectiveRole;
    double RadiusInches = 0.0;
    FVector Position = FVector::ZeroVector;
};

FString ModelSummary(const FLiveCoreState& State, int32 SelectedIndex, int32 FocusedOption = INDEX_NONE,
    bool bOwnerStripesVisible = false);
}
