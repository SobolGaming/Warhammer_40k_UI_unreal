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

FString FinalResultSummary(const FLiveCoreState& State)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        State.DecisionPresentation != ELiveCoreDecisionPresentation::GameComplete || !State.FinalResult.IsSet())
    { return {}; }
    const auto& Result = State.FinalResult.GetValue();
    if (!Result.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Result.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        Result.Revision != State.ProjectionRevision || Result.ProjectionVersion != State.ProjectionVersion ||
        !Result.HasPublicOutcome())
    { return {}; }
    const TCHAR* Outcome = TEXT("Draw");
    if (!Result.bDraw)
    {
        Outcome = Result.WinnerPlayerIds[0].Equals(TEXT("player-a"), ESearchCase::CaseSensitive)
            ? TEXT("Player A wins") : TEXT("Player B wins");
    }
    return FString::Printf(TEXT("%s    /    Final VP    A %d    B %d"), Outcome, Result.VictoryA, Result.VictoryB);
}

static const FLiveCorePublicPoints* CurrentPublicPoints(const FLiveCoreState& State)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot || !State.PublicPoints.IsSet())
    { return {}; }
    const auto& Points = State.PublicPoints.GetValue();
    if (!Points.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Points.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        Points.Revision != State.ProjectionRevision || Points.ProjectionVersion != State.ProjectionVersion)
    { return {}; }
    return &Points;
}

FString FinalResultDetails(const FLiveCoreState& State)
{
    FString Summary = FinalResultSummary(State);
    // Completed 49.5 openings retain their verified pair of mission choices.
    // Keep the header and older profiles on the compact outcome alone.
    if (Summary.IsEmpty() || !State.OpeningChoices) { return Summary; }
    const auto* Points = CurrentPublicPoints(State);
    if (Points && Points->VictoryA == State.FinalResult->RawVictoryA &&
        Points->VictoryB == State.FinalResult->RawVictoryB)
    {
        Summary.Appendf(TEXT("\nRound %lld    /    A %d CP    B %d CP"),
            static_cast<long long>(State.FinalResult->BattleRound), Points->CommandA, Points->CommandB);
    }
    return Summary;
}

FString PublicPointsSummary(const FLiveCoreState& State)
{
    if (State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete) { return FinalResultSummary(State); }
    const auto* Points = CurrentPublicPoints(State);
    if (!Points) { return {}; }
    return FString::Printf(TEXT("A   %d CP   %d VP      B   %d CP   %d VP"),
        Points->CommandA, Points->VictoryA, Points->CommandB, Points->VictoryB);
}

