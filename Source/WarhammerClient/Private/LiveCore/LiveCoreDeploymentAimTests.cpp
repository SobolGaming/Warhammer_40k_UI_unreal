#include "LiveCore/LiveCoreDeploymentAim.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include <limits>

namespace
{
using Warhammer::LiveCore::FDeploymentRow;
constexpr EAutomationTestFlags AimFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FLiveCoreState AimState()
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("aim-test");
    State.ViewerPlayerId = TEXT("player-b");
    State.SessionRevision = State.ProjectionRevision = 29;
    State.ProjectionVersion = 6;
    State.BoardBoundsInches = FBox2D(FVector2D(-5, -3), FVector2D(39, 57));
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Deployment;
    State.RequestId = TEXT("Request");
    State.RequestType = TEXT("submit_deployment_placement");
    FLiveCoreDeploymentRequest Offer;
    Offer.PlayerId = State.ViewerPlayerId;
    Offer.SessionId = State.SessionId;
    Offer.RequestId = State.RequestId;
    Offer.Revision = State.SessionRevision;
    Offer.ArmyId = TEXT("Army");
    Offer.UnitId = TEXT("Unit");
    Offer.GameId = TEXT("Game");
    Offer.RulesetHash = TEXT("Rules");
    Offer.SourceRuleId = TEXT("core_rules_deploy_armies");
    Offer.ProposalDigest = TEXT("Proposal");
    Offer.Members = {{TEXT("Third"), 1.125}, {TEXT("First"), 0.5}, {TEXT("Second"), 1.25},
        {TEXT("Fifth"), 0.75}, {TEXT("Fourth"), 0.625}};
    State.Deployment = Offer;
    return State;
}

TArray<FDeploymentRow> AimRows()
{
    return {
        {TEXT("Third"), TEXT(" .25 "), TEXT("9.999999"), TEXT(" 7 ")},
        {TEXT("First"), TEXT(""), TEXT("3"), TEXT("180")},
        {TEXT("Second"), TEXT("1."), TEXT("2"), TEXT("123.456789")},
        {TEXT("Fifth"), TEXT("4"), TEXT("5"), TEXT("0")},
        {TEXT("Fourth"), TEXT("6"), TEXT("7"), TEXT("90")}
    };
}

