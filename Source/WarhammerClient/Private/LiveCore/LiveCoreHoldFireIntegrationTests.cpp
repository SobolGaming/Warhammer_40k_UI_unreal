#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreHoldFireIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

// prepare_p5_empty_shoot.py checks both histories for an empty declaration,
// no weapon expenditure or attacks, and the transition to B's Movement.
class FHoldFireSessionCheck final : public IAutomationLatentCommand
{
public:
    FHoldFireSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Hold fire timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (State.bUnknown || State.bCanReconcile) { return Finish(TEXT("Hold fire has an unresolved outcome.")); }
        if (!State.RecordedCommandError.IsEmpty()) { return Finish(TEXT("Core rejected the declaration.")); }
        const bool bViewerB = Step == EStep::WaitingB || Step == EStep::MovementB;
        if (!Warhammer::LiveCore::CanInspect(State) || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !Exact(State.SessionId, Id) || State.RequestId.IsEmpty() ||
            !Exact(State.ViewerPlayerId, bViewerB ? TEXT("player-b") : TEXT("player-a")))
        { return Finish(TEXT("Expected the current player's validated projection and pending decision.")); }
        const auto* A = Vehicle(State, TEXT("player-a"), TEXT("vehicles-a:khorne-lord-of-skulls"), 6.6, 0.0);
        const auto* B = Vehicle(State, TEXT("player-b"), TEXT("vehicles-b:khorne-lord-of-skulls"), 40.0, 180.0);
        if (State.Models.Num() != 2 || State.UnplacedModelCount || !A || !B || Exact(A->Id, B->Id))
        { return Finish(TEXT("Expected both undamaged vehicles at their original poses.")); }
        if (State.Deployment || State.Overwatch || State.Melee || State.WeaponGroups || State.AttackCount ||
            State.AttackDice || State.AttackOutcome)
        { return Finish(TEXT("Unexpected movement, attack or weapon group controls.")); }
        if (Step != EStep::MovementA && !NoOutcome(State))
        { return Finish(TEXT("Unexpected command outcome in a fresh player view.")); }
        if (Step == EStep::MovementA || Step == EStep::MovementB) { return CheckMovement(State, *B); }

