#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// The fixture has already submitted A's pledge and Punishment target. The
// separate history check verifies Core's recorded selection and effect.
class FCommandMode494Check final : public IAutomationLatentCommand
{
public:
    FCommandMode494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerB);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Command mode timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step == EStep::WaitA || Step == EStep::ResultA;
        const bool bAfter = Step == EStep::ResultB || Step == EStep::ResultA;
        if (Requests.bUnexpected || Requests.HistoryReads || Requests.Posts != (bAfter ? 1 : 0) ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 2 : 1) : 0))
        { return Finish(TEXT("Expected only player reads, one command and a new projection for each player.")); }

        const FString Header = FString::Printf(TEXT("PLAYER %s   /   R1   /   TURN A   /   ACT %s"),
            bA ? TEXT("A") : TEXT("B"), bAfter ? TEXT("A") : TEXT("B"));
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / command")) || !Exact(State.PlayerHeader(), Header) ||
            !Exact(State.RequestType, bAfter ? TEXT("use_stratagem") : TEXT("select_faction_rule_command_phase_start_option")) ||
            State.CoteriePledge || State.Punishment || State.CurrentDecline() || State.Blessings ||
            State.Deployment || State.Melee || State.Shooting || State.TacticalDraw || State.NewOrders || State.MissionReplacement)
        { return Finish(TEXT("Expected B's mode and then A's stratagem in A's first Command phase.")); }

        // The two player streams have independent request aliases and visible-event counts.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenB || Step == EStep::WaitA)
        { Before = {State.RequestId, State.ProjectionRevision, State.Objectives}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("Expected a new request and later viewer revision only after B's submission.")); }

        const int32 CP = bAfter ? 2 : 1;
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != CP || State.PublicPoints->CommandB != CP ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 || !CheckBoard(State, Before))
        { return Finish(TEXT("Expected unchanged Warlords, objectives and 0 VP, with 1 CP each before and 2 CP each after.")); }

        if (Step == EStep::ResultB)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= SubmittedVersion || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one committed HTTP 200 receipt matching B's refreshed view.")); }
        }
        else if (!NoReceipt(State)) { return Finish(TEXT("Unexpected command result before selection or across handoff.")); }

        if (Step == EStep::WaitA || Step == EStep::ResultB)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State))
            { return Finish(TEXT("Waiting player retained another player's controls.")); }
            return bA ? Handoff(State, PlayerB, EStep::ReturnB) : Handoff(State, PlayerA, EStep::ResultA);
        }
        if (Step == EStep::ResultA)
        {
            if (!CheckStratagem(State))
            { return Finish(TEXT("Expected only A's unanswered Unshakeable Opponents and decline options.")); }
            Test->AddInfo(TEXT("B chose Daemonic Speed once in A's Command phase. Both players have 2 CP and 0 VP. ")
                TEXT("A's Unshakeable Opponents offer remains unanswered."));
            return Finish(nullptr);
        }

        FString SpeedId;
        if (!CheckOffer(State, SpeedId))
        { return Finish(TEXT("Expected all three issued modes for B's Fulgrim, with their sources, descriptions and labels.")); }
        if (Step == EStep::OpenB)
        {
            Previous = State.AbilityModes;
            return Handoff(State, PlayerA, EStep::WaitA);
        }
        if (Step == EStep::ReturnB)
        {
            Previous = State.AbilityModes;
            Step = EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained a mode or submitted a choice.")); }
            return false;
        }
        if (Step != EStep::RefreshB || !Previous || State.ProjectionVersion <= Previous->ProjectionVersion)
        { return Finish(TEXT("Expected a new delivery of B's unanswered ability.")); }
        FLiveCoreState Stale = State;
        Stale.AbilityModes = Previous;
        if (Stale.CurrentAbilityModes() || !Stale.FiniteOptionLabel(1).IsEmpty())
        { return Finish(TEXT("An earlier delivery still exposed a mode after refresh.")); }

        Previous.Reset();
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::ResultB;
        Session->SelectOfferedOption(SpeedId);
        if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts != 1 ||
            !FLiveCoreSnap494TestAccess::PendingCommandMode(*Session, Id, BeforeB.Revision, BeforeB.Request, SpeedId) ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked finite submission of B's issued Daemonic Speed option.")); }
        return false;
    }

