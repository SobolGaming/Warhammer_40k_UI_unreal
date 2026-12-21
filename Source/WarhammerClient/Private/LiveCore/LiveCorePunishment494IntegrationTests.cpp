#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// Setup already submitted A's pledge of one. The separate history check verifies
// Core's recorded selection. This test uses only the current player's issued option.
class FPunishment494Check final : public IAutomationLatentCommand
{
public:
    FPunishment494Check(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OnChanged.BindLambda([this]() { Requests.CaptureReceipt(Session->GetState()); });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id, PlayerA);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Punishment timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::WaitB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        if (Requests.bUnexpected || Requests.Posts != (bAfter ? 1 : 0) || Requests.HistoryReads ||
            Requests.ProjectionsAfterPost != (bAfter ? (bA ? 1 : 2) : 0))
        { return Finish(TEXT("Expected only player reads, one submission and a subsequent projection per player.")); }

        const FString Header = FString::Printf(TEXT("PLAYER %s   /   R1   /   TURN A   /   ACT %s"),
            bA ? TEXT("A") : TEXT("B"), bAfter ? TEXT("B") : TEXT("A"));
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || !Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.ViewerPlayerId, bA ? PlayerA : PlayerB) || State.RequestId.IsEmpty() ||
            !Exact(State.Phase, TEXT("battle / command")) || !Exact(State.PlayerHeader(), Header) ||
            !Exact(State.RequestType, bAfter ? TEXT("select_faction_rule_command_phase_start_option") :
                TEXT("select_primary_mission_choice")) || State.CoteriePledge || State.CurrentDecline() ||
            State.Deployment || State.Melee || State.Shooting || State.TacticalDraw || State.NewOrders || State.MissionReplacement)
        { return Finish(TEXT("Expected A's round-one Command phase, first with A acting and then B.")); }

        // Request aliases, visible-event counts and objectives stay in each viewer's own stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Objectives}; }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("Expected a new request and later revision only after the Punishment submission.")); }
        if (!State.PublicPoints || Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() ||
            State.PublicPoints->CommandA != 1 || State.PublicPoints->CommandB != 1 ||
            State.PublicPoints->VictoryA != 0 || State.PublicPoints->VictoryB != 0 || !CheckBoard(State, Before))
        { return Finish(TEXT("Expected 1 CP and 0 VP each, both Fulgrims at 16 wounds and unchanged poses and objectives.")); }

        if (Step == EStep::ResultA)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                State.ProjectionVersion <= SubmittedVersion || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                State.AcceptedActionCount != 1)
            { return Finish(TEXT("Expected one committed HTTP 200 Punishment receipt matching A's new view.")); }
        }
        else if (!NoReceipt(State)) { return Finish(TEXT("Unexpected receipt before submission or across handoff.")); }

        if (Step == EStep::WaitB || Step == EStep::ResultA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State))
            { return Finish(TEXT("The waiting player retained a target or another player's controls.")); }
            return bA ? Handoff(State, PlayerB, EStep::ResultB) : Handoff(State, PlayerA, EStep::ReturnA);
        }
        if (Step == EStep::ResultB)
        {
            if (!CheckModes(State))
            { return Finish(TEXT("Expected only B's three unanswered Fulgrim modes in issued order.")); }
            Test->AddInfo(TEXT("A condemned B's Fulgrim once. Both players retain 1 CP and 0 VP. ")
                TEXT("B's three Command choices remain unanswered on A's turn."));
            return Finish(nullptr);
        }

        if (!CheckOffer(State))
        { return Finish(TEXT("Expected A's sole Punishment choice to identify B's Fulgrim as the fallback target.")); }
        if (Step == EStep::OpenA)
        {
            Previous = State.Punishment;
            return Handoff(State, PlayerB, EStep::WaitB);
        }
        if (Step == EStep::ReturnA)
        {
            Previous = State.Punishment;
            Step = EStep::RefreshA;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained the target or submitted a choice.")); }
            return false;
        }
        if (Step != EStep::RefreshA || !Previous || State.ProjectionVersion <= Previous->ProjectionVersion)
        { return Finish(TEXT("Expected a new delivery of A's unanswered Punishment request.")); }
        FLiveCoreState Stale = State;
        Stale.Punishment = Previous;
        if (Stale.CurrentPunishment())
        { return Finish(TEXT("A target from the prior delivery was still current after refresh.")); }

        const FString IssuedId = State.Options[0].Id;
        Previous.Reset();
        SubmittedVersion = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(IssuedId);
        if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts != 1 ||
            Session->CanRefresh() || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Expected one locked submission with Punishment controls retired.")); }
        return false;
    }

