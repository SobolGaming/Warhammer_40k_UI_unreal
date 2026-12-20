#include "LiveCore/LiveCoreShootingReview.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"

namespace LiveCoreSnap494Integration
{
class FSoloScoutCheck final : public IAutomationLatentCommand
{
public:
    FSoloScoutCheck(FAutomationTestBase* InTest, FString InId)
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
                Selected.Reset();
                Requests.CaptureReceipt(Session->GetState());
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 155.0)
        { return Finish(TEXT("Solo Scout check timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (!Requests.CurrentNormal(State, Id, bA, bAfter) || State.WeaponGroups || State.OverwatchArmour ||
            State.ScoutAllocation || State.SaveRoll || State.HitRoll || State.WoundRoll ||
            (Previous && (!FLiveCoreSnap494TestAccess::SameGame(*Session, Previous->SquadGameId) ||
                State.Shooting == Previous || !StaleBlocked())) || Requests.Posts != (bAfter ? 1 : 0))
        { return Finish(TEXT("Expected a fresh Shooting view with 1 CP each and no usable prior review.")); }
        if (bAfter) { return Result(State, bA); }
        if (!Exact(State.RequestType, TEXT("submit_shooting_declaration")) || !State.Options.IsEmpty() ||
            State.ScoutAttackRoll || !Selected.IsEmpty())
        { return Finish(TEXT("Expected an unanswered declaration without a default selection.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Shooting)
            { return Finish(TEXT("B must wait without A's declaration controls.")); }
            RevisionB = State.ProjectionRevision;
            RequestB = State.RequestId;
            return Handoff(State, PlayerA, EStep::ReturnA);
        }

        int32 Available = INDEX_NONE;
        if (!Inventory(State, Available))
        { return Finish(TEXT("Expected five Normal rifles with only the Scout at (1, 40.8) available.")); }
        Previous = State.Shooting;
        Rifle = Available;
        if (!LocalChecks(State) || !ReviewRifle())
        { return Finish(TEXT("Expected explicit selection, separate Hold fire and one reviewed rifle without submission.")); }
        Stale = Review;
        if (Step == EStep::OpenA)
        {
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !StaleBlocked() || Requests.Posts)
            { return Finish(TEXT("Refresh retained the old review or sent a command.")); }
            return false;
        }
        if (Step == EStep::RefreshedA) { return Handoff(State, PlayerB, EStep::WaitB); }

        Step = EStep::ResultA;
        if (!Review.Confirm(*Session) || !State.bBusy || !ClearedOffer(State) || !StaleBlocked() ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff() || Requests.Posts != 1)
        { return Finish(TEXT("Expected one locked declaration with repeat confirmation blocked.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitB, ReturnA, ResultA, ResultB };

    bool Inventory(const FLiveCoreState& State, int32& Available) const
    {
        if (State.DecisionPresentation != Presentation::Shooting || !State.Shooting) { return false; }
        const auto& Offer = *State.Shooting;
        if (Offer.InPhaseSquad != ELiveCoreInPhaseSquad::Normal || Offer.bOverwatchSnap || Offer.bRangerRifle ||
            !Offer.UsesExplicitSelection() || !Exact(Offer.ShootingType(), TEXT("normal")) ||
            Offer.EligibleCount != 1 || Offer.EligibleIndex != INDEX_NONE || Offer.Weapons.Num() != 5 ||
            !Offer.AttackerModelId.IsEmpty() || !Offer.TargetModelId.IsEmpty() ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.SquadGameId) || Offer.Round != 1 ||
            !Exact(Offer.SessionId, Id) || !Exact(Offer.ViewerId, PlayerA) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || Offer.ProjectionVersion != State.ProjectionVersion ||
            Offer.SourceRequestId.IsEmpty() || Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() ||
            !Exact(Offer.UnitId, TEXT("army-alpha:scout-redeploy-unit")) ||
            !Exact(Offer.TargetUnitId, TEXT("army-beta:scout-redeploy-unit"))) { return false; }
        if (Previous && (Offer.Revision != Previous->Revision || !Exact(Offer.RequestId, Previous->RequestId) ||
            !Exact(Offer.SourceRequestId, Previous->SourceRequestId) || !Exact(Offer.SourceResultId, Previous->SourceResultId) ||
            !Exact(Offer.VisibilityKey, Previous->VisibilityKey) ||
            (Step == EStep::RefreshedA && Offer.ProjectionVersion <= Previous->ProjectionVersion))) { return false; }

        // Match the fixture by position and the rifle by Core's bearer ID, independent of row order.
        const FVector Positions[] = {{1, 40.8, 0}, {1, 42.6, 0}, {1, 44.4, 0}, {2.8, 42.6, 0}, {2.8, 44.4, 0}};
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
                {
                    return Exact(Old.WeaponId, Shot.WeaponId) && Exact(Old.AttackerModelId, Shot.AttackerModelId) &&
                        Exact(Old.UnavailableReason, Shot.UnavailableReason);
                }))) { return false; }
            Copies.Add(Shot.WeaponId);
            if (Position == Positions[0])
            {
                if (!Shot.UnavailableReason.IsEmpty()) { return false; }
                Available = Index;
            }
            else if (!Exact(Shot.UnavailableReason, TEXT("out_of_range"))) { return false; }
        }
        return Available != INDEX_NONE;
    }

    bool LocalChecks(const FLiveCoreState& State)
    {
        constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
        const auto Rejected = [this](const TArray<int32>& Indices,
            ELiveCoreShootingChoice Intent = ELiveCoreShootingChoice::Fire)
        {
            return !Review.Begin(Previous, Indices, Intent) && !Session->SubmitShooting(*Previous, Indices, Intent);
        };
        if (!LiveCoreProtocol::MakeShootingCommand(State, *Previous, TEXT("solo-implicit")).IsEmpty() ||
            Session->SubmitShooting(*Previous) || !Rejected({}) || !Rejected({Rifle, Rifle}) || !Rejected({Rifle}, Hold))
        { return false; }
        for (int32 Index = 0; Index < Previous->Weapons.Num(); ++Index)
        {
            if (Index != Rifle && (Previous->ToggleSelection(Selected, Index) || !Selected.IsEmpty() ||
                !Rejected({Index}) || !Rejected({Rifle, Index}))) { return false; }
        }
        if (!Previous->ToggleSelection(Selected, Rifle) || !OnlyRifle() ||
            !Previous->ToggleSelection(Selected, Rifle) || !Selected.IsEmpty() || !Rejected(Selected) ||
            !Review.Begin(Previous, {}, Hold) || !Review.Matches(Previous) || !Review.Holding() || Review.Includes(Rifle))
        { return false; }
        Review.Cancel();
        if (!ReviewCleared() || !Previous->ToggleSelection(Selected, Rifle) || !ReviewRifle()) { return false; }
        Review.Cancel();
        return ReviewCleared() && OnlyRifle() && State.Shooting == Previous && !State.bBusy &&
            State.Error.IsEmpty() && !State.AcceptedActionCount && Requests.Posts == 0;
    }

    bool OnlyRifle() const { return Selected.Num() == 1 && Selected[0] == Rifle; }

    bool ReviewRifle()
    {
        if (!OnlyRifle() || !Review.Begin(Previous, Selected) || !Review.Matches(Previous) || Review.Holding() ||
            Requests.Posts) { return false; }
        for (int32 Index = 0; Index < Previous->Weapons.Num(); ++Index)
        {
            if (Review.Includes(Index) != (Index == Rifle)) { return false; }
        }
        return true;
    }

    bool ReviewCleared() const
    {
        return !Review.Matches(Previous) && !Review.Holding() && !Review.Includes(Rifle) && !Review.Confirm(*Session);
    }

    bool StaleBlocked() const
    {
        return Selected.IsEmpty() && ReviewCleared() && !Stale.Confirm(*Session) &&
            !Session->SubmitShooting(*Previous, {Rifle}) &&
            !Session->SubmitShooting(*Previous, {}, ELiveCoreShootingChoice::HoldFire);
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Target, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Target) || !StaleBlocked() || State.bLastCommandHasOutcome ||
            State.AcceptedActionCount || Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff exposed the outgoing view or changed the submission count.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Result(const FLiveCoreState& State, bool bA)
    {
        // The two history checks bind Core's automatic target and group to the accepted pool.
        // The projection should already be at A's first hit, with no manual group choice.
        if (!Exact(State.RequestType, TEXT("use_stratagem")) || State.Shooting ||
            State.ProjectionRevision <= (bA ? Previous->Revision : RevisionB) ||
            Exact(State.RequestId, bA ? Previous->RequestId : RequestB))
        { return Finish(TEXT("Expected a new unanswered Command Re-roll request after the declaration.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.ScoutAttackRoll || !State.Options.IsEmpty())
            { return Finish(TEXT("B must wait without A's die or Command Re-roll controls.")); }
            Test->AddInfo(TEXT("A confirmed one Normal rifle once. Both players retain 1 CP. A's first hit is unanswered."));
            return Finish(nullptr);
        }
        if (State.ProjectionVersion <= Previous->ProjectionVersion || !State.ScoutAttackRoll ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2)
        { return Finish(TEXT("Expected two current options for A's first hit.")); }
        const auto& Hit = State.ScoutAttackRoll.GetValue();
        if (!Exact(Hit.GameId, Previous->SquadGameId) || !Exact(Hit.RequestId, State.RequestId) ||
            Hit.Revision != State.ProjectionRevision || !Exact(Hit.TargetId, Previous->UnitId) ||
            Hit.bWound || Hit.Attack != 1 || Hit.Die < 1 || Hit.Die > 6 || Hit.Cost != 1 ||
            Hit.DeclineId.IsEmpty() || Hit.RerollId.IsEmpty() || Exact(Hit.DeclineId, Hit.RerollId))
        { return Finish(TEXT("Expected the current first hit die for A's Scout squad.")); }
        const int32 Keep = State.Options.IndexOfByPredicate([&Hit](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Hit.DeclineId); });
        const int32 Pay = State.Options.IndexOfByPredicate([&Hit](const FLiveCoreOption& Option)
        { return Option.bAvailable && Exact(Option.Id, Hit.RerollId); });
        if (Keep == INDEX_NONE || Pay == INDEX_NONE || !Exact(State.FiniteOptionLabel(Keep), TEXT("Keep die")) ||
            !Exact(State.FiniteOptionLabel(Pay), TEXT("Command Re-roll (1 CP)")))
        { return Finish(TEXT("Expected free Keep die and Command Re-roll for 1 CP.")); }
        return Handoff(State, PlayerB, EStep::ResultB);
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
    TArray<int32> Selected;
    int32 Rifle = INDEX_NONE;
    int64 RevisionB = -1;
    FString RequestB;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSoloScout494RealTest,
    "Warhammer.LiveCore.Shooting.SoloScout494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreSoloScout494RealTest::RunTest(const FString&)
{
    FString Id;
    if (!LiveCoreSnap494Integration::ReadGame(*this, LiveCoreSnap494Integration::SoloScoutGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreSnap494Integration::FSoloScoutCheck(this, Id));
    return true;
}
#endif
