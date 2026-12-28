#pragma once

#include "CoreMinimal.h"

class FJsonObject;
struct FLiveCoreState;

namespace LiveCoreAttached495
{
inline constexpr auto CatalogSourceHash = TEXT("7026d2ec7a1b88fc4ddd6a7d0d3c1a272ab690d5574a580df347f5fa20842570");

// Kept by the session for one authenticated player. Check private aliases
// only for collisions. A peer's values can never authorize a delivery.
struct FCheckpoint
{
    FString SessionId, GameId, Viewer, RequestId;
    FString ProjectionHash, SourceHash, Cursor, Ruleset;
    FString ViewDigest, PublicDigest;
    FString SelectionRequest, SelectionResult;
    int64 Revision = -1;
};

// Use the session's canonical JSON comparison, including exact numeric tokens.
FString Digest(const TSharedPtr<FJsonObject>& Object);

FString ProjectionHash(const TSharedPtr<FJsonObject>& View);

bool ReadMetadata(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer, FCheckpoint& Out);
bool ReadProjection(const TSharedPtr<FJsonObject>& Envelope, const FCheckpoint& Checkpoint, FLiveCoreState& Candidate);
}
