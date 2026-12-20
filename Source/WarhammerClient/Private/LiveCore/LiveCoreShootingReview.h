#pragma once

#include "LiveCore/LiveCoreSession.h"

// Panel-local snapshot. The session rechecks the exact immutable offer on submission.
class FLiveCoreShootingReview
{
public:
    bool Begin(const TSharedPtr<const FLiveCoreShootingOffer>& Current, const TArray<int32>& Selected,
        ELiveCoreShootingChoice Intent = ELiveCoreShootingChoice::Fire)
    {
        if (!Current || Reviewed.IsValid() || !Current->AllowsSelection(Intent, Selected.Num())) { return false; }
        for (int32 I = 0; I < Selected.Num(); ++I)
        {
            const int32 Index = Selected[I];
            if (!Current->Weapons.IsValidIndex(Index) || Selected.Find(Index) != I ||
                !Current->Weapons[Index].UnavailableReason.IsEmpty()) { return false; }
        }
        Reviewed = Current;
        Indices = Selected;
        Choice = Intent;
        return true;
    }

    void Cancel()
    {
        Reviewed.Reset();
        Indices.Reset();
        Choice = ELiveCoreShootingChoice::Fire;
    }

    bool Matches(const TSharedPtr<const FLiveCoreShootingOffer>& Current) const
    { return Current && Reviewed.Pin() == Current; }

    bool Holding() const { return Choice == ELiveCoreShootingChoice::HoldFire; }
    bool Includes(int32 Index) const { return Indices.Contains(Index); }

    bool Confirm(FLiveCoreSession& Session) const
    {
        const auto Current = Session.GetState().Shooting;
        return Matches(Current) && Session.SubmitShooting(*Current, Indices, Choice);
    }

private:
    TWeakPtr<const FLiveCoreShootingOffer> Reviewed;
    TArray<int32> Indices;
    ELiveCoreShootingChoice Choice = ELiveCoreShootingChoice::Fire;
};
