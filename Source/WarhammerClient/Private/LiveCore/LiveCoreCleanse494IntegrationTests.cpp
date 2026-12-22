#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"

namespace LiveCoreSnap494Integration
{
// prepare_p5_cleanse494.py and prepare_p5_cleanse_start494.py stop after B declines Fire Overwatch.
// Each --verify checks both players' public histories in its own disposable game.
enum class ECleanse494Choice { Continue, Start };

class FCleanse494Check final : public IAutomationLatentCommand
{
public:
    FCleanse494Check(FAutomationTestBase* InTest, FString InId, ECleanse494Choice Choice)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bStart(Choice == ECleanse494Choice::Start) {}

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
        { return Finish(TEXT("Cleanse timed out. Discard this disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }

        const bool bA = Step != EStep::WaitB && Step != EStep::RefreshB && Step != EStep::ResultB;
        const bool bAfter = Step == EStep::ResultA || Step == EStep::ResultB;
        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A")
            : TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A");
        if (!Requests.CurrentNormal(State, Id, bA, bAfter, bStart) || Requests.HistoryReads ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))) ||
            !Exact(State.PlayerHeader(), Header) || !Exact(State.RequestType,
                bAfter ? TEXT("select_shooting_unit") : TEXT("start_mission_action")) ||
            !Exact(State.MissionSummary, bA ? TEXT("fixed: assassination, cleanse") : TEXT("fixed: assassination, bring_it_down")) ||
            !State.TacticalCards.IsEmpty() || State.Shooting || State.WeaponGroups || State.CurrentDecline() ||
            Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("Expected A's Shooting turn, the viewer's Fixed missions, 1 CP and 0 VP each.")); }

        // Compare identities and revisions only within the same player's stream.
        auto& Before = bA ? BeforeA : BeforeB;
        if (Step == EStep::OpenA || Step == EStep::WaitB)
        { Before = {State.RequestId, State.ProjectionRevision, State.Models, State.Objectives}; }
        if (!SameBoard(State, Before))
        { return Finish(TEXT("Expected the prepared models and Expansion Objective 1 to remain unchanged.")); }
        if (bAfter ? (State.ProjectionRevision <= Before.Revision || Exact(State.RequestId, Before.Request)) :
            (State.ProjectionRevision != Before.Revision || !Exact(State.RequestId, Before.Request)))
        { return Finish(TEXT("Expected a new request and later viewer revision only after A answered the Cleanse offer.")); }
        if (!bA && (State.DecisionPresentation != Presentation::OtherActor || !NoControls(State)))
        { return Finish(TEXT("B must wait without A's mission or Shooting controls.")); }

        if (Step == EStep::ResultA)
        {
            if (State.ProjectionVersion <= Delivery || !Exact(State.LastOutcomeCode, TEXT("command_committed")) ||
                !ShootingChoices(State))
            {
                return Finish(bStart ? TEXT("Expected a committed Cleanse start with only the vehicle left to shoot.") :
                    TEXT("Expected a committed continuation with only the Scouts left to shoot."));
            }
            return Handoff(State, PlayerB, EStep::ResultB);
        }
        if (!State.LastOutcomeCode.IsEmpty())
        { return Finish(TEXT("Unexpected receipt before dispatch or after handoff.")); }
        if (Step == EStep::ResultB)
        {
            Test->AddInfo(bStart ? TEXT("A started Cleanse once. Only the vehicle is offered for Shooting.") :
                TEXT("A continued to Shooting once. Only the Scouts are offered for Shooting."));
            Test->AddInfo(TEXT("Both views retain 1 CP and 0 VP each. A's shooting unit remains unanswered."));
            return Finish(nullptr);
        }
        if (bA && !CleanseChoices(State))
        { return Finish(TEXT("Expected the issued continuation and one Cleanse choice for Expansion Objective 1.")); }