FString TurnEndAwardsSummary(const FLiveCoreState& State)
{
    const auto* Points = CurrentPublicPoints(State);
    if (!Points || Points->TurnEndAwards.IsEmpty() || !State.BattleTurn || State.FinalResult ||
        State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete) { return {}; }
    FString Text = TEXT("Recent turn-end awards");
    for (const auto& Award : Points->TurnEndAwards)
    {
        Text.Appendf(TEXT("\n%s   +%d VP   /   R%d   /   %s"), Award.bPlayerA ? TEXT("A") : TEXT("B"),
            Award.Amount, Award.Round, Award.Mission == FLiveCoreTurnEndAward::EMission::Outmanoeuvre
                ? TEXT("Outmanoeuvre") : TEXT("Bring It Down"));
    }
    return Text;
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
// Restrict the surviving forward interval along one axis, including the sides.
bool ClipAxis(double Origin, double Direction, double Min, double Max, double& Entry, double& Exit)
{
    if (Direction == 0.0) { return Origin >= Min && Origin <= Max; }
    const double A = (Min - Origin) / Direction;
    const double B = (Max - Origin) / Direction;
    Entry = FMath::Max(Entry, FMath::Min(A, B));
    Exit = FMath::Min(Exit, FMath::Max(A, B));
    return Entry <= Exit;
}

bool ClipDisc(double X, double Y, double DX, double DY, double Radius, double& Entry, double& Exit)
{
    const double A = DX * DX + DY * DY;
    const double B = X * DX + Y * DY;
    const double C = X * X + Y * Y - Radius * Radius;
    if (!FMath::IsFinite(A) || !FMath::IsFinite(B) || !FMath::IsFinite(C)) { return false; }
    if (A == 0.0) { return C <= 0.0; }
    const double Discriminant = B * B - A * C;
    if (!FMath::IsFinite(Discriminant) || Discriminant < 0.0) { return false; }
    const double Root = FMath::Sqrt(Discriminant);
    Entry = FMath::Max(Entry, (-B - Root) / A);
    Exit = FMath::Min(Exit, (-B + Root) / A);
    return Entry <= Exit;
}

bool TokenHit(const FVector& Offset, const FVector& Ray, const FLiveCoreModel& Model, double& Entry)
{
    double Exit = TNumericLimits<double>::Max();
    Entry = 0.0;
    if (!ClipAxis(Offset.Z, Ray.Z, 0.0, TokenHeightCm, Entry, Exit)) { return false; }

    if (Model.Rectangle.IsSet())
    {
        const FLiveCoreRectangle& Support = Model.Rectangle.GetValue();
        const FVector Half = SupportSizeCm(Support.LengthInches, Support.WidthInches) * 0.5;
        if (Half.ContainsNaN() || Half.X <= 0.0 || Half.Y <= 0.0 ||
            !FMath::IsFinite(Support.RotationDegrees) || !FMath::IsFinite(Model.FacingDegrees)) { return false; }
        const FRotator Rotation = SupportRotation(Model.FacingDegrees, Support.RotationDegrees);
        const FVector Start = Rotation.UnrotateVector(Offset);
        const FVector LocalRay = Rotation.UnrotateVector(Ray);
        return ClipAxis(Start.X, LocalRay.X, -Half.X, Half.X, Entry, Exit) &&
            ClipAxis(Start.Y, LocalRay.Y, -Half.Y, Half.Y, Entry, Exit);
    }

    if (Model.Ellipse.IsSet())
    {
        const auto& Support = Model.Ellipse.GetValue();
        const FVector Half = SupportSizeCm(Support.LengthInches, Support.WidthInches) * 0.5;
        if (Half.ContainsNaN() || Half.X <= 0.0 || Half.Y <= 0.0 ||
            !FMath::IsFinite(Support.RotationDegrees) || !FMath::IsFinite(Model.FacingDegrees)) { return false; }
        const FRotator Rotation = SupportRotation(Model.FacingDegrees, Support.RotationDegrees);
        const FVector Start = Rotation.UnrotateVector(Offset);
        const FVector LocalRay = Rotation.UnrotateVector(Ray);
        // Map the ellipse to a unit disc. Do not renormalize the transformed ray.
        // Entry and Exit must still agree with the height interval and other tokens.
        return ClipDisc(Start.X / Half.X, Start.Y / Half.Y, LocalRay.X / Half.X, LocalRay.Y / Half.Y,
            1.0, Entry, Exit);
    }

    const double Radius = Model.RadiusInches * CmPerInch;
    return FMath::IsFinite(Radius) && Radius > 0.0 &&
        ClipDisc(Offset.X, Offset.Y, Ray.X, Ray.Y, Radius, Entry, Exit);
}
}

namespace
{
struct FTokenHit
{
    int32 Index;
    double Entry;
};

// Keep hover allocation-free. Only explicit clicks need the entire ordered list.
template<typename FVisit>
void ForEachTokenHit(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction, FVisit Visit)
{
    if (!CanInspect(State) || OriginCm.ContainsNaN() || Direction.ContainsNaN()) { return; }
    const FVector Ray = Direction.GetSafeNormal();
    if (Ray.IsNearlyZero()) { return; }
    const FVector2D Centre = State.BoardBoundsInches.GetCenter();
    for (int32 Index = 0; Index < State.Models.Num(); ++Index)
    {
        const auto& Model = State.Models[Index];
        if (Model.PositionInches.ContainsNaN()) { continue; }
        double Entry;
        if (!TokenHit(OriginCm - DisplayPoint(Model.PositionInches, Centre), Ray, Model, Entry))
        { continue; }
        Visit(FTokenHit{Index, Entry});
    }
}

bool BeforeToken(const FLiveCoreState& State, const FTokenHit& A, const FTokenHit& B)
{
    return A.Entry < B.Entry || (A.Entry == B.Entry &&
        State.Models[A.Index].Id.Compare(State.Models[B.Index].Id, ESearchCase::CaseSensitive) < 0);
}
}

