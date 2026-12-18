#include "LiveCore/LiveCoreDeploymentGround.h"

#include "LiveCore/LiveCoreInspection.h"

namespace Warhammer::LiveCore
{
TOptional<FVector2D> DeploymentGroundInches(const FBox2D& BoundsInches, const FVector& OriginCm, const FVector& Direction)
{
    if (!BoundsInches.bIsValid || BoundsInches.Min.ContainsNaN() || BoundsInches.Max.ContainsNaN() ||
        OriginCm.ContainsNaN() || Direction.ContainsNaN() || Direction.Z == 0.0) { return {}; }

    const double T = -OriginCm.Z / Direction.Z;
    if (!FMath::IsFinite(T) || T <= 0.0) { return {}; }

    // The rendered board is centred at the world origin with Core Y reversed.
    const FVector2D HitCm(OriginCm.X + T * Direction.X, -(OriginCm.Y + T * Direction.Y));
    const FVector2D ExtentCm = BoundsInches.GetSize() * CmPerInch * 0.5;
    FVector2D Inches = BoundsInches.GetCenter();
    if (HitCm.ContainsNaN() || ExtentCm.ContainsNaN() || Inches.ContainsNaN()) { return {}; }

    // Test in display units first. An exact edge can round outside the board on division by 2.54.
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        if (ExtentCm[Axis] <= 0.0 || FMath::Abs(HitCm[Axis]) > ExtentCm[Axis]) { return {}; }
        if (HitCm[Axis] == -ExtentCm[Axis]) { Inches[Axis] = BoundsInches.Min[Axis]; }
        else if (HitCm[Axis] == ExtentCm[Axis]) { Inches[Axis] = BoundsInches.Max[Axis]; }
        else { Inches[Axis] += HitCm[Axis] / CmPerInch; }
    }
    return Inches;
}
}
