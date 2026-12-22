#include "LiveCore/LiveCoreSnap494TestAccess.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreZones.h"

namespace LiveCoreWarlord494Integration
{
using LiveCoreSnap494Integration::ClearedOffer;
using LiveCoreSnap494Integration::Exact;
using LiveCoreSnap494Integration::PlayerA;
using LiveCoreSnap494Integration::PlayerB;
using LiveCoreSnap494Integration::Presentation;
using Warhammer::LiveCore::CanInspect;
using Warhammer::LiveCore::CanShowDeploymentZones;
using Warhammer::LiveCore::DeploymentZoneTransforms;
using Warhammer::LiveCore::PlacedUnitRows;
using ELayout = FLiveCoreWarlordReview::ELayout;

// Both tests create their own game. Layout B reaches the first pledge. Layout C
// ends before selecting a unit, so no Layout B placement is used on that board.
struct FWarlord
{
    const TCHAR* Player;
    const TCHAR* Army;
    const TCHAR* Unit;
    const TCHAR* Model;
    double X, Y, Facing;
};

constexpr FWarlord A{PlayerA, TEXT("court-a"), TEXT("court-a:fulgrim"),
    TEXT("court-a:fulgrim:000004077:fulgrim-epic-hero:001"), 4, 55.5, 0};
constexpr FWarlord B{PlayerB, TEXT("court-b"), TEXT("court-b:fulgrim"),
    TEXT("court-b:fulgrim:000004077:fulgrim-epic-hero:001"), 40, 4.5, 180};
constexpr TCHAR Fixed[] = TEXT("fixed:assassination:bring_it_down");
constexpr TCHAR Complete[] = TEXT("complete_reserve_declarations");
constexpr TCHAR Order[] = TEXT("resolve_sequencing_order");
constexpr TCHAR PledgeFirst[] = TEXT("next:warhammer_40000_11th:emperors_children:coterie:pledges:start:player-a");
constexpr TCHAR Quantity[] = TEXT("submit_faction_rule_battle_round_quantity");

struct FStep
{
    const FWarlord* Actor;
    const TCHAR* Request;
    const TCHAR* Option; // A null option requires the current typed placement offer.
};

constexpr FStep Steps[] = {
    {&A, TEXT("select_secondary_missions"), Fixed},
    {&B, TEXT("select_secondary_missions"), Fixed},
    {&A, TEXT("select_reserve_declaration"), Complete},
    {&B, TEXT("select_reserve_declaration"), Complete},
    {&B, TEXT("select_deployment_unit"), TEXT("deploy:court-b:fulgrim")},
    {&B, TEXT("submit_deployment_placement"), nullptr},
    {&A, TEXT("select_deployment_unit"), TEXT("deploy:court-a:fulgrim")},
    {&A, TEXT("submit_deployment_placement"), nullptr},
    {&A, Order, PledgeFirst},
};
constexpr int32 Count = static_cast<int32>(UE_ARRAY_COUNT(Steps));

bool Committed(const FLiveCoreState& State)
{
    return State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
        Exact(State.LastOutcomeCode, TEXT("command_committed"));
}

bool NoReceipt(const FLiveCoreState& State)
{
    return State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome && !State.bLastCommandAccepted &&
        !State.bLastCommandCommitted && State.LastOutcomeCode.IsEmpty();
}

bool Retired(const FLiveCoreState& State)
{
    return ClearedOffer(State) && !State.Deployment && !State.DeploymentZones && !State.BattleTurn &&
        DeploymentZoneTransforms(State, PlayerA).IsEmpty() && DeploymentZoneTransforms(State, PlayerB).IsEmpty() &&
        !State.CoteriePledge && !LiveCoreProtocol::CanReviewPledge(State) && !State.Punishment &&
        !State.AbilityModes && !State.Unshakeable && !State.OtherUnshakeable && !State.CurrentDecline() &&
        !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty() && !CanInspect(State) &&
        PlacedUnitRows(State).IsEmpty();
}

bool Curtain(const FLiveCoreState& State, const TCHAR* Target)
{
    return State.bHandoffPending && Exact(State.HandoffTargetPlayerId, Target) && Retired(State) && NoReceipt(State) &&
        !State.bHasSession && !State.bUnknown && !State.bCanReconcile && !State.bDisplayDeclineSnapshot &&
        State.Endpoint.IsEmpty() && State.SessionId.IsEmpty() && State.ViewerPlayerId.IsEmpty() &&
        State.MissionSummary.IsEmpty() && State.TacticalCards.IsEmpty() && State.Phase.IsEmpty() &&
        !State.BoardBoundsInches.bIsValid && State.Terrain.IsEmpty() && State.Objectives.IsEmpty() &&
        State.Models.IsEmpty() && State.UnplacedModelCount == 0 && State.LastHttpStatus == 0 &&
        State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() && State.ProjectionVersion == 0 &&
        State.SessionRevision == -1 && State.ProjectionRevision == -1;
}

bool Roster(const FLiveCoreState& State, const FWarlord& Hero, bool bRevealed)
{
    const auto* Row = State.PublicArmyRosters.FindByPredicate([&](const auto& Item)
        { return Exact(Item.PlayerId, Hero.Player) && Exact(Item.ArmyId, Hero.Army); });
    const bool bVisible = bRevealed || Exact(State.ViewerPlayerId, Hero.Player);
    if (!Row || !Exact(Row->FactionId, TEXT("emperors-children")) || Row->UnitSelectionIds.Num() != 1 ||
        !Exact(Row->UnitSelectionIds[0], TEXT("fulgrim")) || !Row->Warlord || Row->Warlord->ModelIndex != 1 ||
        !Exact(Row->Warlord->UnitSelectionId, Row->UnitSelectionIds[0]) ||
        !Exact(Row->Warlord->ModelProfileId, TEXT("000004077:fulgrim-epic-hero")) ||
        Row->bAttachmentsDisclosed != bVisible || Row->bStartingCargoDisclosed != bVisible ||
        !Row->Attachments.IsEmpty() || !Row->StartingCargo.IsEmpty() || !Row->Enhancements.IsEmpty())
    { return false; }
    const auto& Ids = Row->DetachmentIds;
    return Exact(Hero.Player, PlayerA)
        ? Ids.Num() == 1 && Exact(Ids[0], TEXT("coterie-of-the-conceited"))
        : Ids.Num() == 2 && Exact(Ids[0], TEXT("court-of-the-phoenician")) && Exact(Ids[1], TEXT("spectacle-of-slaughter"));
}

bool Placed(const FLiveCoreState& State, const FWarlord& Hero, bool bBattle)
{
    const auto* Model = State.Models.FindByPredicate([&](const auto& Item) { return Exact(Item.Id, Hero.Model); });
    // Unit membership and wounds are populated by the battle inspector only.
    return Model && Exact(Model->OwnerPlayerId, Hero.Player) && !Model->Rectangle && !Model->Ellipse &&
        FMath::IsNearlyEqual(Model->RadiusInches, 65.0 / 25.4, 1.e-9) &&
        Model->PositionInches.Equals(FVector(Hero.X, Hero.Y, 0), 1.e-9) && Model->FacingDegrees == Hero.Facing &&
        (!bBattle || (Exact(Model->PlacedUnitId, Hero.Unit) && Model->Wounds &&
            Model->Wounds->Starting == 16 && Model->Wounds->Remaining == 16));
}

bool SameObjectives(const FLiveCoreState& State, TArray<FLiveCoreObjective>& Baseline)
{
    if (State.Objectives.Num() != 6) { return false; }
    if (Baseline.IsEmpty()) { Baseline = State.Objectives; }
    for (const auto& Old : Baseline)
    {
        if (!State.Objectives.ContainsByPredicate([&](const auto& Current)
        {
            return Exact(Current.Id, Old.Id) && Exact(Current.Role, Old.Role) &&
                Current.PositionInches == Old.PositionInches && Current.RadiusInches == Old.RadiusInches;
        })) { return false; }
    }
    return true;
}

bool MatchesLayout(const FLiveCoreState& State, ELayout Layout)
{
    // B and C have the same counts. Check the issued geometry and IDs too.
    const FString Prefix = Layout == ELayout::C ? TEXT("purge-the-foe-vs-disruption-layout-3-") :
        TEXT("purge-the-foe-vs-disruption-layout-2-");
    const FString TerrainPrefix = Prefix + TEXT("terrain-area-");
    if (!CanShowDeploymentZones(State, State.SessionId, State.ViewerPlayerId, State.ProjectionVersion) ||
        DeploymentZoneTransforms(State, PlayerA).Num() != 6 || DeploymentZoneTransforms(State, PlayerB).Num() != 6)
    { return false; }
    // Check both players' issued rings on every delivery, including after
    // each handoff. Core reverses the Layout B mission rings on projection.
    const auto& Zones = State.DeploymentZones.GetValue();
    if (!Exact(Zones.A.Id, Prefix + TEXT("attacker")) || !Exact(Zones.A.OwnerPlayerId, PlayerA) ||
        !Exact(Zones.B.Id, Prefix + TEXT("defender")) || !Exact(Zones.B.OwnerPlayerId, PlayerB))
    { return false; }
    if (State.Terrain.Num() != 30 || State.Objectives.Num() != 6) { return false; }
    for (const auto& Feature : State.Terrain)
    {
        if (!Feature.Id.StartsWith(TerrainPrefix, ESearchCase::CaseSensitive)) { return false; }
    }
    const auto At = [&](const TCHAR* Suffix, double X, double Y)
    {
        return State.Objectives.ContainsByPredicate([&](const auto& Item)
        {
            return Exact(Item.Id, Prefix + Suffix) && Item.PositionInches.Equals(FVector(X, Y, 0), 1.e-6);
        });
    };
    if (Layout == ELayout::B)
    {
        return Zones.A.PolygonInches == TArray<FVector2D>{{0, 40}, {22, 40}, {22, 48}, {44, 48}, {44, 60}, {0, 60}} &&
            Zones.B.PolygonInches == TArray<FVector2D>{{44, 20}, {22, 20}, {22, 12}, {0, 12}, {0, 0}, {44, 0}} &&
            At(TEXT("attacker-home-01"), 17.44, 49.02) && At(TEXT("defender-home-01"), 26.68, 11.3) &&
            At(TEXT("central-01"), 21.97, 33.75) && At(TEXT("central-02"), 22.14, 26.21) &&
            At(TEXT("expansion-01"), 34.99, 42.95) && At(TEXT("expansion-02"), 9.1, 17.03);
    }
    return Zones.A.PolygonInches == TArray<FVector2D>{{0, 0}, {8, 0}, {8, 30}, {14, 30}, {14, 60}, {0, 60}} &&
        Zones.B.PolygonInches == TArray<FVector2D>{{44, 60}, {36, 60}, {36, 30}, {30, 30}, {30, 0}, {44, 0}} &&
        At(TEXT("attacker-home-01"), 8.56, 50.1) && At(TEXT("defender-home-01"), 35.34, 9.9) &&
        At(TEXT("central-01"), 26.09, 32.69) && At(TEXT("central-02"), 18.16, 27.29) &&
        At(TEXT("expansion-01"), 25.19, 50.06) && At(TEXT("expansion-02"), 18.98, 10.13);
}

class FWarlordCheck final : public IAutomationLatentCommand
{
public:
    FWarlordCheck(FAutomationTestBase* InTest, FString InEndpoint, ELayout InLayout)
        : Test(InTest), Endpoint(MoveTemp(InEndpoint)), Layout(InLayout), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session) { return Start(); }
        if (FPlatformTime::Seconds() - Started > 420.0)
        { return Finish(TEXT("Two Warlords timed out. Discard the disposable game without retrying.")); }
        const auto& State = Session->GetState();
        if (bStale || Requests.bUnexpected) { return Finish(TEXT("Unexpected HTTP request or stale presentation.")); }
        if (State.bBusy) { return false; }
        if (!CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !Exact(State.ViewerPlayerId, Viewer) ||
            !Exact(State.Endpoint, Endpoint) || Session->CanCreateWarlords())
        { return Finish(TEXT("Expected a verified HTTP 200 player projection on the dedicated host.")); }