int32 PickModel(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction, int32* HitCount)
{
    int32 Count = 0;
    FTokenHit First{INDEX_NONE, 0};
    ForEachTokenHit(State, OriginCm, Direction, [&](const FTokenHit& Hit)
    {
        ++Count;
        if (First.Index == INDEX_NONE || BeforeToken(State, Hit, First)) { First = Hit; }
    });
    if (HitCount) { *HitCount = Count; }
    return First.Index;
}

void FModelPickCycle::Reset()
{
    Session.Reset();
    Viewer.Reset();
    Version = 0;
    Revision = Position = INDEX_NONE;
    LastIds.Reset();
}

int32 FModelPickCycle::Pick(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction,
    bool bCycleOverlappingBases)
{
    if (!bCycleOverlappingBases)
    {
        Reset();
        return PickModel(State, OriginCm, Direction);
    }
    TArray<FTokenHit, TInlineAllocator<4>> Hits;
    ForEachTokenHit(State, OriginCm, Direction, [&](const FTokenHit& Hit) { Hits.Add(Hit); });
    if (Hits.Num() < 2)
    {
        Reset();
        return Hits.IsEmpty() ? INDEX_NONE : Hits[0].Index;
    }
    Hits.Sort([&](const FTokenHit& A, const FTokenHit& B) { return BeforeToken(State, A, B); });
    bool bSame = Version == State.ProjectionVersion && Revision == State.ProjectionRevision &&
        Session.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Viewer.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) && LastIds.Num() == Hits.Num();
    for (int32 Index = 0; bSame && Index < Hits.Num(); ++Index)
    {
        bSame = LastIds[Index].Equals(State.Models[Hits[Index].Index].Id, ESearchCase::CaseSensitive);
    }
    if (bSame) { Position = (Position + 1) % Hits.Num(); }
    else
    {
        Session = State.SessionId;
        Viewer = State.ViewerPlayerId;
        Version = State.ProjectionVersion;
        Revision = State.ProjectionRevision;
        LastIds.Reset(Hits.Num());
        for (const FTokenHit& Hit : Hits) { LastIds.Add(State.Models[Hit.Index].Id); }
        Position = 0;
    }
    return Hits[Position].Index;
}

namespace
{
bool CanFocusUnit(const FLiveCoreState& State)
{
    return CanInspect(State) && !State.bCanReconcile &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        !State.RequestId.IsEmpty() &&
        (State.ResolveTargets ? State.CurrentResolveTargets() != nullptr :
            State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive) ||
            State.RequestType.Equals(TEXT("select_charging_unit"), ESearchCase::CaseSensitive));
}
}

