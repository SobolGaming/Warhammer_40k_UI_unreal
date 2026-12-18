#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

namespace Warhammer::LiveCore
{
class SLiveHudMark final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SLiveHudMark) {} SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        SetCanTick(false);
        SetVisibility(EVisibility::HitTestInvisible);
    }

private:
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(40, 40); }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
    {
        const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
        const ESlateDrawEffect Effect = ShouldBeEnabled(bParentEnabled)
            ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
        const FLinearColor Tint = Style.GetColorAndOpacityTint();
        static const FSlateRoundedBoxBrush Disc(FLinearColor::White);
        const auto DrawDisc = [&](float Radius, FLinearColor Color)
        {
            const FPaintGeometry Bounds = Geometry.ToPaintGeometry(
                FVector2f(2 * Radius, 2 * Radius), FSlateLayoutTransform(Center - FVector2f(Radius, Radius)));
            FSlateDrawElement::MakeBox(Elements, Layer, Bounds, &Disc, Effect, Tint * Color);
        };
        DrawDisc(20, FLinearColor(0.005f, 0.012f, 0.024f));

        ++Layer;
        const FPaintGeometry Mark = Geometry.ToPaintGeometry(FSlateLayoutTransform(Center));
        const FLinearColor Brass = Tint * FLinearColor(0.86f, 0.56f, 0.21f);
        const FVector2f North(0, -1), East(1, 0), South(0, 1), West(-1, 0);
        const auto Diamond = [&](float Radius, float Width, FLinearColor Color)
        {
            FSlateDrawElement::MakeLines(Elements, Layer, Mark, TArray<FVector2f>{
                North * Radius, East * Radius, South * Radius, West * Radius, North * Radius},
                Effect, Color, true, Width);
        };
        Diamond(14, 1.5f, Brass);
        Diamond(8, 1, Tint * FLinearColor(0.47f, 0.28f, 0.11f));
        for (const FVector2f Axis : {North, East, South, West})
        {
            FSlateDrawElement::MakeLines(Elements, Layer, Mark, TArray<FVector2f>{Axis * 9.f, Axis * 18.f},
                Effect, Brass, true, 2.5f);
        }
        DrawDisc(3, FLinearColor(0.09f, 0.87f, 0.73f));
        return Layer;
    }
};
}
