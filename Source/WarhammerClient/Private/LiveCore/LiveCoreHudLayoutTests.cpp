#include "LiveCore/LiveCoreHudLayout.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Framework/Application/SlateApplication.h"
#include "LiveCore/SLiveActionScrollBox.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Layout/SSpacer.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreActionScrollTest,
    "Warhammer.LiveCore.Unit.Hud.ActionScroll", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreActionScrollTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    if (!FSlateApplication::IsInitialized())
    {
        AddError(TEXT("The Action scroll check needs Slate."));
        return false;
    }

    // Keep the child size fixed to isolate the width consumed by the scrollbar.
    EVisibility Bar = EVisibility::Collapsed;
    const auto Scroll = SNew(SLiveActionScrollBox)
        .ConsumeMouseWheel(EConsumeMouseWheel::Always)
        .OnScrollBarVisibilityChanged_Lambda([&Bar](EVisibility Value) { Bar = Value; })
        + SScrollBox::Slot().Padding(0, 0, 9, 0)[SNew(SSpacer).Size(FVector2D(160, 450))];
    const auto Layout = [&Scroll](float Height)
    {
        const FGeometry Area = FGeometry::MakeRoot(FVector2f(317.f, Height), FSlateLayoutTransform());
        Scroll->SlatePrepass(1.f);
        Scroll->Tick(Area, 0.0, 1.f / 60.f);
        Scroll->SlatePrepass(1.f);
        return Scroll->GetDesiredSize().X;
    };

    const auto Width = Layout(520.f);
    TestTrue(TEXT("Short content keeps an inactive scrollbar slot"),
        Bar == EVisibility::Hidden && Scroll->GetViewFraction() == 1.f);
    Scroll->ScrollToEnd();
    TestEqual(TEXT("Overflow keeps the same reserved width"), Layout(320.f), Width);
    TestTrue(TEXT("Long content scrolls to the last row"), Bar == EVisibility::Visible &&
        Scroll->GetScrollOffset() > 0.f && Scroll->GetScrollOffset() == Scroll->GetScrollOffsetOfEnd());
    TestEqual(TEXT("Returning to a short form keeps that width"), Layout(520.f), Width);
    TestTrue(TEXT("No visible bar or effective offset remains"),
        Bar == EVisibility::Hidden && Scroll->GetViewOffsetFraction() == 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHudLayoutTest,
    "Warhammer.LiveCore.Unit.Hud.Layout", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FLiveCoreHudLayoutTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const auto CheckLayout = [this](FVector2D Pixels, float ParentScale, float ExpectedScale, bool bWide)
    {
        const FVector2D LocalSize = Pixels / ParentScale;
        const FLiveHudLayout Layout = ComputeLiveHudLayout(LocalSize, ParentScale);
        const FVector2D Canvas = LocalSize / Layout.Scale;
        const double BoardWidth = Canvas.X - Layout.ActionWidth - (Layout.bWide ? Layout.IntelWidth : 0.f);
        AddInfo(FString::Printf(TEXT("%s pixels at parent scale %.2f"), *Pixels.ToString(), ParentScale));
        TestTrue(TEXT("Effective pixel scale"), FMath::IsNearlyEqual(Layout.Scale * ParentScale, ExpectedScale));
        TestEqual(TEXT("Separate intel panel"), Layout.bWide, bWide);
        TestEqual(TEXT("Action panel width"), Layout.ActionWidth, bWide ? 365.f : 340.f);
        TestEqual(TEXT("Intel panel width"), Layout.IntelWidth, 270.f);
        const double BoardHeight = Canvas.Y - HudHeaderHeight - HudDividerHeight - HudFooterHeight -
            HudHelpHeight - (Layout.bWide ? 0 : HudInspectorHeight);
        TestTrue(TEXT("Usable camera surface includes neither help nor inspector"),
            BoardWidth >= 660.0 && BoardHeight >= (bWide ? 477.9 : 355.9));
        if (Pixels == FVector2D(1200, 674))
        { TestTrue(TEXT("Compact play leaves 410 units"), FMath::IsNearlyEqual(BoardHeight, 410.0, 0.01)); }
    };

    CheckLayout({1200, 674}, 1.f, 1.f, false);
    CheckLayout({1200, 674}, 0.625f, 1.f, false);
    CheckLayout({1319, 720}, 1.f, 1.f, false);
    CheckLayout({1320, 720}, 1.f, 1.f, true);
    CheckLayout({1600, 854}, 1.f, 1.f, true);
    CheckLayout({1600, 854}, 1.5f, 1.f, true);
    CheckLayout({2880, 1620}, 1.f, 1.5f, true);
    CheckLayout({2880, 1620}, 1.5f, 1.5f, true);
    CheckLayout({2160, 1350}, 1.25f, 1.25f, true);
    CheckLayout({1200, 1600}, 1.f, 1.f, false);
    CheckLayout({768, 900}, 1.f, 0.75f, false);
    CheckLayout({1024, 465}, 1.f, 0.75f, true);

    TestEqual(TEXT("Unarranged geometry"), ComputeLiveHudLayout(FVector2D::ZeroVector, 1.f).Scale, 1.f);
    TestEqual(TEXT("Zero parent scale"), ComputeLiveHudLayout({1600, 854}, 0.f).Scale, 1.f);
    TestEqual(TEXT("Invalid parent scale"),
        ComputeLiveHudLayout({1600, 854}, std::numeric_limits<float>::quiet_NaN()).Scale, 1.f);
    TestTrue(TEXT("A denied handoff leaves a safe explanation"),
        HandoffNotice(false, true, 401).Contains(TEXT("HTTP 401")) &&
        HandoffNotice(false, true, 401).Contains(TEXT("credentials")));
    TestTrue(TEXT("A retry does not display the previous failure"),
        HandoffNotice(true, true, 401) == HandoffNotice(true, false, 0));
    TestTrue(TEXT("Idle handoff ignores previous HTTP status"),
        HandoffNotice(false, false, 401) == HandoffNotice(false, false, 0));
    TestTrue(TEXT("Connection and invalid projection have feedback"),
        HandoffNotice(false, true, 0).Contains(TEXT("connection")) &&
        HandoffNotice(false, true, 200).Contains(TEXT("verify")));
    return true;
}
#endif