TArray<int32> FocusMembers(const FLiveCoreState& State, int32 OptionIndex)
{
    if (!CanFocusUnit(State) || !State.Options.IsValidIndex(OptionIndex)) { return {}; }
    const auto& Option = State.Options[OptionIndex];
    if (!Option.bAvailable || !Option.OfferedUnit.IsSet() ||
        Option.bRequiresResolveTarget != State.ResolveTargets.IsValid() ||
        ((State.HeroicCharge || Option.bRequiresHeroicCharge) && !State.CurrentHeroicCharge()) ||
        Option.OfferedUnit->Location != ELiveCoreUnitLocation::Battlefield) { return {}; }

    // Only the current split-fire choice verifies the opposing card and every
    // member. Friendly movement, shooting, Charge and Fight stay owner-bound.
    TArray<int32> Members;
    for (const FString& Id : Option.OfferedUnit->ModelIds)
    {
        const int32 Index = State.Models.IndexOfByPredicate([&](const FLiveCoreModel& Model)
        { return Model.Id.Equals(Id, ESearchCase::CaseSensitive); });
        if (Index == INDEX_NONE || Members.Contains(Index)) { return {}; }
        const auto& Member = State.Models[Index];
        if (const auto* Order = State.ResolveTargets.Get())
        {
            if (!Member.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
                !Member.PlacedUnitId.Equals(Order->Targets[OptionIndex].Id, ESearchCase::CaseSensitive)) { return {}; }
        }
        else if (!Member.OwnerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive)) { return {}; }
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

TArray<FPlacedUnitRow> PlacedUnitRows(const FLiveCoreState& State)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot) { return {}; }
    auto Player = [](const FString& Id)
    {
        return Id.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            Id.Equals(TEXT("player-b"), ESearchCase::CaseSensitive);
    };
    if (!Player(State.ViewerPlayerId)) { return {}; }

    // Do not present a partial group if a placed model lacks a verified ordinary unit.
    // Reserve, embarked and destroyed models never enter State.Models.
    TArray<int32> Order;
    Order.Reserve(State.Models.Num());
    for (int32 Index = 0; Index < State.Models.Num(); ++Index)
    {
        const auto& Model = State.Models[Index];
        if (!Player(Model.OwnerPlayerId) || Model.Id.IsEmpty() || Model.PlacedUnitId.IsEmpty()) { return {}; }
        Order.Add(Index);
    }
    Order.Sort([&](int32 A, int32 B)
    { return State.Models[A].Id.Compare(State.Models[B].Id, ESearchCase::CaseSensitive) < 0; });
    for (int32 I = 1; I < Order.Num(); ++I)
    {
        if (State.Models[Order[I - 1]].Id.Equals(State.Models[Order[I]].Id, ESearchCase::CaseSensitive)) { return {}; }
    }
    // Stable sort keeps the model IDs in exact order within each unit.
    Order.StableSort([&](int32 A, int32 B)
    {
        const auto& Left = State.Models[A];
        const auto& Right = State.Models[B];
        const int32 OwnerOrder = Left.OwnerPlayerId.Compare(Right.OwnerPlayerId, ESearchCase::CaseSensitive);
        if (OwnerOrder != 0) { return OwnerOrder < 0; }
        return Left.PlacedUnitId.Compare(Right.PlacedUnitId, ESearchCase::CaseSensitive) < 0;
    });

    TArray<FPlacedUnitRow> Rows;
    for (int32 Index : Order)
    {
        const auto& Model = State.Models[Index];
        if (Rows.IsEmpty() || !Rows.Last().OwnerPlayerId.Equals(Model.OwnerPlayerId, ESearchCase::CaseSensitive) ||
            !Rows.Last().UnitId.Equals(Model.PlacedUnitId, ESearchCase::CaseSensitive))
        {
            auto& NewRow = Rows.AddDefaulted_GetRef();
            NewRow.OwnerPlayerId = Model.OwnerPlayerId;
            NewRow.UnitId = Model.PlacedUnitId;
            NewRow.Label = Model.PlacedUnitName.IsEmpty() ? NewRow.UnitId :
                Model.PlacedUnitName + TEXT("\n") + NewRow.UnitId;
            NewRow.SessionId = State.SessionId;
            NewRow.ViewerPlayerId = State.ViewerPlayerId;
            NewRow.Revision = State.ProjectionRevision;
            NewRow.ProjectionVersion = State.ProjectionVersion;
        }
        Rows.Last().Members.Add(Index);
        Rows.Last().ModelIds.Add(Model.Id);
    }
    return Rows;
}

int32 InspectPlacedUnit(const FLiveCoreState& State, const FPlacedUnitRow& Row, int32 SelectedModel)
{
    if (!Row.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !Row.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        Row.Revision != State.ProjectionRevision || Row.ProjectionVersion != State.ProjectionVersion) { return INDEX_NONE; }
    for (const auto& Current : PlacedUnitRows(State))
    {
        if (!Current.OwnerPlayerId.Equals(Row.OwnerPlayerId, ESearchCase::CaseSensitive) ||
            !Current.UnitId.Equals(Row.UnitId, ESearchCase::CaseSensitive)) { continue; }
        if (Row.Members != Current.Members || Row.ModelIds.Num() != Current.ModelIds.Num()) { return INDEX_NONE; }
        for (int32 I = 0; I < Current.ModelIds.Num(); ++I)
        {
            if (!Current.ModelIds[I].Equals(Row.ModelIds[I], ESearchCase::CaseSensitive)) { return INDEX_NONE; }
        }
        return Current.Members.Contains(SelectedModel) ? SelectedModel : Current.Members[0];
    }
    return INDEX_NONE;
}

