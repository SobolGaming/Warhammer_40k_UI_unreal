#include "LiveCore/LiveCoreDeploymentGround.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreInspection.h"
#include "Misc/AutomationTest.h"

#include <limits>

namespace
{
constexpr EAutomationTestFlags DeploymentGroundFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentGroundRayTest,
    "Warhammer.LiveCore.Unit.Deployment.GroundRay", DeploymentGroundFlags)
bool FLiveCoreDeploymentGroundRayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FBox2D Bounds(FVector2D(5, 5), FVector2D(45, 65));
    const FVector Down(0, 0, -1);
    const auto Vertical = DeploymentGroundInches(Bounds, FVector(10.795, 8.89, 100), Down);
    TestTrue(TEXT("Centred on (25, 35) inches with reversed Y"),
        Vertical.IsSet() && Vertical->Equals(FVector2D(29.25, 31.5), 1.e-10));

    const FVector2D Target(30.123456789, 43.568247135);
    const FVector Ground = DisplayPoint(FVector(Target, 0), Bounds.GetCenter());
    const FVector Offset(42, -15, 96);
    const auto Oblique = DeploymentGroundInches(Bounds, Ground + Offset, -Offset * 0.25);
    TestTrue(TEXT("Oblique ray recovers the unsnapped ground point"),
        Oblique.IsSet() && Oblique->Equals(Target, 1.e-10));

    // These half-extents can round outwards when converted back to inches.
    const FBox2D Edges(FVector2D(0, 0), FVector2D(26, 52));
    for (const FVector2D Corner : {Edges.Min, Edges.Max})
    {
        const FVector Above = DisplayPoint(FVector(Corner, 10), Edges.GetCenter());
        const auto Hit = DeploymentGroundInches(Edges, Above, Down);
        TestTrue(TEXT("Exact board corner is included"), Hit.IsSet() && *Hit == Corner);
    }
    for (const FVector2D Outside : {FVector2D(-1.e-9, 26), FVector2D(26 + 1.e-9, 26),
        FVector2D(13, -1.e-9), FVector2D(13, 52 + 1.e-9)})
    {
        const FVector Above = DisplayPoint(FVector(Outside, 10), Edges.GetCenter());
        TestFalse(TEXT("Off-board hit is never clamped"), DeploymentGroundInches(Edges, Above, Down).IsSet());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentGroundMissTest,
    "Warhammer.LiveCore.Unit.Deployment.GroundMiss", DeploymentGroundFlags)
bool FLiveCoreDeploymentGroundMissTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FBox2D Bounds(FVector2D(0, 0), FVector2D(44, 60));
    const FVector Above(0, 0, 100);
    const FVector Down(0, 0, -1);
    TestFalse(TEXT("Zero direction"), DeploymentGroundInches(Bounds, Above, FVector::ZeroVector).IsSet());
    TestFalse(TEXT("Parallel ray"), DeploymentGroundInches(Bounds, Above, FVector::ForwardVector).IsSet());
    TestFalse(TEXT("Ground behind ray"), DeploymentGroundInches(Bounds, Above, -Down).IsSet());
    TestFalse(TEXT("No forward travel"), DeploymentGroundInches(Bounds, FVector::ZeroVector, Down).IsSet());

    FBox2D Invalid = Bounds;
    Invalid.bIsValid = false;
    TestFalse(TEXT("Invalid box"), DeploymentGroundInches(Invalid, Above, Down).IsSet());
    TestFalse(TEXT("Zero width"), DeploymentGroundInches(FBox2D(Bounds.Min, FVector2D(0, 60)), Above, Down).IsSet());
    TestFalse(TEXT("Inverted height"), DeploymentGroundInches(FBox2D(Bounds.Min, FVector2D(44, -1)), Above, Down).IsSet());
    Invalid = Bounds;
    Invalid.Min.Y = -std::numeric_limits<double>::infinity();
    TestFalse(TEXT("Infinite extent"), DeploymentGroundInches(Invalid, Above, Down).IsSet());
    FVector BadOrigin = Above;
    BadOrigin.X = std::numeric_limits<double>::quiet_NaN();
    TestFalse(TEXT("NaN origin"), DeploymentGroundInches(Bounds, BadOrigin, Down).IsSet());
    FVector BadRay = Down;
    BadRay.Z = -std::numeric_limits<double>::infinity();
    TestFalse(TEXT("Infinite ray"), DeploymentGroundInches(Bounds, Above, BadRay).IsSet());
    return true;
}

#endif