        if (Id.IsEmpty())
        {
            const FString Prefix = TEXT("session-unreal-live-");
            FGuid Suffix;
            if (StartupRequests != 4 || !Committed(State) || State.AcceptedActionCount != 0 ||
                !State.SessionId.StartsWith(Prefix, ESearchCase::CaseSensitive) || State.SessionId.Len() != Prefix.Len() + 32 ||
                !FGuid::ParseExact(State.SessionId.Right(32), EGuidFormats::Digits, Suffix))
            { return Finish(TEXT("Expected one fresh preset creation and committed administrator start.")); }
            Id = State.SessionId;
            Requests.Observe(*Session, Id);
        }
        if (!Exact(State.SessionId, Id) ||
            !FLiveCoreSnap494TestAccess::SameGame(*Session, Id.RightChop(FCString::Strlen(TEXT("session-")))))
        { return Finish(TEXT("The original game identity changed.")); }
        if (bAwaiting)
        {
            if (Requests.ReceiptStatus != 200 || Requests.ReceiptRevision <= Before ||
                Requests.ReceiptRevision != State.ProjectionRevision || State.ProjectionVersion <= Delivery ||
                Exact(State.RequestId, Previous) || !Committed(State) || State.AcceptedActionCount != LocalCount + 1)
            { return Finish(TEXT("Expected one committed HTTP 200 command and its fresh same-viewer projection.")); }
            ++Completed;
            ++LocalCount;
            bAwaiting = false;
        }
        else if (Handoffs && !NoReceipt(State))
        { return Finish(TEXT("A fresh viewer inherited another player's action count or command receipt.")); }
        if (Requests.Posts != Completed || Requests.ProjectionsAfterPost != Completed + Handoffs ||
            Requests.RequestsSeen != 2 * (Completed + Handoffs))
        { return Finish(TEXT("Unexpected command, metadata or projection count.")); }
        if (!CheckProjection(State))
        { return Finish(TEXT("Unexpected phase, mission visibility, public roster, points or Warlord placement.")); }

