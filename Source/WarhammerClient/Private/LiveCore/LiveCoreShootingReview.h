#pragma once

#include "LiveCore/LiveCoreSession.h"

// Panel-local snapshot. The session rechecks the exact immutable offer on submission.
class FLiveCoreShootingReview
{
public:
    bool Begin(const TSharedPtr<const FLiveCoreShootingOffer>& Current, const TArray<int32>& Selected,
        ELiveCoreShootingChoice Intent = ELiveCoreShootingChoice::Fire,
        const TArray<FLiveCoreRifleTarget>& SelectedTargets = {})
    {
        if (!Current || Reviewed.IsValid() || !Current->AllowsSelection(Intent, Selected.Num(), SelectedTargets)) { return false; }
        for (int32 I = 0; I < Selected.Num(); ++I)
        {
            const int32 Index = Selected[I];
            if (!Current->Weapons.IsValidIndex(Index) || Selected.Find(Index) != I ||
                !Current->Weapons[Index].UnavailableReason.IsEmpty()) { return false; }
        }
        Reviewed = Current;
        Indices = Selected;
        Targets = SelectedTargets;
        Choice = Intent;
        return true;
    }

    bool BeginTargets(const TSharedPtr<const FLiveCoreShootingOffer>& Current,
        const TArray<FLiveCoreRifleTarget>& Selected)
    { return Begin(Current, {}, ELiveCoreShootingChoice::Fire, Selected); }

    void Cancel()
    {
        Reviewed.Reset();
        Indices.Reset();
        Targets.Reset();
        Choice = ELiveCoreShootingChoice::Fire;
    }

    bool Matches(const TSharedPtr<const FLiveCoreShootingOffer>& Current) const
    { return Current && Reviewed.Pin() == Current; }

    bool Holding() const { return Choice == ELiveCoreShootingChoice::HoldFire; }
    bool Includes(int32 Index) const
    {
        return Indices.Contains(Index) || Targets.ContainsByPredicate(
            [Index](const FLiveCoreRifleTarget& Row) { return Row.WeaponIndex == Index; });
    }
    bool IncludesTarget(int32 Index, const FString& TargetId) const
    {
        return Targets.ContainsByPredicate(
            [&](const FLiveCoreRifleTarget& Row) { return Row.Matches(Index, TargetId); });
    }

    bool Confirm(FLiveCoreSession& Session) const
    {
        const auto Current = Session.GetState().Shooting;
        return Matches(Current) && Session.SubmitShooting(*Current, Indices, Choice, Targets);
    }

private:
    TWeakPtr<const FLiveCoreShootingOffer> Reviewed;
    TArray<int32> Indices;
    TArray<FLiveCoreRifleTarget> Targets;
    ELiveCoreShootingChoice Choice = ELiveCoreShootingChoice::Fire;
};
