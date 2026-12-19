#include "LiveCore/LiveCoreGrid.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "LiveCore/LiveCoreCamera.h"
#include "LiveCore/LiveCoreDeploymentGround.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreGridTest
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

FLiveCoreState Board()
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("grid");
    State.ViewerPlayerId = TEXT("player-a");
    State.ProjectionVersion = 2;
    State.SessionRevision = State.ProjectionRevision = 3;
    State.DecisionPresentation = ELiveCoreDecisionPresentation::NoPending;
    State.BoardBoundsInches = FBox2D(FVector2D(-3.5, 2.25), FVector2D(56.5, 46.25));
    return State;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreGridGeometryTest,
    "Warhammer.LiveCore.Unit.Grid.GeometryAndPicking", LiveCoreGridTest::Flags)
bool FLiveCoreGridGeometryTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto State = LiveCoreGridTest::Board();
    const FVector2D Target(10.125, 19.6875);
    auto& Model = State.Models.AddDefaulted_GetRef();
    Model.PositionInches = FVector(Target, 0);
    Model.RadiusInches = 0.5;
    const FVector Above = DisplayPoint(Model.PositionInches, State.BoardBoundsInches.GetCenter()) + FVector(0, 0, 10);
    for (int32 Spacing : {0, 1, 5})
    {
        const auto Strips = BoardGridTransforms(State, Spacing);
        const int32 Expected = Spacing == 0 ? 0 : (Spacing == 1 ? 102 : 19);
        if (!TestEqual(TEXT("Interior strips only"), Strips.Num(), Expected)) { return false; }
        if (Spacing)
        {
            const int32 FirstRow = 59 / Spacing;
            TestTrue(TEXT("First column at a full step from minimum X"), Strips[0].GetLocation().Equals(
                FVector((Spacing - 30) * CmPerInch, 0, 0.03)));
            TestTrue(TEXT("First row at reflected minimum Y plus one step"), Strips[FirstRow].GetLocation().Equals(
                FVector(0, (22 - Spacing) * CmPerInch, 0.03)));
            TestTrue(TEXT("Strips span the board in the correct axis"),
                FMath::IsNearlyEqual(Strips[0].GetScale3D().Y * 100, 44 * CmPerInch) &&
                FMath::IsNearlyEqual(Strips[FirstRow].GetScale3D().X * 100, 60 * CmPerInch));
        }
        TestEqual(TEXT("Same token at every scale"), PickModel(State, Above, FVector::DownVector), 0);
        const auto Hit = DeploymentGroundInches(State.BoardBoundsInches, Above, FVector::DownVector);
        TestTrue(TEXT("Fractional ground point stays continuous"), Hit.IsSet() && Hit.GetValue().Equals(Target, 1.e-6));
        TestFalse(TEXT("Outside clicks stay outside"), DeploymentGroundInches(
            State.BoardBoundsInches, FVector(30.01 * CmPerInch, 0, 10), FVector::DownVector).IsSet());
    }
    State.BoardBoundsInches.Max = State.BoardBoundsInches.Min + FVector2D(10.01, 5.5);
    TestEqual(TEXT("Skip a strip that would cross a fractional edge"), BoardGridTransforms(State, 5).Num(), 2);
    TestTrue(TEXT("Unsupported spacing stays off"), BoardGridTransforms(State, 2).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreGridScopeTest,
    "Warhammer.LiveCore.Unit.Grid.ScopeAndScale", LiveCoreGridTest::Flags)
bool FLiveCoreGridScopeTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    auto State = LiveCoreGridTest::Board();
    const auto Current = [&State]() { return CanShowBoardGrid(State, TEXT("grid"), TEXT("player-a"), 2); };
    TestTrue(TEXT("Current matching delivery"), Current());
    TestFalse(TEXT("Wrong session"), CanShowBoardGrid(State, TEXT("GRID"), TEXT("player-a"), 2));
    TestFalse(TEXT("Wrong viewer"), CanShowBoardGrid(State, TEXT("grid"), TEXT("Player-a"), 2));
    TestFalse(TEXT("Replaced projection"), CanShowBoardGrid(State, TEXT("grid"), TEXT("player-a"), 1));
    for (bool* Blocker : {&State.bBusy, &State.bUnknown, &State.bCanReconcile,
        &State.bHandoffPending, &State.bDisplayDeclineSnapshot})
    {
        *Blocker = true;
        TestTrue(TEXT("Invalidated grid has no geometry"), !Current() && BoardGridTransforms(State, 1).IsEmpty());
        *Blocker = false;
    }
    State.bHasSession = false;
    TestFalse(TEXT("Disconnected"), Current());
    State.bHasSession = true;
    ++State.SessionRevision;
    TestFalse(TEXT("Stale projection"), Current());
    --State.SessionRevision;
    State.BoardBoundsInches.Max.X += 1000;
    TestTrue(TEXT("Excessive extent rejected"), !Current() && BoardGridTransforms(State, 1).IsEmpty());

    FTabletopCamera Camera;
    TestFalse(TEXT("No camera layout"), GridReadable(Camera, 1));
    FCameraLayout Layout;
    Layout.ViewportPixels = FVector2D(1280, 720);
    Layout.SurfacePixels = FBox2D(FVector2D(360, 100), FVector2D(1000, 680));
    Camera.SetBounds(FBox(FVector(-77, -56, -2), FVector(77, 56, 2)));
    Camera.SetLayout(Layout);
    TestTrue(TEXT("Fine grid at frame"), GridReadable(Camera, 1));
    Camera.Orbit(FVector2D(0, -500));
    Camera.Zoom(-8);
    Camera.Zoom(-8);
    TestFalse(TEXT("Fine grid suppressed at shallow, distant view"), GridReadable(Camera, 1));
    TestTrue(TEXT("Wider spacing remains readable"), GridReadable(Camera, 5));
    Camera.Zoom(8);
    Camera.Zoom(8);
    TestTrue(TEXT("Original spacing returns on zoom in"), GridReadable(Camera, 1));
    return true;
}
#endif
