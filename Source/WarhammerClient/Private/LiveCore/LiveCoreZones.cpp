#include "LiveCore/LiveCoreZones.h"

#include "LiveCore/LiveCoreGrid.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

bool FLiveCoreDeploymentZones::CanOutlineOn(const FBox2D& Board) const
{
    const auto Fits = [&Board](const FLiveCoreDeploymentZone& Zone)
    {
        const auto& Ring = Zone.PolygonInches;
        const int32 Count = Ring.Num();
        if (Count != 4 && Count != 6) { return false; }
        FBox2D Box(ForceInit);
        for (const auto& Point : Ring)
        {
            if (Point.ContainsNaN()) { return false; }
            Box += Point;
        }
        if (!Zone.BoundsInches.bIsValid || Box != Zone.BoundsInches ||
            Box.Min.X < Board.Min.X || Box.Min.Y < Board.Min.Y ||
            Box.Max.X > Board.Max.X || Box.Max.Y > Board.Max.Y) { return false; }

        // Each edge must have room for two inset strips. Six alternating
        // horizontal and vertical edges have three distinct X and Y values.
        // Their middle lines must meet at the inward corner, never cross.
        int32 Inward = 0;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector2D& Corner = Ring[I];
            const FVector2D From = Corner - Ring[(I + Count - 1) % Count];
            const FVector2D To = Ring[(I + 1) % Count] - Corner;
            const double Turn = From.X * To.Y - From.Y * To.X;
            if ((To.X != 0 && To.Y != 0) || Turn == 0 || FMath::Abs(To.X) + FMath::Abs(To.Y) < 0.5)
            { return false; }
            if (Turn < 0)
            {
                if (!Box.IsInside(Corner)) { return false; }
                ++Inward;
            }
        }
        return Inward == (Count == 6 ? 1 : 0);
    };
    const auto& First = A.BoundsInches;
    const auto& Second = B.BoundsInches;
    return Board.bIsValid && !Board.Min.ContainsNaN() && !Board.Max.ContainsNaN() &&
        !A.Id.IsEmpty() && !B.Id.IsEmpty() && !A.Id.Equals(B.Id, ESearchCase::CaseSensitive) &&
        A.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
        B.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Fits(A) && Fits(B) &&
        (First.Max.X <= Second.Min.X || Second.Max.X <= First.Min.X ||
         First.Max.Y <= Second.Min.Y || Second.Max.Y <= First.Min.Y);
}

namespace Warhammer::LiveCore
{
bool CanShowDeploymentZones(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion)
{
    // The grid guard tests the rendered board and delivery, independent of the chosen spacing.
    if (!State.DeploymentZones.IsSet() ||
        !CanShowBoardGrid(State, RenderedSession, RenderedViewer, RenderedVersion)) { return false; }
    const auto& Zones = State.DeploymentZones.GetValue();
    return Zones.Revision == State.ProjectionRevision && Zones.ProjectionVersion == State.ProjectionVersion &&
        Zones.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Zones.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) &&
        (Zones.ViewerPlayerId.Equals(Zones.A.OwnerPlayerId, ESearchCase::CaseSensitive) ||
         Zones.ViewerPlayerId.Equals(Zones.B.OwnerPlayerId, ESearchCase::CaseSensitive)) &&
        Zones.CanOutlineOn(State.BoardBoundsInches);
}

TArray<FTransform> DeploymentZoneTransforms(const FLiveCoreState& State, const FString& OwnerPlayerId)
{
    if (!CanShowDeploymentZones(State, State.SessionId, State.ViewerPlayerId, State.ProjectionVersion)) { return {}; }
    const auto& Zones = State.DeploymentZones.GetValue();
    const bool bFirst = OwnerPlayerId.Equals(Zones.A.OwnerPlayerId, ESearchCase::CaseSensitive);
    if (!bFirst && !OwnerPlayerId.Equals(Zones.B.OwnerPlayerId, ESearchCase::CaseSensitive)) { return {}; }
    const auto& Zone = bFirst ? Zones.A : Zones.B;
    const FVector2D Origin = State.BoardBoundsInches.GetCenter();
    // Keep the border above the grid (0.04 cm) and below path previews (0.06 cm).
    constexpr double Width = 0.45;
    TArray<FTransform> Strips;
    const auto& Ring = Zone.PolygonInches;
    if (Ring.Num() == 6)
    {
        // Work in Core inches before reflecting Y. The interior of each
        // counterclockwise edge lies to its left. Horizontal strips span the
        // full edge. Vertical strips meet their inset faces, extending at
        // the inward corner instead of leaving a gap.
        constexpr double Inset = Width / CmPerInch;
        Strips.Reserve(Ring.Num());
        for (int32 I = 0; I < Ring.Num(); ++I)
        {
            FVector2D Start = Ring[I];
            FVector2D End = Ring[(I + 1) % Ring.Num()];
            if (Start.Y == End.Y)
            {
                End.Y += End.X > Start.X ? Inset : -Inset;
            }
            else
            {
                const auto& Before = Ring[(I + Ring.Num() - 1) % Ring.Num()];
                const auto& After = Ring[(I + 2) % Ring.Num()];
                End.X += End.Y > Start.Y ? -Inset : Inset;
                Start.Y += Start.X > Before.X ? Inset : -Inset;
                End.Y += After.X > Start.X ? Inset : -Inset;
            }
            const FVector Position = DisplayPoint(FVector((Start + End) * 0.5, 0), Origin);
            const FVector2D SizeCm = (End - Start).GetAbs() * CmPerInch;
            Strips.Emplace(FQuat::Identity, Position + FVector(0, 0, 0.05), FVector(SizeCm, 0.01) / 100.0);
        }
        return Strips;
    }

    const auto& Bounds = Zone.BoundsInches;
    const auto Centre = DisplayPoint(FVector(Bounds.GetCenter(), 0), Origin);
    const FVector2D Size = Bounds.GetSize() * CmPerInch;
    for (double Side : {1.0, -1.0})
    {
        Strips.Emplace(FQuat::Identity, Centre + FVector(0, Side * (Size.Y - Width) * 0.5, 0.05),
            FVector(Size.X, Width, 0.01) / 100.0);
    }
    for (double Side : {-1.0, 1.0})
    {
        Strips.Emplace(FQuat::Identity, Centre + FVector(Side * (Size.X - Width) * 0.5, 0, 0.05),
            FVector(Width, Size.Y - 2 * Width, 0.01) / 100.0);
    }
    return Strips;
}
}
