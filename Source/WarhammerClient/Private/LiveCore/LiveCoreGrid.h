#pragma once

#include "CoreMinimal.h"

struct FLiveCoreState;

namespace Warhammer::LiveCore
{
class FTabletopCamera;

bool CanShowBoardGrid(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion);
// Interior strips of a 100 cm cube mesh. The existing board marks the perimeter.
TArray<FTransform> BoardGridTransforms(const FLiveCoreState& State, int32 SpacingInches);
bool GridReadable(const FTabletopCamera& Camera, int32 SpacingInches);
}
