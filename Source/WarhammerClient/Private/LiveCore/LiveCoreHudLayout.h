#pragma once

#include "CoreMinimal.h"

namespace Warhammer::LiveCore
{
struct FLiveHudLayout
{
    float Scale = 1.f;
    float ActionWidth = 350.f;
    float IntelWidth = 270.f;
    bool bWide = false;
};

// LocalSize is measured above the SDPIScaler. Its child gets LocalSize / Scale.
inline FLiveHudLayout ComputeLiveHudLayout(FVector2D LocalSize, float ParentScale)
{
    if (LocalSize.ContainsNaN() || LocalSize.X < 1.0 || LocalSize.Y < 1.0 ||
        !FMath::IsFinite(ParentScale) || ParentScale <= 0.f)
    {
        return {};
    }

    // Keep the parent scale between the 1600x900 and 1920x1080 reference sizes.
    // Use at least one pixel per logical unit unless the 1024x620 canvas cannot fit.
    const double Large = FMath::Min(LocalSize.X / 1920.0, LocalSize.Y / 1080.0);
    const double Standard = FMath::Min(LocalSize.X / 1600.0, LocalSize.Y / 900.0);
    const double Preferred = FMath::Max(1.0 / ParentScale, FMath::Clamp(1.0, Large, Standard));
    const double Fit = FMath::Min(LocalSize.X / 1024.0, LocalSize.Y / 620.0);

    FLiveHudLayout Layout;
    Layout.Scale = static_cast<float>(FMath::Min(Preferred, Fit));
    Layout.bWide = LocalSize.X / Layout.Scale >= 1320.0;
    Layout.ActionWidth = Layout.bWide ? 365.f : 340.f;
    return Layout;
}
}