        if (Step == EStep::OpenA || Step == EStep::WaitB)
        {
            Delivery = State.ProjectionVersion;
            Step = bA ? EStep::RefreshA : EStep::RefreshB;
            Session->Refresh();
            if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.Posts)
            { return Finish(TEXT("Refresh retained old controls or submitted a choice.")); }
            return false;
        }
        if (Step == EStep::RefreshA || Step == EStep::RefreshB)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Refresh did not replace this player's view.")); }
            return bA ? Handoff(State, PlayerB, EStep::WaitB) : Handoff(State, PlayerA, EStep::ReturnA);
        }

        // Dispatch clears the option array. Copy the exact ID from A's new delivery.
        const FString Selected = State.Options[bStart ? 1 : 0].Id;
        Delivery = State.ProjectionVersion;
        Step = EStep::ResultA;
        Session->SelectOfferedOption(Selected);
        if (!State.bBusy || !ClearedOffer(State) || !NoControls(State) || Requests.bUnexpected ||
            Requests.Posts != 1 || Requests.ProjectionsAfterPost || Session->CanRefresh() || Session->CanBeginPlayerHandoff() ||
            !FLiveCoreSnap494TestAccess::PendingCleanse(*Session, Id, BeforeA.Revision, BeforeA.Request,
                bStart ? StartId : ContinueId))
        { return Finish(TEXT("Expected exactly one locked finite command for A's chosen Cleanse option.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, WaitB, RefreshB, ReturnA, ResultA, ResultB };
    struct FBefore
    {
        FString Request;
        int64 Revision = -1;
        TArray<FLiveCoreModel> Models;
        TArray<FLiveCoreObjective> Objectives;
    };
    static constexpr TCHAR Scout[] = TEXT("army-alpha:scout-redeploy-unit");
    static constexpr TCHAR Vehicle[] = TEXT("army-alpha:strategic-reserve-unit");
    static constexpr TCHAR Objective[] = TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");
    static constexpr TCHAR ContinueId[] = TEXT("continue_to_shooting");
    static constexpr TCHAR StartId[] = TEXT("start:cleanse-objective:army-alpha:scout-redeploy-unit:")
        TEXT("take-and-hold-vs-purge-the-foe-layout-3-expansion-01");

    static bool CleanseChoices(const FLiveCoreState& State)
    {
        if (!State.Cleanse || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2)
        { return false; }
        const auto& Skip = State.Options[0];
        const auto& Start = State.Options[1];
        return Skip.bRequiresCleanse && Start.bRequiresCleanse && Skip.bAvailable && Start.bAvailable &&
            State.HasAvailableOption(Skip.Id) && State.HasAvailableOption(Start.Id) &&
            Exact(Skip.Id, ContinueId) && Exact(Skip.Label, TEXT("Continue to shooting")) &&
            Exact(Start.Id, StartId) &&
            Exact(Start.Label, TEXT("Cleanse \u2014 CORE Intercessor-like Infantry (army-alpha:scout-redeploy-unit) ")
                TEXT("\u2014 Expansion Objective 1 (take-and-hold-vs-purge-the-foe-layout-3-expansion-01)")) &&
            Exact(State.FiniteOptionLabel(0), TEXT("Continue to shooting\nSkip Cleanse")) &&
            Exact(State.FiniteOptionLabel(1), TEXT("Start Cleanse\nCORE Intercessor-like Infantry\nExpansion Objective 1"));
    }

    bool ShootingChoices(const FLiveCoreState& State) const
    {
        if (State.Cleanse || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
            State.HasAvailableOption(ContinueId) || State.HasAvailableOption(StartId) ||
            State.HasAvailableOption(bStart ? Scout : Vehicle)) { return false; }
        const auto& Unit = State.Options[0];
        const auto& End = State.Options[1];
        const TCHAR* Shooter = bStart ? Vehicle : Scout;
        const auto Members = Warhammer::LiveCore::FocusMembers(State, 0);
        if (Members.Num() != (bStart ? 1 : 5) || !Warhammer::LiveCore::FocusMembers(State, 1).IsEmpty()) { return false; }
        for (const int32 Index : Members)
        {
            if (!State.Models.IsValidIndex(Index) || !Exact(State.Models[Index].PlacedUnitId, Shooter)) { return false; }
        }
        return !Unit.bRequiresCleanse && !End.bRequiresCleanse && Unit.OfferedUnit && !End.OfferedUnit &&
            Exact(Unit.Id, Shooter) && State.HasAvailableOption(Unit.Id) && Unit.bShowShootingUnitId &&
            Exact(Unit.Label, bStart ? TEXT("CORE Vehicle Monster") : TEXT("CORE Intercessor-like Infantry")) &&
            Exact(State.FiniteOptionLabel(0), Unit.Label + TEXT("\n") + Unit.Id) &&
            Exact(End.Id, TEXT("complete_shooting_phase")) && State.HasAvailableOption(End.Id) &&
            Exact(End.Label, TEXT("Complete Shooting Phase")) && End.SkippedShootingUnitIds.Num() == 1 &&
            Exact(End.SkippedShootingUnitIds[0], Shooter) &&
            Exact(State.FiniteOptionLabel(1), FString(TEXT("End Shooting and skip 1 unit\n")) + Shooter);
    }

    bool SameBoard(const FLiveCoreState& State, const FBefore& Before) const
    {
        if (State.Objectives.Num() != Before.Objectives.Num() ||
            !State.Objectives.ContainsByPredicate([](const FLiveCoreObjective& Marker)
            {
                return Exact(Marker.Id, Objective) && Exact(Marker.Role, TEXT("expansion")) &&
                    Marker.PositionInches.Equals(FVector(36.56, 37.92, 0), 1.e-6);
            })) { return false; }
        for (const auto& Old : Before.Objectives)
        {
            if (!State.Objectives.ContainsByPredicate([&](const FLiveCoreObjective& Marker)
            {
                return Exact(Marker.Id, Old.Id) && Exact(Marker.Role, Old.Role) &&
                    Marker.PositionInches == Old.PositionInches && Marker.RadiusInches == Old.RadiusInches;
            })) { return false; }
        }
        // Match the prepared poses without relying on projection order or comparing player aliases.
        TArray<FVector> ScoutsA = {FVector(37.6, 40, 0), FVector(37.6, 41.8, 0), FVector(37.6, 43.6, 0),
            FVector(35.8, 40, 0), FVector(35.8, 41.8, 0)};
        TArray<FVector> ScoutsB = {FVector(3, 3, 0), FVector(3, 4.8, 0), FVector(3, 6.6, 0),
            FVector(4.8, 3, 0), FVector(4.8, 4.8, 0)};
        bool bFoundVehicle = false;
        for (const auto& Old : Before.Models)
        {
            const bool bA = Exact(Old.OwnerPlayerId, PlayerA);
            if (!bA && !Exact(Old.OwnerPlayerId, PlayerB)) { return false; }
            const bool bVehicle = Exact(Old.PlacedUnitId, Vehicle);
            if (bVehicle)
            {
                if (!bStart || !bA || bFoundVehicle || Old.PositionInches != FVector(7, 57, 0)) { return false; }
                bFoundVehicle = true;
            }
            else
            {
                if (!Exact(Old.PlacedUnitId, bA ? Scout : TEXT("army-beta:scout-redeploy-unit"))) { return false; }
                auto& Formation = bA ? ScoutsA : ScoutsB;
                const int32 Index = Formation.IndexOfByPredicate([&](const FVector& Point)
                    { return Old.PositionInches.Equals(Point, 1.e-6); });
                if (Index == INDEX_NONE) { return false; }
                Formation.RemoveAtSwap(Index);
            }
            const int32 Wounds = bVehicle ? 12 : 2;
            if (Old.FacingDegrees != (bA ? 0 : 180) ||
                !State.Models.ContainsByPredicate([&](const FLiveCoreModel& Model)
                {
                    return Exact(Model.Id, Old.Id) && Exact(Model.OwnerPlayerId, Old.OwnerPlayerId) &&
                        Exact(Model.PlacedUnitId, Old.PlacedUnitId) && Model.PositionInches == Old.PositionInches &&
                        Model.FacingDegrees == Old.FacingDegrees && Model.RadiusInches == Old.RadiusInches &&
                        Model.Wounds && Model.Wounds->Starting == Wounds && Model.Wounds->Remaining == Wounds;
                })) { return false; }
        }
        return ScoutsA.IsEmpty() && ScoutsB.IsEmpty() && bFoundVehicle == bStart;
    }

    static bool NoControls(const FLiveCoreState& State)
    {
        return !State.Cleanse && State.Options.IsEmpty() && !State.HasAvailableOption(ContinueId) &&
            !State.HasAvailableOption(StartId) &&
            State.FiniteOptionLabel(0).IsEmpty() && State.FiniteOptionLabel(1).IsEmpty();
    }

    bool Handoff(const FLiveCoreState& State, const TCHAR* Viewer, EStep Next)
    {
        const int32 Before = Requests.RequestsSeen;
        if (!PrivateHandoff(*Session, State, Viewer) || !NoControls(State) || State.bHasSession ||
            State.BattleTurn || !Exact(State.PlayerHeader(), TEXT("LOCAL PLAY")) || !State.Phase.IsEmpty() ||
            !State.TacticalCards.IsEmpty() || !State.Objectives.IsEmpty() || !State.Terrain.IsEmpty() ||
            State.bLastCommandHasOutcome || State.bLastCommandAccepted || State.bLastCommandCommitted ||
            State.AcceptedActionCount || !State.LastOutcomeCode.IsEmpty() || State.LastHttpStatus ||
            State.SessionRevision != -1 || State.ProjectionRevision != -1 || State.ProjectionVersion ||
            Requests.RequestsSeen != Before)
        { return Finish(TEXT("Handoff retained player data or made a request before Ready.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error)
        {
            Test->AddError(FString::Printf(TEXT("%s Stage %d, posts %d, receipt HTTP %d, last HTTP %d."),
                Error, static_cast<int32>(Step), Requests.Posts, Requests.ReceiptStatus, Session->GetState().LastHttpStatus));
        }
        Session->Shutdown();
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    const bool bStart;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    EStep Step = EStep::OpenA;
    FBefore BeforeA, BeforeB;
    uint64 Delivery = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanse494RealTest,
    "Warhammer.LiveCore.Shooting.Cleanse494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCleanse494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, CleanseGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FCleanse494Check(this, Id, ECleanse494Choice::Continue));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCleanseStart494RealTest,
    "Warhammer.LiveCore.Shooting.CleanseStart494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreCleanseStart494RealTest::RunTest(const FString&)
{
    using namespace LiveCoreSnap494Integration;
    FString Id;
    if (!ReadGame(*this, CleanseStartGame, Id)) { return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FCleanse494Check(this, Id, ECleanse494Choice::Start));
    return true;
}
#endif
