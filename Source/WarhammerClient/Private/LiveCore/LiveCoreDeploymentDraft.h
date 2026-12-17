#pragma once

#include "LiveCore/LiveCoreSession.h"

namespace Warhammer::LiveCore
{
// Only Review freezes a pose. Pending input is private while the command is
// unresolved and may return to editing only against the same verified offer.
struct FDeploymentDraft
{
    enum class EStage : uint8 { Editing, Review, Submitted };
    EStage Stage = EStage::Editing;
    FString X;
    FString Y;
    FString Facing = TEXT("0");
    FString Error;
    FVector2D PositionInches = FVector2D::ZeroVector;
    double FacingDegrees = 0.0;
    TOptional<FLiveCoreDeploymentRequest> Offer;

    bool Review(const FLiveCoreDeploymentRequest& Current, FString InX, FString InY, FString InFacing);
    void Edit();
    void OnSessionChanged(const FLiveCoreState& State);
};
}
