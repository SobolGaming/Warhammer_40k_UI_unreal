#include "LiveCore/LiveCoreGrid.h"

#include "LiveCore/LiveCoreCamera.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

namespace Warhammer::LiveCore
{
namespace
{
bool GridBoundsSupported(const FLiveCoreState& State)
{
    if (!CanInspect(State) || State.bDisplayDeclineSnapshot || State.bCanReconcile) { return false; }
    const auto& Bounds = State.BoardBoundsInches;
    if (Bounds.Min.ContainsNaN() || Bounds.Max.ContainsNaN()) { return false; }
    // Bound optional geometry even for an unexpectedly large Core board.
    const FVector2D Size = Bounds.GetSize();
    return Size.X > 0 && Size.Y > 0 && Size.X <= 512 && Size.Y <= 512;
}
}

bool CanShowBoardGrid(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion)
{
    return GridBoundsSupported(State) && RenderedVersion == State.ProjectionVersion &&
        RenderedSession.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        RenderedViewer.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive);
}

TArray<FTransform> BoardGridTransforms(const FLiveCoreState& State, int32 SpacingInches)
{
    TArray<FTransform> Strips;
    if ((SpacingInches != 1 && SpacingInches != 5) || !GridBoundsSupported(State)) { return Strips; }

    // Anchor to the lower Core bounds. Work in offsets from that origin to keep
    // the strip spacing independent of the board's absolute location.
    const FVector2D Size = State.BoardBoundsInches.GetSize();
    const FVector2D Centre = Size * 0.5;
    constexpr double WidthCm = 0.14;
    for (int32 Axis : {0, 1})
    {
        for (int32 Offset = SpacingInches; (Size[Axis] - Offset) * CmPerInch >= WidthCm * 0.5;
            Offset += SpacingInches)
        {
            FVector Point(Centre, 0);
            Point[Axis] = Offset;
            FVector Position = DisplayPoint(Point, Centre);
            // Span 0.02 to 0.04 cm above the table, below the path's 0.06 cm underside.
            Position.Z = 0.03;
            FVector Dimensions(Size * CmPerInch, 0.02);
            Dimensions[Axis] = WidthCm;
            Strips.Emplace(FQuat::Identity, Position, Dimensions / 100.0);
        }
    }
    return Strips;
}

bool GridReadable(const FTabletopCamera& Camera, int32 SpacingInches)
{
    if (!Camera.IsReady() || (SpacingInches != 1 && SpacingInches != 5)) { return false; }
    // Estimate the foreshortened spacing at camera focus. Suppress fine lines
    // below three pixels instead of silently substituting a different scale.
    const auto& Layout = Camera.GetLayout();
    const double FocalPixels = Layout.ViewportPixels.X /
        (2.0 * FMath::Tan(FMath::DegreesToRadians(Layout.HorizontalFovDegrees * 0.5)));
    const double Pixels = FocalPixels * SpacingInches * CmPerInch *
        FMath::Sin(FMath::DegreesToRadians(Camera.GetElevation())) / Camera.GetDistance();
    return Pixels >= 3.0;
}
}
