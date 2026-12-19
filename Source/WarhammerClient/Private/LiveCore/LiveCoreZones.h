#pragma once

#include "CoreMinimal.h"

struct FLiveCoreState;

namespace Warhammer::LiveCore
{
bool CanShowDeploymentZones(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// Four inner strips of a 100 cm cube. Their outer edges follow the issued perimeter.
TArray<FTransform> DeploymentZoneTransforms(const FLiveCoreState& State, const FString& OwnerPlayerId);
}
