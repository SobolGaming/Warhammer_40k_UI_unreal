#pragma once

#include "LiveCore/LiveCoreDeploymentDraft.h"

namespace Warhammer::LiveCore
{
// One local click for a row in a particular delivery of a deployment offer.
// The panel owns editing/review and calls Reset on cancellation or invalidation.
struct FDeploymentAim
{
    bool Arm(const FLiveCoreState& State, int32 Index, int32 Via = INDEX_NONE);
    int32 ActiveWaypoint() const { return WaypointIndex; }
    void Reset();
    int32 ActiveRow(const FLiveCoreState& State) const;

    // Consumes the target. Failure leaves every input field untouched.
    bool Apply(const FLiveCoreState& State, const FVector2D& PointInches, TArray<FDeploymentRow>& Rows);

private:
    int32 RowIndex = INDEX_NONE;
    int32 WaypointIndex = INDEX_NONE;
    uint64 ProjectionVersion = 0;
    FBox2D BoardBoundsInches = FBox2D(ForceInit);
    FLiveCoreDeploymentRequest Offer;
};
}
