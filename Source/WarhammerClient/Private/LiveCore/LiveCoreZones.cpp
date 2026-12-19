#include "LiveCore/LiveCoreZones.h"

#include "LiveCore/LiveCoreGrid.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

bool FLiveCoreDeploymentZones::CanOutlineOn(const FBox2D& Board) const
{
    // Keep both borders distinct and leave an open interior at the displayed line width.
    const auto Fits = [&Board](const FBox2D& Box)
    {
        return Box.bIsValid && !Box.Min.ContainsNaN() && !Box.Max.ContainsNaN() &&
            Box.Min.X >= Board.Min.X && Box.Min.Y >= Board.Min.Y &&
            Box.Max.X <= Board.Max.X && Box.Max.Y <= Board.Max.Y &&
            Box.GetSize().X >= 0.5 && Box.GetSize().Y >= 0.5;
    };
    const auto& First = A.BoundsInches;
    const auto& Second = B.BoundsInches;
    return Board.bIsValid && !A.Id.IsEmpty() && !B.Id.IsEmpty() && !A.Id.Equals(B.Id, ESearchCase::CaseSensitive) &&
        A.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
        B.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Fits(First) && Fits(Second) &&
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
    const auto& Bounds = bFirst ? Zones.A.BoundsInches : Zones.B.BoundsInches;
    const auto Centre = DisplayPoint(FVector(Bounds.GetCenter(), 0), State.BoardBoundsInches.GetCenter());
    const FVector2D Size = Bounds.GetSize() * CmPerInch;
    // Keep the border above the grid (0.04 cm) and below path previews (0.06 cm).
    constexpr double Width = 0.45;
    TArray<FTransform> Strips;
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
