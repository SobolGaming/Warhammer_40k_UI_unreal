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

bool CanInspect(const FLiveCoreState& State);
bool ShowDeclineSnapshot(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// Return a local index into this projection only. The display cylinder has no rules significance.
int32 PickModel(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction);
FString ModelSummary(const FLiveCoreState& State, int32 SelectedIndex);
}