int32 FScoutRifleRow::BearerIndex(const FLiveCoreState& State) const
{
    const auto Current = Offer.Pin();
    // The 49.4 Normal readers checked each physical copy and its bearer,
    // including unavailable Scout and reserve weapons.
    if (!Current || Current != State.Shooting || Current->InPhaseSquad != ELiveCoreInPhaseSquad::Normal ||
        Current->bOverwatchSnap || Current->bRangerRifle || Current->SquadGameId.IsEmpty() ||
        !CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        State.DecisionPresentation != ELiveCoreDecisionPresentation::Shooting ||
        !State.RequestType.Equals(TEXT("submit_shooting_declaration"), ESearchCase::CaseSensitive) ||
        !Current->SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !Current->ViewerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Current->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
        Current->Revision != State.ProjectionRevision || Current->ProjectionVersion != State.ProjectionVersion ||
        !Current->Weapons.IsValidIndex(WeaponIndex)) { return INDEX_NONE; }

    const auto& Rifle = Current->Weapons[WeaponIndex];
    int32 Found = INDEX_NONE;
    for (int32 I = 0; I < State.Models.Num(); ++I)
    {
        const auto& Model = State.Models[I];
        if (!Model.Id.Equals(Rifle.AttackerModelId, ESearchCase::CaseSensitive)) { continue; }
        if (Found != INDEX_NONE || !Model.OwnerPlayerId.Equals(Current->ViewerId, ESearchCase::CaseSensitive) ||
            !Model.PlacedUnitId.Equals(Current->UnitId, ESearchCase::CaseSensitive)) { return INDEX_NONE; }
        Found = I;
    }
    return Found;
}

TArray<FReserveUnitRow> ReserveUnitRows(const FLiveCoreState& State)
{
    if (!CanFocusUnit(State) || State.bDisplayDeclineSnapshot ||
        !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
        State.RequestId.TrimStartAndEnd().IsEmpty() ||
        (!State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
         !State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive))) { return {}; }

    // BindUnitOptions proves actor, owner, ordinary membership and null poses.
    // Never reconstruct a missing offer from the army list or an unplaced count.
    TArray<FReserveUnitRow> Rows;
    TSet<FString> OptionIds, ClaimedModels, PlacedModels, PlacedUnits;
    for (const auto& Model : State.Models)
    {
        PlacedModels.Add(Model.Id);
        if (!Model.PlacedUnitId.IsEmpty()) { PlacedUnits.Add(Model.PlacedUnitId); }
    }
    int32 Remaining = State.UnplacedModelCount;
    for (int32 Index = 0; Index < State.Options.Num(); ++Index)
    {
        const auto& Item = State.Options[Index];
        if (OptionIds.Contains(Item.Id)) { return {}; }
        OptionIds.Add(Item.Id);
        if (!Item.OfferedUnit) { continue; }
        const auto& Unit = Item.OfferedUnit.GetValue();
        for (const auto& Id : Unit.ModelIds)
        {
            if (ClaimedModels.Contains(Id)) { return {}; }
            ClaimedModels.Add(Id);
        }
        if (!Item.bAvailable || Unit.Location != ELiveCoreUnitLocation::Reserve) { continue; }
        if (Unit.bRemainingCombat || Item.Id.TrimStartAndEnd().IsEmpty() || Item.Label.TrimStartAndEnd().IsEmpty() ||
            PlacedUnits.Contains(Item.Id) || Unit.ModelIds.IsEmpty() || Unit.ModelIds.Num() > Remaining ||
            Unit.ModelIds.ContainsByPredicate([&](const FString& Id)
            { return Id.TrimStartAndEnd().IsEmpty() || PlacedModels.Contains(Id); })) { return {}; }
        Remaining -= Unit.ModelIds.Num();

        auto& Row = Rows.AddDefaulted_GetRef();
        Row.SessionId = State.SessionId;
        Row.ViewerPlayerId = State.ViewerPlayerId;
        Row.RequestId = State.RequestId;
        Row.Revision = State.ProjectionRevision;
        Row.ProjectionVersion = State.ProjectionVersion;
        Row.OptionIndex = Index;
        // This Movement family binds the unit_instance_id to the exact option_id.
        Row.UnitId = Row.OptionId = Item.Id;
        Row.Label = Item.Label;
        Row.ModelIds = Unit.ModelIds;
    }
    return Rows;
}

