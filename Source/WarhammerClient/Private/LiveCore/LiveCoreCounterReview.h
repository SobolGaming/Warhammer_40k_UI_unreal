#pragma once

#include "LiveCore/LiveCoreSession.h"

// One offered target. Review holds no projection data across a handoff or refresh.
class FLiveCoreCounterReview
{
public:
    bool Begin(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !LiveCoreProtocol::CanReviewCounteroffensive(State)) { return false; }
        Reviewed = State.Counteroffensive;
        return true;
    }

    bool Matches(const FLiveCoreState& State) const
    {
        return Reviewed.Pin() == State.Counteroffensive && LiveCoreProtocol::CanReviewCounteroffensive(State);
    }

    void Cancel() { Reviewed.Reset(); }

    bool Confirm(FLiveCoreSession& Session)
    {
        const auto Offer = Reviewed.Pin();
        if (!Offer || !Matches(Session.GetState())) { return false; }
        Cancel();
        return Session.SubmitCounteroffensive(*Offer);
    }

private:
    TWeakPtr<const FLiveCoreCounterOffer> Reviewed;
};
