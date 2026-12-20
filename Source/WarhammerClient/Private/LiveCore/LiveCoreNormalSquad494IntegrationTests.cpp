#include "LiveCore/LiveCoreShootingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

namespace LiveCoreSnap494Integration
{
class FNormalSquadCheck final : public IAutomationLatentCommand
{
public:
    FNormalSquadCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]()
            {
                Review.Cancel();
                Requests.CaptureReceipt(Session->GetState());
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Normal squad check timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Current(State, bA, bAfter))
        { return Finish(TEXT("Expected the current Shooting view with both Scout squads and 1 CP each.")); }
        if (bAfter) { return Result(State, bA); }

        if (!Exact(State.RequestType, TEXT("submit_shooting_declaration")) || !State.Options.IsEmpty() ||
            State.WeaponGroups || (Previous && (State.Shooting == Previous || !StaleBlocked() || Requests.Posts)))
        { return Finish(TEXT("Expected only the fresh declaration. Earlier reviews and offers must be unusable.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Shooting)
            { return Finish(TEXT("B must wait without A's shooting controls.")); }
            RevisionB = State.ProjectionRevision;
            RequestB = State.RequestId;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        TArray<int32> Selected;
        int32 Unavailable = INDEX_NONE;
        if (!Inventory(State, Selected, Unavailable))
        { return Finish(TEXT("Expected A's five distinct Normal rifles, with only (1, 42.6) out of range.")); }
        const auto Offer = State.Shooting;
        if (Previous && (Offer->Revision != Previous->Revision || !Exact(Offer->RequestId, Previous->RequestId) ||
            !Exact(Offer->SourceRequestId, Previous->SourceRequestId) || !Exact(Offer->SourceResultId, Previous->SourceResultId) ||
            !Exact(Offer->VisibilityKey, Previous->VisibilityKey) ||
            (Step == EStep::RefreshedA && Offer->ProjectionVersion <= Previous->ProjectionVersion)))
        { return Finish(TEXT("A's declaration changed before confirmation or refresh did not deliver a new view.")); }
        Previous = Offer;
        Pair = MoveTemp(Selected);
        if (Step == EStep::OpenA && !LocalChecks(State, Unavailable))
        { return Finish(TEXT("Invalid, cleared or cancelled selections must leave A's offer untouched.")); }
        if (!Review.Begin(Offer, Pair) || !Review.Matches(Offer) || Review.Holding() || Requests.Posts)
        { return Finish(TEXT("Expected a local review of two selected rifles.")); }
        for (int32 Index = 0; Index < Offer->Weapons.Num(); ++Index)
        {
            if (Review.Includes(Index) != Pair.Contains(Index))
            { return Finish(TEXT("Review did not match the selected physical copies.")); }
        }
        Stale = Review;
        if (Step == EStep::OpenA)
        {
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !ReviewCleared() || Requests.Posts)
            { return Finish(TEXT("Refresh retained a shooting review or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshedA) { return Handoff(State, PlayerB, EStep::WaitB); }

        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !StaleBlocked() ||
            Session->CanBeginPlayerHandoff() || Session->CanRefresh() || Requests.Posts != 1)
        { return Finish(TEXT("Expected one locked Normal declaration with duplicate confirmation blocked.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, ResultA, ResultB };

    bool Current(const FLiveCoreState& State, bool bA, bool bAfter) const
    {
        const auto& Points = State.PublicPoints;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 200 || !Exact(State.SessionId, Id) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || !Exact(State.Phase, TEXT("battle / shooting")) ||
            State.RequestId.IsEmpty() || State.Models.Num() != 10 || State.UnplacedModelCount != 4 ||
            State.Deployment || State.Overwatch || State.Counteroffensive || State.Melee || State.AttackDice || State.AttackCount ||
            !Points || !Exact(Points->ViewerPlayerId, State.ViewerPlayerId) || !Exact(Points->SessionId, Id) ||
            Points->Revision != State.ProjectionRevision || Points->ProjectionVersion != State.ProjectionVersion ||
            Points->CommandA != 1 || Points->CommandB != 1 || Points->VictoryA != 0 || Points->VictoryB != 0 ||
            Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return false; }
        if (bAfter && bA)
        {
            return Requests.ReceiptStatus == 200 && Requests.ReceiptRevision == State.ProjectionRevision &&
                State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
                State.AcceptedActionCount == 1;
        }
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    bool Inventory(const FLiveCoreState& State, TArray<int32>& Selected, int32& Unavailable) const
    {
        if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting) { return false; }
        const auto& Offer = *State.Shooting;
        if (!Offer.bNormalSquad || Offer.bOverwatchSnap || Offer.bRangerRifle || !Exact(Offer.ShootingType(), TEXT("normal")) ||
            Offer.Round != 1 || Offer.EligibleCount != 4 || Offer.EligibleLimit() != 4 ||
            Offer.EligibleIndex != INDEX_NONE || Offer.Weapons.Num() != 5 || !Exact(Offer.SessionId, Id) ||
            !Exact(Offer.ViewerId, PlayerA) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || Offer.ProjectionVersion != State.ProjectionVersion ||
            Offer.SourceRequestId.IsEmpty() || Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() ||
            !Exact(Offer.UnitId, TEXT("army-alpha:scout-redeploy-unit")) ||
            !Exact(Offer.TargetUnitId, TEXT("army-beta:scout-redeploy-unit"))) { return false; }

        // The fixture positions identify the physical copies. Use Core's eligibility on each row.
        const FVector Positions[] = {{1, 39, 0}, {1, 40.8, 0}, {2.8, 39, 0}, {2.8, 40.8, 0}, {1, 42.6, 0}};
        TSet<FString> Copies;
        for (const FVector& Position : Positions)
        {
            const auto* Model = State.Models.FindByPredicate([&](const FLiveCoreModel& Row)
            {
                return Exact(Row.OwnerPlayerId, PlayerA) && Exact(Row.PlacedUnitId, Offer.UnitId) &&
                    Row.PositionInches.Equals(Position, 1.e-6);
            });
            if (!Model || Model->Id.IsEmpty()) { return false; }
            const int32 Index = Offer.Weapons.IndexOfByPredicate([Model](const FLiveCoreShot& Row)
            { return Exact(Row.AttackerModelId, Model->Id); });
            if (Index == INDEX_NONE) { return false; }
            const auto& Shot = Offer.Weapons[Index];
            if (Shot.WeaponId.IsEmpty() || Copies.Contains(Shot.WeaponId) ||
                !Exact(Shot.WargearId, TEXT("core-bolt-rifle")) || !Exact(Shot.ProfileId, TEXT("core-bolt-rifle:standard")) ||
                (Previous && !Previous->Weapons.ContainsByPredicate([&Shot](const FLiveCoreShot& Old)
                { return Exact(Old.WeaponId, Shot.WeaponId) && Exact(Old.AttackerModelId, Shot.AttackerModelId); })))
            { return false; }
            Copies.Add(Shot.WeaponId);
            if (Position == Positions[4])
            {
                if (!Exact(Shot.UnavailableReason, TEXT("out_of_range"))) { return false; }
                Unavailable = Index;
            }
            else if (!Shot.UnavailableReason.IsEmpty()) { return false; }
            // Select (1, 40.8) then (1, 39). The history check compares Core's original order.
            if (Position == Positions[0] || Position == Positions[1]) { Selected.Insert(Index, 0); }
        }
        return Selected.Num() == 2 && Unavailable != INDEX_NONE;
    }

    bool LocalChecks(const FLiveCoreState& State, int32 Unavailable)
    {
        const auto Rejected = [this](const TArray<int32>& Indices,
            ELiveCoreShootingChoice Intent = ELiveCoreShootingChoice::Fire)
        {
            return !Review.Begin(Previous, Indices, Intent) && !Session->SubmitShooting(*Previous, Indices, Intent);
        };
        if (Session->SubmitShooting(*Previous) || !Rejected({}) || !Rejected({Unavailable}) ||
            !Rejected({Pair[0], Unavailable}) || !Rejected({Pair[0], Pair[0]}) ||
            !Rejected(Pair, ELiveCoreShootingChoice::HoldFire) ||
            !Review.Begin(Previous, {Pair[0]}) || !Review.Includes(Pair[0]) || Review.Includes(Pair[1]))
        { return false; }
        Review.Cancel();
        if (!ReviewCleared() || !Review.Begin(Previous, {}, ELiveCoreShootingChoice::HoldFire) ||
            !Review.Matches(Previous) || !Review.Holding() || Review.Includes(Pair[0]) || Review.Includes(Pair[1]))
        { return false; }
        Review.Cancel();
        return ReviewCleared() && State.Shooting == Previous && !State.bBusy && State.Error.IsEmpty() &&
            !State.AcceptedActionCount && Requests.Posts == 0;
    }

    bool ReviewCleared() const
    {
        return !Review.Matches(Previous) && !Review.Holding() && !Review.Includes(Pair[0]) &&
            !Review.Includes(Pair[1]) && !Review.Confirm(*Session);
    }

    bool StaleBlocked() const
    {
        return ReviewCleared() && !Stale.Confirm(*Session) && !Session->SubmitShooting(*Previous, Pair) &&
            !Session->SubmitShooting(*Previous, {}, ELiveCoreShootingChoice::HoldFire);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !StaleBlocked() ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff exposed the outgoing view or allowed a stale declaration.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        // Compare revisions and request identities only within each viewer's own history.
        if (!Exact(State.RequestType, TEXT("select_attack_weapon_group")) || State.Shooting ||
            State.ProjectionRevision <= (bA ? Previous->Revision : RevisionB) ||
            Exact(State.RequestId, bA ? Previous->RequestId : RequestB) || !StaleBlocked() || Requests.Posts != 1)
        { return Finish(TEXT("Expected a new unanswered weapon group request after the single declaration.")); }
        if (bA)
        {
            if (State.ProjectionVersion <= Previous->ProjectionVersion ||
                State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
                Exact(State.Options[0].Id, State.Options[1].Id) ||
                State.Options.ContainsByPredicate([](const FLiveCoreOption& Option)
                { return !Option.bAvailable || Option.Id.IsEmpty() || Option.Label.IsEmpty(); }))
            { return Finish(TEXT("Expected two distinct unselected weapon groups for A.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (State.DecisionPresentation != Presentation::OtherActor || State.WeaponGroups || !State.Options.IsEmpty())
        { return Finish(TEXT("B must wait for A's weapon group choice.")); }
        Test->AddInfo(TEXT("A confirmed two Normal Scout rifles once. Both players retain 1 CP and A's group choice is unanswered."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    FLiveCoreShootingReview Review, Stale;
    TSharedPtr<const FLiveCoreShootingOffer> Previous;
    TArray<int32> Pair;
    int64 RevisionB = -1;
    FString RequestB;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalSquad494RealTest,
    "Warhammer.LiveCore.Shooting.NormalSquad494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreNormalSquad494RealTest::RunTest(const FString& Parameters)
{
    FString Id;
    if (!LiveCoreSnap494Integration::ReadGame(*this, LiveCoreSnap494Integration::SquadGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FNormalSquadCheck(this, Id));
    return true;
}
#endif