int32 InspectReserveUnit(const FLiveCoreState& State, const FReserveUnitRow& Row)
{
    if (Row.ProjectionVersion != State.ProjectionVersion || Row.Revision != State.ProjectionRevision ||
        !Row.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !Row.ViewerPlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
        !Row.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive)) { return INDEX_NONE; }
    for (const auto& Current : ReserveUnitRows(State))
    {
        if (Current.OptionIndex != Row.OptionIndex) { continue; }
        if (!Current.UnitId.Equals(Row.UnitId, ESearchCase::CaseSensitive) ||
            !Current.OptionId.Equals(Row.OptionId, ESearchCase::CaseSensitive) ||
            !Current.Label.Equals(Row.Label, ESearchCase::CaseSensitive) ||
            Current.ModelIds.Num() != Row.ModelIds.Num()) { return INDEX_NONE; }
        for (int32 I = 0; I < Current.ModelIds.Num(); ++I)
        {
            if (!Current.ModelIds[I].Equals(Row.ModelIds[I], ESearchCase::CaseSensitive)) { return INDEX_NONE; }
        }
        return Current.OptionIndex;
    }
    return INDEX_NONE;
}

namespace
{
bool CanHoverObjective(const FLiveCoreState& State, int32 Index)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        !State.Objectives.IsValidIndex(Index)) { return false; }
    const auto& Marker = State.Objectives[Index];
    if (!Marker.HasDisplayData()) { return false; }
    for (const auto& Other : State.Objectives)
    {
        if (&Other != &Marker && Other.Id.Equals(Marker.Id, ESearchCase::CaseSensitive)) { return false; }
    }
    return true;
}

bool CanHoverModel(const FLiveCoreState& State, int32 Index)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        !State.Models.IsValidIndex(Index)) { return false; }
    const auto& Model = State.Models[Index];
    if (Model.Id.IsEmpty() || Model.Id.Len() > 256 || Model.PositionInches.ContainsNaN()) { return false; }
    for (const TCHAR C : Model.Id) { if (C < 32 || C == 127) { return false; } }
    return Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
        Model.OwnerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive);
}
}

FModelOwnerCue ModelOwnerCue(const FLiveCoreState& State, int32 Index)
{
    if (!CanHoverModel(State, Index) ||
        (!State.ViewerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
         !State.ViewerPlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive))) { return {}; }
    const auto& Owner = State.Models[Index].OwnerPlayerId;
    if (Owner.Equals(TEXT("player-a"), ESearchCase::CaseSensitive))
    { return {TEXT("Player A (player-a)"), PlayerAColour, 1}; }
    if (Owner.Equals(TEXT("player-b"), ESearchCase::CaseSensitive))
    { return {TEXT("Player B (player-b)"), PlayerBColour, 2}; }
    return {};
}

void FModelOwnerCue::AppendStripes(const FLiveCoreModel& Model, const FVector& TokenCentreCm, TArray<FTransform>& Out) const
{
    if (!StripeCount) { return; }
    // The stripes fit inside the inscribed circle at any facing, even on an oval.
    double Span = 2.0 * Model.RadiusInches;
    if (Model.Rectangle) { Span = FMath::Min(Model.Rectangle->LengthInches, Model.Rectangle->WidthInches); }
    else if (Model.Ellipse) { Span = FMath::Min(Model.Ellipse->LengthInches, Model.Ellipse->WidthInches); }
    Span *= CmPerInch;
    if (!FMath::IsFinite(Span) || Span <= 0.0 || TokenCentreCm.ContainsNaN()) { return; }

    // A 100 cm cube just above the token cap, below even the shallow pink destinations.
    const FVector Scale = FVector(0.20 * Span, 0.60 * Span, 0.04) / 100.0;
    for (int32 I = 0; I < StripeCount; ++I)
    {
        const double X = (I - (StripeCount - 1) * 0.5) * 0.36 * Span;
        Out.Emplace(FQuat::Identity, TokenCentreCm + FVector(X, 0, TokenHeightCm * 0.5 + 0.02), Scale);
    }
}

