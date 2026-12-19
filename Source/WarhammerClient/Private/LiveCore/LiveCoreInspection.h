#pragma once

#include "CoreMinimal.h"

struct FLiveCoreState;

namespace Warhammer::LiveCore
{
inline constexpr double CmPerInch = 2.54;
inline constexpr double TokenHeightCm = 1.4;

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

bool CanInspect(const FLiveCoreState& State);
FString PublicPointsSummary(const FLiveCoreState& State);
bool ShowDeclineSnapshot(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// Return a local index into this projection only. The display token has no rules significance.
int32 PickModel(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction);
// These indices are local to the current projection. A reserve or cargo choice
// never borrows a placed model (including its transport) for focus.
int32 FocusForModel(const FLiveCoreState& State, int32 ModelIndex);
TArray<int32> FocusMembers(const FLiveCoreState& State, int32 OptionIndex);
FString ModelSummary(const FLiveCoreState& State, int32 SelectedIndex);
}
