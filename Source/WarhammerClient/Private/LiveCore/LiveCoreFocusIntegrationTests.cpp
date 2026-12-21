#include "LiveCore/LiveCoreGrid.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreZones.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LiveCore/LiveCoreSnap494TestAccess.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p3_focus.py stops at A's first Movement unit choice. Only the
// explicit selection below may advance this disposable session.
class FMovementFocusSessionCheck final : public IAutomationLatentCommand
{
public:
    FMovementFocusSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Requests.Observe(*Session, Id);
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Movement focus test timed out. Discard this disposable game.")); }

        if (Requests.bUnexpected || Requests.Posts != (Step == EStep::Actions ? 1 : 0))
        { return Finish(TEXT("Only the explicit placed squad selection may send a command.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || State.Models.Num() != 10 || State.UnplacedModelCount != 4)
        { return Finish(TEXT("Expected a verified player view with ten placed and four unplaced models.")); }
        if (Step != EStep::Actions && (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome))
        { return Finish(TEXT("Local focus, refresh and handoff must leave the game untouched.")); }
        if (Step != EStep::Open && !BoardMatches(State))
        { return Finish(TEXT("A model changed before any movement action.")); }

        if (!Warhammer::LiveCore::CanShowBoardGrid(State, Id, State.ViewerPlayerId, State.ProjectionVersion) ||
            Warhammer::LiveCore::BoardGridTransforms(State, 1).Num() != 102 ||
            Warhammer::LiveCore::BoardGridTransforms(State, 5).Num() != 19)
        { return Finish(TEXT("Each delivered view must support both grid spacings on the same board.")); }

        if (!CheckZones(State))
        { return Finish(TEXT("Both current deployment outlines must match the prepared board.")); }

        if (!CheckHover(State))
        { return Finish(TEXT("Expected transient inspection of the first model in this viewer's current delivery.")); }

        if (!CheckRoster(State))
        { return Finish(TEXT("Expected two inspectable placed squads and no stale selection.")); }

        switch (Step)
        {
        case EStep::Open:
            if (!CheckUnitFocus(State)) { return Finish(TEXT("Expected A's five infantry and two reserve choices.")); }
            Originals = State.Models;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            RequestA = State.RequestId;
            // Check the same notification the scene uses to drop cached indices,
            // even for a refresh with no change to the Core revision.
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Requests.CaptureReceipt(Current);
                bCleared = Current.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
                    Current.RequestId.IsEmpty() && Current.Options.IsEmpty() && !Warhammer::LiveCore::CanInspect(Current) &&
                    LastHover.Details(Current).IsEmpty() &&
                    !Warhammer::LiveCore::CanShowBoardGrid(Current, Id, Current.ViewerPlayerId, Current.ProjectionVersion) &&
                    Warhammer::LiveCore::BoardGridTransforms(Current, 1).IsEmpty() &&
                    !Current.DeploymentZones.IsSet() &&
                    !Warhammer::LiveCore::CanShowDeploymentZones(Current, Id, Current.ViewerPlayerId, Current.ProjectionVersion) &&
                    Warhammer::LiveCore::DeploymentZoneTransforms(Current, TEXT("player-a")).IsEmpty() &&
                    Warhammer::LiveCore::DeploymentZoneTransforms(Current, TEXT("player-b")).IsEmpty() &&
                    Warhammer::LiveCore::PlacedUnitRows(Current).IsEmpty() &&
                    Warhammer::LiveCore::InspectPlacedUnit(Current, LastRow, INDEX_NONE) == INDEX_NONE &&
                    NoFocus(Current);
            });
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !bCleared) { return Finish(TEXT("Refresh retained stale focus.")); }
            return false;

        case EStep::Refreshed:
            if (State.ProjectionVersion <= DeliveryA || !SameOffer(State) ||
                Warhammer::LiveCore::CanShowBoardGrid(State, Id, State.ViewerPlayerId, DeliveryA) ||
                Warhammer::LiveCore::CanShowDeploymentZones(State, Id, State.ViewerPlayerId, DeliveryA))
            { return Finish(TEXT("Expected fresh focus bindings for the same A request after refresh.")); }
            return Handoff(TEXT("player-b"), EStep::OtherViewer);

        case EStep::OtherViewer:
            if (!State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) ||
                !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || !NoFocus(State))
            { return Finish(TEXT("B must see the board without A's unit controls or focus.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);

        case EStep::Returned:
        {
            if (!SameOffer(State)) { return Finish(TEXT("Expected A's original unit choices on return.")); }
            if (Requests.Posts || Requests.bUnexpected) { return Finish(TEXT("Reserve inspection sent a command.")); }
            const FString OfferedId = State.Options[SquadIndex].Id;
            Step = EStep::Actions;
            bCleared = false;
            Session->SelectOfferedOption(OfferedId);
            if (!State.bBusy || !bCleared) { return Finish(TEXT("Unit dispatch retained stale focus.")); }
            return false;
        }
        case EStep::Actions:
            if (!State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) || State.ProjectionRevision <= RevisionA ||
                Requests.ReceiptStatus != 200 || Requests.ReceiptRevision != State.ProjectionRevision ||
                Requests.ProjectionsAfterPost != 1 ||
                !State.bLastCommandHasOutcome || !State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 1 || !State.RequestType.Equals(TEXT("select_movement_action"), ESearchCase::CaseSensitive) ||
                State.Options.Num() != 3 || State.RequestId.IsEmpty() || State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || !NoFocus(State) ||
                Choice(State, TEXT("normal_move")) == INDEX_NONE || Choice(State, TEXT("advance")) == INDEX_NONE ||
                Choice(State, TEXT("remain_stationary")) == INDEX_NONE)
            { return Finish(TEXT("Expected one accepted unit selection and A's movement actions without unit focus.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Movement focus test stage."));
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Actions };

    static int32 Choice(const FLiveCoreState& State, const TCHAR* Expected)
    {
        return State.Options.IndexOfByPredicate([Expected](const FLiveCoreOption& Item)
            { return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive); });
    }

    static bool Reserve(const FLiveCoreState& State, const TCHAR* Expected, int32 Count)
    {
        const int32 Index = Choice(State, Expected);
        if (Index == INDEX_NONE) { return false; }
        const auto& Unit = State.Options[Index].OfferedUnit;
        if (!Unit.IsSet() || Unit->Location != ELiveCoreUnitLocation::Reserve || Unit->ModelIds.Num() != Count ||
            !Warhammer::LiveCore::FocusMembers(State, Index).IsEmpty()) { return false; }
        for (const FString& Member : Unit->ModelIds)
        {
            if (Member.IsEmpty() || State.Models.ContainsByPredicate([&Member](const FLiveCoreModel& Model)
                { return Member.Equals(Model.Id, ESearchCase::CaseSensitive); })) { return false; }
        }
        return true;
    }

    bool PreviousReservesStale(const FLiveCoreState& State) const
    {
        for (const auto& Row : LastReserves)
        {
            if (Warhammer::LiveCore::InspectReserveUnit(State, Row) != INDEX_NONE) { return false; }
        }
        return true;
    }

    bool CheckReserveRows(const FLiveCoreState& State)
    {
        using namespace Warhammer::LiveCore;
        auto Rows = ReserveUnitRows(State);
        if (Rows.Num() != 2 || !PreviousReservesStale(State)) { return false; }
        // The fixture has one placed option. Keep the two reserves in issued order.
        int32 Next = 0;
        for (int32 Index = 0; Index < State.Options.Num(); ++Index)
        {
            if (Index == SquadIndex) { continue; }
            const auto& Option = State.Options[Index];
            if (!Rows.IsValidIndex(Next) || !Option.OfferedUnit) { return false; }
            const auto& Row = Rows[Next++];
            const auto& Members = Option.OfferedUnit->ModelIds;
            if (!Row.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
                !Row.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
                !Row.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
                !Row.UnitId.Equals(Option.Id, ESearchCase::CaseSensitive) ||
                !Row.OptionId.Equals(Option.Id, ESearchCase::CaseSensitive) ||
                !Row.Label.Equals(Option.Label, ESearchCase::CaseSensitive) ||
                Row.Revision != State.ProjectionRevision || Row.ProjectionVersion != State.ProjectionVersion ||
                Row.OptionIndex != Index || Row.ModelIds.Num() != Members.Num()) { return false; }
            for (int32 Member = 0; Member < Members.Num(); ++Member)
            {
                if (!Row.ModelIds[Member].Equals(Members[Member], ESearchCase::CaseSensitive)) { return false; }
            }
            const int32 Focus = InspectReserveUnit(State, Row);
            if (Focus != Index || !FocusMembers(State, Focus).IsEmpty()) { return false; }
        }
        LastReserves = MoveTemp(Rows);
        return Next == LastReserves.Num();
    }

    bool CheckZones(const FLiveCoreState& State) const
    {
        using namespace Warhammer::LiveCore;
        if (!State.DeploymentZones.IsSet() || !CanShowDeploymentZones(State, Id, State.ViewerPlayerId, State.ProjectionVersion) ||
            State.BoardBoundsInches.Min != FVector2D(0, 0) || State.BoardBoundsInches.Max != FVector2D(44, 60))
        { return false; }
        const auto& Pair = State.DeploymentZones.GetValue();
        // These assignments belong to the pinned disposable session fixture.
        // Both views must independently deliver the same world rectangles.
        return Pair.SessionId.Equals(Id, ESearchCase::CaseSensitive) &&
            Pair.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) &&
            Pair.Revision == State.ProjectionRevision && Pair.ProjectionVersion == State.ProjectionVersion &&
            Pair.A.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Pair.A.Id.Equals(TEXT("take-and-hold-vs-purge-the-foe-layout-3-attacker"), ESearchCase::CaseSensitive) &&
            Pair.A.BoundsInches.Min == FVector2D(0, 42) && Pair.A.BoundsInches.Max == FVector2D(44, 60) &&
            Pair.B.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
            Pair.B.Id.Equals(TEXT("take-and-hold-vs-purge-the-foe-layout-3-defender"), ESearchCase::CaseSensitive) &&
            Pair.B.BoundsInches.Min == FVector2D(0, 0) && Pair.B.BoundsInches.Max == FVector2D(44, 18) &&
            DeploymentZoneTransforms(State, TEXT("player-a")).Num() == 4 &&
            DeploymentZoneTransforms(State, TEXT("player-b")).Num() == 4;
    }

