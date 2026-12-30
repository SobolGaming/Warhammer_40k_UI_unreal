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

// The approved path advances one step per committed command. Refresh and
// handoff can observe an earlier viewer checkpoint but cannot skip a receipt.
enum class EStage : uint8
{
    Deployment, Order, Form, Movement, Action, Overwatch, ShootingWindow, ShootingUnit, ShootingType, WarpSurge, BindingShadow,
    DefenderCommand, BeforeShock, AfterAbilities, DefenderMovement, DefenderAction, DefenderOverwatch, DefenderShooting,
    RoundTwoOrder, RoundTwoForm, RoundTwoMovement
};

inline bool DeathWindow(EStage Stage)
{
    return Stage == EStage::DefenderCommand || Stage == EStage::BeforeShock || Stage == EStage::AfterAbilities;
}

inline int32 DeathNumber(EStage Stage)
{
    return Stage == EStage::DefenderCommand ? 1 : Stage == EStage::BeforeShock ? 2 : Stage == EStage::AfterAbilities ? 3 : 0;
}

// Kept for one authenticated player. Compare only public state across players.
// A private alias collision can invalidate a delivery, never authorize it.
struct FCheckpoint
{
    FString SessionId, GameId, Viewer, RequestId;
    FString ProjectionHash, SourceHash, Cursor, Ruleset;
    FString ViewDigest, PublicDigest;
    // Public turn-start evidence is stable across all stages of this stationary route.
    // The board digest also includes points, which change at the turn boundary.
    FString OpeningDigest;
    bool BindOpening(const FString& Observed)
    {
        if (Observed.IsEmpty()) { return true; }
        if (OpeningDigest.IsEmpty()) { OpeningDigest = Observed; }
        return OpeningDigest.Equals(Observed, ESearchCase::CaseSensitive);
    }
    // Only retain aliases from projections this player actually saw.
    FString SelectionResult, WindowId;
    FString ReactionWindowId, ReactionRecordId;
    FString ShootingWindowId, ShootingRecordId, DraughtResultId;
    int64 Revision = -1;
    EStage Stage = EStage::Deployment;
    bool Placed() const { return Stage != EStage::Deployment; }
    bool Follows(EStage Prior) const
    {
        return (Stage == EStage::Order && Prior == EStage::Deployment) ||
            (Stage == EStage::Form && Prior == EStage::Order) ||
            (Stage == EStage::Movement && Prior == EStage::Form) ||
            (Stage == EStage::Action && Prior == EStage::Movement) ||
            (Stage == EStage::Overwatch && Prior == EStage::Action) ||
            (Stage == EStage::ShootingWindow && Prior == EStage::Overwatch) ||
            (Stage == EStage::ShootingUnit && Prior == EStage::ShootingWindow) ||
            (Stage == EStage::ShootingType && Prior == EStage::ShootingUnit) ||
            (Stage == EStage::WarpSurge && Prior == EStage::ShootingType) ||
            (Stage == EStage::BindingShadow && Prior == EStage::WarpSurge) ||
            (Stage == EStage::DefenderCommand && Prior == EStage::BindingShadow) ||
            (Stage == EStage::BeforeShock && Prior == EStage::DefenderCommand) ||
            (Stage == EStage::AfterAbilities && Prior == EStage::BeforeShock) ||
            (Stage == EStage::DefenderMovement && Prior == EStage::AfterAbilities) ||
            (Stage == EStage::DefenderAction && Prior == EStage::DefenderMovement) ||
            (Stage == EStage::DefenderOverwatch && Prior == EStage::DefenderAction) ||
            (Stage == EStage::DefenderShooting && Prior == EStage::DefenderOverwatch) ||
            (Stage == EStage::RoundTwoOrder && Prior == EStage::DefenderShooting) ||
            (Stage == EStage::RoundTwoForm && Prior == EStage::RoundTwoOrder) ||
            (Stage == EStage::RoundTwoMovement && Prior == EStage::RoundTwoForm);
    }
    // A player can miss several steps between handoffs. Carry the retired
    // aliases through both command receipts and subsequent verified reads.
    TSet<FString> PriorRequests;
    // A projection includes its viewer and issued request. A new decision
    // cannot point at a projection previously verified for either player.
    TSet<FString> PriorProjectionHashes;
    bool HasSeenProjection(const FString& Hash) const
    {
        return ProjectionHash.Equals(Hash, ESearchCase::CaseSensitive) || PriorProjectionHashes.Contains(Hash);
    }
    TArray<FString> PriorCursors;
    // A cursor is opaque. FString's default equality would fold case.
    bool HasPriorCursor(const FString& Value) const
    {
        return PriorCursors.ContainsByPredicate([&Value](const FString& Entry)
        { return Value.Equals(Entry, ESearchCase::CaseSensitive); });
    }
    bool HasPriorRequest(const FString& Value) const
    {
        for (const auto& Entry : PriorRequests)
        {
            if (Value.Equals(Entry, ESearchCase::CaseSensitive)) { return true; }
        }
        return false;
    }
    // A refresh may repeat an observed window and its catalog entry. A later
    // window must be fresh. The three Death Denied requests share one
    // catalog record per viewer. Never share it between players.
    TMap<FString, EStage> TimingAliases;
    bool BindTiming(const TSharedPtr<FJsonObject>& Decision);
    bool BindHistory(const FCheckpoint& Previous)
    {
        if (!Viewer.Equals(Previous.Viewer, ESearchCase::CaseSensitive) || Stage < Previous.Stage) { return false; }
        if (!BindOpening(Previous.OpeningDigest)) { return false; }
        SelectionResult = Previous.SelectionResult;
        WindowId = Previous.WindowId;
        ReactionWindowId = Previous.ReactionWindowId;
        ReactionRecordId = Previous.ReactionRecordId;
        ShootingWindowId = Previous.ShootingWindowId;
        ShootingRecordId = Previous.ShootingRecordId;
        DraughtRequest = Previous.DraughtRequest;
        DraughtEffectDigest = Previous.DraughtEffectDigest;
        DraughtResultId = Previous.DraughtResultId;
        // A used the shooter request. B may first see it with the type decision.
        ShooterRequest = Stage >= EStage::ShootingType && Previous.Stage == EStage::ShootingUnit ?
            Previous.RequestId : Previous.ShooterRequest;
        ShooterResult = Previous.ShooterResult;
        WarpWindow = Previous.WarpWindow;
        BindingWindow = Previous.BindingWindow;
        PriorRequests = Previous.PriorRequests;
        PriorProjectionHashes = Previous.PriorProjectionHashes;
        PriorCursors = Previous.PriorCursors;
        TimingAliases = Previous.TimingAliases;
        if (Stage != Previous.Stage)
        {
            PriorRequests.Add(Previous.RequestId);
            PriorProjectionHashes.Add(Previous.ProjectionHash);
            PriorCursors.Add(Previous.Cursor);
        }
        return DistinctAliases();
    }
    bool DistinctAliases() const;
    // Only the session can supply the first effect from a confirmed B command.
    ELiveCoreAttachedEffect First = ELiveCoreAttachedEffect::None;
    // Round one's form still identifies the verified route through B's turn.
    // Neither viewer can infer the new order from those earlier choices.
    ELiveCoreAttachedEffect RoundTwoFirst = ELiveCoreAttachedEffect::None;
    // ShadowForm verifies the complete ordered catalog. Keep only the index
    // of B's accepted choice, never a request, option or delivery from B.
    int32 ConfirmedFormIndex = INDEX_NONE;
    // Cumulative visible events since the offer to skip B's Shooting.
    // B alone sees the end-of-turn scoring checkpoint. A alone sees the next one.
    int32 VisibleSinceShooting(EStage Step) const
    {
        const bool bPlayerA = Viewer.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
        const int32 Opening = bPlayerA ? 36 : 37;
        if (Step == EStage::DefenderShooting) { return 0; }
        if (Step == EStage::RoundTwoOrder) { return Opening; }
        if (RoundTwoFirst != ELiveCoreAttachedEffect::Commander && RoundTwoFirst != ELiveCoreAttachedEffect::Shadow)
        { return INDEX_NONE; }
        if (Step == EStage::RoundTwoForm) { return Opening + (RoundTwoFirst == ELiveCoreAttachedEffect::Commander ? 4 : 3); }
        if (Step == EStage::RoundTwoMovement) { return Opening + (bPlayerA ? 35 : 34); }
        return INDEX_NONE;
    }
    bool HasDeathRoute() const
    {
        return (First == ELiveCoreAttachedEffect::Commander && ConfirmedFormIndex == 0) || // Wreathed
            (First == ELiveCoreAttachedEffect::Shadow && ConfirmedFormIndex == 2); // Shadow Lord
    }
    TSharedPtr<const FReviewedPlacement> Expected;
    // B's current delivery only. Refresh replaces this identity even at the same revision.
    TSharedPtr<const FLiveCoreAttachedOrder> Order;
    TSharedPtr<const FLiveCoreAttachedForms> FormOffer;
    // A's own Movement delivery, independent of B's form receipt.
    TSharedPtr<const FLiveCoreAttachedUnit> UnitOffer;
    TSharedPtr<const FLiveCoreAttachedHold> HoldOffer;
    TSharedPtr<const FLiveCoreAttachedDecline> DeclineOffer;
    TSharedPtr<const FLiveCoreAttachedDraught> DraughtOffer;
    ELiveCoreDraughtChoice DraughtChoice = ELiveCoreDraughtChoice::None;
    // Compare the recorded use to this viewer's previous request, never a peer's aliases.
    FString DraughtRequest, DraughtEffectDigest;
    TSharedPtr<const FLiveCoreAttachedShooter> ShooterOffer;
    // Keep the selection's source aliases after retiring the shooter offer.
    FString ShooterRequest, ShooterResult;
    TSharedPtr<const FLiveCoreAttachedNormal> NormalOffer;
    // B can first see the game again in Fight. Never borrow A's Charge alias.
    FString WarpWindow, BindingWindow;
    TSharedPtr<const FLiveCoreAttachedWarp> WarpOffer;
    TSharedPtr<const FLiveCoreAttachedBinding> BindingOffer;
    TSharedPtr<const FLiveCoreAttachedDeath> DeathOffer;
    TSharedPtr<const FLiveCoreAttachedUnit> DefenderOffer;
    TSharedPtr<const FLiveCoreAttachedHold> DefenderHoldOffer;
    TSharedPtr<const FLiveCoreAttachedDecline> DefenderDeclineOffer;
    TSharedPtr<const FLiveCoreAttachedEnd> DefenderEndOffer;

