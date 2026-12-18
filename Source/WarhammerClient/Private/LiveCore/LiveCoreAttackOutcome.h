#pragma once

#include "CoreMinimal.h"

class FJsonObject;

namespace LiveCoreAttackOutcome
{
// Retain with the exact pending command. Index comes from AttackDice.OptionIds.
struct FChoice
{
    FString RequestDigest;
    FString OptionId;
    int32 Index = INDEX_NONE;
};

// Transport only. Never copy the cursors or event records into HUD state.
struct FRange
{
    FString Session;
    FString Game;
    FString Viewer;
    FString FromCursor;
    FString ToCursor;
    FString ProjectionHash;
    int64 FromRevision = -1;
    int64 ToRevision = -1;
};

// These bindings live only through command and projection verification.
struct FRead
{
    FChoice Choice;
    FRange Range;
    FString NextDigest;
};

// Only this value reaches the HUD. The roll and the gathered count are different.
struct FResult
{
    int32 Die = 0; // One-based position.
    int32 Before = 0;
    int32 After = 0;
    int32 RollTotal = 0;
    int32 Attacks = 0;
};

FString DecisionDigest(const TSharedPtr<FJsonObject>& Decision);
TOptional<FRange> ReadRange(const TSharedPtr<FJsonObject>& Receipt, int64 ExpectedRevision);
FString NextDecisionDigest(const TSharedPtr<FJsonObject>& ProjectionEnvelope, const FRange& Range);
TOptional<FResult> ReadDelta(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);
}