    Warhammer::LiveCore::FBoardHover LastHover;

    bool CheckHover(const FLiveCoreState& State)
    {
        if (!LastHover.Details(State).IsEmpty() || !LastHover.Update(State, 0)) { return false; }
        const auto& First = State.Models[0];
        const FString Text = LastHover.Details(State);
        return Text.Contains(First.Id, ESearchCase::CaseSensitive) &&
            Text.Contains(First.OwnerPlayerId, ESearchCase::CaseSensitive) && !LastHover.Update(State, 0);
    }

    bool CheckRoster(const FLiveCoreState& State)
    {
        using namespace Warhammer::LiveCore;
        if (Step != EStep::Open && InspectPlacedUnit(State, LastRow, INDEX_NONE) != INDEX_NONE) { return false; }
        const auto Rows = PlacedUnitRows(State);
        if (Rows.Num() != 2 || Rows[0].Members.Num() != 5 || Rows[1].Members.Num() != 5) { return false; }
        TSet<int32> Seen;
        for (int32 Side = 0; Side < Rows.Num(); ++Side)
        {
            const auto& Row = Rows[Side];
            if (Row.Members.Num() != 5 || Row.ModelIds.Num() != 5 ||
                !Row.OwnerPlayerId.Equals(Side == 0 ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
                InspectPlacedUnit(State, Row, INDEX_NONE) != Row.Members[0] ||
                InspectPlacedUnit(State, Row, Rows[1 - Side].Members.Last()) != Row.Members[0]) { return false; }
            for (int32 Member = 0; Member < Row.Members.Num(); ++Member)
            {
                const int32 Index = Row.Members[Member];
                if (!State.Models.IsValidIndex(Index) || Seen.Contains(Index) ||
                    InspectPlacedUnit(State, Row, Index) != Index) { return false; }
                Seen.Add(Index);
                const auto& Model = State.Models[Index];
                if (!Model.Id.Equals(Row.ModelIds[Member], ESearchCase::CaseSensitive) ||
                    !Model.OwnerPlayerId.Equals(Row.OwnerPlayerId, ESearchCase::CaseSensitive) ||
                    !Model.PlacedUnitId.Equals(Row.UnitId, ESearchCase::CaseSensitive)) { return false; }
                const bool bOffered = Side == 0 && Step != EStep::OtherViewer && Step != EStep::Actions;
                if (FocusForModel(State, Index) != (bOffered ? Choice(State, TEXT("army-alpha:scout-redeploy-unit")) : INDEX_NONE))
                { return false; }
            }
        }
        LastRow = Rows[0];
        return Seen.Num() == State.Models.Num();
    }

    Warhammer::LiveCore::FPlacedUnitRow LastRow;

    bool CheckUnitFocus(const FLiveCoreState& State)
    {
        SquadIndex = Choice(State, TEXT("army-alpha:scout-redeploy-unit"));
        if (!State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.RequestId.IsEmpty() ||
            State.Options.Num() != 3 || SquadIndex == INDEX_NONE ||
            !Reserve(State, TEXT("army-alpha:deep-strike-unit"), 3) ||
            !Reserve(State, TEXT("army-alpha:strategic-reserve-unit"), 1)) { return false; }
        const auto& Squad = State.Options[SquadIndex].OfferedUnit;
        const auto Members = Warhammer::LiveCore::FocusMembers(State, SquadIndex);
        if (!Squad.IsSet() || Squad->Location != ELiveCoreUnitLocation::Battlefield ||
            Squad->ModelIds.Num() != 5 || Members.Num() != 5) { return false; }
        int32 Friendly = 0;
        for (int32 Index = 0; Index < State.Models.Num(); ++Index)
        {
            const auto& Model = State.Models[Index];
            const bool bFriendly = Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive);
            if (!bFriendly && !Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) { return false; }
            if (bFriendly) { ++Friendly; }
            const bool bListed = Squad->ModelIds.ContainsByPredicate([&Model](const FString& Member)
                { return Member.Equals(Model.Id, ESearchCase::CaseSensitive); });
            if (bListed != bFriendly || Members.Contains(Index) != bFriendly ||
                Warhammer::LiveCore::FocusForModel(State, Index) != (bFriendly ? SquadIndex : INDEX_NONE))
            { return false; }
        }
        return Friendly == 5 && CheckReserveRows(State);
    }