private:
    enum class EStep { OpenA, WaitB, ReturnA, RefreshA, ResultA, ResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreObjective> Objectives;
    };
    static constexpr TCHAR Target[] = TEXT("court-b:fulgrim");
    static constexpr TCHAR ModelB[] = TEXT("court-b:fulgrim:000004077:fulgrim-epic-hero:001");

    bool CheckOffer(const FLiveCoreState& State) const
    {
        const auto* Offer = State.CurrentPunishment();
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !Offer || Offer != State.Punishment.Get() || Offer == Previous.Get() ||
            !Exact(Offer->SessionId, Id) || !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) ||
            !Exact(Offer->ViewerId, PlayerA) || !Exact(Offer->RequestId, State.RequestId) ||
            Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
            !Exact(Offer->TargetId, Target) || !Exact(Offer->ModelId, ModelB) ||
            !Exact(Offer->Summary, TEXT("Enemy Warlord   /   Fulgrim\nFallback target   /   court-b:fulgrim\n\n")
                TEXT("No preferred targets. Condemn one enemy unit for 0 CP. Submit now sends your choice immediately.")))
        { return false; }
        const auto& Option = State.Options[0];
        return Option.bRequiresPunishment && Option.bAvailable && !Option.Id.IsEmpty() && Exact(Offer->OptionId, Option.Id) &&
            (!Previous || Exact(Previous->OptionId, Option.Id)) && State.HasAvailableOption(Option.Id) &&
            Exact(Option.Label, TEXT("Select court-b:fulgrim")) && Exact(State.FiniteOptionLabel(0), Option.Label);
    }

    static bool CheckModes(const FLiveCoreState& State)
    {
        const TCHAR* Labels[] = {TEXT("Beguiling Form"), TEXT("Daemonic Speed"), TEXT("Enthralling Hypnosis (Aura)")};
        if (State.Punishment || State.CurrentPunishment() || State.DecisionPresentation != Presentation::FiniteOptions ||
            State.Options.Num() != static_cast<int32>(UE_ARRAY_COUNT(Labels))) { return false; }
        TSet<FString> Ids;
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const auto& Option = State.Options[I];
            if (Option.bRequiresPunishment || !Option.bAvailable || Option.Id.IsEmpty() || Ids.Contains(Option.Id) ||
                !Exact(Option.Label, Labels[I]) || !Exact(State.FiniteOptionLabel(I), Option.Label)) { return false; }
            Ids.Add(Option.Id);
        }
        return true;
    }

    static bool CheckBoard(const FLiveCoreState& State, const FBefore& Before)
    {
        if (State.Objectives.IsEmpty() || State.Objectives.Num() != Before.Objectives.Num()) { return false; }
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
                FVector(4, 55.5, 0), 0) &&
            HasWarlord(PlayerB, Target, ModelB, FVector(40, 4.5, 0), 180);
    }

    static bool NoReceipt(const FLiveCoreState& State)
    {
        return !State.bLastCommandHasOutcome && !State.bLastCommandAccepted && !State.bLastCommandCommitted &&
            State.AcceptedActionCount == 0 && State.LastOutcomeCode.IsEmpty();
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.Punishment && !State.CurrentPunishment() && !State.CoteriePledge &&
            State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        if (!PrivateHandoff(*Session, State, Viewer) || !NoControls(State) || !NoReceipt(State) ||
            State.BattleTurn || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) ||
            !State.Phase.IsEmpty() || !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() ||
            !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() || State.LastHttpStatus != 0 ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion != 0 ||
            Requests.Posts != (Next == EStep::ResultB ? 1 : 0))
        { return Finish(TEXT("Handoff retained player data or sent a command.")); }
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
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    TSharedPtr<const FLiveCorePunishment> Previous;
    uint64 SubmittedVersion = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePunishment494RealTest,
    "Warhammer.LiveCore.Command.Punishment494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCorePunishment494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, PunishmentGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FPunishment494Check(this, Id));
    return true;
}
#endif
