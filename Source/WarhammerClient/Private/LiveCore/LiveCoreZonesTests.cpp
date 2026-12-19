#include "LiveCore/LiveCoreZones.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "LiveCore/LiveCoreDeploymentGround.h"
#include "LiveCore/LiveCoreGrid.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreZonesTest
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic 49.3 projection. B comes first. A's inset ring starts at its
// upper-right corner. Neither the order nor the zone IDs imply an owner.
constexpr const TCHAR* First = TEXT(R"("one":{"entity_kind":"deployment_zone","deployment_zone_id":"one",
    "owner_player_id":"player-b","shape":{"circle_cutouts":[],"polygon_cutouts":[],
    "polygons":[[{"x_inches":0,"y_inches":0},{"x_inches":44,"y_inches":0},
                 {"x_inches":44,"y_inches":18},{"x_inches":0,"y_inches":18}]]}})");
constexpr const TCHAR* Second = TEXT(R"("two":{"entity_kind":"deployment_zone","deployment_zone_id":"two",
    "owner_player_id":"player-a","shape":{"circle_cutouts":[],"polygon_cutouts":[],
    "polygons":[[{"x_inches":38.75,"y_inches":56.25},{"x_inches":4,"y_inches":56.25},
                 {"x_inches":4,"y_inches":40.5},{"x_inches":38.75,"y_inches":40.5}]]}})");

FString Projection()
{
    return FString(TEXT(R"({"schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "session_id":"session-Zone","session_revision":32,"projection_state_hash":"test","projection":{
        "projection_schema":"game-view-v14-viewer-identities","viewer_role":"player","viewer_player_id":"player-a",
        "projection_state_hash":"test","game_id":"Zone","stage":"battle","player_ids":["player-a","player-b"],
        "public_secondary_mission_choices":[],"pending_decision":null,"pending_proposal":null,
        "battlefield_view":{"schema_version":"battlefield-view-v5-rules-unit-membership",
            "coordinate_space":"battlefield_inches_right_handed_z_up","coordinate_spec_version":"battlefield-coordinate-v1",
            "bounds":{"min_x_inches":0,"min_y_inches":0,"min_z_inches":0,"max_x_inches":44,"max_y_inches":60},
            "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{},
                "deployment_zones_by_id":{$first,$second}}}}})"))
        .Replace(TEXT("$first"), First).Replace(TEXT("$second"), Second);
}

bool Read(FLiveCoreState& State, const FString& Wire, const TCHAR* Viewer = TEXT("player-a"))
{
    State.bHasSession = true;
    State.SessionId = TEXT("session-Zone");
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error, Viewer, TEXT("Zone"));
}

bool Current(const FLiveCoreState& State)
{
    return Warhammer::LiveCore::CanShowDeploymentZones(State, State.SessionId, State.ViewerPlayerId, State.ProjectionVersion);
}

bool Hidden(const FLiveCoreState& State)
{
    using namespace Warhammer::LiveCore;
    return !Current(State) && DeploymentZoneTransforms(State, TEXT("player-a")).IsEmpty() &&
        DeploymentZoneTransforms(State, TEXT("player-b")).IsEmpty();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreZonesProjectionTest,
    "Warhammer.LiveCore.Unit.Zones.AuthoritativePair", LiveCoreZonesTest::Flags)
bool FLiveCoreZonesProjectionTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreZonesTest;
    using namespace Warhammer::LiveCore;
    const FString Wire = Projection();
    FLiveCoreState State;
    if (!TestTrue(TEXT("A fresh delivery provides both outlines"), Read(State, Wire) && Current(State) &&
        State.DeploymentZones.IsSet())) { return false; }
    const auto& Pair = State.DeploymentZones.GetValue();
    TestEqualSensitive(TEXT("A's ID"), Pair.A.Id, FString(TEXT("two")));
    TestEqualSensitive(TEXT("B's ID"), Pair.B.Id, FString(TEXT("one")));
    TestTrue(TEXT("Issued assignments and exact fractional bounds"),
        Pair.A.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
        Pair.B.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Pair.A.BoundsInches.Min == FVector2D(4, 40.5) && Pair.A.BoundsInches.Max == FVector2D(38.75, 56.25) &&
        Pair.B.BoundsInches.Min == FVector2D(0, 0) && Pair.B.BoundsInches.Max == FVector2D(44, 18));
    FLiveCoreState Alternate;
    const FString Swapped = Wire.Replace(First, *FString(First).Replace(TEXT("player-b"), TEXT("player-a")))
        .Replace(Second, *FString(Second).Replace(TEXT("player-a"), TEXT("player-b")));
    TestTrue(TEXT("Owners follow the projection even when sides swap"),
        Read(Alternate, Swapped) && Current(Alternate) && Alternate.DeploymentZones.IsSet() &&
        Alternate.DeploymentZones->A.Id.Equals(TEXT("one"), ESearchCase::CaseSensitive) &&
        Alternate.DeploymentZones->A.BoundsInches.Max == FVector2D(44, 18) &&
        Alternate.DeploymentZones->B.Id.Equals(TEXT("two"), ESearchCase::CaseSensitive));

    // Every case starts with a valid pair. An unsupported optional map must
    // replace it with neither outline while leaving the new board usable.
    auto Unsupported = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        auto Next = State;
        const FString Changed = Wire.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, Read(Next, Changed) && Next.ProjectionVersion > State.ProjectionVersion &&
            !Next.DeploymentZones.IsSet() && Hidden(Next) && CanInspect(Next) && BoardGridTransforms(Next, 5).Num() == 19);
    };
    Unsupported(TEXT("Missing map"), TEXT("deployment_zones_by_id"), TEXT("unrelated"));
    const FString Rows = FString(First) + TEXT(",") + Second;
    Unsupported(TEXT("Empty map"), *Rows, TEXT(""));
    Unsupported(TEXT("No second owner"), *Rows, First);
    Unsupported(TEXT("Extra row"), Second, *(FString(Second) + TEXT(",\"extra\":null")));
    Unsupported(TEXT("Wrong map type"), *(TEXT("{") + Rows + TEXT("}")), TEXT("[]"));
    Unsupported(TEXT("Null row"), Second, TEXT("\"two\":null"));
    Unsupported(TEXT("Case-mismatched ID"), TEXT("\"two\":"), TEXT("\"TWO\":"));
    Unsupported(TEXT("Empty ID and key"), TEXT("\"two\""), TEXT("\"\""));
    Unsupported(TEXT("Unsafe ID and key"), TEXT("\"two\""), TEXT("\"two words\""));
    Unsupported(TEXT("Wrong kind"), TEXT("\"deployment_zone\""), TEXT("\"battlefield_region\""));
    Unsupported(TEXT("Repeated owner"), First, *FString(First).Replace(TEXT("player-b"), TEXT("player-a")));
    Unsupported(TEXT("Owner is case sensitive"), First, *FString(First).Replace(TEXT("player-b"), TEXT("Player-b")));
    Unsupported(TEXT("Foreign owner"), First, *FString(First).Replace(TEXT("player-b"), TEXT("player-c")));
    Unsupported(TEXT("Unknown board schema"), TEXT("battlefield-view-v5-rules-unit-membership"), TEXT("future"));
    Unsupported(TEXT("Unknown coordinates"), TEXT("battlefield-coordinate-v1"), TEXT("future"));
    Unsupported(TEXT("Raised table"), TEXT("\"min_z_inches\":0"), TEXT("\"min_z_inches\":1"));
    Unsupported(TEXT("Text coordinate"), TEXT("40.5"), TEXT("\"40.5\""));
    Unsupported(TEXT("Boolean coordinate"), TEXT("40.5"), TEXT("true"));
    Unsupported(TEXT("Off board"), TEXT("56.25"), TEXT("60.001"));
    Unsupported(TEXT("Overlapping rectangles"), TEXT("40.5"), TEXT("17.5"));
    Unsupported(TEXT("No height"), TEXT("40.5"), TEXT("56.25"));
    Unsupported(TEXT("Too narrow for two strips"), TEXT("40.5"), TEXT("56.125"));
    Unsupported(TEXT("Slanted side"), TEXT("4,\"y_inches\":40.5"), TEXT("5,\"y_inches\":40.5"));
    Unsupported(TEXT("Repeated point"), TEXT("4,\"y_inches\":40.5"), TEXT("4,\"y_inches\":56.25"));
    Unsupported(TEXT("Clockwise ring"), TEXT("40.5"), TEXT("59"));
    Unsupported(TEXT("Missing vertex"), TEXT(",{\"x_inches\":38.75,\"y_inches\":40.5}"), TEXT(""));
    Unsupported(TEXT("Multiple rings"), TEXT("\"polygons\":[["), TEXT("\"polygons\":[[],["));
    Unsupported(TEXT("Circle cutout"), TEXT("\"circle_cutouts\":[]"), TEXT("\"circle_cutouts\":[{}]"));
    Unsupported(TEXT("Polygon cutout"), TEXT("\"polygon_cutouts\":[]"), TEXT("\"polygon_cutouts\":[{}]"));
    Unsupported(TEXT("Undisclosed cutouts"), TEXT("\"circle_cutouts\":[],"), TEXT(""));
    Unsupported(TEXT("Unexpected point field"), TEXT("\"y_inches\":40.5"), TEXT("\"y_inches\":40.5,\"z_inches\":0"));
    TestFalse(TEXT("A projection cannot satisfy a B read"), Read(State, Wire, TEXT("player-b")));
    TestFalse(TEXT("Duplicate map keys reject the entire wire"), Read(State, Wire.Replace(Second, First)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreZonesScopeTest,
    "Warhammer.LiveCore.Unit.Zones.ScopeAndRefresh", LiveCoreZonesTest::Flags)
bool FLiveCoreZonesScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreZonesTest;
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Initial delivery"), Read(State, Projection()) && Current(State))) { return false; }
    const auto Previous = State;
    if (!TestTrue(TEXT("Same revision refresh"), Read(State, Projection()) && Current(State) &&
        State.ProjectionRevision == Previous.ProjectionRevision && State.ProjectionVersion > Previous.ProjectionVersion))
    { return false; }
    TestFalse(TEXT("Old scene delivery"), CanShowDeploymentZones(State, State.SessionId, State.ViewerPlayerId, Previous.ProjectionVersion));
    TestFalse(TEXT("Wrong session"), CanShowDeploymentZones(State, TEXT("session-zone"), State.ViewerPlayerId, State.ProjectionVersion));
    TestFalse(TEXT("Wrong viewer"), CanShowDeploymentZones(State, State.SessionId, TEXT("Player-a"), State.ProjectionVersion));
    const auto Refreshed = State.DeploymentZones;
    State.DeploymentZones = Previous.DeploymentZones;
    TestTrue(TEXT("Replayed pair on a new delivery"), Hidden(State));
    State.DeploymentZones = Refreshed;
    State.DeploymentZones->ViewerPlayerId = TEXT("player-b");
    TestTrue(TEXT("Another player's pair"), Hidden(State));
    State.DeploymentZones = Refreshed;
    State.DeploymentZones->SessionId = TEXT("session-zone");
    TestTrue(TEXT("Another session's pair"), Hidden(State));
    State.DeploymentZones = Refreshed;
    --State.DeploymentZones->Revision;
    TestTrue(TEXT("Earlier pair revision"), Hidden(State));
    State.DeploymentZones = Refreshed;
    State.DeploymentZones->A.Id = State.DeploymentZones->B.Id;
    TestTrue(TEXT("Duplicate outline IDs"), Hidden(State));
    State.DeploymentZones = Refreshed;
    State.BoardBoundsInches.Max.X = 513;
    TestTrue(TEXT("Unsupported board scale"), Hidden(State));
    State.BoardBoundsInches.Max.X = 44;
    for (bool* Blocker : {&State.bBusy, &State.bUnknown, &State.bCanReconcile, &State.bHandoffPending, &State.bDisplayDeclineSnapshot})
    {
        *Blocker = true;
        TestTrue(TEXT("No geometry in transition"), Hidden(State));
        *Blocker = false;
    }
    ++State.SessionRevision;
    TestTrue(TEXT("Receipt is ahead of the board"), Hidden(State));
    --State.SessionRevision;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh drops the previous pair"), !State.DeploymentZones.IsSet() && Hidden(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreZonesGeometryTest,
    "Warhammer.LiveCore.Unit.Zones.DisplayAndPicking", LiveCoreZonesTest::Flags)
bool FLiveCoreZonesGeometryTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreZonesTest;
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Current inset rectangle"), Read(State, Projection()) && Current(State))) { return false; }
    const FVector2D Target(4.0625, 40.5625);
    auto& Model = State.Models.AddDefaulted_GetRef();
    Model.PositionInches = FVector(Target, 0);
    Model.RadiusInches = 0.5;
    const FVector Above = DisplayPoint(Model.PositionInches, State.BoardBoundsInches.GetCenter()) + FVector(0, 0, 10);
    const auto A = DeploymentZoneTransforms(State, TEXT("player-a"));
    const auto B = DeploymentZoneTransforms(State, TEXT("player-b"));
    if (!TestTrue(TEXT("Exactly four edges for each player"), A.Num() == 4 && B.Num() == 4)) { return false; }
    TestTrue(TEXT("Unknown owner has no geometry"), DeploymentZoneTransforms(State, TEXT("Player-b")).IsEmpty());
    // The display meshes are 100 cm cubes. Check their exterior faces, including
    // the Y reflection and the joins between full-width rows and inset columns.
    auto Strip = [](const FTransform& Transform, double X0, double Y0, double X1, double Y1)
    {
        return Transform.TransformPosition(FVector(-50, -50, 0)).Equals(FVector(X0, Y0, 0.05), 1.e-5) &&
            Transform.TransformPosition(FVector(50, 50, 0)).Equals(FVector(X1, Y1, 0.05), 1.e-5);
    };
    constexpr double Left = -18 * 2.54, Right = 16.75 * 2.54, Top = -26.25 * 2.54, Bottom = -10.5 * 2.54;
    constexpr double Width = 0.45;
    TestTrue(TEXT("A's exact inset edges"),
        Strip(A[0], Left, Bottom - Width, Right, Bottom) && Strip(A[1], Left, Top, Right, Top + Width) &&
        Strip(A[2], Left, Top + Width, Left + Width, Bottom - Width) &&
        Strip(A[3], Right - Width, Top + Width, Right, Bottom - Width));
    TestTrue(TEXT("B's board edges"), Strip(B[0], -22 * 2.54, 30 * 2.54 - Width, 22 * 2.54, 30 * 2.54) &&
        Strip(B[1], -22 * 2.54, 12 * 2.54, 22 * 2.54, 12 * 2.54 + Width));
    TestTrue(TEXT("Both grid spacings remain available"),
        BoardGridTransforms(State, 1).Num() == 102 && BoardGridTransforms(State, 5).Num() == 19);
    TestEqual(TEXT("A token on the outline remains pickable"), PickModel(State, Above, FVector::DownVector), 0);
    const auto Hit = DeploymentGroundInches(State.BoardBoundsInches, Above, FVector::DownVector);
    TestTrue(TEXT("The fractional point stays unsnapped"), Hit.IsSet() && Hit.GetValue().Equals(Target, 1.e-6));
    return true;
}
#endif
