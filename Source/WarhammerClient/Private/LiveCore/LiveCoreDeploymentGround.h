#pragma once

#include "CoreMinimal.h"

namespace Warhammer::LiveCore
{
// Invert DisplayPoint at the flat board surface. A hit supplies draft coordinates only.
TOptional<FVector2D> DeploymentGroundInches(const FBox2D& BoundsInches, const FVector& OriginCm, const FVector& Direction);
}
