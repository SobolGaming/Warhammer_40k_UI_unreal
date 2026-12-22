#pragma once

#include "CoreMinimal.h"

struct FLiveCoreState;

namespace Warhammer::LiveCore
{
bool CanShowDeploymentZones(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// One inner strip per issued edge, using 100 cm cube instances.
TArray<FTransform> DeploymentZoneTransforms(const FLiveCoreState& State, const FString& OwnerPlayerId);
}
