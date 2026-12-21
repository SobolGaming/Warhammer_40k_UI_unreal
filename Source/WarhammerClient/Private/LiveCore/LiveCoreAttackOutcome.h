#pragma once

#include "CoreMinimal.h"

class FJsonObject;

// Only a checked player event range can produce this transient annotation.
struct FLiveCoreHeroicChargeRoll
{
    FString UnitId;
    int32 First = 0, Second = 0, Value = 0;
    bool bMoveAvailable = false;
};

namespace LiveCoreAttackOutcome
{
// Retain with the exact pending command. Only an attack die choice has an index.
struct FChoice
{
    FString RequestDigest;
    FString OptionId;
    int32 Index = INDEX_NONE;
    bool bChargeDecline = false;
    bool bFightUse = false;
    bool bHitDecline = false;
    bool bWoundUse = false;
    bool bSaveUse = false;
    // Only set for the paid interruption. Never sent as a target choice.
    FString HeroicTargetId = {};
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

// Only for comparing the new public board with the current viewer's receipt.
struct FSaveView
{
    FString Defender, Model, Attacker, AttackingModel;
    int32 Remaining = 0;
    int32 EnemyRemaining = 0;
};

// These bindings live only through command and projection verification.
struct FRead
{
    FChoice Choice;
    FRange Range;
    FString NextDigest;
    FSaveView SaveView = {};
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

bool ConfirmSaveRemoval(const TSharedPtr<FJsonObject>& Projection, const TSharedPtr<FJsonObject>& Row);

struct FSaveResult
{
    int32 Original = 0;
    int32 Replacement = 0;
    int32 Cost = 0;
    bool bSuccessful = false;
};

TOptional<FSaveResult> ReadSave(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest, const FSaveView* RefreshedView = nullptr);

struct FWoundResult
{
    int32 Original = 0;
    int32 Replacement = 0;
    int32 Cost = 0;
    bool bSuccessful = false;
    bool bCritical = false;
};

TOptional<FWoundResult> ReadWound(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);

struct FHitResult
{
    int32 Face = 0;
    bool bSuccessful = false;
    bool bCritical = false;
};

TOptional<FHitResult> ReadHit(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);

struct FShockResult
{
    FString UnitId;
    int32 Values[2] = {};
    int32 Modifier = 0;
    int32 Total = 0;
    int32 Leadership = 0;
    bool bPassed = false;
};

TOptional<FShockResult> ReadShock(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);

struct FChargeResult
{
    FString UnitId;
    int32 Values[2] = {};
    int32 Total = 0;
    bool bMoveAvailable = false;
};

TOptional<FLiveCoreHeroicChargeRoll> ReadHeroicCharge(const FString& Text, const FRange& Range,
    const FChoice& Choice, const FString& NextDigest, bool bTargetOffer);
TOptional<FChargeResult> ReadChargeMiss(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);
FString DecisionDigest(const TSharedPtr<FJsonObject>& Decision);
TOptional<FRange> ReadRange(const TSharedPtr<FJsonObject>& Receipt, int64 ExpectedRevision, bool bHitDecline = false);
FString NextDecisionDigest(const TSharedPtr<FJsonObject>& ProjectionEnvelope, const FRange& Range);
TOptional<FResult> ReadDelta(const FString& Text, const FRange& Range, const FChoice& Choice,
    const FString& NextDigest);
}
