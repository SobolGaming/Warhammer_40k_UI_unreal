#pragma once

#include "LiveCore/LiveCoreSession.h"

// A review belongs to one delivered offer, even if a new delivery repeats its IDs.
class FLiveCoreStratagemReview
{
public:
    bool Begin(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !CanReview(State)) { return false; }
        Reviewed = State.CurrentDecline();
        return true;
    }

    bool Matches(const FLiveCoreState& State) const
    {
        return Reviewed.Pin() == State.CurrentDecline() && CanReview(State);
    }

    void Cancel() { Reviewed.Reset(); }

    bool Confirm(FLiveCoreSession& Session)
    {
        const auto Offer = Reviewed.Pin();
        if (!Offer || !Matches(Session.GetState())) { return false; }
        Cancel();
        if (Session.GetState().HeroicIntervention) { return Session.SubmitStratagemDecline(*Offer, true); }
        return Session.SubmitStratagemUse(*Offer);
    }

private:
    static bool CanReview(const FLiveCoreState& State)
    {
        return LiveCoreProtocol::CanDeclineHeroic(State) || LiveCoreProtocol::ReviewableStratagem(State);
    }

    TWeakPtr<const FLiveCoreDeclineOffer> Reviewed;
};
