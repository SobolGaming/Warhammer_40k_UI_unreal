#pragma once

#include "LiveCore/LiveCoreSession.h"

class FJsonObject;

namespace LiveCoreAttached495
{
inline constexpr auto CatalogSourceHash = TEXT("7026d2ec7a1b88fc4ddd6a7d0d3c1a272ab690d5574a580df347f5fa20842570");

// Kept privately after confirmation. The other player receives only their
// own verified projection, never the original player's offer or draft.
struct FReviewedPlacement
{
    FLiveCoreDeploymentRequest Offer;
    TArray<FLiveCoreDeploymentPose> Poses;
};

// Kept by the session for one authenticated player. Check private aliases
// only for collisions. A peer's values can never authorize a delivery.
struct FCheckpoint
{
    FString SessionId, GameId, Viewer, RequestId;
    FString ProjectionHash, SourceHash, Cursor, Ruleset;
    FString ViewDigest, PublicDigest;
    FString SelectionRequest, SelectionResult;
    // Once placed, RequestId and Cursor describe sequencing. Preserve
    // earlier aliases only if this viewer saw the deployment.
    FString PlacementRequest, PlacementCursor, WindowId;
    int64 Revision = -1;
    bool bPlaced = false;
    TSharedPtr<const FReviewedPlacement> Expected;

    void RememberPlacement(const FCheckpoint& Previous);
    bool DistinctAliases(const FCheckpoint* Peer = nullptr) const;
};

// Use the session's canonical JSON comparison, including exact numeric tokens.
FString Digest(const TSharedPtr<FJsonObject>& Object);

FString ProjectionHash(const TSharedPtr<FJsonObject>& View);
FString UnitName(const TSharedPtr<FJsonObject>& Unit, const FString& Id);

bool ReadMetadata(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer, FCheckpoint& Out);
bool ReadProjection(const TSharedPtr<FJsonObject>& Envelope, const FCheckpoint& Checkpoint, FLiveCoreState& Candidate);
}