        if (!Exact(State.Phase, TEXT("battle / shooting")) ||
            !Exact(State.RequestType, TEXT("submit_shooting_declaration")) || !State.Options.IsEmpty())
        { return Finish(TEXT("Expected the prepared shooting declaration.")); }
        if (Step == EStep::WaitingB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.Shooting || Hold(*Refreshed))
            { return Finish(TEXT("B received or could submit A's declaration.")); }
            RequestB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(TEXT("player-a"), EStep::ReturnedA);
        }

        const auto Current = State.Shooting;
        if (!Current || !CheckOffer(State, *Current, *A, *B))
        { return Finish(TEXT("Expected A's current Ichor cannon and Skullhurler offer against B.")); }
        if (Step == EStep::OpenA)
        {
            if (Session->SubmitShooting(*Current, TArray<int32>{}))
            { return Finish(TEXT("An ordinary empty weapon selection dispatched without Hold fire.")); }
            if (Session->SubmitShooting(*Current, TArray<int32>{0}, ELiveCoreShootingChoice::HoldFire))
            { return Finish(TEXT("Hold fire dispatched with a selected weapon.")); }
            if (State.bBusy || State.Shooting != Current || !State.Error.IsEmpty() || !NoOutcome(State))
            { return Finish(TEXT("An invalid declaration disturbed the current offer.")); }
            Original = Current;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
            { return Finish(TEXT("Refresh retained declaration or handoff controls.")); }
            return false;
        }
        if (Current->Revision != Original->Revision || !Exact(Current->RequestId, Original->RequestId) ||
            !Exact(Current->SourceRequestId, Original->SourceRequestId) ||
            !Exact(Current->SourceResultId, Original->SourceResultId) || !Exact(Current->VisibilityKey, Original->VisibilityKey))
        { return Finish(TEXT("A's pending declaration changed before confirmation.")); }
        if (Step == EStep::RefreshedA)
        {
            if (Current == Original || Current->ProjectionVersion <= Original->ProjectionVersion || Hold(*Original))
            { return Finish(TEXT("Refresh did not invalidate the old Hold fire confirmation.")); }
            Refreshed = Current;
            return Handoff(TEXT("player-b"), EStep::WaitingB);
        }

        // Delivery numbers can repeat after handoff. Only the returned offer may submit.
        if (Current == Original || Current == Refreshed || Hold(*Original) || Hold(*Refreshed))
        { return Finish(TEXT("A pre-handoff Hold fire confirmation remained usable on return.")); }
        Session->OnChanged.BindLambda([this]()
        {
            // The projection GET will replace the POST status.
            const auto& Snapshot = Session->GetState();
            if (ReceiptStatus < 0 && Snapshot.bBusy && Snapshot.bLastCommandHasOutcome)
            { ReceiptStatus = Snapshot.LastHttpStatus; }
        });
        Step = EStep::MovementA;
        if (!Hold(*Current) || !State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Could not dispatch Hold fire once and clear the declaration controls.")); }
        if (Hold(*Current)) { return Finish(TEXT("A second Hold fire confirmation dispatched while busy.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshedA, WaitingB, ReturnedA, MovementA, MovementB };

    static bool Exact(const FString& Left, const FString& Right) { return Left.Equals(Right, ESearchCase::CaseSensitive); }

    bool Hold(const FLiveCoreShootingOffer& Offer)
    {
        return Session->SubmitShooting(Offer, TArray<int32>{}, ELiveCoreShootingChoice::HoldFire);
    }

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, const TCHAR* Owner, const TCHAR* Unit,
        double X, double Facing)
    {
        return State.Models.FindByPredicate([=](const FLiveCoreModel& Model)
        {
            return Exact(Model.OwnerPlayerId, Owner) && Exact(Model.PlacedUnitId, Unit) && !Model.Id.IsEmpty() &&
                Model.Rectangle && Model.PositionInches.Equals(FVector(X, 57.4, 0.0), 1.e-9) && Model.FacingDegrees == Facing &&
                Model.Wounds && Model.Wounds->Starting == 24 && Model.Wounds->Remaining == 24;
        });
    }

    static bool CheckOffer(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer,
        const FLiveCoreModel& A, const FLiveCoreModel& B)
    {
        if (State.DecisionPresentation != Presentation::Shooting || !Exact(Offer.SessionId, State.SessionId) ||
            !Exact(Offer.ViewerId, State.ViewerPlayerId) || !Exact(Offer.RequestId, State.RequestId) ||
            Offer.Revision != State.ProjectionRevision || Offer.ProjectionVersion != State.ProjectionVersion ||
            Offer.Round != 1 || !Exact(Offer.UnitId, A.PlacedUnitId) || !Exact(Offer.AttackerModelId, A.Id) ||
            !Exact(Offer.TargetUnitId, B.PlacedUnitId) || !Exact(Offer.TargetModelId, B.Id) ||
            Offer.SourceRequestId.IsEmpty() || Offer.SourceResultId.IsEmpty() || Offer.VisibilityKey.IsEmpty() ||
            Offer.EligibleCount != 2 || Offer.EligibleIndex != INDEX_NONE || Offer.Weapons.Num() != 2 ||
            Exact(Offer.Weapons[0].WeaponId, Offer.Weapons[1].WeaponId))
        { return false; }
        const auto Eligible = [&Offer](const TCHAR* Profile)
        {
            return Offer.Weapons.ContainsByPredicate([Profile](const FLiveCoreShot& Weapon)
            {
                return Exact(Weapon.ProfileId, Profile) && !Weapon.WeaponId.IsEmpty() && Weapon.UnavailableReason.IsEmpty();
            });
        };
        return Eligible(TEXT("000002642:ichor-cannon:standard")) && Eligible(TEXT("000002642:skullhurler:standard"));
    }

    bool CheckMovement(const FLiveCoreState& State, const FLiveCoreModel& B)
    {
        if (State.Shooting || !Exact(State.Phase, TEXT("battle / movement")) ||
            !Exact(State.RequestType, TEXT("select_movement_unit")))
        { return Finish(TEXT("Expected B's Movement choice after holding fire.")); }
        // Compare each request and visible-event count only with that player's earlier view.
        if (Step == EStep::MovementA)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one accepted and committed HTTP 200 declaration.")); }
            if (State.ProjectionRevision <= Original->Revision || Exact(State.RequestId, Original->RequestId) ||
                State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected A to wait without controls for B's new Movement decision.")); }
            return Handoff(TEXT("player-b"), EStep::MovementB);
        }
        if (State.ProjectionRevision <= RevisionB || Exact(State.RequestId, RequestB) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bAvailable || State.Options[0].Label.IsEmpty() || !Exact(State.Options[0].Id, B.PlacedUnitId))
        { return Finish(TEXT("Expected B's sole vehicle as the available Movement choice.")); }
        return Finish(nullptr);
    }

    static bool NoOutcome(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0;
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Shooting && State.Options.IsEmpty() &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && !State.PublicPoints;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start private handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!Curtain.bHandoffPending || !Exact(Curtain.HandoffTargetPlayerId, Target) || !Cleared(Curtain) ||
            !NoOutcome(Curtain) || !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.SessionId.IsEmpty() ||
            !Curtain.Models.IsEmpty() || !Curtain.PublicArmyRosters.IsEmpty() || !Curtain.MissionSummary.IsEmpty())
        { return Finish(TEXT("Expected a cleared handoff screen for the next player.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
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
    EStep Step = EStep::OpenA;
    TSharedPtr<const FLiveCoreShootingOffer> Original;
    TSharedPtr<const FLiveCoreShootingOffer> Refreshed;
    FString RequestB;
    int64 RevisionB = -1;
    int32 ReceiptStatus = -1;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHoldFireRealTest,
    "Warhammer.LiveCore.Shooting.HoldFireSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreHoldFireRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5EMPTY_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5decl-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Hold fire game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreHoldFireIntegration::FHoldFireSessionCheck(this, Id));
    return true;
}
#endif
