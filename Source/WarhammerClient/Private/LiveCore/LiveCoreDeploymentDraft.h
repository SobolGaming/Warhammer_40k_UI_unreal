#pragma once

#include "LiveCore/LiveCoreSession.h"

namespace Warhammer::LiveCore
{
struct FWaypointRow
{
    FString X;
    FString Y;
    FString Facing = TEXT("0");
};

struct FDeploymentRow
{
    FString ModelId;
    FString X;
    FString Y;
    FString Facing = TEXT("0");
    TArray<FWaypointRow> Waypoints = {};
};

// Rows retain the player's text. Review freezes one complete ordered pose set.
// Unresolved input stays private until the same offer is verified again.
struct FDeploymentDraft
{
    enum class EStage : uint8 { Editing, Review, Submitted };
    EStage Stage = EStage::Editing;
    TArray<FDeploymentRow> Rows;
    FString Error;
    TArray<FLiveCoreDeploymentPose> Poses;
    TOptional<FLiveCoreDeploymentRequest> Offer;

    ELiveCorePlacementChoice PlacementChoice() const { return Choice; }
    bool ReviewChargeDecline(const FLiveCoreState& State, TArray<FDeploymentRow> InRows);
    bool ConfirmChargeDecline(FLiveCoreSession& Session);
    bool ReviewStay(const FLiveCoreDeploymentRequest& Current, TArray<FDeploymentRow> InRows);
    bool ToggleDisembark(const FLiveCoreDeploymentRequest& Current);
    bool SelectArrivalMethod(const FLiveCoreDeploymentRequest& Current, ELiveCorePlacementChoice Method);
    bool Review(const FLiveCoreDeploymentRequest& Current, TArray<FDeploymentRow> InRows);
    void Edit();
    void OnSessionChanged(const FLiveCoreState& State);

private:
    ELiveCorePlacementChoice Choice = ELiveCorePlacementChoice::Offered;
};
}