int32 PickObjective(const FLiveCoreState& State, const FVector& OriginCm, const FVector& Direction)
{
    if (!CanInspect(State) || State.bCanReconcile || State.bDisplayDeclineSnapshot ||
        State.BoardBoundsInches.Min.ContainsNaN() || State.BoardBoundsInches.Max.ContainsNaN() ||
        OriginCm.ContainsNaN() || Direction.ContainsNaN()) { return INDEX_NONE; }
    const FVector Ray = Direction.GetSafeNormal();
    if (Ray.IsNearlyZero()) { return INDEX_NONE; }

    int32 Hit = INDEX_NONE;
    double Nearest = TNumericLimits<double>::Max();
    const FVector2D Centre = State.BoardBoundsInches.GetCenter();
    for (int32 Index = 0; Index < State.Objectives.Num(); ++Index)
    {
        const auto& Marker = State.Objectives[Index];
        if (!Marker.HasDisplayData()) { continue; }
        const FVector Offset = OriginCm - DisplayPoint(Marker.PositionInches, Centre);
        double Entry = 0.0;
        double Exit = TNumericLimits<double>::Max();
        if (!ClipAxis(Offset.Z, Ray.Z, 0.0, ObjectiveHeightCm, Entry, Exit) ||
            !ClipDisc(Offset.X, Offset.Y, Ray.X, Ray.Y, Marker.RadiusInches * CmPerInch, Entry, Exit))
        { continue; }
        if (Hit == INDEX_NONE || Entry < Nearest || (Entry == Nearest &&
            Marker.Id.Compare(State.Objectives[Hit].Id, ESearchCase::CaseSensitive) < 0))
        {
            Hit = Index;
            Nearest = Entry;
        }
    }
    return CanHoverObjective(State, Hit) ? Hit : INDEX_NONE;
}

bool FBoardHover::IsCurrent(const FLiveCoreState& State) const
{
    if (Index == INDEX_NONE || Delivery != State.ProjectionVersion || Revision != State.ProjectionRevision ||
        !SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) ||
        !ViewerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive)) { return false; }
    if (bObjective)
    {
        if (!CanHoverObjective(State, Index)) { return false; }
        const auto& Marker = State.Objectives[Index];
        return EntityId.Equals(Marker.Id, ESearchCase::CaseSensitive) &&
            ObjectiveRole.Equals(Marker.Role, ESearchCase::CaseSensitive) &&
            RadiusInches == Marker.RadiusInches && Position == Marker.PositionInches;
    }
    if (!CanHoverModel(State, Index)) { return false; }
    const auto& Model = State.Models[Index];
    return EntityId.Equals(Model.Id, ESearchCase::CaseSensitive) &&
        OwnerId.Equals(Model.OwnerPlayerId, ESearchCase::CaseSensitive) && Position == Model.PositionInches;
}

bool FBoardHover::Update(const FLiveCoreState& State, int32 ModelHit, int32 ObjectiveHit, int32 ModelHits)
{
    const bool bMarker = ModelHit == INDEX_NONE;
    const int32 Hit = bMarker ? ObjectiveHit : ModelHit;
    const int32 Count = bMarker ? 0 : FMath::Clamp(ModelHits, 1, FMath::Max(1, State.Models.Num()));
    if (Hit == Index && bMarker == bObjective && HitCount == Count && IsCurrent(State)) { return false; }
    if (bMarker ? !CanHoverObjective(State, Hit) : !CanHoverModel(State, Hit)) { return Clear(); }

    Clear();
    Index = Hit;
    Delivery = State.ProjectionVersion;
    Revision = State.ProjectionRevision;
    SessionId = State.SessionId;
    ViewerId = State.ViewerPlayerId;
    bObjective = bMarker;
    HitCount = Count;
    if (bObjective)
    {
        const auto& Marker = State.Objectives[Hit];
        EntityId = Marker.Id;
        ObjectiveRole = Marker.Role;
        Position = Marker.PositionInches;
        RadiusInches = Marker.RadiusInches;
    }
    else
    {
        const auto& Model = State.Models[Hit];
        EntityId = Model.Id;
        OwnerId = Model.OwnerPlayerId;
        Position = Model.PositionInches;
    }
    return true;
}

bool FBoardHover::Clear()
{
    if (Index == INDEX_NONE) { return false; }
    *this = FBoardHover();
    return true;
}

