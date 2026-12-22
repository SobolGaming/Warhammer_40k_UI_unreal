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
        Mode = EReview::Default;
        return true;
    }

    bool BeginInsaneBravery(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !LiveCoreProtocol::ReviewableInsaneBravery(State)) { return false; }
        Reviewed = State.CurrentDecline();
        Mode = EReview::InsaneBravery;
        return true;
    }

    bool MatchesInsaneBravery(const FLiveCoreState& State) const
    {
        return Mode == EReview::InsaneBravery && Reviewed.Pin() == State.CurrentDecline() &&
            LiveCoreProtocol::ReviewableInsaneBravery(State);
    }

    bool BeginIntoTheFray(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !LiveCoreProtocol::ReviewableIntoTheFray(State)) { return false; }
        Reviewed = State.CurrentDecline();
        Mode = EReview::IntoTheFray;
        return true;
    }

    bool BeginRapidIngress(const FLiveCoreState& State)
    {
        if (Reviewed.IsValid() || !LiveCoreProtocol::ReviewableRapidIngress(State)) { return false; }
        Reviewed = State.CurrentDecline();
        Mode = EReview::RapidIngress;
        return true;
    }

    bool MatchesRapidIngress(const FLiveCoreState& State) const
    {
        return Mode == EReview::RapidIngress && Reviewed.Pin() == State.CurrentDecline() &&
            LiveCoreProtocol::ReviewableRapidIngress(State);
    }

    bool MatchesIntoTheFray(const FLiveCoreState& State) const
    {
        return Mode == EReview::IntoTheFray && Reviewed.Pin() == State.CurrentDecline() && LiveCoreProtocol::ReviewableIntoTheFray(State);
    }

    bool Matches(const FLiveCoreState& State) const
    {
        if (Mode == EReview::InsaneBravery) { return MatchesInsaneBravery(State); }
        if (Mode == EReview::IntoTheFray) { return MatchesIntoTheFray(State); }
        if (Mode == EReview::RapidIngress) { return MatchesRapidIngress(State); }
        return Reviewed.Pin() == State.CurrentDecline() && CanReview(State);
    }

    void Cancel() { Reviewed.Reset(); Mode = EReview::Default; }

    bool Confirm(FLiveCoreSession& Session)
    {
        const auto Offer = Reviewed.Pin();
        if (!Offer || !Matches(Session.GetState())) { return false; }
        const EReview Intent = Mode;
        Cancel();
        if (Intent == EReview::InsaneBravery) { return Session.SubmitInsaneBravery(*Session.GetState().InsaneBravery); }
        if (Intent == EReview::RapidIngress) { return Session.SubmitRapidIngress(*Session.GetState().RapidIngress); }
        if (Intent == EReview::IntoTheFray) { return Session.SubmitIntoTheFray(*Session.GetState().HeroicIntervention); }
        if (LiveCoreProtocol::CanReviewDecline(Session.GetState())) { return Session.SubmitStratagemDecline(*Offer, true); }
        return Session.SubmitStratagemUse(*Offer);
    }

private:
    static bool CanReview(const FLiveCoreState& State)
    {
        return LiveCoreProtocol::CanReviewDecline(State) || LiveCoreProtocol::ReviewableStratagem(State);
    }

    enum class EReview : uint8 { Default, IntoTheFray, RapidIngress, InsaneBravery };
    EReview Mode = EReview::Default;
    TWeakPtr<const FLiveCoreDeclineOffer> Reviewed;
};
