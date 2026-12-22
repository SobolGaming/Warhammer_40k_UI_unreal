#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Preparation already paid for Into the Fray. This client selects Khârn once and stops after Core rolls.
class FHeroicSingle494Check final : public IAutomationLatentCommand
{
public:
    FHeroicSingle494Check(FAutomationTestBase* InTest, FString InEndpoint, FString InId)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(Endpoint, Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Heroic charge timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0))
        { return Finish(TEXT("Only A's charging-unit selection may send a command.")); }
        if (State.bBusy) { return false; }
        if (Requests.HistoryReads != (bAfter ? 1 : 0) || Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0) ||
            !Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            State.HeroicIntervention || State.CurrentDecline() || State.ChargeRoll || State.ChargeOutcome ||
            State.ChargeTarget || State.Deployment || State.Impact || State.FightStart || State.Melee || State.Shooting)
        { return Finish(TEXT("Expected a current player view with no stratagem, re-roll or movement proposal.")); }

        if (Step == EStep::ResultA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= SubmittedVersion || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one accepted and committed HTTP 200 selection in A's view.")); }
            if (!CheckRoll(State))
            { return Finish(TEXT("Expected Khârn's automatic 2D6 Charge roll and the Into the Fray limit.")); }
            bMiss = !State.HeroicChargeRoll->bMoveAvailable;
        }
        else if (!NoReceipt(State) || State.HeroicChargeRoll)
        { return Finish(TEXT("A receipt or roll appeared before selection or crossed a handoff.")); }

        // B owns the interrupted turn. A acts in either branch, including the next round after a miss.
        const TCHAR* Header = bMiss
            ? (bA ? TEXT("PLAYER A   /   R2   /   TURN A   /   ACT A") : TEXT("PLAYER B   /   R2   /   TURN A   /   ACT A"))
            : (bA ? TEXT("PLAYER A   /   R1   /   TURN B   /   ACT A") : TEXT("PLAYER B   /   R1   /   TURN B   /   ACT A"));
        const TCHAR* Request = !bAfter ? TEXT("select_charging_unit") :
            bMiss ? TEXT("select_faction_rule_battle_round_option") : TEXT("select_charge_targets");
        if (!Exact(State.PlayerHeader(), Header) || !Exact(State.RequestType, Request) ||
            !Exact(State.Phase, bMiss ? TEXT("battle / command") : TEXT("battle / charge")))
        { return Finish(TEXT("Expected A's interrupted Charge or A's round-two Blessings after a miss.")); }
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 0 || State.PublicPoints->CommandB != 2 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != (bMiss ? 4 : 0))
        { return Finish(TEXT("Expected A at 0 CP, B at 2 CP and only B's 4 VP for Outmaneuver on a miss.")); }

        // Request aliases, board identities and revision counters are compared within each viewer only.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Models, State.Objectives}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("Only the single selection should change this viewer's request and revision.")); }
        if (!CheckBoard(State, Before))
        { return Finish(TEXT("Expected the three original models, wounds, positions, facings and objectives.")); }
        const int32 ReadsBeforeFocus = Requests.RequestsSeen;
        if (!CheckFocus(State, bA && !bAfter) || Requests.RequestsSeen != ReadsBeforeFocus || State.bBusy)
        { return Finish(TEXT("Expected the same three owner cues and only A's issued Khârn choice to focus a model.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                State.HeroicCharge || State.CurrentHeroicCharge() || State.Blessings || !State.FiniteOptionLabel(0).IsEmpty())
            { return Finish(TEXT("B should wait without A's options, roll or Blessings.")); }
            if (Step == EStep::WaitB) { return Handoff(State, PlayerA, EStep::ReturnA); }
            Test->AddInfo(bMiss
                ? TEXT("A selected Khârn once. Core reported no move. B gained 4 VP. A's round-two Blessings remain unanswered.")
                : TEXT("A selected Khârn once. B waits for A's unanswered Charge target choice. Neither player scored."));
            return Finish(nullptr);
        }
        if (bAfter)
        {
            if (State.HeroicCharge || State.CurrentHeroicCharge() || State.DecisionPresentation != Presentation::FiniteOptions ||
                State.Options.ContainsByPredicate([](const FLiveCoreOption& Item)
                { return Item.bRequiresHeroicCharge || Item.OfferedUnit.IsSet(); }) ||
                !(bMiss ? CheckBlessings(State) : CheckTargets(State)))
            { return Finish(TEXT("Expected only A's first new offer, with the charging-unit controls retired.")); }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        return SelectOnA(State);
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshedA, ResultA, ResultB };
    static constexpr TCHAR Hero[] = TEXT("vehicles-a:kharn-the-betrayer");
    static constexpr TCHAR Enemy[] = TEXT("vehicles-b:khorne-lord-of-skulls");

    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
        TArray<FLiveCoreObjective> Objectives;
    };

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before)
    {
        if (State.Models.Num() != 3 || State.UnplacedModelCount || Before.Objectives.IsEmpty() ||
            State.Objectives.Num() != Before.Objectives.Num()) { return false; }
        for (const auto& Old : Before.Objectives)
        {
            if (!State.Objectives.ContainsByPredicate([&](const FLiveCoreObjective& Current)
            {
                return Exact(Current.Id, Old.Id) && Exact(Current.Role, Old.Role) &&
                    Current.PositionInches == Old.PositionInches && Current.RadiusInches == Old.RadiusInches;
            })) { return false; }
        }
        const auto HasModel = [&](const TCHAR* Owner, const TCHAR* Unit, const FVector& Position,
            double Facing, int32 Wounds, bool bVehicle)
        {
            const auto* Old = Before.Models.FindByPredicate([&](const FLiveCoreModel& Item)
            { return Exact(Item.PlacedUnitId, Unit); });
            return Old && !Old->Id.IsEmpty() && State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.Id, Old->Id) && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                    Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing && Item.Wounds &&
                    Item.Wounds->Starting == Wounds && Item.Wounds->Remaining == Wounds && !Item.Ellipse &&
                    Item.Rectangle.IsSet() == bVehicle && Item.Rectangle == Old->Rectangle && Item.RadiusInches == Old->RadiusInches;
            });
        };
        return HasModel(PlayerA, Hero, FVector(21.1, 54, 0), 0, 5, false) &&
            HasModel(PlayerA, TEXT("vehicles-a:khorne-lord-of-skulls"), FVector(18.25, 57.46, 0), 0, 24, true) &&
            HasModel(PlayerB, Enemy, FVector(29.5, 57.46, 0), 180, 24, true);
    }

    static bool CheckFocus(const FLiveCoreState& State, bool bOffered)
    {
        using namespace Warhammer::LiveCore;
        const auto Rows = PlacedUnitRows(State);
        if (Rows.Num() != 3) { return false; }
        for (const auto& Row : Rows)
        {
            const int32 Index = InspectPlacedUnit(State, Row, INDEX_NONE);
            const bool bHero = bOffered && Exact(Row.UnitId, Hero);
            const bool bEnemy = Exact(Row.UnitId, Enemy);
            const auto Cue = ModelOwnerCue(State, Index);
            if (Cue.StripeCount != (bEnemy ? 2 : 1) || Cue.Colour != (bEnemy ? PlayerBColour : PlayerAColour) ||
                !ModelSummary(State, Index).Contains(bEnemy ? PlayerB : PlayerA, ESearchCase::CaseSensitive)) { return false; }
            if (!State.Models.IsValidIndex(Index) || Row.Members.Num() != 1 || Row.Members[0] != Index ||
                FocusForModel(State, Index) != (bHero ? 0 : INDEX_NONE)) { return false; }
            if (bHero)
            {
                const auto Members = FocusMembers(State, 0);
                if (Members.Num() != 1 || Members[0] != Index || State.Options.Num() != 1) { return false; }
                const auto& Unit = State.Options[0].OfferedUnit;
                if (!Unit || Unit->Location != ELiveCoreUnitLocation::Battlefield || Unit->ModelIds.Num() != 1 ||
                    !Exact(Unit->ModelIds[0], State.Models[Index].Id)) { return false; }
            }
        }
        return bOffered || FocusMembers(State, 0).IsEmpty();
    }

    bool SelectOnA(const FLiveCoreState& State)
    {
        const auto Offer = State.HeroicCharge;
        if (!Offer || State.CurrentHeroicCharge() != Offer.Get() || State.Blessings ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !State.Options[0].bRequiresHeroicCharge || !State.Options[0].bAvailable || !Exact(State.Options[0].Id, Hero) ||
            !Exact(State.Options[0].Label, TEXT("Khârn The Betrayer")) || State.FiniteOptionLabel(0).TrimStartAndEnd().IsEmpty() ||
            !Exact(Offer->UnitId, Hero) || !Exact(Offer->TargetId, Enemy) || !Exact(Offer->ViewerId, PlayerA) ||
            !Exact(Offer->RequestId, State.RequestId) || !Exact(Offer->SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || Offer->RequestDigest.IsEmpty() ||
            !State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            { return Exact(Model.PlacedUnitId, Hero) && Exact(Model.Id, Offer->ModelId); }) ||
            !State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
            { return Exact(Model.PlacedUnitId, Enemy) && Exact(Model.Id, Offer->TargetModelId); }) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            (Step != EStep::OpenA && (!HeldOffer || HeldOffer == Offer || !Exact(HeldOffer->RequestDigest, Offer->RequestDigest))))
        { return Finish(TEXT("Expected a fresh, single option for Khârn facing B's Lord of Skulls.")); }

        // Holding the earlier offer distinguishes deliveries even if handoff reused a version.
        HeldOffer = Offer;
        if (Step == EStep::OpenA) { return Handoff(State, PlayerB, EStep::WaitB); }
        if (Step == EStep::ReturnA)
        {
            BeforeRefresh = State.ProjectionVersion;
            Step = EStep::RefreshedA;
            Session->Refresh();
            if (!State.bBusy || !Cleared(State) || !NoReceipt(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained A's charge or submitted a command.")); }
            return false;
        }
        if (Step != EStep::RefreshedA || State.ProjectionVersion <= BeforeRefresh)
        { return Finish(TEXT("Expected a new delivery of the unanswered charging-unit choice.")); }

        const FString Issued = State.Options[0].Id;
        SubmittedVersion = State.ProjectionVersion;
        Requests.Observe(*Session, Id, true, BeforeA.Revision);
        Step = EStep::ResultA;
        if (!Session->SubmitHeroicCharge(*Offer) || !State.bBusy || !Cleared(State) || Requests.Posts != 1 ||
            Requests.bUnexpected || Session->CanRefresh() || Session->CanBeginPlayerHandoff() ||
            !FLiveCoreSnap494TestAccess::PendingHeroicCharge(*Session, Id, BeforeA.Revision, BeforeA.Request, Issued))
        { return Finish(TEXT("Expected one locked finite command with the issued unit, request and revision.")); }
        return false;
    }

    static bool CheckRoll(const FLiveCoreState& State)
    {
        // Only this fixture has no modifiers and one enemy at 3.96 inches. Core supplies the outcome.
        const auto& Roll = State.HeroicChargeRoll;
        return Roll && Exact(Roll->UnitId, Hero) && Roll->First >= 1 && Roll->First <= 6 &&
            Roll->Second >= 1 && Roll->Second <= 6 && Roll->Value == FMath::Min(Roll->First + Roll->Second, 6) &&
            Roll->bMoveAvailable == (Roll->Value >= 4);
    }

    static bool CheckTargets(const FLiveCoreState& State)
    {
        if (State.Blessings || State.Options.Num() != 2) { return false; }
        const auto& Target = State.Options[0];
        const auto& Decline = State.Options[1];
        return Target.bAvailable && Exact(Target.Id, TEXT("charge-targets:0000")) && Exact(Target.Label, Enemy) &&
            Decline.bAvailable && Exact(Decline.Id, TEXT("decline_charge_targets")) &&
            Exact(Decline.Label, TEXT("Do not make a Charge move")) &&
            !State.FiniteOptionLabel(0).IsEmpty() && !State.FiniteOptionLabel(1).IsEmpty();
    }

    static bool CheckBlessings(const FLiveCoreState& State)
    {
        const auto* Pool = State.CurrentBlessings();
        return Pool && Pool->Summary.Contains(TEXT("Round 2   /   2 affected units")) &&
            Pool->Summary.Contains(TEXT("Base 8   /   Bloodshed 0   /   Idol 1")) &&
            Pool->Choices.Num() == State.Options.Num() && State.Options.Num() >= 2 &&
            State.HasAvailableOption(TEXT("world_eaters:blessings:none"));
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return ClearedOffer(State) && Warhammer::LiveCore::ModelOwnerCue(State, 0).StripeCount == 0 &&
            !State.HeroicCharge && !State.CurrentHeroicCharge() &&
            !State.HeroicChargeRoll && !State.HeroicIntervention &&
            !State.BattleTurn && !State.Blessings && !State.ChargeRoll && !State.ChargeTarget && !State.ChargeOutcome &&
            !State.Deployment && !Warhammer::LiveCore::CanInspect(State) && Warhammer::LiveCore::FocusMembers(State, 0).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* NextPlayer, EStep Next)
    {
        const int32 Before = Requests.RequestsSeen;
        if (!PrivateHandoff(*Session, State, NextPlayer) || !Cleared(State) || !NoReceipt(State) ||
            State.bHasSession || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || !State.Phase.IsEmpty() ||
            !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() || !State.Terrain.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 0 ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion != 0 ||
            Requests.RequestsSeen != Before)
        { return Finish(TEXT("Handoff retained player data or made a request before Ready.")); }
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
    FString Endpoint, Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    TSharedPtr<const FLiveCoreHeroicCharge> HeldOffer;
    uint64 BeforeRefresh = 0, SubmittedVersion = 0;
    bool bMiss = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingle494RealTest,
    "Warhammer.LiveCore.Charge.HeroicSingle494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreHeroicSingle494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, HeroicSingleGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FHeroicSingle494Check(this, TEXT("http://127.0.0.1:19159"), Id));
    return true;
}
#endif
