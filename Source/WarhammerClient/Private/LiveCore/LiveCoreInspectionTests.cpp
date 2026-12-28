#include "LiveCore/LiveCoreInspection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreSession.h"
#include "Migration/E02InputPolicy.h"
#include "Misc/AutomationTest.h"

#include <limits>

namespace
{
constexpr EAutomationTestFlags InspectionFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FLiveCoreState InspectionState()
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("inspection-test-session");
    State.ViewerPlayerId = TEXT("player-a");
    State.SessionRevision = State.ProjectionRevision = 23;
    State.ProjectionVersion = 4;
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden;
    State.BoardBoundsInches = FBox2D(FVector2D(5, 5), FVector2D(45, 65));
    State.UnplacedModelCount = 13;
    State.Models.Add(FLiveCoreModel{TEXT("model:a/Issued"), TEXT("player-b"), FVector(29.25, 31.5, 2.75), 0.75, 123.875, {}});
    return State;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlacedOwnerTest,
    "Warhammer.LiveCore.Unit.Inspection.PlacedOwner", InspectionFlags)
bool FLiveCorePlacedOwnerTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    auto Friend = State.Models[0];
    Friend.Id = TEXT("second");
    Friend.OwnerPlayerId = TEXT("player-a");
    State.Models.Add(Friend);
    for (const TCHAR* Viewer : {TEXT("player-a"), TEXT("player-b")})
    {
        State.ViewerPlayerId = Viewer;
        const auto B = ModelOwnerCue(State, 0);
        const auto A = ModelOwnerCue(State, 1);
        TestTrue(TEXT("Owner follows each placed model, independent of viewer, overlap and delivery order"),
            A.StripeCount == 1 && A.Tint(false) == PlayerAColour &&
            B.StripeCount == 2 && B.Tint(false) == PlayerBColour && A.Colour != B.Colour);
        TestTrue(TEXT("Selection is green and clearing it restores each owner's colour"),
            A.Tint(true) == FLinearColor(0.16f, 1.0f, 0.28f) && A.Tint(true) == B.Tint(true) &&
            A.Tint(false) == PlayerAColour && B.Tint(false) == PlayerBColour);
        FBoardHover Hover;
        TestTrue(TEXT("Owner labels retain exact IDs and the legend requires a displayed batch"),
            Hover.Update(State, 0) && Hover.Details(State).Contains(TEXT("Player B (player-b)")) &&
            ModelSummary(State, 1).Contains(TEXT("Player A (player-a)")) &&
            ModelSummary(State, INDEX_NONE, INDEX_NONE, true).Contains(TEXT("Player A   1 stripe     Player B   2 stripes")) &&
            !ModelSummary(State, INDEX_NONE).Contains(TEXT("stripe")));
    }
    for (const TCHAR* Bad : {TEXT(""), TEXT("PLAYER-B"), TEXT("private-unknown")})
    {
        State.Models[0].OwnerPlayerId = Bad;
        const auto Unknown = ModelOwnerCue(State, 0);
        TestTrue(TEXT("Do not infer or echo an absent or unrecognized owner"),
            Unknown.StripeCount == 0 && Unknown.Colour != PlayerAColour && Unknown.Colour != PlayerBColour &&
            ModelSummary(State, 0).Contains(TEXT("Owner   Unavailable")) &&
            !ModelSummary(State, 0).Contains(TEXT("private-unknown")));
    }
    State.ViewerPlayerId = TEXT("PLAYER-A");
    TestTrue(TEXT("Unsupported viewer receives no cue"), !ModelOwnerCue(State, 1).StripeCount);
    State.ViewerPlayerId = TEXT("player-a");
    ++State.SessionRevision;
    TestTrue(TEXT("An expired delivery loses its cue"), !ModelOwnerCue(State, 1).StripeCount);
    --State.SessionRevision;
    State.bHandoffPending = true;
    TestTrue(TEXT("No cues during handoff, including a retained DTO and a stale selection"),
        !ModelOwnerCue(State, 1).StripeCount && !ModelOwnerCue(State, INDEX_NONE).StripeCount &&
        !ModelSummary(State, INDEX_NONE, INDEX_NONE, true).Contains(TEXT("stripe")) &&
        !ModelSummary(State, 1).Contains(TEXT("player-a")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOwnerStripeTest,
    "Warhammer.LiveCore.Unit.Inspection.OwnerStripes", InspectionFlags)
bool FLiveCoreOwnerStripeTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    auto& Model = State.Models[0];
    const auto Base = DisplayPoint(Model.PositionInches, State.BoardBoundsInches.GetCenter());
    const auto Centre = Base + FVector(0, 0, TokenHeightCm * 0.5);
    const auto Check = [&](double SpanInches, int32 Count)
    {
        TArray<FTransform> Stripes;
        ModelOwnerCue(State, 0).AppendStripes(Model, Centre, Stripes);
        TestEqual(TEXT("Distinct stripe count"), Stripes.Num(), Count);
        for (const auto& Strip : Stripes)
        {
            const auto Offset = Strip.GetLocation() - Base;
            const auto Half = Strip.GetScale3D() * 50.0;
            TestTrue(TEXT("Entire stripe within the narrowest diameter above the raised cap, below a pink destination"),
                (Offset.GetAbs() + Half).Size2D() < SpanInches * CmPerInch * 0.5 &&
                FMath::IsNearlyEqual(Offset.Z - Half.Z, TokenHeightCm) && Offset.Z + Half.Z < 1.8);
        }
        if (Stripes.Num() == 2)
        {
            TestTrue(TEXT("A gap separates B's two stripes"),
                Stripes[1].GetLocation().X - Stripes[0].GetLocation().X > Stripes[0].GetScale3D().X * 100.0);
        }
        TestEqual(TEXT("The raised paint is outside the pick volume"),
            PickModel(State, Base + FVector(-30, 0, TokenHeightCm + 0.02), FVector::ForwardVector), INDEX_NONE);
        TestEqual(TEXT("The original cap still picks the model"),
            PickModel(State, Centre + FVector(0, 0, 10), -FVector::UpVector), 0);
    };
    Check(1.5, 2);
    Model.RadiusInches = 0;
    Model.Rectangle = FLiveCoreRectangle{2, 5, 45};
    Model.OwnerPlayerId = TEXT("player-a");
    Check(2, 1);
    Model.Rectangle.Reset();
    Model.Ellipse = FLiveCoreEllipse{6, 3, 80};
    Model.OwnerPlayerId = TEXT("player-b");
    Check(3, 2);
    Model.OwnerPlayerId.Reset();
    Check(3, 0);
    TestEqual(TEXT("Inspection does not accept actions"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverlapCycleTest,
    "Warhammer.LiveCore.Unit.Inspection.OverlapCycle", InspectionFlags)
bool FLiveCoreOverlapCycleTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Box = State.Models[0];
    Box.Id = TEXT("model:Z/Issued");
    Box.FacingDegrees = 0;
    Box.RadiusInches = 0;
    Box.Rectangle = FLiveCoreRectangle{1, 4, 0};
    State.Models.Add(Box);
    FLiveCoreModel Oval = State.Models[0];
    Oval.Id = TEXT("model:z/Issued");
    Oval.PositionInches.Z += 1;
    Oval.FacingDegrees = 0;
    Oval.RadiusInches = 0;
    Oval.Ellipse = FLiveCoreEllipse{4, 2, 0};
    State.Models.Add(Oval);

    // The shifted board centre is (25, 35) inches. The ray enters the raised oval
    // first, then both lower caps at X = 0.7 cm relative to their shared centre.
    const FVector Base(10.795, 8.89, 6.985);
    const FVector Origin = Base + FVector(5, 0, 10);
    const FVector Direction(-1, 0, -2);
    FModelPickCycle Cycle;
    auto Click = [&](const FVector& From) { return Cycle.Pick(State, From, Direction); };
    TestEqual(TEXT("Hover sees the raised oval"), PickModel(State, Origin, Direction), 2);
    TestEqual(TEXT("First click agrees with hover"), Click(Origin), 2);
    TestEqual(TEXT("Tied caps use Z before a"), Click(Origin), 1);
    TestEqual(TEXT("Hover stays nearest"), PickModel(State, Origin, Direction), 2);
    TestEqual(TEXT("Same ordered hits after a small pointer move"), Click(Origin + FVector(0, 0.1, 0)), 0);
    TestEqual(TEXT("Wrap back to the nearest"), Click(Origin), 2);

    // At X = 1.6 cm the lower circle is hit before the box side at X = 1.27 cm.
    const FVector Shifted = Origin + FVector(0.9, 0, 0);
    TestEqual(TEXT("Same members in a new order restart at the oval"), Click(Shifted), 2);
    TestEqual(TEXT("The circle is now second"), Click(Shifted), 0);
    const FVector WithoutCircle = Origin + FVector(0, 2.1, 0);
    TestEqual(TEXT("Losing only the circle restarts at the oval"), Click(WithoutCircle), 2);
    TestEqual(TEXT("The box is still under the pointer"), Click(WithoutCircle), 1);
    TestEqual(TEXT("Returning to the original list starts fresh"), Click(Origin), 2);
    TestEqual(TEXT("Inspection stays local"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverlapPreferenceTest,
    "Warhammer.LiveCore.Unit.Inspection.OverlapPreference", InspectionFlags)
bool FLiveCoreOverlapPreferenceTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Raised = State.Models[0];
    Raised.Id = TEXT("model:b/Issued");
    Raised.PositionInches.Z += 1;
    State.Models.Add(Raised);
    const FVector Origin(10.795, 8.89, 100);
    FModelPickCycle Cycle;
    const auto Pick = [&](bool bCycle) { return Cycle.Pick(State, Origin, FVector::DownVector, bCycle); };
    int32 Hits = 0;
    const int32 Front = PickModel(State, Origin, FVector::DownVector, &Hits);
    FBoardHover Hover;
    TestTrue(TEXT("Hover sees both models, nearest first"), Front == 1 && Hits == 2 &&
        Hover.Update(State, Front, INDEX_NONE, Hits));
    TestTrue(TEXT("The count remains when the hint is disabled"),
        Hover.Details(State, true).Contains(TEXT("2 models here. Click again to cycle.")) &&
        Hover.Details(State, false).Contains(TEXT("2 models here.")) &&
        !Hover.Details(State, false).Contains(TEXT("cycle")));
    TestEqual(TEXT("Start at the front"), Pick(true), 1);
    TestEqual(TEXT("Disabling overrides the next pick"), Pick(false), 1);
    TestEqual(TEXT("Repeat stays at the front"), Pick(false), 1);
    TestEqual(TEXT("Enabling starts a new cycle"), Pick(true), 1);
    TestEqual(TEXT("Second hit"), Pick(true), 0);
    TestEqual(TEXT("Wrap to front"), Pick(true), 1);
    TestEqual(TEXT("Empty ground with cycling off"),
        Cycle.Pick(State, FVector(0, 0, 100), FVector::DownVector, false), INDEX_NONE);
    State.bHandoffPending = true;
    TestTrue(TEXT("Disabling cycling cannot bypass handoff"),
        Pick(false) == INDEX_NONE && Hover.Details(State, false).IsEmpty());
    TestEqual(TEXT("No accepted actions"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverlapResetTest,
    "Warhammer.LiveCore.Unit.Inspection.OverlapReset", InspectionFlags)
bool FLiveCoreOverlapResetTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Other = State.Models[0];
    Other.Id = TEXT("model:b/Issued");
    State.Models.Add(Other);
    const FVector Origin(10.795, 8.89, 100);
    FModelPickCycle Cycle;
    auto Click = [&]() { return Cycle.Pick(State, Origin, FVector::DownVector); };
    int32 Hits = INDEX_NONE;
    const int32 Front = PickModel(State, Origin, FVector::DownVector, &Hits);
    FBoardHover Hover;
    TestTrue(TEXT("Hover explains the overlap"), Hits == 2 && Hover.Update(State, Front, INDEX_NONE, Hits) &&
        Hover.Details(State).Contains(TEXT("2 models here.")));
    TestTrue(TEXT("Same front model, no longer overlapping"), Hover.Update(State, Front) &&
        !Hover.Details(State).Contains(TEXT("cycle")));
    TestEqual(TEXT("First circle"), Click(), 0);
    TestEqual(TEXT("Second circle"), Click(), 1);
    TestEqual(TEXT("Wrap"), Click(), 0);
    Cycle.Reset();
    TestEqual(TEXT("Explicit reset"), Click(), 0);
    TestEqual(TEXT("Empty ground"), Cycle.Pick(State, FVector(0, 0, 100), FVector::DownVector), INDEX_NONE);
    TestEqual(TEXT("Miss discards the cycle"), Click(), 0);
    State.bHandoffPending = true;
    TestEqual(TEXT("No stale picks during handoff"), Click(), INDEX_NONE);
    State.bHandoffPending = false;
    TestEqual(TEXT("Handoff cleared the cycle even for the same viewer"), Click(), 0);
    State.ViewerPlayerId = TEXT("player-b");
    TestEqual(TEXT("Different viewer"), Click(), 0);
    ++State.ProjectionVersion;
    TestEqual(TEXT("Same revision delivered again"), Click(), 0);
    ++State.SessionRevision;
    ++State.ProjectionRevision;
    TestEqual(TEXT("New visible revision"), Click(), 0);
    State.SessionId = State.SessionId.ToUpper();
    TestEqual(TEXT("Different session ID by case"), Click(), 0);
    State.Models[1].Id = TEXT("model:b/ISSUED");
    TestEqual(TEXT("Different hit ID at the same index"), Click(), 0);
    TestEqual(TEXT("Fresh list still cycles"), Click(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInspectionFocusTest,
    "Warhammer.LiveCore.Unit.Inspection.MovementFocus", InspectionFlags)
bool FLiveCoreInspectionFocusTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    State.RequestType = TEXT("select_movement_unit");
    State.RequestId = TEXT("choose-unit");
    for (const TCHAR* Id : { TEXT("first"), TEXT("second") })
    {
        auto& Member = State.Models.AddDefaulted_GetRef();
        Member.Id = Id;
        Member.OwnerPlayerId = State.ViewerPlayerId;
    }
    FLiveCoreOption Squad;
    Squad.Id = TEXT("squad");
    Squad.OfferedUnit.Emplace().ModelIds = { TEXT("second"), TEXT("first") };
    State.Options.AddDefaulted();
    State.Options.Add(Squad);
    TestEqual(TEXT("Inspect either member"), FocusForModel(State, 1), 1);
    TestEqual(TEXT("Same squad for both"), FocusForModel(State, 2), 1);
    TestTrue(TEXT("Highlight in offer order"), FocusMembers(State, 1) == TArray<int32>{2, 1});
    TestTrue(TEXT("No focus for opponent, blank hit or missing option"),
        FocusForModel(State, 0) == INDEX_NONE && FocusForModel(State, INDEX_NONE) == INDEX_NONE &&
        FocusMembers(State, 0).IsEmpty() && FocusMembers(State, 2).IsEmpty());
    auto Blocked = [&]() { return FocusForModel(State, 1) == INDEX_NONE && FocusMembers(State, 1).IsEmpty(); };
    State.Options[1].OfferedUnit->Location = ELiveCoreUnitLocation::Reserve;
    TestTrue(TEXT("No invented reserve pose"), Blocked());
    State.Options[1].OfferedUnit->Location = ELiveCoreUnitLocation::Embarked;
    TestTrue(TEXT("No passenger pose"), Blocked());
    State.Options[1] = Squad;
    State.Options[1].OfferedUnit->ModelIds[0] = TEXT("SECOND");
    TestTrue(TEXT("No partial or folded match"), Blocked());
    State.Options[1] = Squad;
    State.Options.Add(Squad);
    TestEqual(TEXT("No ambiguous member"), FocusForModel(State, 1), INDEX_NONE);
    State.Options.Pop();
    State.bBusy = true;
    TestTrue(TEXT("Refresh clears"), Blocked());
    State.bBusy = false;
    State.bHandoffPending = true;
    TestTrue(TEXT("Handoff clears"), Blocked());
    State.bHandoffPending = false;
    State.ViewerPlayerId = TEXT("player-b");
    TestTrue(TEXT("Viewer mismatch"), Blocked());
    State.ViewerPlayerId = TEXT("player-a");
    ++State.SessionRevision;
    TestTrue(TEXT("Stale projection"), Blocked());
    TestEqual(TEXT("No accepted actions"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveFocusTest,
    "Warhammer.LiveCore.Unit.Inspection.ReserveFocus", InspectionFlags)
bool FLiveCoreReserveFocusTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    using Location = ELiveCoreUnitLocation;
    FLiveCoreState State = InspectionState();
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    State.RequestType = TEXT("select_movement_unit");
    State.RequestId = TEXT("choose-unit");
    State.Models[0].OwnerPlayerId = State.ViewerPlayerId;
    State.Models[0].PlacedUnitId = TEXT("placed");
    State.UnplacedModelCount = 5;
    auto Add = [&](const TCHAR* Id, Location Where, TArray<FString> Members)
    {
        auto& Item = State.Options.AddDefaulted_GetRef();
        Item.Id = Id;
        Item.Label = TEXT("Shared label");
        auto& Unit = Item.OfferedUnit.Emplace();
        Unit.Location = Where;
        Unit.ModelIds = MoveTemp(Members);
    };
    Add(TEXT("z-unit"), Location::Reserve, {TEXT("r3"), TEXT("r1"), TEXT("r2")});
    Add(TEXT("placed"), Location::Battlefield, {State.Models[0].Id});
    Add(TEXT("passenger"), Location::Embarked, {TEXT("cargo")});
    Add(TEXT("a-unit"), Location::Reserve, {TEXT("r4")});
    const auto Rows = ReserveUnitRows(State);
    if (!TestTrue(TEXT("Only reserves in offer order, even with shared labels"),
        Rows.Num() == 2 && Rows[0].OptionIndex == 0 && Rows[1].OptionIndex == 3 &&
        Rows[0].UnitId == TEXT("z-unit") && Rows[1].OptionId == TEXT("a-unit") &&
        Rows[0].Label == State.Options[0].Label && Rows[0].ModelIds == State.Options[0].OfferedUnit->ModelIds &&
        Rows[1].ModelIds == TArray<FString>{TEXT("r4")})) { return false; }
    TestTrue(TEXT("Local focus returns the issued option without a token or command"),
        InspectReserveUnit(State, Rows[0]) == 0 && InspectReserveUnit(State, Rows[1]) == 3 &&
        FocusMembers(State, 0).IsEmpty() && FocusMembers(State, 3).IsEmpty() &&
        State.Models.Num() == 1 && FocusForModel(State, 0) == 1 && PlacedUnitRows(State).Num() == 1 &&
        State.AcceptedActionCount == 0);

    auto Reject = [&](const TCHAR* Reason, auto Change)
    {
        FLiveCoreState Other = State;
        Change(Other);
        TestEqual(Reason, InspectReserveUnit(Other, Rows[0]), INDEX_NONE);
    };
    Reject(TEXT("Same revision redelivered"), [](auto& S) { ++S.ProjectionVersion; });
    Reject(TEXT("New revision"), [](auto& S) { ++S.ProjectionRevision; ++S.SessionRevision; });
    Reject(TEXT("Stale projection"), [](auto& S) { ++S.SessionRevision; });
    Reject(TEXT("Other session"), [](auto& S) { S.SessionId = S.SessionId.ToUpper(); });
    Reject(TEXT("Other viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Reject(TEXT("Other request"), [](auto& S) { S.RequestId = S.RequestId.ToUpper(); });
    Reject(TEXT("Action follow-up"), [](auto& S) { S.RequestType = TEXT("select_movement_action"); });
    Reject(TEXT("Waiting viewer"), [](auto& S) { S.DecisionPresentation = ELiveCoreDecisionPresentation::OtherActor; });
    Reject(TEXT("Refresh"), [](auto& S) { S.bBusy = true; });
    Reject(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Reject(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
    Reject(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Reject(TEXT("Historical board"), [](auto& S) { S.bDisplayDeclineSnapshot = true; });
    Reject(TEXT("Unavailable option"), [](auto& S) { S.Options[0].bAvailable = false; });
    Reject(TEXT("Missing binding"), [](auto& S) { S.Options[0].OfferedUnit.Reset(); });
    Reject(TEXT("Passenger"), [](auto& S) { S.Options[0].OfferedUnit->Location = Location::Embarked; });
    Reject(TEXT("Option order changed"), [](auto& S) { S.Options.Swap(0, 3); });
    Reject(TEXT("Label changed"), [](auto& S) { S.Options[0].Label = TEXT("Other"); });
    Reject(TEXT("Member order changed"), [](auto& S) { S.Options[0].OfferedUnit->ModelIds.Swap(0, 2); });
    Reject(TEXT("Member case changed"), [](auto& S) { S.Options[0].OfferedUnit->ModelIds[0] = TEXT("R3"); });
    auto Forged = Rows[0];
    Forged.OptionId = Forged.OptionId.ToUpper();
    TestEqual(TEXT("Exact option identity"), InspectReserveUnit(State, Forged), INDEX_NONE);
    Forged = Rows[0];
    Forged.UnitId = Forged.UnitId.ToUpper();
    TestEqual(TEXT("Exact unit identity"), InspectReserveUnit(State, Forged), INDEX_NONE);

    auto Invalid = [&](const TCHAR* Reason, auto Change)
    {
        FLiveCoreState Other = State;
        Change(Other);
        TestTrue(Reason, ReserveUnitRows(Other).IsEmpty() && InspectReserveUnit(Other, Rows[0]) == INDEX_NONE);
    };
    Invalid(TEXT("Repeated option"), [](auto& S) { S.Options[3].Id = S.Options[0].Id; });
    Invalid(TEXT("Second membership claim"), [](auto& S) { S.Options[3].OfferedUnit->ModelIds[0] = TEXT("r1"); });
    Invalid(TEXT("Member already placed"), [](auto& S) { S.Models[0].Id = TEXT("r2"); });
    Invalid(TEXT("Unit already placed"), [](auto& S) { S.Models[0].PlacedUnitId = TEXT("z-unit"); });
    Invalid(TEXT("No reserve members"), [](auto& S) { S.Options[0].OfferedUnit->ModelIds.Reset(); });
    Invalid(TEXT("More members than unplaced models"), [](auto& S) { S.UnplacedModelCount = 3; });
    State.Options[0].OfferedUnit.Reset();
    const auto Single = ReserveUnitRows(State);
    TestTrue(TEXT("An unverified option cannot create a reserve row"),
        Single.Num() == 1 && InspectReserveUnit(State, Single[0]) == 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShooterFocusTest,
    "Warhammer.LiveCore.Unit.Inspection.ShooterFocus", InspectionFlags)
bool FLiveCoreShooterFocusTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    State.RequestType = TEXT("select_shooting_unit");
    State.RequestId = TEXT("shooter");
    State.Models[0].OwnerPlayerId = State.ViewerPlayerId;
    FLiveCoreOption& Shooter = State.Options.AddDefaulted_GetRef();
    Shooter.Id = TEXT("squad");
    Shooter.OfferedUnit.Emplace().ModelIds.Add(State.Models[0].Id);
    State.Options.AddDefaulted_GetRef().Id = TEXT("complete_shooting_phase");
    TestTrue(TEXT("Local focus works both ways for the current shooter"),
        FocusMembers(State, 0) == TArray<int32>{0} && FocusForModel(State, 0) == 0);
    TestTrue(TEXT("Completion has no members"), FocusMembers(State, 1).IsEmpty());
    auto Blocked = [&]() { return FocusForModel(State, 0) == INDEX_NONE && FocusMembers(State, 0).IsEmpty(); };
    State.RequestType = TEXT("select_shooting_type");
    TestTrue(TEXT("Shooting type cannot reuse shooter focus"), Blocked());
    State.RequestType = TEXT("SELECT_SHOOTING_UNIT");
    TestTrue(TEXT("Request type is exact"), Blocked());
    State.RequestType = TEXT("select_shooting_unit");
    State.bHandoffPending = true;
    TestTrue(TEXT("Focus does not cross handoff"), Blocked());
    State.bHandoffPending = false;
    State.DecisionPresentation = ELiveCoreDecisionPresentation::OtherActor;
    TestTrue(TEXT("No opponent focus"), Blocked());
    TestEqual(TEXT("No local submission"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInspectionRayTest,
    "Warhammer.LiveCore.Unit.Inspection.DisplayedTokenRay", InspectionFlags)
bool FLiveCoreInspectionRayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    // Independent display oracle for the shifted board at (25, 35) inches.
    // The radius is 1.905 cm and the Y axis reverses on display.
    const FVector Base(10.795, 8.89, 6.985);
    const FVector Above = Base + FVector(0, 0, 100);
    const FVector Down(0, 0, -1);
    TestEqual(TEXT("Elevated token cap"), PickModel(State, Above + FVector(1.90, 0, 0), Down), 0);
    TestEqual(TEXT("Outside radius"), PickModel(State, Above + FVector(1.91, 0, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Square corner outside circle"), PickModel(State, Above + FVector(1.5, 1.5, 0), Down), INDEX_NONE);
    const FVector Oblique(-12, 8, 10);
    TestEqual(TEXT("Oblique ray through elevated token"), PickModel(State, Base + Oblique, -Oblique), 0);
    TestEqual(TEXT("Passing above the finite token"), PickModel(State, Base + Oblique + FVector(0, 0, 5), -Oblique), INDEX_NONE);
    TestEqual(TEXT("Side wall below top cap"), PickModel(State, Base + FVector(-10, 0, 1.39), FVector::ForwardVector), 0);
    TestEqual(TEXT("Above top cap"), PickModel(State, Base + FVector(-10, 0, 1.41), FVector::ForwardVector), INDEX_NONE);
    TestEqual(TEXT("Ray pointing away"), PickModel(State, Above, -Down), INDEX_NONE);
    TestEqual(TEXT("Zero direction"), PickModel(State, Above, FVector::ZeroVector), INDEX_NONE);

    FLiveCoreModel Other = State.Models[0];
    Other.Id = TEXT("model:Z/Issued");
    Other.PositionInches.Z += 5;
    State.Models.Add(Other);
    TestEqual(TEXT("Nearest hit wins over array order"), PickModel(State, Above, Down), 1);
    State.Models[1].PositionInches.Z = State.Models[0].PositionInches.Z;
    TestEqual(TEXT("Exact tie uses case-sensitive issued ID order"), PickModel(State, Above, Down), 1);
    State.Models.Swap(0, 1);
    TestEqual(TEXT("Tie is stable after reordering"), PickModel(State, Above, Down), 0);
    State.Models.Reset();
    TestEqual(TEXT("Unplaced rows offer no targets"), PickModel(State, Above, Down), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectangularRayTest,
    "Warhammer.LiveCore.Unit.Inspection.RectangularRay", InspectionFlags)
bool FLiveCoreRectangularRayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Circle = State.Models[0];
    Circle.Id = TEXT("model:Z/Issued");
    State.Models[0].RadiusInches = 0;
    State.Models[0].FacingDegrees = 0;
    State.Models[0].Rectangle = FLiveCoreRectangle{7.5, 5.0, 0};

    // Independent oracle for the shifted, Y-reflected board. Half extents are 9.525 by 6.35 cm.
    TestTrue(TEXT("Full displayed size in centimetres"), SupportSizeCm(7.5, 5).Equals(FVector(19.05, 12.7, 1.4), 1.e-6));
    const FVector Base(10.795, 8.89, 6.985);
    const FVector Above = Base + FVector(0, 0, 100);
    const FVector Down(0, 0, -1);
    TestEqual(TEXT("Full dimensions reach the elevated corner"), PickModel(State, Above + FVector(9.52, 6.34, 0), Down), 0);
    TestEqual(TEXT("Length lies along X"), PickModel(State, Above + FVector(9.53, 0, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Width lies along Y"), PickModel(State, Above + FVector(0, -6.36, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Forward ray only"), PickModel(State, Above, -Down), INDEX_NONE);

    // 345.25 + 59.75 wraps to +45 degrees in Core and points toward negative display Y.
    State.Models[0].FacingDegrees = 345.25;
    State.Models[0].Rectangle->RotationDegrees = 59.75;
    TestTrue(TEXT("The displayed length axis respects both rotations and handedness"),
        SupportRotation(345.25, 59.75).Vector().Equals(FVector(0.70710678, -0.70710678, 0), 1.e-6));
    TestEqual(TEXT("Rotated long axis"), PickModel(State, Above + FVector(6, -6, 0), Down), 0);
    TestEqual(TEXT("Outside the short axis despite being in the bounding box"),
        PickModel(State, Above + FVector(6, 6, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Rotated corner outside the inscribed disc"), PickModel(State, Above + FVector(11, -2.4, 0), Down), 0);
    TestEqual(TEXT("Just past the rotated end"), PickModel(State, Above + FVector(11, -2.5, 0), Down), INDEX_NONE);
    const FVector Side(12, -12, 1.39);
    const FVector Toward(-1, 1, 0);
    TestEqual(TEXT("Elevated side below cap"), PickModel(State, Base + Side, Toward), 0);
    TestEqual(TEXT("Above finite cap"), PickModel(State, Base + Side + FVector(0, 0, 0.02), Toward), INDEX_NONE);
    TestEqual(TEXT("Below raised hull"), PickModel(State, Base + Side - FVector(0, 0, 1.4), Toward), INDEX_NONE);
    TestEqual(TEXT("Oblique through the cap"), PickModel(State, Base + FVector(18, -18, 12), FVector(-3, 3, -2)), 0);

    const FString Summary = ModelSummary(State, 0);
    TestTrue(TEXT("Inspector shows the issued model, pose, owner, dimensions and local rotation"),
        Summary.Contains(State.Models[0].Id, ESearchCase::CaseSensitive) && Summary.Contains(TEXT("player-b")) &&
        Summary.Contains(TEXT("345.250")) && Summary.Contains(TEXT("Rectangular support (in)")) && Summary.Contains(TEXT("7.500 x 5.000")) &&
        !Summary.Contains(TEXT("Hull")) && Summary.Contains(TEXT("Rotation")) && Summary.Contains(TEXT("59.750")));
    State.Models.Add(Circle);
    State.Models[1].PositionInches.Z -= 1;
    TestEqual(TEXT("Nearer hull wins over circle"), PickModel(State, Above, Down), 0);
    State.Models[1].PositionInches.Z += 2;
    TestEqual(TEXT("Nearer circle wins over hull"), PickModel(State, Above, Down), 1);
    State.Models[1].PositionInches.Z = State.Models[0].PositionInches.Z;
    TestEqual(TEXT("Equal cap heights use case-sensitive issued ID order"), PickModel(State, Above, Down), 1);
    State.Models.Swap(0, 1);
    TestEqual(TEXT("Tie remains stable in reverse order"), PickModel(State, Above, Down), 0);
    State.bHandoffPending = true;
    TestTrue(TEXT("Handoff suppresses picking and hull details"),
        PickModel(State, Above, Down) == INDEX_NONE && !ModelSummary(State, 1).Contains(TEXT("Rectangular support (in)")));
    TestEqual(TEXT("Inspection stays local"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEllipticalRayTest,
    "Warhammer.LiveCore.Unit.Inspection.EllipticalRay", InspectionFlags)
bool FLiveCoreEllipticalRayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Circle = State.Models[0];
    Circle.Id = TEXT("model:Z/Issued");
    State.Models[0].RadiusInches = 0;
    State.Models[0].FacingDegrees = 0;
    State.Models[0].Ellipse = FLiveCoreEllipse{120.0 / 25.4, 92.0 / 25.4, 0};
    TestTrue(TEXT("Show full support dimensions in inches"),
        ModelSummary(State, 0).Contains(TEXT("Elliptical support (in)   4.724 x 3.622   Local Rotation   0.000°")));

    // Independent display oracle for the shifted board and a 120 x 92 mm support.
    // Semiaxes are 6 and 4.6 cm. At X = 4.8 cm the curved edge is at Y = 2.76 cm.
    const FVector Base(10.795, 8.89, 6.985);
    const FVector Above = Base + FVector(0, 0, 100);
    auto Pick = [&](double X, double Y) { return PickModel(State, Above + FVector(X, Y, 0), FVector::DownVector); };
    TestTrue(TEXT("Length along X"), Pick(5.99, 0) == 0 && Pick(6.01, 0) == INDEX_NONE);
    TestTrue(TEXT("Width along Y"), Pick(0, -4.59) == 0 && Pick(0, -4.61) == INDEX_NONE);
    TestTrue(TEXT("Curved edge inside both the bounding box and outer circle"),
        Pick(4.8, 2.75) == 0 && Pick(4.8, 2.77) == INDEX_NONE);
    TestEqual(TEXT("Ray pointing away"), PickModel(State, Above, FVector::UpVector), INDEX_NONE);
    TestEqual(TEXT("Side near the tangent"), PickModel(State, Base + FVector(-10, 4.59, 1), FVector::ForwardVector), 0);
    TestEqual(TEXT("Just outside the tangent"), PickModel(State, Base + FVector(-10, 4.61, 1), FVector::ForwardVector), INDEX_NONE);

    // The sum wraps to 45 degrees in Core, reflected to -45 degrees for display.
    State.Models[0].FacingDegrees = 345.25;
    State.Models[0].Ellipse->RotationDegrees = 59.75;
    TestTrue(TEXT("Both rotations and handedness determine the long axis"),
        Pick(4.24, -4.24) == 0 && Pick(4.25, -4.25) == INDEX_NONE && Pick(4.24, 4.24) == INDEX_NONE);
    const FVector Toward(-1, 1, 0);
    TestEqual(TEXT("Rotated side below cap"), PickModel(State, Base + FVector(12, -12, 1.39), Toward), 0);
    TestEqual(TEXT("Above cap"), PickModel(State, Base + FVector(12, -12, 1.41), Toward), INDEX_NONE);
    TestEqual(TEXT("Below raised base"), PickModel(State, Base + FVector(12, -12, -0.01), Toward), INDEX_NONE);
    TestEqual(TEXT("Oblique cap hit"), PickModel(State, Base + FVector(18, -18, 12), FVector(-3, 3, -2)), 0);
    TestEqual(TEXT("Oblique crossing below base"), PickModel(State, Base + FVector(18, -18, 12), FVector(-1, 1, -2)), INDEX_NONE);
    const FString Summary = ModelSummary(State, 0);
    TestTrue(TEXT("Inspector keeps pose facing separate from the local support rotation"),
        Summary.Contains(State.Models[0].Id, ESearchCase::CaseSensitive) && Summary.Contains(TEXT("player-b")) &&
        Summary.Contains(TEXT("Facing   345.250°")) && Summary.Contains(TEXT("Local Rotation   59.750°")) &&
        !Summary.Contains(TEXT("Rectangular support")));
    FBoardHover Hover;
    TestTrue(TEXT("Hover uses the same hit"), Hover.Update(State, Pick(4.24, -4.24)) &&
        Hover.Details(State).Contains(State.Models[0].Id, ESearchCase::CaseSensitive));
    State.Models.Add(Circle);
    TestEqual(TEXT("Equal cap heights use case-sensitive ID order"), Pick(0, 0), 1);
    const FVector Side = Base + FVector(-10, 0, 1);
    TestEqual(TEXT("The wider ellipse is closer from the side"), PickModel(State, Side, FVector::ForwardVector), 0);
    State.Models[1].PositionInches.X -= 2;
    TestEqual(TEXT("Compare hit distances in world centimetres"), PickModel(State, Side, FVector::ForwardVector), 1);
    State.bHandoffPending = true;
    TestTrue(TEXT("Handoff hides the details and suppresses picking"), Pick(0, 0) == INDEX_NONE &&
        Hover.Details(State).IsEmpty() && !ModelSummary(State, 0).Contains(TEXT("Elliptical support")));
    TestEqual(TEXT("Inspection stays local"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInspectionDisclosureTest,
    "Warhammer.LiveCore.Unit.Inspection.CurrentViewerOnly", InspectionFlags)
bool FLiveCoreInspectionDisclosureTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FLiveCoreState Current = InspectionState();
    const FLiveCoreModel& Model = Current.Models[0];
    TestTrue(TEXT("A hidden decision can coexist with a visible model"), CanInspect(Current));
    const FString Selected = ModelSummary(Current, 0);
    TestTrue(TEXT("Exact issued model identity"), Selected.Contains(Model.Id, ESearchCase::CaseSensitive));
    TestTrue(TEXT("Supplied owner differs from viewer"), Selected.Contains(Model.OwnerPlayerId, ESearchCase::CaseSensitive));
    TestTrue(TEXT("Source position in inches"), Selected.Contains(TEXT("29.25")) && Selected.Contains(TEXT("31.5")) && Selected.Contains(TEXT("2.75")));
    TestTrue(TEXT("Source facing in degrees"), Selected.Contains(TEXT("123.875°")));
    TestFalse(TEXT("Session ID stays out of the inspector"), Selected.Contains(Current.SessionId));
    TestFalse(TEXT("Empty click removes selected identity"), ModelSummary(Current, INDEX_NONE).Contains(Model.Id));
    TestFalse(TEXT("Stale index does not substitute another model"), ModelSummary(Current, 1).Contains(Model.Id));
    FLiveCoreState Empty = Current;
    Empty.Models.Reset();
    const FString Summary = ModelSummary(Empty, INDEX_NONE);
    TestTrue(TEXT("Explicit count when all supplied models are unplaced"), Summary.Contains(TEXT("13")) && Summary.Contains(TEXT("unplaced")));

    // Retain the old DTO deliberately. Invalidating the projection must suppress
    // inspection even when its local delivery counter has not changed.
    const auto CheckSuppressed = [this, &Model](const FLiveCoreState& Stale)
    {
        TestFalse(TEXT("Inspection disabled"), CanInspect(Stale));
        const FString Text = ModelSummary(Stale, 0);
        TestFalse(TEXT("No stale model, owner or counts"), Text.Contains(Model.Id) || Text.Contains(Model.OwnerPlayerId) || Text.Contains(TEXT("13")));
        TestEqual(TEXT("No stale hit"), PickModel(Stale, FVector(10.795, 8.89, 100), FVector(0, 0, -1)), INDEX_NONE);
    };
    FLiveCoreState State = Current;
    State.bBusy = true;
    CheckSuppressed(State);
    State = Current;
    State.bUnknown = true;
    CheckSuppressed(State);
    State = Current;
    State.bHandoffPending = true;
    CheckSuppressed(State);
    State = Current;
    State.bHasSession = false;
    CheckSuppressed(State);
    State = Current;
    ++State.SessionRevision;
    CheckSuppressed(State);
    State = Current;
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Unavailable;
    CheckSuppressed(State);
    State = Current;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    State.Error = TEXT("Projection request failed.");
    CheckSuppressed(State);
    State = Current;
    State.ProjectionVersion = 0;
    CheckSuppressed(State);
    State = Current;
    State.ViewerPlayerId.Reset();
    CheckSuppressed(State);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHoverHitTest,
    "Warhammer.LiveCore.Unit.Inspection.HoverHit", InspectionFlags)
bool FLiveCoreHoverHitTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    FLiveCoreModel Hull = State.Models[0];
    Hull.Id = TEXT("model:a/ISSUED");
    Hull.OwnerPlayerId = State.ViewerPlayerId;
    Hull.PositionInches.X += 10;
    Hull.Rectangle = FLiveCoreRectangle{7.5, 5.0, 0};
    Hull.RadiusInches = 0;
    State.Models.Add(Hull);
    const FString Selection = ModelSummary(State, 0);
    FBoardHover Hover;
    auto Move = [&](double X)
    {
        return Hover.Update(State, PickModel(State, FVector(X, 8.89, 100), FVector(0, 0, -1)));
    };
    FLiveCoreState Invalid = State;
    Invalid.Models[0].Id = TEXT("first\nsecond");
    TestFalse(TEXT("No multiline identity"), Hover.Update(Invalid, 0));
    Invalid.Models[0] = State.Models[0];
    Invalid.Models[0].OwnerPlayerId = TEXT("PLAYER-B");
    TestFalse(TEXT("Unknown owner"), Hover.Update(Invalid, 0));
    TestTrue(TEXT("No hit initially"), Hover.Details(State).IsEmpty());
    TestTrue(TEXT("Visible opponent under hidden decision"), Move(10.795));
    const FString First = Hover.Details(State);
    TestTrue(TEXT("Exact board ID, owner and Core inches only"),
        First.Contains(TEXT("model:a/Issued"), ESearchCase::CaseSensitive) &&
        First.Contains(TEXT("player-b")) && First.Contains(TEXT("Position (in)   X 29.250   Y 31.500   Z 2.750")) &&
        !First.Contains(State.SessionId) && !First.Contains(State.ViewerPlayerId));
    TestFalse(TEXT("Moving on the same token needs no text update"), Move(11.0));
    TestTrue(TEXT("Move directly to the rectangular support"), Move(36.195));
    const FString Second = Hover.Details(State);
    TestTrue(TEXT("Only the exact new model is shown"),
        Second.Contains(Hull.Id, ESearchCase::CaseSensitive) && Second.Contains(Hull.OwnerPlayerId) &&
        !Second.Contains(State.Models[0].Id, ESearchCase::CaseSensitive));
    TestTrue(TEXT("Empty space clears the readout"), Move(0.0) && Hover.Details(State).IsEmpty());
    TestFalse(TEXT("Empty space stays idle"), Move(0.0));
    TestTrue(TEXT("Explicit cancellation discards the hit"),
        Move(10.795) && Hover.Clear() && Hover.Details(State).IsEmpty() && !Hover.Clear());
    TestEqual(TEXT("Previous inspection still resolves"), ModelSummary(State, 0), Selection);
    TestEqual(TEXT("No action accepted"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHoverInvalidationTest,
    "Warhammer.LiveCore.Unit.Inspection.HoverInvalidation", InspectionFlags)
bool FLiveCoreHoverInvalidationTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FLiveCoreState State = InspectionState();
    auto Check = [&](const TCHAR* Reason, auto Change)
    {
        FBoardHover Hover;
        Hover.Update(State, 0);
        FLiveCoreState Next = State;
        Change(Next);
        TestTrue(Reason, Hover.IsCurrent(State) && !Hover.IsCurrent(Next) && Hover.Details(Next).IsEmpty());
    };
    Check(TEXT("Busy before any new delivery"), [](auto& S) { S.bBusy = true; });
    Check(TEXT("Handoff curtain"), [](auto& S) { S.bHandoffPending = true; });
    Check(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
    Check(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Check(TEXT("Last visible snapshot"), [](auto& S) { S.bDisplayDeclineSnapshot = true; });
    Check(TEXT("Viewer changed"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Check(TEXT("Session case changed"), [](auto& S) { S.SessionId = S.SessionId.ToUpper(); });
    Check(TEXT("Same-revision refresh"), [](auto& S) { ++S.ProjectionVersion; });
    Check(TEXT("New revision"), [](auto& S) { ++S.ProjectionRevision; ++S.SessionRevision; });
    Check(TEXT("Stale receipt"), [](auto& S) { ++S.SessionRevision; });
    Check(TEXT("Failed read"), [](auto& S) { LiveCoreProtocol::InvalidateProjectionPresentation(S); });
    Check(TEXT("Index reused"), [](auto& S) { S.Models[0].Id = TEXT("model:a/ISSUED"); });
    Check(TEXT("Owner missing"), [](auto& S) { S.Models[0].OwnerPlayerId.Reset(); });
    Check(TEXT("Position changed"), [](auto& S) { S.Models[0].PositionInches.Z += 1; });
    Check(TEXT("Placed token removed"), [](auto& S) { S.Models.Reset(); });
    FBoardHover Hover;
    Hover.Update(State, 0);
    FLiveCoreState Busy = State;
    Busy.bBusy = true;
    TestTrue(TEXT("Invalid delivery clears even with the same index"),
        Hover.Update(Busy, 0) && !Hover.IsCurrent(State) && Hover.Details(State).IsEmpty());
    TestFalse(TEXT("No invalid index fallback"), Hover.Update(State, State.Models.Num()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreObjectiveRayTest,
    "Warhammer.LiveCore.Unit.Inspection.ObjectiveRay", InspectionFlags)
bool FLiveCoreObjectiveRayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    State.Models.Reset();
    State.Objectives.Add(FLiveCoreObjective{TEXT("north"), FVector(26, 33, 1.5), 1.0, TEXT("central")});
    // The nonzero board origin gives a centre at (25,35). Display Y is reflected.
    const FVector Base(2.54, 5.08, 3.81);
    const FVector Above = Base + FVector(0, 0, 100);
    const FVector Down = FVector::DownVector;
    TestEqual(TEXT("At the edge of an elevated marker"), PickObjective(State, Above + FVector(2.53, 0, 0), Down), 0);
    TestEqual(TEXT("Outside the drawn radius"), PickObjective(State, Above + FVector(2.55, 0, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Outside disc at a square corner"), PickObjective(State, Above + FVector(2, 2, 0), Down), INDEX_NONE);
    TestEqual(TEXT("Physical side"), PickObjective(State, Base + FVector(-6, 0, 0.69), FVector::ForwardVector), 0);
    TestEqual(TEXT("Above the top"), PickObjective(State, Base + FVector(-6, 0, 0.71), FVector::ForwardVector), INDEX_NONE);
    TestEqual(TEXT("Below the base"), PickObjective(State, Base + FVector(-6, 0, -0.01), FVector::ForwardVector), INDEX_NONE);
    const FVector Oblique(20, -40, 140);
    TestEqual(TEXT("Oblique view"), PickObjective(State, Base + Oblique, -Oblique), 0);
    TestEqual(TEXT("Behind the origin"), PickObjective(State, Above, -Down), INDEX_NONE);
    TestEqual(TEXT("Zero ray"), PickObjective(State, Above, FVector::ZeroVector), INDEX_NONE);
    FVector BadOrigin = Above;
    BadOrigin.X = std::numeric_limits<double>::quiet_NaN();
    FVector BadRay = Down;
    BadRay.Z = std::numeric_limits<double>::infinity();
    TestEqual(TEXT("Nonfinite origin"), PickObjective(State, BadOrigin, Down), INDEX_NONE);
    TestEqual(TEXT("Nonfinite direction"), PickObjective(State, Above, BadRay), INDEX_NONE);
    TestEqual(TEXT("A marker is never a model click"), PickModel(State, Above, Down), INDEX_NONE);

    State.Objectives.Add(FLiveCoreObjective{TEXT("south"), FVector(26, 33, 3), 1.0, TEXT("central")});
    TestEqual(TEXT("Nearest disc wins"), PickObjective(State, Above, Down), 1);
    State.Objectives[1].PositionInches.Z = 1.5;
    TestEqual(TEXT("Exact tie uses the issued ID"), PickObjective(State, Above, Down), 0);
    State.Objectives.Swap(0, 1);
    TestEqual(TEXT("Map order does not decide"), PickObjective(State, Above, Down), 1);
    State.Objectives[0].Id = TEXT("north");
    TestEqual(TEXT("Duplicate identity"), PickObjective(State, Above, Down), INDEX_NONE);
    State.Objectives.Pop();
    State.Objectives[0].RadiusInches = std::numeric_limits<double>::infinity();
    TestEqual(TEXT("Invalid dimensions"), PickObjective(State, Above, Down), INDEX_NONE);
    State.Objectives[0].RadiusInches = 1.0;
    State.Objectives[0].PositionInches.X = std::numeric_limits<double>::quiet_NaN();
    TestEqual(TEXT("Invalid position"), PickObjective(State, Above, Down), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreObjectiveHoverTest,
    "Warhammer.LiveCore.Unit.Inspection.ObjectiveHover", InspectionFlags)
bool FLiveCoreObjectiveHoverTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State = InspectionState();
    State.Objectives.Add(FLiveCoreObjective{TEXT("North-01"), FVector(23.7, 35.75, 0), 20.0 / 25.4, TEXT("central")});
    State.Objectives.Add(FLiveCoreObjective{TEXT("South-02"), FVector(20.3, 24.25, 0), 20.0 / 25.4, TEXT("central")});
    State.Models[0].PositionInches = State.Objectives[0].PositionInches;
    const FVector Origin = DisplayPoint(State.Objectives[0].PositionInches, State.BoardBoundsInches.GetCenter()) +
        FVector(0, 0, 100);
    const int32 Model = PickModel(State, Origin, FVector::DownVector);
    const int32 Objective = PickObjective(State, Origin, FVector::DownVector);
    FBoardHover Hover;
    TestTrue(TEXT("A model takes priority on overlap"), Model == 0 && Objective == 0 &&
        Hover.Update(State, Model, Objective) &&
        Hover.Details(State).Contains(State.Models[0].Id, ESearchCase::CaseSensitive));
    State.Models[0].PositionInches.X += 10.0;
    const FString Selection = ModelSummary(State, 0);
    TestTrue(TEXT("Same local index, different entity kind"),
        Hover.Update(State, PickModel(State, Origin, FVector::DownVector), Objective));
    TestEqualSensitive(TEXT("Issued fields only in inches"), Hover.Details(State),
        FString(TEXT("Objective   North-01\nRole   central\nPosition (in)   X 23.700   Y 35.750   Z 0.000\nDiameter (in)   1.575")));
    TestFalse(TEXT("Unchanged pointer target"), Hover.Update(State, INDEX_NONE, 0));
    FLiveCoreTerrainArea& Area = State.TerrainAreas.AddDefaulted_GetRef();
    Area.Id = TEXT("terrain-north");
    Area.Classification = TEXT("mixed");
    Area.ObjectiveId = TEXT("North-01");
    const FString Footprint = Hover.Details(State);
    TestTrue(TEXT("Terrain association distinguishes the objective from its marker"),
        Footprint.Contains(TEXT("Gold outline")) && Footprint.Contains(TEXT("terrain-north (mixed)")) &&
        Footprint.Contains(TEXT("Marker diameter (in)   1.575")));
    Area.ObjectiveId = TEXT("north-01");
    TestFalse(TEXT("Objective identities are case-sensitive"), Hover.Details(State).Contains(TEXT("Gold outline")));
    State.TerrainAreas.Reset();
    TestTrue(TEXT("Distinguish two markers of the same role"), Hover.Update(State, INDEX_NONE, 1) &&
        Hover.Details(State).Contains(TEXT("South-02"), ESearchCase::CaseSensitive));
    TestTrue(TEXT("Empty ground clears"), Hover.Update(State, INDEX_NONE) && Hover.Details(State).IsEmpty());
    TestTrue(TEXT("Hover is separate from selected inspection and commands"),
        ModelSummary(State, 0) == Selection && State.AcceptedActionCount == 0);
    Hover.Update(State, INDEX_NONE, 0);
    auto Check = [&](const TCHAR* Reason, auto Change)
    {
        FLiveCoreState Next = State;
        Change(Next);
        TestTrue(Reason, Hover.IsCurrent(State) && !Hover.IsCurrent(Next) && Hover.Details(Next).IsEmpty());
    };
    Check(TEXT("Viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Check(TEXT("Session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Check(TEXT("Refresh at unchanged revision"), [](auto& S) { ++S.ProjectionVersion; });
    Check(TEXT("Revision"), [](auto& S) { ++S.SessionRevision; ++S.ProjectionRevision; });
    Check(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Check(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Check(TEXT("Uncertain"), [](auto& S) { S.bUnknown = true; });
    Check(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Check(TEXT("Snapshot"), [](auto& S) { S.bDisplayDeclineSnapshot = true; });
    Check(TEXT("Identity"), [](auto& S) { S.Objectives[0].Id = TEXT("north-01"); });
    Check(TEXT("Ambiguous identity"), [](auto& S) { S.Objectives[1].Id = S.Objectives[0].Id; });
    Check(TEXT("Position"), [](auto& S) { S.Objectives[0].PositionInches.Z += 1; });
    Check(TEXT("Dimensions"), [](auto& S) { S.Objectives[0].RadiusInches += 1; });
    Check(TEXT("Role"), [](auto& S) { S.Objectives[0].Role = TEXT("expansion"); });
    Check(TEXT("Missing marker"), [](auto& S) { S.Objectives.Reset(); });
    TestTrue(TEXT("Invalid index drops the card"), Hover.Update(State, INDEX_NONE, 2) && Hover.Details(State).IsEmpty());
    State.Objectives[0].Id = TEXT("unsafe\nid");
    TestFalse(TEXT("Reject invalid identity"), Hover.Update(State, INDEX_NONE, 0));
    State.Objectives[0].Id = TEXT("North-01");
    State.ViewerPlayerId = TEXT("player-b");
    TestTrue(TEXT("B can inspect fresh data"), Hover.Update(State, INDEX_NONE, 0) && Hover.IsCurrent(State));
    TestTrue(TEXT("Cancellation"), Hover.Clear() && Hover.Details(State).IsEmpty() && !Hover.Clear());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInspectionGestureTest,
    "Warhammer.LiveCore.Unit.Inspection.PrimaryClickOwnership", InspectionFlags)
bool FLiveCoreInspectionGestureTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::Migration::E02;
    FInputPolicy Policy;
    FPointerSample Start;
    Start.bInsideViewport = true;
    Start.Logical = FVector2D(100, 100);
    FPointerSample End = Start;
    End.Logical.X += 3;
    constexpr EPointerButton Primary = EPointerButton::Primary;
    TestTrue(TEXT("Press owns the pointer"), Policy.Press(Start, Primary, {}).bAcquireCapture);
    TestEqual(TEXT("Wheel cannot zoom during a pick"), Policy.Wheel(Start, {}, 1).CameraAction, ECameraAction::None);
    const auto Click = Policy.Release(End, Primary, {});
    TestTrue(TEXT("A small displacement is a click"), Click.bReleaseCapture && Click.bRequestWorldPick);
    TestFalse(TEXT("A second release does nothing"), Policy.Release(End, Primary, {}).bRequestWorldPick);

    End.Logical.X += 1;
    Policy.Press(Start, Primary, {});
    TestFalse(TEXT("Threshold crossed on release"), Policy.Release(End, Primary, {}).bRequestWorldPick);
    Policy.Press(Start, Primary, {});
    TestEqual(TEXT("A primary drag cannot move the camera"), Policy.Move(End).CameraAction, ECameraAction::None);
    TestFalse(TEXT("Returning a drag to its origin cannot select"), Policy.Release(Start, Primary, {}).bRequestWorldPick);
    End = Start;
    End.bInsideViewport = false;
    Policy.Press(Start, Primary, {});
    TestFalse(TEXT("Release outside the board"), Policy.Release(End, Primary, {}).bRequestWorldPick);
    const FHitTarget Panel{EInputOwner::HudBackground, FString(), true};
    Policy.Press(Start, Primary, Panel);
    TestFalse(TEXT("Panel click cannot inspect the world"), Policy.Release(Start, Primary, Panel).bRequestWorldPick);
    Policy.Press(Start, Primary, {});
    Policy.Escape();
    TestFalse(TEXT("Escape cancels the click"), Policy.Release(Start, Primary, {}).bRequestWorldPick);
    Policy.Press(Start, Primary, {});
    Policy.CaptureLost();
    TestFalse(TEXT("Lost capture cancels the click"), Policy.Release(Start, Primary, {}).bRequestWorldPick);
    Policy.Press(Start, Primary, {});
    Policy.FocusChanged(false);
    Policy.FocusChanged(true);
    TestFalse(TEXT("Focus restoration cannot resurrect a click"), Policy.Release(Start, Primary, {}).bRequestWorldPick);
    for (const auto Button : {EPointerButton::Secondary, EPointerButton::Middle})
    {
        Policy.Press(Start, Button, {});
        TestFalse(TEXT("Camera release cannot pick"), Policy.Release(Start, Button, {}).bRequestWorldPick);
    }
    TestFalse(TEXT("Inspection creates no proposal"), Policy.Snapshot().SelectedIntent.IsSet());
    TestEqual(TEXT("Inspection never confirms a proposal"), Policy.Snapshot().ConfirmAttempts, uint64(0));
    return true;
}

#endif
