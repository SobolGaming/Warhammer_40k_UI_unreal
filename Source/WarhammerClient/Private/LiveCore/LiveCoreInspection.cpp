#include "LiveCore/LiveCoreInspection.h"

#include "LiveCore/LiveCoreSession.h"

namespace Warhammer::LiveCore
{
bool CanInspect(const FLiveCoreState& State)
{
    // Fresh projections can retain a recorded command rejection in Error.
    // Read invalidation has a typed signal independent of that diagnostic.
    return State.bHasSession && !State.SessionId.IsEmpty() && !State.ViewerPlayerId.IsEmpty()
        && !State.bBusy && !State.bUnknown && !State.bHandoffPending
        && State.ProjectionVersion > 0 && State.ProjectionRevision >= 0
        && State.ProjectionRevision == State.SessionRevision && State.BoardBoundsInches.bIsValid
        && State.DecisionPresentation != ELiveCoreDecisionPresentation::Unavailable;
}

bool ShowDeclineSnapshot(const FLiveCoreState& State, const FString& RenderedSession,
    const FString& RenderedViewer, uint64 RenderedVersion)
{
    return State.bDisplayDeclineSnapshot && State.bHasSession && !State.bHandoffPending && !State.bCanReconcile
        && (State.bBusy || State.bUnknown) && State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable
        && !RenderedSession.IsEmpty() && RenderedSession.Equals(State.SessionId, ESearchCase::CaseSensitive)
        && !RenderedViewer.IsEmpty() && RenderedViewer.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive)
        && RenderedVersion > 0 && RenderedVersion == State.ProjectionVersion
        && State.ProjectionRevision >= 0 && State.ProjectionRevision == State.SessionRevision && State.BoardBoundsInches.bIsValid;
}

namespace
{
// Intersect the forward ray with the token's vertical slab and circular footprint.
// This uses its actual elevation and covers both caps and the visible rim.
bool TokenHit(const FVector& Offset, const FVector& Ray, double Radius, double& Entry)
{
    double Exit = TNumericLimits<double>::Max();
    Entry = 0.0;
    if (Ray.Z == 0.0)
    {
        if (Offset.Z < 0.0 || Offset.Z > TokenHeightCm) { return false; }
    }
    else
    {
        const double A = -Offset.Z / Ray.Z;
        const double B = (TokenHeightCm - Offset.Z) / Ray.Z;
        Entry = FMath::Max(Entry, FMath::Min(A, B));
        Exit = FMath::Max(A, B);
        if (Entry > Exit) { return false; }
    }

    const double A = Ray.X * Ray.X + Ray.Y * Ray.Y;
    const double B = Offset.X * Ray.X + Offset.Y * Ray.Y;
    const double C = Offset.X * Offset.X + Offset.Y * Offset.Y - Radius * Radius;
    if (A == 0.0) { return C <= 0.0; }
    const double Discriminant = B * B - A * C;
    if (Discriminant < 0.0) { return false; }
    const double Root = FMath::Sqrt(Discriminant);
    Entry = FMath::Max(Entry, (-B - Root) / A);
    Exit = FMath::Min(Exit, (-B + Root) / A);
    return Entry <= Exit;
}
}

int32 PickModel(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction)
{
    if (!CanInspect(State) || OriginCm.ContainsNaN() || Direction.ContainsNaN()) { return INDEX_NONE; }
    const FVector Ray = Direction.GetSafeNormal();
    if (Ray.IsNearlyZero()) { return INDEX_NONE; }

    int32 Selected = INDEX_NONE;
    double Nearest = TNumericLimits<double>::Max();
    const FVector2D Centre = State.BoardBoundsInches.GetCenter();
    for (int32 Index = 0; Index < State.Models.Num(); ++Index)
    {
        const auto& Model = State.Models[Index];
        if (Model.PositionInches.ContainsNaN() || !FMath::IsFinite(Model.RadiusInches) || Model.RadiusInches <= 0.0)
        { continue; }
        double Entry;
        if (!TokenHit(OriginCm - DisplayPoint(Model.PositionInches, Centre), Ray, Model.RadiusInches * CmPerInch, Entry))
        { continue; }
        if (Selected == INDEX_NONE || Entry < Nearest || (Entry == Nearest &&
            Model.Id.Compare(State.Models[Selected].Id, ESearchCase::CaseSensitive) < 0))
        {
            Selected = Index;
            Nearest = Entry;
        }
    }
    return Selected;
}

namespace
{
bool CanFocusUnit(const FLiveCoreState& State)
{
    return CanInspect(State) && !State.bCanReconcile &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        !State.RequestId.IsEmpty() &&
        (State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive));
}
}

TArray<int32> FocusMembers(const FLiveCoreState& State, int32 OptionIndex)
{
    if (!CanFocusUnit(State) || !State.Options.IsValidIndex(OptionIndex)) { return {}; }
    const auto& Option = State.Options[OptionIndex];
    if (!Option.bAvailable || !Option.OfferedUnit.IsSet() ||
        Option.OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield) { return {}; }

    TArray<int32> Members;
    for (const FString& Id : Option.OfferedUnit->ModelIds)
    {
        const int32 Index = State.Models.IndexOfByPredicate([&](const FLiveCoreModel& Model)
        { return Model.Id.Equals(Id, ESearchCase::CaseSensitive); });
        if (Index == INDEX_NONE || Members.Contains(Index) ||
            !State.Models[Index].OwnerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive)) { return {}; }
        Members.Add(Index);
    }
    return Members;
}

int32 FocusForModel(const FLiveCoreState& State, int32 ModelIndex)
{
    if (!CanFocusUnit(State) || !State.Models.IsValidIndex(ModelIndex)) { return INDEX_NONE; }
    const FString& Id = State.Models[ModelIndex].Id;
    int32 Found = INDEX_NONE;
    for (int32 Index = 0; Index < State.Options.Num(); ++Index)
    {
        const auto& Unit = State.Options[Index].OfferedUnit;
        if (!Unit.IsSet() || !Unit->ModelIds.ContainsByPredicate([&](const FString& Member)
            { return Member.Equals(Id, ESearchCase::CaseSensitive); })) { continue; }
        if (Found != INDEX_NONE) { return INDEX_NONE; }
        Found = Index;
    }
    return FocusMembers(State, Found).Contains(ModelIndex) ? Found : INDEX_NONE;
}

FString ModelSummary(const FLiveCoreState& State, int32 SelectedIndex)
{
    if (ShowDeclineSnapshot(State, State.SessionId, State.ViewerPlayerId, State.ProjectionVersion))
    { return TEXT("Last verified board. Model inspection is paused."); }
    if (!CanInspect(State)) { return TEXT("Waiting for the current player view."); }
    FString Text = FString::Printf(TEXT("Visible models   %d placed   /   %d unplaced"),
        State.Models.Num(), State.UnplacedModelCount);
    if (State.Models.IsValidIndex(SelectedIndex))
    {
        const auto& Model = State.Models[SelectedIndex];
        Text += FString::Printf(TEXT("\nModel   %s\nOwner   %s\nPosition (in)   X %.3f   Y %.3f   Z %.3f\nFacing   %.3f°\nClick empty space to clear."),
            *Model.Id, *Model.OwnerPlayerId, Model.PositionInches.X, Model.PositionInches.Y, Model.PositionInches.Z, Model.FacingDegrees);
    }
    else if (!State.Models.IsEmpty())
    {
        Text += TEXT("\nClick a blue token to inspect it.");
    }
    else
    {
        Text += TEXT("\nNo placed models to inspect.");
    }
    return Text;
}
}