FString FBoardHover::Details(const FLiveCoreState& State, bool bCycleOverlappingBases) const
{
    if (!IsCurrent(State)) { return {}; }
    if (bObjective)
    {
        const auto* Area = State.TerrainAreas.FindByPredicate([this](const FLiveCoreTerrainArea& Candidate)
        {
            return Candidate.ObjectiveId.Equals(EntityId, ESearchCase::CaseSensitive);
        });
        if (Area)
        {
            return FString::Printf(TEXT("Objective   %s\nRole   %s\nObjective footprint   Gold outline")
                TEXT("\nTerrain area   %s (%s)\nMarker position (in)   X %.3f   Y %.3f   Z %.3f\nMarker diameter (in)   %.3f"),
                *EntityId, *ObjectiveRole, *Area->Id, *Area->Classification, Position.X, Position.Y, Position.Z, RadiusInches * 2.0);
        }
        return FString::Printf(TEXT("Objective   %s\nRole   %s\nPosition (in)   X %.3f   Y %.3f   Z %.3f\nDiameter (in)   %.3f"),
            *EntityId, *ObjectiveRole, Position.X, Position.Y, Position.Z, RadiusInches * 2.0);
    }
    FString Text = FString::Printf(TEXT("Model   %s\nOwner   %s\nPosition (in)   X %.3f   Y %.3f   Z %.3f"),
        *EntityId, ModelOwnerCue(State, Index).Label, Position.X, Position.Y, Position.Z);
    if (HitCount > 1)
    {
        Text.Appendf(TEXT("\n%d models here."), HitCount);
        if (bCycleOverlappingBases) { Text += TEXT(" Click again to cycle."); }
    }
    return Text;
}

FString ModelSummary(const FLiveCoreState& State, int32 SelectedIndex, int32 FocusedOption, bool bOwnerStripesVisible)
{
    if (ShowDeclineSnapshot(State, State.SessionId, State.ViewerPlayerId, State.ProjectionVersion))
    { return TEXT("Last verified board. Model inspection is paused."); }
    if (!CanInspect(State)) { return TEXT("Waiting for the current player view."); }
    FString Text = FString::Printf(TEXT("Visible models   %d placed   /   %d unplaced"),
        State.Models.Num(), State.UnplacedModelCount);
    if (State.Models.IsValidIndex(SelectedIndex))
    {
        const auto& Model = State.Models[SelectedIndex];
        if (!State.bCanReconcile && !State.bDisplayDeclineSnapshot && !Model.PlacedUnitId.IsEmpty())
        {
            const FString& Label = Model.PlacedUnitName.IsEmpty() ? Model.PlacedUnitId : Model.PlacedUnitName;
            // The inspector already shows the focused option above this summary.
            if (!State.Options.IsValidIndex(FocusedOption) ||
                !State.Options[FocusedOption].Label.Equals(Label, ESearchCase::CaseSensitive))
            { Text += TEXT("\nUnit   ") + Label; }
        }
        Text += FString::Printf(TEXT("\nModel   %s\nOwner   %s\nPosition (in)   X %.3f   Y %.3f   Z %.3f\nFacing   %.3f°"),
            *Model.Id, ModelOwnerCue(State, SelectedIndex).Label,
            Model.PositionInches.X, Model.PositionInches.Y, Model.PositionInches.Z, Model.FacingDegrees);
        if (Model.Rectangle.IsSet())
        {
            const auto& Support = Model.Rectangle.GetValue();
            Text += FString::Printf(TEXT("\nRectangular support (in)   %.3f x %.3f   Local Rotation   %.3f°"),
                Support.LengthInches, Support.WidthInches, Support.RotationDegrees);
        }
        else if (Model.Ellipse.IsSet())
        {
            const auto& Support = Model.Ellipse.GetValue();
            Text += FString::Printf(TEXT("\nElliptical support (in)   %.3f x %.3f   Local Rotation   %.3f°"),
                Support.LengthInches, Support.WidthInches, Support.RotationDegrees);
        }
        if (Model.Wounds.IsSet())
        {
            Text += FString::Printf(TEXT("\nWounds   %d of %d remaining"), Model.Wounds->Remaining, Model.Wounds->Starting);
        }
        Text += TEXT("\nClick empty space to clear.");
    }
    else if (!State.Models.IsEmpty())
    {
        if (bOwnerStripesVisible && !State.bCanReconcile && !State.bDisplayDeclineSnapshot)
        { Text += TEXT("\nPlayer A   1 stripe     Player B   2 stripes"); }
        Text += TEXT("\nClick a token to inspect its owner.");
    }
    else
    {
        Text += TEXT("\nNo placed models to inspect.");
    }
    return Text;
}
}