        if (!MatchesLayout(State, Layout))
        { return Finish(TEXT("Deployment outlines, terrain or objectives differ from the reviewed layout.")); }
        if (Layout == ELayout::C && Completed >= 4) { return FirstDeployment(State); }
        if (Completed >= Count - 1) { return Command(State); }
        const auto& Next = Steps[Completed];
        if (!Exact(Viewer, Next.Actor->Player))
        {
            const bool bSecret = Completed < 4;
            if (State.DecisionPresentation != (bSecret ? Presentation::Hidden : Presentation::OtherActor) ||
                !Exact(State.RequestType, bSecret ? TEXT("hidden_decision") : Next.Request) ||
                State.RequestId.IsEmpty() != bSecret || State.Deployment || !State.Options.IsEmpty())
            { return Finish(TEXT("An outgoing viewer saw the wrong waiting state or opposing controls.")); }
            return Handoff(Next.Actor->Player);
        }
        return Submit(State, Next);
    }

private:
    bool Start()
    {
        Session = FLiveCoreSession::Create();
        Session->OnChanged.BindLambda([this]() { Observe(); });
        FLiveCoreWarlordReview Review;
        if (!Review.Begin(*Session, Endpoint) || !Review.IsOpen() || !Exact(Review.GetEndpoint(), Endpoint) ||
            Review.GetLayout() != ELayout::B)
        { return Finish(TEXT("The opt-in Two Warlords review was unavailable.")); }
        if (Layout == ELayout::C && (!Review.SelectLayout(ELayout::C) || Review.GetLayout() != ELayout::C))
        { return Finish(TEXT("Could not preview Layout C.")); }
        Review.Cancel();
        if (Review.Confirm(*Session) || Review.IsOpen() || !Review.GetEndpoint().IsEmpty() ||
            Session->GetState().bBusy || StartupRequests || !Review.Begin(*Session, Endpoint) ||
            Review.GetLayout() != ELayout::B)
        { return Finish(TEXT("Cancel must reopen on default Layout B without a request.")); }
        if ((Layout == ELayout::C && !Review.SelectLayout(ELayout::C)) || Review.GetLayout() != Layout ||
            !Review.IsOpen() || !Exact(Review.GetEndpoint(), Endpoint) || Session->GetState().bBusy || StartupRequests)
        { return Finish(TEXT("The chosen layout must remain local until confirmation.")); }
        if (!Review.Confirm(*Session) || Review.Confirm(*Session) || Review.IsOpen() ||
            !Session->GetState().bBusy || StartupRequests != 1 || Session->CanCreateWarlords())
        { return Finish(TEXT("Expected one locked creation after confirmation.")); }
        return false;
    }

    void Observe()
    {
        const auto& State = Session->GetState();
        if (Id.IsEmpty())
        {
            if (!State.bBusy) { return; }
            // Each new dispatch exposes the preceding response before the next GET replaces it.
            // Catalog, create, administrator start, then A's first projection.
            constexpr int32 PriorStatus[] = {0, 200, 201, 200};
            bStale |= StartupRequests >= 4 || State.LastHttpStatus != PriorStatus[StartupRequests] ||
                (StartupRequests == 2 && (!State.bHasSession || State.SessionRevision != 0)) ||
                (StartupRequests == 3 && (!Committed(State) || State.SessionRevision != -1));
            ++StartupRequests;
            return;
        }
        if (State.bHandoffPending) { bStale |= !Curtain(State, Viewer); }
        else if (!Exact(State.ViewerPlayerId, Viewer) || (State.bBusy && (!bAwaiting || !Retired(State))))
        { bStale = true; }
        if (bAwaiting) { Requests.CaptureReceipt(State, Completed + 1); }
    }

    bool CheckProjection(const FLiveCoreState& State) const
    {
        const bool bCommand = Completed >= Count - 1;
        const bool bSelected = Completed >= (Exact(Viewer, PlayerA) ? 1 : 2);
        const int32 PlacedCount = bCommand ? 2 : (Completed >= 6 ? 1 : 0);
        const auto& Points = State.PublicPoints;
        const TCHAR* Phase = Completed < 2 ? TEXT("setup / select_secondary_missions") :
            Completed < 4 ? TEXT("setup / declare_battle_formations") :
            bCommand ? TEXT("battle / command") : TEXT("setup / deploy_armies");
        return Exact(State.Phase, Phase) && State.TacticalCards.IsEmpty() &&
            Exact(State.MissionSummary, bSelected ? TEXT("fixed: assassination, bring_it_down") : TEXT("")) &&
            State.bHasPublicArmyRosters && State.PublicArmyRosters.Num() == 2 &&
            Roster(State, A, Completed >= 4) && Roster(State, B, Completed >= 4) &&
            State.BoardBoundsInches.Min == FVector2D(0, 0) && State.BoardBoundsInches.Max == FVector2D(44, 60) &&
            State.Models.Num() == PlacedCount && State.UnplacedModelCount == 2 - PlacedCount &&
            (!PlacedCount || Placed(State, B, bCommand)) &&
            (!bCommand || (Placed(State, A, true) && PlacedUnitRows(State).Num() == 2)) &&
            Points && !Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty() &&
            Points->CommandA == 0 && Points->CommandB == 0 && Points->VictoryA == 0 && Points->VictoryB == 0 &&
            !State.Punishment && !State.AbilityModes && !State.Unshakeable && !State.OtherUnshakeable &&
            (Completed == Count || (!State.CoteriePledge && !LiveCoreProtocol::CanReviewPledge(State)));
    }

    bool Handoff(const TCHAR* Target)
    {
        Viewer = Target;
        const auto& State = Session->GetState();
        if (!LiveCoreSnap494Integration::PrivateHandoff(*Session, State, Target) || !Curtain(State, Target) ||
            State.bBusy || Session->CanBeginPlayerHandoff() || Requests.RequestsSeen != 2 * (Completed + Handoffs))
        { return Finish(TEXT("The privacy curtain retained player data or sent a request before Ready.")); }
        ++Handoffs;
        LocalCount = 0;
        Session->ContinuePlayerHandoff();
        if (!State.bBusy || !Curtain(State, Target) || Requests.Posts != Completed)
        { return Finish(TEXT("Ready must keep the curtain up while opening the next viewer.")); }
        return false;
    }

    bool Submit(const FLiveCoreState& State, const FStep& Next)
    {
        auto& Seen = Exact(Viewer, PlayerA) ? SeenA : SeenB;
        auto& Last = Exact(Viewer, PlayerA) ? LastA : LastB;
        if (!Exact(Viewer, Next.Actor->Player) || !Exact(State.RequestType, Next.Request) ||
            State.RequestId.IsEmpty() || Seen.Contains(State.RequestId) || State.ProjectionRevision <= Last)
        { return Finish(TEXT("Expected a new request for the current actor.")); }
        Before = State.ProjectionRevision;
        Last = Before;
        Delivery = State.ProjectionVersion;
        Previous = State.RequestId;
        Seen.Add(Previous);
        Requests.ReceiptStatus = -1;
        Requests.ReceiptRevision = -1;
        bAwaiting = true;
        if (Next.Option)
        {
            const int32 Index = State.Options.IndexOfByPredicate([&](const auto& Option)
                { return Option.bAvailable && Exact(Option.Id, Next.Option); });
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Deployment || Index == INDEX_NONE ||
                !State.HasAvailableOption(Next.Option) || State.FiniteOptionLabel(Index).IsEmpty())
            { return Finish(TEXT("Expected a current issued finite option.")); }
            const FString Issued = State.Options[Index].Id;
            Session->SelectOfferedOption(Issued);
        }
        else
        {
            if (!State.Deployment || State.DecisionPresentation != Presentation::Deployment || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected the selected Warlord's placement editor.")); }
            const auto Offer = State.Deployment.GetValue();
            const auto& Hero = *Next.Actor;
            if (Offer.Action != ELiveCoreGroundAction::Deployment || !Exact(Offer.SessionId, Id) ||
                !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer.GameId) || !Exact(Offer.RequestId, Previous) ||
                Offer.Revision != Before || !Exact(Offer.PlayerId, Viewer) || !Exact(Offer.ArmyId, Hero.Army) ||
                !Exact(Offer.UnitId, Hero.Unit) || Offer.Members.Num() != 1 || !Exact(Offer.Members[0].ModelId, Hero.Model))
            { return Finish(TEXT("The issued placement does not match this viewer's Warlord.")); }
            const FLiveCoreDeploymentPose Pose{Offer.Members[0].ModelId, FVector2D(Hero.X, Hero.Y), Hero.Facing};
            if (!Session->SubmitDeployment(Offer, {Pose}))
            { return Finish(TEXT("The single-model placement did not dispatch.")); }
        }
        if (!State.bBusy || !Retired(State) || Session->CanBeginPlayerHandoff() || Session->CanRefresh() ||
            Requests.bUnexpected || Requests.Posts != Completed + 1)
        { return Finish(TEXT("Dispatch must retire the current controls and send just one player command.")); }
        return false;
    }

    bool FirstDeployment(const FLiveCoreState& State)
    {
        const FStep& First = Steps[4];
        if (Completed != 4 || SeenA.Num() != 2 || SeenB.Num() != 2 || State.Deployment ||
            !Exact(State.RequestType, First.Request) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected B's first unit selection after four commands and no placement.")); }
        if (Exact(Viewer, PlayerA))
        {
            if (State.DecisionPresentation != Presentation::OtherActor || !State.Options.IsEmpty() ||
                !State.FiniteOptionLabel(0).IsEmpty() || State.ProjectionRevision <= LastA || SeenA.Contains(State.RequestId))
            { return Finish(TEXT("A must wait without B's deployment controls.")); }
            return Handoff(PlayerB);
        }
        if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 1 ||
            !Exact(State.Options[0].Id, First.Option) || !State.HasAvailableOption(First.Option) ||
            State.FiniteOptionLabel(0).IsEmpty() || State.ProjectionRevision <= LastB || SeenB.Contains(State.RequestId))
        { return Finish(TEXT("B must have exactly one issued Fulgrim deployment choice.")); }
        if (WaitingB.IsEmpty())
        {
            WaitingB = State.RequestId;
            RevisionB = State.ProjectionRevision;
            return Handoff(PlayerA);
        }
        if (Handoffs != 5 || !Exact(WaitingB, State.RequestId) || RevisionB != State.ProjectionRevision)
        { return Finish(TEXT("B's unanswered deployment request changed during the round trip.")); }
        Test->AddInfo(TEXT("Two Warlords on Layout C. Four commands and five private handoffs. ")
            TEXT("Both chose Fixed and no reserves. B's first unit selection remains unanswered."));
        return Finish(nullptr);
    }

    bool Command(const FLiveCoreState& State)
    {
        const bool bPledge = Completed == Count;
        const bool bA = Exact(Viewer, PlayerA);
        const TCHAR* Header = bA ? TEXT("PLAYER A   /   R1   /   TURN A   /   ACT A") :
            TEXT("PLAYER B   /   R1   /   TURN A   /   ACT A");
        if (!Exact(State.PlayerHeader(), Header) || !Exact(State.RequestType, bPledge ? Quantity : Order) ||
            State.RequestId.IsEmpty() || State.Deployment || State.CurrentDecline())
        { return Finish(TEXT("Expected A's first Command phase and current round-start decision.")); }
        if (!SameObjectives(State, bA ? ObjectivesA : ObjectivesB))
        { return Finish(TEXT("Expected this viewer's six original objectives throughout sequencing and the pledge.")); }
        if (!bA)
        {
            if (State.DecisionPresentation != Presentation::OtherActor || State.CoteriePledge ||
                LiveCoreProtocol::CanReviewPledge(State) || !State.Options.IsEmpty() || !State.FiniteOptionLabel(0).IsEmpty() ||
                State.ProjectionRevision <= LastB || Exact(State.RequestId, WaitingB))
            { return Finish(TEXT("B must wait for A without access to sequencing or pledge controls.")); }
            LastB = State.ProjectionRevision;
            WaitingB = State.RequestId;
            return Handoff(PlayerA);
        }
        if (bPledge)
        {
            const auto& Offer = State.CoteriePledge;
            if (!Offer || State.DecisionPresentation != Presentation::CoteriePledge || !State.Options.IsEmpty() ||
                !LiveCoreProtocol::CanReviewPledge(State) || !Exact(Offer->SessionId, Id) || !Exact(Offer->ViewerId, PlayerA) ||
                !FLiveCoreSnap494TestAccess::SameGame(*Session, Offer->GameId) || !Exact(Offer->RequestId, State.RequestId) ||
                Offer->Revision != State.ProjectionRevision || Offer->ProjectionVersion != State.ProjectionVersion ||
                Offer->Round != 1 || !Exact(Offer->UnitId, A.Unit) || !Exact(Offer->ModelId, A.Model) ||
                !Exact(Offer->Label, TEXT("Pledge enemy units destroyed this battle round")))
            { return Finish(TEXT("Expected A's real round-one quantity editor for the Coterie Warlord.")); }
        }
        else
        {
            const int32 Index = State.Options.IndexOfByPredicate([](const auto& Option)
                { return Exact(Option.Id, PledgeFirst); });
            if (State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 2 ||
                Index == INDEX_NONE || !State.Options[Index].bAvailable || !State.Options[1 - Index].bAvailable ||
                !Exact(State.FiniteOptionLabel(Index), TEXT("Pledges to the Dark Prince")))
            { return Finish(TEXT("Expected A's two issued sequencing choices including the mandatory pledge.")); }
        }
        // Check each offer in both viewer streams. Only compare the returning A
        // view to A's own saved identity and visible-event count.
        if (WaitingA.IsEmpty())
        {
            WaitingA = State.RequestId;
            RevisionA = State.ProjectionRevision;
            return Handoff(PlayerB);
        }
        if (!Exact(State.RequestId, WaitingA) || State.ProjectionRevision != RevisionA)
        { return Finish(TEXT("A's unanswered request changed during the round trip.")); }
        WaitingA.Reset();
        if (!bPledge) { return Submit(State, Steps[Completed]); }
        if (Handoffs != 8 || SeenA.Num() != 5 || SeenB.Num() != 4 || SeenA.Contains(State.RequestId))
        { return Finish(TEXT("Expected nine distinct player commands and eight private handoffs.")); }
        Test->AddInfo(TEXT("Created Two Warlords on 49.4. Nine player commands committed. Both Warlords have ")
            TEXT("16 wounds, each player has 0 CP and 0 VP, and A's round-one pledge remains unanswered."));
        return Finish(nullptr);
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error)
        {
            Test->AddError(FString::Printf(TEXT("After %d player commands and %d handoffs (HTTP %d). %s"),
                Completed, Handoffs, Session->GetState().LastHttpStatus, Error));
        }
        Session->Shutdown();
        if (Session->GetState().DeploymentZones) { Test->AddError(TEXT("Shutdown retained deployment zones.")); }
        return true;
    }

    FAutomationTestBase* Test;
    FString Endpoint, Id, Previous, WaitingA, WaitingB;
    ELayout Layout;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    const TCHAR* Viewer = PlayerA;
    TSet<FString> SeenA, SeenB;
    TArray<FLiveCoreObjective> ObjectivesA, ObjectivesB;
    int32 Completed = 0, Handoffs = 0, LocalCount = 0, StartupRequests = 0;
    int64 Before = -1, LastA = -1, LastB = -1, RevisionA = -1, RevisionB = -1;
    uint64 Delivery = 0;
    bool bAwaiting = false, bStale = false;
};

bool Run(FAutomationTestBase& Test, ELayout Layout)
{
    const FString Endpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_LIVE_CORE_TEST_URL"));
    FString Valid, Error;
    if (LiveCoreProtocol::ParseCoreProfile(FCommandLine::Get()) != LiveCoreProtocol::ECoreProfile::Core494 ||
        !LiveCoreProtocol::ValidateEndpoint(Endpoint, Valid, Error) || Valid != TEXT("http://127.0.0.1:19159"))
    { Test.AddError(TEXT("Set WH_LIVE_CORE_TEST_URL for dedicated loopback Core 49.4.0 on port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWarlordCheck(&Test, Valid, Layout));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWarlord494RealTest,
    "Warhammer.LiveCore.Setup.Warlord494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreWarlord494RealTest::RunTest(const FString&)
{
    return LiveCoreWarlord494Integration::Run(*this, FLiveCoreWarlordReview::ELayout::B);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFields494RealTest,
    "Warhammer.LiveCore.Setup.Fields494", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreFields494RealTest::RunTest(const FString&)
{
    return LiveCoreWarlord494Integration::Run(*this, FLiveCoreWarlordReview::ELayout::C);
}
#endif