bool SameInputs(const TArray<FDeploymentRow>& A, const TArray<FDeploymentRow>& B)
{
    if (A.Num() != B.Num()) { return false; }
    for (int32 Index = 0; Index < A.Num(); ++Index)
    {
        const auto& L = A[Index];
        const auto& R = B[Index];
        if (!L.ModelId.Equals(R.ModelId, ESearchCase::CaseSensitive) || !L.X.Equals(R.X, ESearchCase::CaseSensitive) ||
            !L.Y.Equals(R.Y, ESearchCase::CaseSensitive) || !L.Facing.Equals(R.Facing, ESearchCase::CaseSensitive) ||
            L.Waypoints.Num() != R.Waypoints.Num()) { return false; }
        for (int32 Via = 0; Via < L.Waypoints.Num(); ++Via)
        {
            const auto& Left = L.Waypoints[Via];
            const auto& Right = R.Waypoints[Via];
            if (!Left.X.Equals(Right.X, ESearchCase::CaseSensitive) ||
                !Left.Y.Equals(Right.Y, ESearchCase::CaseSensitive) ||
                !Left.Facing.Equals(Right.Facing, ESearchCase::CaseSensitive)) { return false; }
        }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentAimTest,
    "Warhammer.LiveCore.Unit.Deployment.OneShotPick", AimFlags)
bool FLiveCoreDeploymentAimTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FDeploymentAim Aim;
    auto State = AimState();
    auto Rows = AimRows();
    const FVector2D Point(7.12385, 3.0001);
    TestEqual(TEXT("Initially unarmed"), Aim.ActiveRow(State), INDEX_NONE);
    TestFalse(TEXT("No implicit first row"), Aim.Apply(State, Point, Rows));
    TestTrue(TEXT("Select then cancel"), Aim.Arm(State, 0));
    Aim.Reset();
    TestFalse(TEXT("Cancelled pick"), Aim.Apply(State, Point, Rows));
    TestTrue(TEXT("Bad replacement disarms"), Aim.Arm(State, 4) && !Aim.Arm(State, 5) &&
        Aim.ActiveRow(State) == INDEX_NONE && !Aim.Arm(State, INDEX_NONE));
    TestTrue(TEXT("Retarget while editing"), Aim.Arm(State, 1) && Aim.Arm(State, 2) && Aim.ActiveRow(State) == 2);
    TestTrue(TEXT("A pick needs no other completed fields or existing tokens"), Aim.Apply(State, Point, Rows));
    auto Expected = AimRows();
    Expected[2].X = TEXT("7.124");
    Expected[2].Y = TEXT("3.000");
    TestTrue(TEXT("Only X and Y of the selected model change"), SameInputs(Rows, Expected));
    TestEqual(TEXT("Success disarms"), Aim.ActiveRow(State), INDEX_NONE);
    TestFalse(TEXT("Second click ignored"), Aim.Apply(State, FVector2D::ZeroVector, Rows));
    TestTrue(TEXT("Second click preserves all fields"), SameInputs(Rows, Expected));
    TestTrue(TEXT("Another explicit pick"), Aim.Arm(State, 1) && Aim.Apply(State, FVector2D(-0.0004, -1.0008), Rows));
    Expected[1].X = TEXT("0.000");
    Expected[1].Y = TEXT("-1.001");
    TestTrue(TEXT("Negative near zero, sign and padding"), SameInputs(Rows, Expected));
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Existing review accepts the draft"), Draft.Review(*State.Deployment, Rows) && Draft.Poses.Num() == 5))
    { return false; }
    TestTrue(TEXT("Review uses the displayed decimals and original facing"),
        Draft.Poses[2].PositionInches == FVector2D(7.124, 3) && Draft.Poses[2].FacingDegrees == 123.456789);
    Draft.Edit();
    TestTrue(TEXT("Back to editing without losing typed precision"), SameInputs(Draft.Rows, Expected));

    State.Deployment->Members.SetNum(1);
    State.ViewerPlayerId = State.Deployment->PlayerId = TEXT("player-a");
    State.Error = TEXT("Previous rejection with a verified current offer");
    Rows.SetNum(1);
    TestTrue(TEXT("A single model can target a board edge after recovery"), Aim.Arm(State, 0) &&
        Aim.Apply(State, FVector2D(-5, 57), Rows) && Rows[0].X == TEXT("-5.000") && Rows[0].Y == TEXT("57.000"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttachedDraft495Test,
    "Warhammer.LiveCore.Unit.Deployment.AttachedDraft495", AimFlags)
bool FLiveCoreAttachedDraft495Test::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    auto State = AimState();
    auto& Offer = *State.Deployment;
    Offer.PlayerId = State.ViewerPlayerId = TEXT("player-a");
    Offer.UnitId = TEXT("attached-unit:guards");
    Offer.Members.Reset();
    State.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(FLiveCoreAttachedDeployment{1, 10});
    auto Delivery = MakeShared<FLiveCoreAttachedDelivery>();
    Delivery->ProjectionHash = FString::ChrN(64, TEXT('a'));
    Delivery->ProjectionVersion = State.ProjectionVersion;
    Delivery->PublicBaseline = TEXT("public-board");
    Offer.AttachedDelivery = Delivery;
    TArray<FDeploymentRow> Rows;
    for (int32 Index = 0; Index < 11; ++Index)
    {
        auto& Member = Offer.Members.AddDefaulted_GetRef();
        Member.ModelId = FString::Printf(TEXT("model-%d"), Index);
        Member.PhysicalUnitId = Index == 10 ? TEXT("leader") : TEXT("guards");
        if (Index == 10) { Member.Ellipse = FLiveCoreEllipse{60.0 / 25.4, 35.5 / 25.4, 0}; }
        else { Member.RadiusInches = 25.0 / 25.4 / 2; }
        Rows.Add(FDeploymentRow{Member.ModelId, TEXT("27"), TEXT("55"), Index == 10 ? TEXT("92.5") : TEXT("15")});
    }

    FDeploymentAim Aim;
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Can pick both components but no waypoints"), Offer.MemberLimit() == 11 &&
        Aim.Arm(State, 9) && !Aim.Arm(State, 10, 0) && !Aim.Arm(State, 11) &&
        Aim.Arm(State, 10) && Aim.Apply(State, FVector2D(25, 55), Rows) && Rows.Last().X == TEXT("25.000")))
    { return false; }
    auto Partial = Rows;
    Partial.Last().Facing.Reset();
    TestTrue(TEXT("No partial preview without the Leader's angle"), !Draft.Review(Offer, Partial) &&
        Draft.Error.Contains(TEXT("Row 11")) && !Draft.Offer && Draft.Poses.IsEmpty() && SameInputs(Draft.Rows, Partial));
    auto Reordered = Rows;
    Reordered.Swap(9, 10);
    TestFalse(TEXT("Bodyguard and Leader cannot be swapped"), Draft.Review(Offer, Reordered));
    if (!TestTrue(TEXT("Complete review preserves both facings"), Draft.Review(Offer, Rows) && Draft.Poses.Num() == 11 &&
        Draft.Poses[9].FacingDegrees == 15 && Draft.Poses.Last().FacingDegrees == 92.5 &&
        Draft.Poses.Last().PositionInches == FVector2D(25, 55))) { return false; }
    Draft.Edit();
    TestTrue(TEXT("Edit preserves the delivery and all inputs"), Draft.Offer && Draft.Offer->AttachedDelivery == Delivery &&
        Draft.Poses.IsEmpty() && SameInputs(Draft.Rows, Rows));
    TestTrue(TEXT("Arm the current row"), Aim.Arm(State, 10));
    auto Replacement = State;
    Replacement.Deployment->AttachedDelivery = MakeShared<FLiveCoreAttachedDelivery>(*Delivery);
    TestTrue(TEXT("An equal-looking delivery cannot reuse a pick or edit"),
        !Aim.Apply(Replacement, FVector2D(26, 55), Rows) && !Draft.Review(*Replacement.Deployment, Rows));
    TestTrue(TEXT("Review again on the same delivery"), Draft.Review(Offer, Rows));
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    State.bBusy = true;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Dispatch retires all private input"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty());
    State.bBusy = false;
    ++State.ProjectionVersion;
    TestFalse(TEXT("A stale delivery cannot arm a new pick"), Aim.Arm(State, 10));
    --State.ProjectionVersion;
    Offer.Members.Last().PhysicalUnitId = TEXT("guards");
    TestTrue(TEXT("A substituted physical unit loses the extended limit"), Offer.MemberLimit() == 5 &&
        !Aim.Arm(State, 0) && !Draft.Review(Offer, Rows));
    Offer.AttachedDelivery.Reset();
    for (auto& Member : Offer.Members) { Member.PhysicalUnitId.Reset(); }
    Offer.Members.Last().Ellipse.Reset();
    Offer.Members.Last().RadiusInches = 0.5;
    State.AttachedDeployment.Reset();
    TestTrue(TEXT("Eleven ordinary circles still exceed the editor limit"), Offer.MemberLimit() == 5 &&
        !Aim.Arm(State, 0) && !Draft.Review(Offer, Rows));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentAimRowsTest,
    "Warhammer.LiveCore.Unit.Deployment.PickRowIntegrity", AimFlags)
bool FLiveCoreDeploymentAimRowsTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const auto State = AimState();
    auto Reject = [&](const TCHAR* Label, TArray<FDeploymentRow> Rows, FVector2D Point)
    {
        const auto Before = Rows;
        FDeploymentAim Aim;
        TestTrue(Label, Aim.Arm(State, 1) && !Aim.Apply(State, Point, Rows) &&
            SameInputs(Rows, Before) && Aim.ActiveRow(State) == INDEX_NONE);
    };
    auto Rows = AimRows();
    const FVector2D Point(2, 9);
    Rows.Pop();
    Reject(TEXT("Omitted last member"), Rows, Point);
    Rows = AimRows();
    Rows.Add(FDeploymentRow{TEXT("extra"), TEXT(""), TEXT(""), TEXT("0")});
    Reject(TEXT("Extra row"), Rows, Point);
    Rows = AimRows();
    Rows.Swap(0, 4);
    Reject(TEXT("Reordered neighbours"), Rows, Point);
    Rows = AimRows();
    Rows[1].ModelId = TEXT("first");
    Reject(TEXT("Case drift on target"), Rows, Point);
    Rows = AimRows();
    Rows.Last().ModelId = Rows[0].ModelId;
    Reject(TEXT("Duplicate after target"), Rows, Point);

    Reject(TEXT("No rounding outside the lower edge"), AimRows(), FVector2D(-5.0001, 0));
    Reject(TEXT("No clamping beyond the upper edge"), AimRows(), FVector2D(1, 57.0001));
    FVector2D Invalid = Point;
    Invalid.X = std::numeric_limits<double>::quiet_NaN();
    Reject(TEXT("Nonfinite X"), AimRows(), Invalid);
    Invalid = Point;
    Invalid.Y = std::numeric_limits<double>::infinity();
    Reject(TEXT("Nonfinite Y"), AimRows(), Invalid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentAimScopeTest,
    "Warhammer.LiveCore.Unit.Deployment.PickCurrentOffer", AimFlags)
bool FLiveCoreDeploymentAimScopeTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const auto Current = AimState();
    const auto Before = AimRows();
    auto CheckChange = [&](const TCHAR* Label, auto Change, bool bCanStartNewPick = false)
    {
        auto Changed = Current;
        Change(Changed);
        FDeploymentAim Aim;
        auto Rows = Before;
        TestTrue(Label, Aim.Arm(Current, 2) && Aim.ActiveRow(Changed) == INDEX_NONE &&
            !Aim.Apply(Changed, FVector2D(3, 4), Rows) && SameInputs(Rows, Before) &&
            Aim.ActiveRow(Current) == INDEX_NONE && Aim.Arm(Changed, 2) == bCanStartNewPick);
    };
    CheckChange(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    CheckChange(TEXT("Unknown"), [](auto& S) { S.bUnknown = true; });
    CheckChange(TEXT("Reconciliation pending"), [](auto& S) { S.bCanReconcile = true; });
    CheckChange(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    CheckChange(TEXT("Detached"), [](auto& S) { S.bHasSession = false; });
    CheckChange(TEXT("Hidden"), [](auto& S) { S.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden; });
    CheckChange(TEXT("Invalidated"), [](auto& S) { LiveCoreProtocol::InvalidateDecisionPresentation(S); });
    CheckChange(TEXT("Wrong type"), [](auto& S) { S.RequestType = TEXT("movement"); });
    CheckChange(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    CheckChange(TEXT("Wrong session"), [](auto& S) { S.SessionId = TEXT("AIM-test"); });
    CheckChange(TEXT("Wrong request"), [](auto& S) { S.RequestId = TEXT("request"); });
    CheckChange(TEXT("Receipt ahead"), [](auto& S) { ++S.SessionRevision; });
    CheckChange(TEXT("Older offer"), [](auto& S) { --S.Deployment->Revision; });
    CheckChange(TEXT("Revision limit"), [](auto& S)
    { S.SessionRevision = S.ProjectionRevision = S.Deployment->Revision = Warhammer::Migration::E01::MaximumExactRevision; });
    CheckChange(TEXT("No applied projection"), [](auto& S) { S.ProjectionVersion = 0; });
    CheckChange(TEXT("No board"), [](auto& S) { S.BoardBoundsInches = FBox2D(ForceInit); });
    CheckChange(TEXT("Empty board"), [](auto& S) { S.BoardBoundsInches.Min = S.BoardBoundsInches.Max; });
    CheckChange(TEXT("No digest"), [](auto& S) { S.Deployment->ProposalDigest.Reset(); });
    CheckChange(TEXT("Unidentified member"), [](auto& S) { S.Deployment->Members[1].ModelId.Reset(); });
    CheckChange(TEXT("Duplicate member"), [](auto& S) { S.Deployment->Members[3] = S.Deployment->Members[4]; });
    CheckChange(TEXT("Oversize unit"), [](auto& S) { S.Deployment->Members.Add(FLiveCoreDeploymentMember{TEXT("Extra"), 1}); });
    CheckChange(TEXT("Invalid base"), [](auto& S) { S.Deployment->Members[4].RadiusInches = 0; });
    CheckChange(TEXT("Same revision, new projection"), [](auto& S) { ++S.ProjectionVersion; }, true);
    CheckChange(TEXT("Different board"), [](auto& S) { S.BoardBoundsInches.Min.X -= 1; }, true);
    CheckChange(TEXT("Different context"), [](auto& S) { S.Deployment->ProposalDigest = TEXT("proposal"); }, true);
    CheckChange(TEXT("Changed member order"), [](auto& S) { S.Deployment->Members.Swap(1, 4); }, true);
    CheckChange(TEXT("Changed footprint"), [](auto& S) { S.Deployment->Members[4].RadiusInches = 2; }, true);
    CheckChange(TEXT("New viewer"), [](auto& S) { S.ViewerPlayerId = S.Deployment->PlayerId = TEXT("player-a"); }, true);
    CheckChange(TEXT("New session"), [](auto& S) { S.SessionId = S.Deployment->SessionId = TEXT("new"); }, true);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRedeployAimTest, "Warhammer.LiveCore.Unit.Redeploy.AimAndRecovery", AimFlags)
bool FLiveCoreRedeployAimTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto State = AimState();
    auto& Offer = *State.Deployment;
    Offer.Action = ELiveCoreGroundAction::Redeployment;
    Offer.SourceRuleId = TEXT("core_rules:redeploy");
    for (auto& Member : Offer.Members) { Member.PlacedPoseDigest = TEXT("original"); }
    FDeploymentAim Aim;
    TestFalse(TEXT("Mismatched family"), Aim.Arm(State, 0));
    State.RequestType = TEXT("submit_redeploy_placement");
    auto Rows = AimRows();
    Rows[1].X = TEXT("8");
    TestTrue(TEXT("Pick replacement"), Aim.Arm(State, 0) && Aim.Apply(State, FVector2D(6, 7), Rows) &&
        Rows[0].X == TEXT("6.000") && Rows[0].Y == TEXT("7.000"));
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Review"), Draft.Review(Offer, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    auto OriginalDraft = Draft;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Unchanged offer recovers reviewed values"), Draft.Stage == FDeploymentDraft::EStage::Editing &&
        SameInputs(Rows, Draft.Rows) && Draft.Poses.IsEmpty());
    TestTrue(TEXT("Arm again"), Aim.Arm(State, 1));
    Offer.Members.Last().PlacedPoseDigest = TEXT("changed");
    TestFalse(TEXT("Stale aim cannot apply"), Aim.Apply(State, FVector2D(9, 4), Rows));
    OriginalDraft.OnSessionChanged(State);
    TestTrue(TEXT("Changed original discards submitted rows"), OriginalDraft.Rows.IsEmpty() && !OriginalDraft.Offer.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutAimTest, "Warhammer.LiveCore.Unit.Scout.AimAndRecovery", AimFlags)
bool FLiveCoreScoutAimTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto State = AimState();
    auto& Offer = *State.Deployment;
    Offer.Action = ELiveCoreGroundAction::ScoutMove;
    Offer.SourceRuleId = TEXT("core_rules:scouts");
    Offer.ScoutDistanceInches = 6;
    for (auto& Member : Offer.Members) { Member.PlacedPoseDigest = TEXT("original"); }
    State.RequestType = Offer.DecisionType();
    FDeploymentAim Aim;
    auto Rows = AimRows();
    Offer.Members[0].StartFacingDegrees = 0.000000001;
    Rows[0].Facing = FString::Printf(TEXT("%.17g"), Offer.Members[0].StartFacingDegrees);
    TestTrue(TEXT("Pick a Scout endpoint"), Aim.Arm(State, 1) && Aim.Apply(State, FVector2D(6, 50), Rows) &&
        Rows[1].X == TEXT("6.000") && Rows[1].Y == TEXT("50.000") && Rows[1].Facing == TEXT("180"));
    Rows[1].Waypoints = {{TEXT("3"), TEXT("49.5"), TEXT("135")}, {TEXT(""), TEXT(""), TEXT("9")}};
    TestTrue(TEXT("Aim at second waypoint only"), Aim.Arm(State, 1, 1) && Aim.ActiveWaypoint() == 1 &&
        Aim.Apply(State, FVector2D(4, 50.1), Rows) && Rows[1].Waypoints[1].X == TEXT("4.000") &&
        Rows[1].Waypoints[1].Y == TEXT("50.100") && Rows[1].Waypoints[1].Facing == TEXT("9") &&
        Rows[1].Waypoints[0].X == TEXT("3") && Rows[1].X == TEXT("6.000") && Rows[1].Facing == TEXT("180"));
    TestTrue(TEXT("A removed waypoint cannot overwrite an endpoint"), Aim.Arm(State, 1, 2) &&
        !Aim.Apply(State, FVector2D(8, 8), Rows) && Rows[1].X == TEXT("6.000"));
    TestFalse(TEXT("No waypoint slot beyond editor capacity"), Aim.Arm(State, 1, FLiveCoreDeploymentPose::MaxWaypoints));
    TestTrue(TEXT("Bind waypoint to delivery"), Aim.Arm(State, 1, 0));
    ++State.ProjectionVersion;
    TestFalse(TEXT("Stale point ignored"), Aim.Apply(State, FVector2D(8, 8), Rows));
    FDeploymentDraft Draft;
    auto Invalid = Rows;
    Invalid[1].Waypoints[1].Facing = TEXT("360");
    TestTrue(TEXT("Invalid waypoint leaves no partial preview"), !Draft.Review(Offer, Invalid) &&
        Draft.Poses.IsEmpty() && Draft.Error.Contains(TEXT("Row 2 waypoint 2")) &&
        Draft.Rows[1].Waypoints[1].Facing == TEXT("360") && Draft.Rows.Last().Y == TEXT("7"));
    Invalid[1].Waypoints[1] = {TEXT("-"), TEXT("2"), TEXT("0")};
    TestFalse(TEXT("Partial coordinate"), Draft.Review(Offer, Invalid));
    Invalid[1].Waypoints.Init(Rows[1].Waypoints[0], FLiveCoreDeploymentPose::MaxWaypoints + 1);
    TestFalse(TEXT("Too many points"), Draft.Review(Offer, Invalid));
    auto PlacementRows = Rows;
    PlacementRows[0].Facing = TEXT("0");
    TestTrue(TEXT("Deployment rejects the waypoint itself"), !Draft.Review(*AimState().Deployment, PlacementRows) &&
        Draft.Error == TEXT("Unsupported waypoint list on row 2.") && Draft.Poses.IsEmpty());
    if (!TestTrue(TEXT("Review paths"), Draft.Review(Offer, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    TestTrue(TEXT("Waypoint order and facing"), Draft.Poses[1].Waypoints.Num() == 2 &&
        Draft.Poses[1].Waypoints[0].PositionInches == FVector2D(3, 49.5) &&
        Draft.Poses[1].Waypoints[0].FacingDegrees == 135 && Draft.Poses[1].Waypoints[1].FacingDegrees == 9);
    TestTrue(TEXT("Original Scout facing retained"), Draft.Poses[0].FacingDegrees == Offer.Members[0].StartFacingDegrees);
    auto Recovered = Draft;
    Recovered.OnSessionChanged(State);
    TestTrue(TEXT("Matching starts restore all inputs"), Recovered.Stage == FDeploymentDraft::EStage::Editing &&
        SameInputs(Rows, Recovered.Rows) && Recovered.Poses.IsEmpty());
    auto Handoff = State;
    Handoff.bHandoffPending = true;
    Recovered.OnSessionChanged(Handoff);
    TestTrue(TEXT("Handoff clears waypoints"), Recovered.Rows.IsEmpty() && Recovered.Poses.IsEmpty());
    TestTrue(TEXT("New pick"), Aim.Arm(State, 0));
    Offer.Members.Last().StartInches.X += 0.001;
    TestFalse(TEXT("Changed start cancels pick"), Aim.Apply(State, FVector2D(3, 7), Rows));
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Different path drops submitted draft"), Draft.Rows.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalAimTest, "Warhammer.LiveCore.Unit.NormalMove.AimAndReplacement", AimFlags)
bool FLiveCoreNormalAimTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    namespace Boundary = Warhammer::Migration::E01;
    auto State = AimState();
    auto& Offer = *State.Deployment;
    Offer.Action = ELiveCoreGroundAction::NormalMove;
    Offer.SourceRuleId.Reset();
    Offer.RulesetHash.Reset();
    State.RequestType = Offer.DecisionType();
    Offer.Members.Add(FLiveCoreDeploymentMember{TEXT("Sixth"), 0.75});
    for (auto& Member : Offer.Members) { Member.PlacedPoseDigest = TEXT("original"); }
    FDeploymentAim Aim;
    auto Rows = AimRows();
    Rows.Add(FDeploymentRow{TEXT("Sixth"), TEXT("12"), TEXT("3"), TEXT("90")});
    for (int32 Index = 1; Index <= 9; ++Index)
    {
        Rows.Last().Waypoints.Add(FWaypointRow{FString::FromInt(Index), TEXT("3"), TEXT("45")});
    }
    const int32 LastModel = Rows.Num() - 1;
    const int32 LastVia = Rows.Last().Waypoints.Num() - 1;
    if (!TestTrue(TEXT("Aim only at a current model and existing waypoint"),
        !Aim.Arm(State, -1) && !Aim.Arm(State, LastModel, -2) &&
        Aim.Arm(State, LastModel, LastVia + 1) && !Aim.Apply(State, FVector2D(10, 3), Rows) &&
        Aim.Arm(State, LastModel, LastVia) && Aim.Apply(State, FVector2D(10, 3), Rows) &&
        Rows.Last().Waypoints.Last().X == TEXT("10.000") && Rows.Last().X == TEXT("12")))
    { return false; }
    Rows[1].Waypoints = {{TEXT(""), TEXT(""), TEXT("135")}};
    if (!TestTrue(TEXT("Pick waypoint then destination without changing facing"),
        Aim.Arm(State, 1, 0) && Aim.Apply(State, FVector2D(4, 50), Rows) &&
        Aim.Arm(State, 1) && Aim.Apply(State, FVector2D(6, 51), Rows) &&
        Rows[1].Waypoints[0].X == TEXT("4.000") && Rows[1].Waypoints[0].Y == TEXT("50.000") &&
        Rows[1].Waypoints[0].Facing == TEXT("135") && Rows[1].X == TEXT("6.000") &&
        Rows[1].Y == TEXT("51.000") && Rows[1].Facing == TEXT("180"))) { return false; }
    FDeploymentDraft Draft;
    Rows.Last().Waypoints.Last().Facing = TEXT("-1");
    TestTrue(TEXT("Invalid facing on the last waypoint blocks the entire preview"),
        !Draft.Review(Offer, Rows) && Draft.Poses.IsEmpty());
    Rows.Last().Waypoints.Last().Facing = TEXT("45");
    if (!TestTrue(TEXT("Review Normal Move"), Draft.Review(Offer, Rows))) { return false; }
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Encode the complete reviewed route"), Boundary::ReadCommandEnvelope(
        LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses), Envelope, ReadError,
        Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Paths = Payload->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths"));
    if (!TestEqual(TEXT("One path per model"), Paths.Num(), Rows.Num())) { return false; }
    const auto LastPath = Paths.Last()->AsObject();
    const auto& Poses = LastPath->GetArrayField(TEXT("poses"));
    TestTrue(TEXT("Last path preserves the picked waypoint before the endpoint"),
        LastPath->GetStringField(TEXT("model_id")) == Rows.Last().ModelId &&
        Poses.Num() == Rows.Last().Waypoints.Num() + 2 &&
        Poses[LastVia + 1]->AsObject()->GetObjectField(TEXT("position"))->GetNumberField(TEXT("x")) == 10 &&
        Poses.Last()->AsObject()->GetObjectField(TEXT("position"))->GetNumberField(TEXT("x")) == 12);
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    State.bUnknown = true;
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Unknown command locks inputs"), Draft.Stage == FDeploymentDraft::EStage::Submitted &&
        SameInputs(Rows, Draft.Rows));
    State.bUnknown = false;
    State.bLastCommandHasOutcome = State.bLastCommandCommitted = true;
    State.bLastCommandAccepted = false;
    ++State.ProjectionVersion;
    Offer.Revision = State.ProjectionRevision = ++State.SessionRevision;
    Offer.RequestId = State.RequestId = TEXT("Replacement");
    Offer.ProposalDigest = TEXT("ReplacementProposal");
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Committed rejection with new request clears all edits"),
        Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() &&
        Draft.Poses.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAdvanceAimTest, "Warhammer.LiveCore.Unit.Advance.RollChange", AimFlags)
bool FLiveCoreAdvanceAimTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto State = AimState();
    auto& Offer = *State.Deployment;
    Offer.Action = ELiveCoreGroundAction::Advance;
    Offer.SourceRuleId.Reset();
    Offer.RulesetHash.Reset();
    Offer.AdvanceBonusInches = 4;
    Offer.AdvanceRollDigest = TEXT("FirstRoll");
    State.RequestType = Offer.DecisionType();
    for (auto& Member : Offer.Members) { Member.PlacedPoseDigest = TEXT("original"); }
    FDeploymentAim Aim;
    auto Rows = AimRows();
    Rows[1].X = TEXT("2");
    Rows[1].Waypoints = {{TEXT("3"), TEXT("49.5"), TEXT("75")}};
    const auto Before = Rows;
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("Can aim an Advance waypoint and review paths"),
        Aim.Arm(State, 1, 0) && Draft.Review(Offer, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    auto Same = Draft;
    Same.OnSessionChanged(State);
    TestTrue(TEXT("Same offer retains all Advance inputs"), SameInputs(Same.Rows, Before) &&
        Same.Stage == FDeploymentDraft::EStage::Editing);
    Offer.AdvanceRollDigest = TEXT("DifferentRollWithSameBonus");
    TestTrue(TEXT("Changed roll cancels pick even if bonus is the same"),
        !Aim.Apply(State, FVector2D(4, 50), Rows) && SameInputs(Rows, Before));
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Changed roll discards draft"), Draft.Rows.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}

#endif