private:
    enum class EStep { OpenB, WaitA, ReturnB, RefreshB, ResultB, ResultA };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreObjective> Objectives;
    };
    static constexpr TCHAR UnitB[] = TEXT("court-b:fulgrim");
    static constexpr TCHAR ModelB[] = TEXT("court-b:fulgrim:000004077:fulgrim-epic-hero:001");

    bool CheckOffer(const FLiveCoreState& State, FString& SpeedId) const
    {
        struct FExpectedMode
        {
            const TCHAR* Label;
            const TCHAR* Rule;
            const TCHAR* Semantic;
            const TCHAR* Description;
        };
        const FExpectedMode Modes[] = {
            {TEXT("Beguiling Form"), TEXT("gw-11e-emperors-children-fulgrim-datasheet-2026-07:datasheet:000004077:7"),
                TEXT("defensive_hit_roll_modifier"), TEXT("Defensive Hit roll modifier")},
            {TEXT("Daemonic Speed"), TEXT("gw-11e-emperors-children-fulgrim-datasheet-2026-07:datasheet:000004077:8"),
                TEXT("fights_first"), TEXT("Fights First")},
            {TEXT("Enthralling Hypnosis (Aura)"), TEXT("gw-11e-emperors-children-fulgrim-datasheet-2026-07:datasheet:000004077:9"),
                TEXT("fall_back_leadership_denial_aura"), TEXT("Fall Back Leadership test aura")}
        };
        const auto* Offer = State.CurrentAbilityModes();
        if (State.DecisionPresentation != Presentation::FiniteOptions || !Offer || Offer != State.AbilityModes.Get() ||
            Offer == Previous.Get() || !Exact(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Exact(Offer->ViewerId, PlayerB) || !Exact(Offer->ActivePlayerId, PlayerA) || Offer->Round != 1 ||
            !Exact(Offer->RequestId, State.RequestId) || Offer->Revision != State.ProjectionRevision ||
            Offer->ProjectionVersion != State.ProjectionVersion || !Offer->bPlaced || !Exact(Offer->UnitId, UnitB) ||
            !Exact(Offer->RulesUnitId, UnitB) || !Exact(Offer->ModelId, ModelB) ||
            !Exact(Offer->Summary, TEXT("Your Warlord   /   Fulgrim\nUnit   /   court-b:fulgrim\n\n")
                TEXT("Choose one mode during your opponent's Command phase. Submit now sends it immediately.")) ||
            State.Options.Num() != static_cast<int32>(UE_ARRAY_COUNT(Modes)) || Offer->Choices.Num() != State.Options.Num() ||
            (Previous && Previous->Choices.Num() != Offer->Choices.Num())) { return false; }

        TSet<FString> Seen;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            const auto& Option = State.Options[Index];
            const auto& Choice = Offer->Choices[Index];
            const auto& Expected = Modes[Index];
            if (!Option.bRequiresAbilityModes || !Option.bAvailable || Option.Id.IsEmpty() || Seen.Contains(Option.Id) ||
                !State.HasAvailableOption(Option.Id) || !Exact(Choice.Id, Option.Id) ||
                !Exact(Option.Label, Expected.Label) || !Exact(Choice.Label, Expected.Label) ||
                !Exact(State.FiniteOptionLabel(Index), Expected.Label) || !Exact(Choice.RuleId, Expected.Rule) ||
                !Exact(Choice.Semantic, Expected.Semantic) || !Exact(Choice.Description, Expected.Description) ||
                (Previous && !Exact(Previous->Choices[Index].Id, Option.Id))) { return false; }
            Seen.Add(Option.Id);
            if (Exact(Choice.Semantic, TEXT("fights_first"))) { SpeedId = Option.Id; }
        }
        // Pin the observed fixture ID, but submit only the ID copied from this delivery.
        return Exact(SpeedId, TEXT("catalog-ir:command-phase-ability-mode:court-b:fulgrim:")
            TEXT("000004077:fulgrim-epic-hero:001:000004077:daemonic-speed"));
    }

    static bool CheckStratagem(const FLiveCoreState& State)
    {
        if (State.AbilityModes || State.CurrentAbilityModes() || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != 2) { return false; }
        const auto Offered = [&](int32 Index, const TCHAR* OptionId, const TCHAR* Label)
        {
            const auto& Option = State.Options[Index];
            return !Option.bRequiresAbilityModes && Option.bAvailable && Exact(Option.Id, OptionId) &&
                Exact(Option.Label, Label) && Exact(State.FiniteOptionLabel(Index), Label);
        };
        return Offered(0, TEXT("decline_stratagem_window"), TEXT("Decline Stratagem Window")) &&
            Offered(1, TEXT("use-stratagem:000010015003:target:court-a:fulgrim"), TEXT("UNSHAKEABLE OPPONENTS"));
    }

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before)
    {
        if (Before.Objectives.IsEmpty() || State.Objectives.Num() != Before.Objectives.Num()) { return false; }
        for (const auto& Old : Before.Objectives)
        {
            if (!State.Objectives.ContainsByPredicate([&](const FLiveCoreObjective& Current)
            {
                return Exact(Old.Id, Current.Id) && Exact(Old.Role, Current.Role) &&
                    Old.PositionInches == Current.PositionInches && Old.RadiusInches == Current.RadiusInches;
            })) { return false; }
        }
        const auto HasWarlord = [&](const TCHAR* Owner, const TCHAR* Unit, const TCHAR* Model,
            const FVector& Position, double Facing)
        {
            return State.Models.ContainsByPredicate([&](const FLiveCoreModel& Item)
            {
                return Exact(Item.Id, Model) && Exact(Item.OwnerPlayerId, Owner) && Exact(Item.PlacedUnitId, Unit) &&
                    Item.PositionInches.Equals(Position, 1.e-9) && Item.FacingDegrees == Facing && Item.Wounds &&
                    Item.Wounds->Starting == 16 && Item.Wounds->Remaining == 16;
            });
        };
        return State.Models.Num() == 2 && State.UnplacedModelCount == 0 &&
            HasWarlord(PlayerA, TEXT("court-a:fulgrim"), TEXT("court-a:fulgrim:000004077:fulgrim-epic-hero:001"),
                FVector(4, 55.5, 0), 0) && HasWarlord(PlayerB, UnitB, ModelB, FVector(40, 4.5, 0), 180);
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.AbilityModes && !State.CurrentAbilityModes() && !State.Punishment && !State.CoteriePledge &&
            State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        const int32 Before = Requests.RequestsSeen;
        if (!PrivateHandoff(*Session, State, Viewer) || !NoControls(State) || !NoReceipt(State) ||
            State.BattleTurn || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || State.bHasSession ||
            !State.Phase.IsEmpty() || !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() ||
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
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenB;
    FBefore BeforeA, BeforeB;
    TSharedPtr<const FLiveCoreAbilityModes> Previous;
    uint64 SubmittedVersion = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCommandMode494RealTest,
    "Warhammer.LiveCore.Command.CommandMode494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCommandMode494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, CommandModeGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FCommandMode494Check(this, Id));
    return true;
}
#endif
