#include "LiveCore/LiveCoreDeploymentAim.h"

#include "LiveCore/LiveCoreInspection.h"
#include "Migration/CoreBoundaryEvidence.h"

namespace Warhammer::LiveCore
{
namespace
{
bool CurrentDeployment(const FLiveCoreState& State)
{
    if (!CanInspect(State) || State.bCanReconcile ||
        State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment || !State.Deployment.IsSet() ||
        !State.RequestType.Equals(State.Deployment->DecisionType(), ESearchCase::CaseSensitive)) { return false; }

    const auto& Offer = State.Deployment.GetValue();
    if (Offer.AttachedDelivery && (!State.AttachedDeployment || !Offer.IsAttachedDeployment() ||
        Offer.AttachedDelivery->ProjectionVersion != State.ProjectionVersion)) { return false; }
    return State.SessionId.Equals(Offer.SessionId, ESearchCase::CaseSensitive) &&
        State.ViewerPlayerId.Equals(Offer.PlayerId, ESearchCase::CaseSensitive) &&
        State.RequestId.Equals(Offer.RequestId, ESearchCase::CaseSensitive) &&
        State.ProjectionRevision == Offer.Revision && Offer.Revision < Migration::E01::MaximumExactRevision;
}

bool CompleteOffer(const FLiveCoreDeploymentRequest& Offer)
{
    FString Error;
    if (!LiveCoreProtocol::ValidateSessionId(Offer.SessionId, Error) ||
        !(Offer.PlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
          Offer.PlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive)) ||
        Offer.RequestId.IsEmpty() || Offer.GameId.IsEmpty() || Offer.ArmyId.IsEmpty() || Offer.UnitId.IsEmpty() ||
        Offer.ProposalDigest.IsEmpty() || !Offer.HasPlacementContext() ||
        Offer.Members.IsEmpty() || Offer.Members.Num() > Offer.MemberLimit()) { return false; }

    TSet<FString> Seen;
    for (const auto& Member : Offer.Members)
    {
        if (Member.ModelId.IsEmpty() || Seen.Contains(Member.ModelId) ||
            !Member.HasSupport()) { return false; }
        Seen.Add(Member.ModelId);
    }
    return true;
}

FString ClickCoordinate(double Inches)
{
    // Board bounds match the projection reader's +/- 1e6 inch limit. Format
    // integers around a literal decimal point so locale cannot change the text.
    const int32 Thousandths = FMath::RoundToInt32(FMath::Abs(Inches) * 1000.0);
    const TCHAR* Sign = Inches < 0.0 && Thousandths != 0 ? TEXT("-") : TEXT("");
    return FString::Printf(TEXT("%s%d.%03d"), Sign, Thousandths / 1000, Thousandths % 1000);
}
}

bool FDeploymentAim::Arm(const FLiveCoreState& State, int32 Index, int32 Via)
{
    Reset();
    if (!CurrentDeployment(State) || State.Deployment->IsConsolidate() || !State.Deployment->Members.IsValidIndex(Index) ||
        !CompleteOffer(*State.Deployment) || (Via != INDEX_NONE &&
        (!State.Deployment->SupportsWaypoints() || Via < 0 || Via >= FLiveCoreDeploymentPose::MaxWaypoints))) { return false; }

    const auto& Bounds = State.BoardBoundsInches;
    if (Bounds.Min.ContainsNaN() || Bounds.Max.ContainsNaN() ||
        Bounds.Min.X >= Bounds.Max.X || Bounds.Min.Y >= Bounds.Max.Y ||
        Bounds.Min.X < -1.e6 || Bounds.Min.Y < -1.e6 || Bounds.Max.X > 1.e6 || Bounds.Max.Y > 1.e6) { return false; }

    RowIndex = Index;
    WaypointIndex = Via;
    ProjectionVersion = State.ProjectionVersion;
    BoardBoundsInches = Bounds;
    Offer = *State.Deployment;
    return true;
}

void FDeploymentAim::Reset()
{
    *this = FDeploymentAim();
}

int32 FDeploymentAim::ActiveRow(const FLiveCoreState& State) const
{
    return RowIndex != INDEX_NONE && State.ProjectionVersion == ProjectionVersion && CurrentDeployment(State) &&
        State.BoardBoundsInches == BoardBoundsInches && Offer.AttachedDelivery == State.Deployment->AttachedDelivery &&
        Offer.Matches(*State.Deployment) ? RowIndex : INDEX_NONE;
}

bool FDeploymentAim::Apply(const FLiveCoreState& State, const FVector2D& PointInches, TArray<FDeploymentRow>& Rows)
{
    const int32 Target = ActiveRow(State);
    const int32 Via = WaypointIndex;
    Reset();
    if (Target == INDEX_NONE || PointInches.ContainsNaN() ||
        !State.BoardBoundsInches.IsInsideOrOn(PointInches)) { return false; }

    const auto& Members = State.Deployment->Members;
    if (Rows.Num() != Members.Num()) { return false; }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        if (!Rows[Index].ModelId.Equals(Members[Index].ModelId, ESearchCase::CaseSensitive)) { return false; }
    }

    auto Pick = [&PointInches](auto& Point)
    {
        Point.X = ClickCoordinate(PointInches.X);
        Point.Y = ClickCoordinate(PointInches.Y);
    };
    if (Via == INDEX_NONE) { Pick(Rows[Target]); }
    else if (Rows[Target].Waypoints.IsValidIndex(Via)) { Pick(Rows[Target].Waypoints[Via]); }
    else { return false; }
    return true;
}
}