    bool MatchesRoundTwoReceipt(const FCheckpoint& Receipt) const
    {
        const auto Equal = [](const FString& A, const FString& B)
        { return !A.IsEmpty() && A.Equals(B, ESearchCase::CaseSensitive); };
        return (Stage == EStage::RoundTwoOrder || Stage == EStage::RoundTwoForm) && Stage == Receipt.Stage &&
            Viewer.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && Equal(Viewer, Receipt.Viewer) &&
            HasDeathRoute() && First == Receipt.First && ConfirmedFormIndex == Receipt.ConfirmedFormIndex &&
            DraughtChoice == ELiveCoreDraughtChoice::Pass && DraughtChoice == Receipt.DraughtChoice &&
            RoundTwoFirst == Receipt.RoundTwoFirst && Expected && Expected == Receipt.Expected &&
            Revision == Receipt.Revision && Equal(Cursor, Receipt.Cursor) && Equal(RequestId, Receipt.RequestId) &&
            Equal(ProjectionHash, Receipt.ProjectionHash) && Equal(PublicDigest, Receipt.PublicDigest) &&
            Equal(GameId, Receipt.GameId) && Equal(SessionId, Receipt.SessionId);
    }
};

// Use the session's canonical JSON comparison, including exact numeric tokens.
FString Digest(const TSharedPtr<FJsonObject>& Object);

FString ProjectionHash(const TSharedPtr<FJsonObject>& View);
FString UnitName(const TSharedPtr<FJsonObject>& Unit, const FString& Id);

// Layout 1 (attached 49.5) and Layout 3 (standard 49.6) use the same public area rows.
// Each caller must first verify its own complete mission pin.
bool ReadPinnedTerrainAreas(const TSharedPtr<FJsonObject>& Mission, TArray<FLiveCoreTerrainArea>& Out);

bool ReadOverwatch(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Request,
    const FString& RequestId, bool bTurnB);
bool ReadMetadata(const TSharedPtr<FJsonObject>& Metadata, const FString& Viewer, FCheckpoint& Out);
bool ReadRecordedRejection(const TSharedPtr<FJsonObject>& Metadata, const FCheckpoint& Previous,
    const FString& Code, FCheckpoint& Out);
bool ReadProjection(const TSharedPtr<FJsonObject>& Envelope, FCheckpoint& Checkpoint, FLiveCoreState& Candidate);
}