    bool SameOffer(const FLiveCoreState& State)
    {
        return State.ProjectionRevision == RevisionA && State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) &&
            CheckUnitFocus(State);
    }

    bool NoFocus(const FLiveCoreState& State) const
    {
        if (!Warhammer::LiveCore::ReserveUnitRows(State).IsEmpty() || !PreviousReservesStale(State) ||
            !Warhammer::LiveCore::FocusMembers(State, SquadIndex).IsEmpty()) { return false; }
        for (const auto& Option : State.Options)
        {
            if (Option.OfferedUnit.IsSet()) { return false; }
        }
        for (int32 Index = 0; Index < Originals.Num(); ++Index)
        {
            if (Warhammer::LiveCore::FocusForModel(State, Index) != INDEX_NONE) { return false; }
        }
        return true;
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        bCleared = false;
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start player handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!bCleared || !Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() || Curtain.UnplacedModelCount != 0)
        { return Finish(TEXT("Former viewer state survived the handoff curtain.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool BoardMatches(const FLiveCoreState& State) const
    {
        for (const auto& Start : Originals)
        {
            const auto* Model = State.Models.FindByPredicate([&Start](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Start.Id, ESearchCase::CaseSensitive); });
            if (!Model || !Model->OwnerPlayerId.Equals(Start.OwnerPlayerId, ESearchCase::CaseSensitive) ||
                Model->RadiusInches != Start.RadiusInches ||
                Model->FacingDegrees != Start.FacingDegrees || Model->PositionInches != Start.PositionInches)
            { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        if (Session->GetState().DeploymentZones.IsSet())
        { Test->AddError(TEXT("The closed session retained deployment zones.")); }
        return true;
    }

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    FLiveCoreSnap494TestAccess Requests;
    TArray<Warhammer::LiveCore::FReserveUnitRow> LastReserves;
    EStep Step = EStep::Open;
    TArray<FLiveCoreModel> Originals;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
    FString RequestA;
    int32 SquadIndex = INDEX_NONE;
    bool bCleared = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMovementFocusRealTest,
    "Warhammer.LiveCore.Movement.FocusSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreMovementFocusRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P3FOCUS_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3focus-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    { AddError(TEXT("Prepare a fresh disposable Movement focus game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FMovementFocusSessionCheck(this, Id));
    return true;
}
#endif
