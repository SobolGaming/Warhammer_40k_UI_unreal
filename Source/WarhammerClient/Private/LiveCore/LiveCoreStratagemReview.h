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
        bIntoTheFray = false;
        return true;
    }

    bool BeginIntoTheFray(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !LiveCoreProtocol::ReviewableIntoTheFray(State)) { return false; }
        Reviewed = State.CurrentDecline();
        bIntoTheFray = true;
        return true;
    }

    bool MatchesIntoTheFray(const FLiveCoreState& State) const
    {
        return bIntoTheFray && Reviewed.Pin() == State.CurrentDecline() && LiveCoreProtocol::ReviewableIntoTheFray(State);
    }

    bool Matches(const FLiveCoreState& State) const
    {
        return bIntoTheFray ? MatchesIntoTheFray(State) : Reviewed.Pin() == State.CurrentDecline() && CanReview(State);
    }

    void Cancel() { Reviewed.Reset(); bIntoTheFray = false; }

    bool Confirm(FLiveCoreSession& Session)
    {
        const auto Offer = Reviewed.Pin();
        if (!Offer || !Matches(Session.GetState())) { return false; }
        const bool bPaidHeroic = bIntoTheFray;
        Cancel();
        if (bPaidHeroic) { return Session.SubmitIntoTheFray(*Session.GetState().HeroicIntervention); }
        if (LiveCoreProtocol::CanReviewDecline(Session.GetState())) { return Session.SubmitStratagemDecline(*Offer, true); }
        return Session.SubmitStratagemUse(*Offer);
    }

private:
    static bool CanReview(const FLiveCoreState& State)
    {
        return LiveCoreProtocol::CanReviewDecline(State) || LiveCoreProtocol::ReviewableStratagem(State);
    }

    bool bIntoTheFray = false;
    TWeakPtr<const FLiveCoreDeclineOffer> Reviewed;
};
