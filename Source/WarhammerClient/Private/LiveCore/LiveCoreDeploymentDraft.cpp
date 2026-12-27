#include "LiveCore/LiveCoreDeploymentDraft.h"

namespace Warhammer::LiveCore
{
namespace
{
// Explicit decimal syntax. Never turn partial input, exponents, overflow or
// locale-specific punctuation into a different pose via a prefix conversion.
bool ReadDecimal(const FString& Input, double& Value)
{
    const FString Text = Input.TrimStartAndEnd();
    if (Text.IsEmpty() || Text.Len() > 24) { return false; }
    bool bPoint = false;
    bool bDigit = false;
    for (int32 Index = 0; Index < Text.Len(); ++Index)
    {
        const TCHAR Char = Text[Index];
        if (Index == 0 && Char == TEXT('-')) { continue; }
        if (!bPoint && Char == TEXT('.')) { bPoint = true; continue; }
        if (Char < TEXT('0') || Char > TEXT('9')) { return false; }
        bDigit = true;
    }
    if (!bDigit) { return false; }
    Value = FCString::Atod(*Text);
    return FMath::IsFinite(Value);
}

bool RowsMatch(const FLiveCoreDeploymentRequest& Current, const TArray<FDeploymentRow>& Rows)
{
    if (Rows.IsEmpty() || Rows.Num() > Current.MemberLimit() ||
        Rows.Num() != Current.Members.Num()) { return false; }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FString& Id = Rows[Index].ModelId;
        if (Id.IsEmpty() || !Id.Equals(Current.Members[Index].ModelId, ESearchCase::CaseSensitive)) { return false; }
        for (int32 Prior = 0; Prior < Index; ++Prior)
        {
            if (Id.Equals(Rows[Prior].ModelId, ESearchCase::CaseSensitive)) { return false; }
        }
    }
    return true;
}
}

bool FDeploymentDraft::ReviewChargeDecline(const FLiveCoreState& State, TArray<FDeploymentRow> InRows)
{
    if (Stage != EStage::Editing || Choice != ELiveCorePlacementChoice::Offered || !State.Deployment ||
        !LiveCoreProtocol::CanDeclineChargeMove(State, *State.Deployment) || !RowsMatch(*State.Deployment, InRows))
    { return false; }
    Rows = MoveTemp(InRows); // Edit can restore a partial path. No coordinates enter the decline.
    Poses.Reset();
    Error.Reset();
    Offer = State.Deployment;
    Choice = ELiveCorePlacementChoice::DeclineCharge;
    Stage = EStage::Review;
    return true;
}

bool FDeploymentDraft::ConfirmChargeDecline(FLiveCoreSession& Session)
{
    if (Stage != EStage::Review || Choice != ELiveCorePlacementChoice::DeclineCharge || !Offer ||
        !Poses.IsEmpty() || !RowsMatch(*Offer, Rows) || !LiveCoreProtocol::CanDeclineChargeMove(Session.GetState(), *Offer))
    { return false; }
    const auto Current = *Offer; // Dispatch synchronously invalidates the panel and its review.
    Stage = EStage::Submitted;
    if (!Session.SubmitChargeMoveDecline(Current))
    {
        Edit();
        return false;
    }
    return true;
}

bool FDeploymentDraft::ReviewStay(const FLiveCoreDeploymentRequest& Current, TArray<FDeploymentRow> InRows)
{
    if (Stage != EStage::Editing || !Current.AllowsStay() || !Current.HasPlacementContext() ||
        Choice != ELiveCorePlacementChoice::Offered ||
        (Current.IsConsolidate() ? !InRows.IsEmpty() : !RowsMatch(Current, InRows))) { return false; }
    // Pile In keeps unsent fields for Edit. Consolidate has no input rows.
    Rows = MoveTemp(InRows);
    Poses.Reset();
    Offer = Current;
    Error.Reset();
    Choice = ELiveCorePlacementChoice::Stay;
    Stage = EStage::Review;
    return true;
}

bool FDeploymentDraft::ToggleDisembark(const FLiveCoreDeploymentRequest& Current)
{
    if (Stage != EStage::Editing || !Current.AllowsCombatDisembark()) { return false; }
    Choice = Choice == ELiveCorePlacementChoice::Offered
        ? ELiveCorePlacementChoice::Combat : ELiveCorePlacementChoice::Offered;
    return true;
}

bool FDeploymentDraft::SelectArrivalMethod(const FLiveCoreDeploymentRequest& Current, ELiveCorePlacementChoice Method)
{
    if (Stage != EStage::Editing || Choice == Method || !Current.AllowsArrivalMethod(Method) ||
        !Current.HasPlacementContext() || (Offer && (Offer->ArrivalMethods != Current.ArrivalMethods ||
        !Offer->Matches(Current)))) { return false; }

    // No position, facing or failed validation survives a change of method.
    Rows.Reset();
    Poses.Reset();
    Error.Reset();
    Offer = Current;
    Choice = Method;
    return true;
}

bool FDeploymentDraft::Review(const FLiveCoreDeploymentRequest& Current, TArray<FDeploymentRow> InRows)
{
    if (Stage != EStage::Editing || Current.IsConsolidate() ||
        ((Current.IsFallBack() || Current.IsTriggeredPath() || Current.IsNormalMove() || Current.IsAdvance() ||
          Current.IsRectangularDeployment() || Current.bTwoReachable || Current.HasEllipticalMember()) && !Current.HasPlacementContext())) { return false; }
    // An edited review cannot be rebound to a fresh delivery with identical public contents.
    if ((Current.AttachedDelivery && !Current.IsAttachedDeployment()) ||
        (Offer && (Offer->AttachedDelivery != Current.AttachedDelivery ||
            (Offer->AttachedDelivery && !Offer->Matches(Current))))) { return false; }
    if (Current.RapidPlacement && (!Current.HasPlacementContext() || (Offer && !Offer->Matches(Current)))) { return false; }
    if (Current.ArrivalMethods && !Current.RequiresArrivalChoice())
    {
        if (!Current.AcceptsArrivalChoice(Choice) || !Current.HasPlacementContext() ||
            (Offer && (Offer->ArrivalMethods != Current.ArrivalMethods || !Offer->Matches(Current))))
        { return false; }
    }
    else if (Current.RequiresArrivalChoice() || Choice == ELiveCorePlacementChoice::DeepStrike ||
        Choice == ELiveCorePlacementChoice::StrategicReserves)
    {
        if (!Current.AllowsArrivalMethod(Choice) || !Current.HasPlacementContext() || !Offer ||
            Offer->ArrivalMethods != Current.ArrivalMethods || !Offer->Matches(Current))
        {
            Error = TEXT("Choose an arrival method for the current unit first.");
            return false;
        }
    }
    if (Choice == ELiveCorePlacementChoice::Combat && !Current.AllowsCombatDisembark())
    {
        Error = TEXT("The current request does not offer Combat Disembark.");
        return false;
    }
    if (!RowsMatch(Current, InRows))
    {
        Rows.Reset();
        Error = TEXT("The draft no longer matches the offered models. Re-enter the current unit.");
        return false;
    }

    // Keep even the rows after an invalid field, but publish no partial preview.
    Rows = MoveTemp(InRows);
    TArray<FLiveCoreDeploymentPose> Parsed;
    Parsed.Reserve(Rows.Num());
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FDeploymentRow& Row = Rows[Index];
        FLiveCoreDeploymentPose& Pose = Parsed.AddDefaulted_GetRef();
        Pose.ModelId = Row.ModelId;
        if (Row.Waypoints.Num() > FLiveCoreDeploymentPose::MaxWaypoints ||
            (!Current.SupportsWaypoints() && !Row.Waypoints.IsEmpty()))
        {
            Error = FString::Printf(TEXT("Unsupported waypoint list on row %d."), Index + 1);
            return false;
        }
        const double StartFacing = Current.Members[Index].StartFacingDegrees;
        auto ReadPoint = [&](const auto& Input, auto& Output, const FString& Label)
        {
            auto Coordinate = [&](const FString& Value, const TCHAR* Axis, double& Inches)
            {
                if (ReadDecimal(Value, Inches) && FMath::Abs(Inches) <= 1.e6) { return true; }
                Error = FString::Printf(TEXT("%s needs %s in decimal inches between -1000000 and 1000000."), *Label, Axis);
                return false;
            };
            if (!Coordinate(Input.X, TEXT("X"), Output.PositionInches.X) ||
                !Coordinate(Input.Y, TEXT("Y"), Output.PositionInches.Y)) { return false; }
            // Preserve an unchanged projected angle even if displayed in scientific notation.
            if (Current.IsPathMove() && Input.Facing.Equals(FString::Printf(TEXT("%.17g"), StartFacing), ESearchCase::CaseSensitive))
            {
                Output.FacingDegrees = StartFacing;
            }
            else if (!ReadDecimal(Input.Facing, Output.FacingDegrees) ||
                Output.FacingDegrees < 0.0 || Output.FacingDegrees >= 360.0)
            {
                Error = FString::Printf(TEXT("%s needs a facing of at least 0 and less than 360 degrees."), *Label);
                return false;
            }
            return true;
        };
        for (int32 Via = 0; Via < Row.Waypoints.Num(); ++Via)
        {
            if (!ReadPoint(Row.Waypoints[Via], Pose.Waypoints.AddDefaulted_GetRef(),
                FString::Printf(TEXT("Row %d waypoint %d"), Index + 1, Via + 1))) { return false; }
        }
        if (!ReadPoint(Row, Pose, FString::Printf(TEXT("Row %d"), Index + 1))) { return false; }
    }
    Error.Reset();
    Offer = Current;
    Poses = MoveTemp(Parsed);
    Stage = EStage::Review;
    return true;
}

void FDeploymentDraft::Edit()
{
    Stage = EStage::Editing;
    if (Choice == ELiveCorePlacementChoice::Stay || Choice == ELiveCorePlacementChoice::DeclineCharge)
    { Choice = ELiveCorePlacementChoice::Offered; }
    // Editing the same method retains the coordinates and their original binding.
    if (Offer && !Offer->ArrivalMethods && !Offer->RapidPlacement && !Offer->AttachedDelivery) { Offer.Reset(); }
    Poses.Reset();
    Error.Reset();
}

void FDeploymentDraft::OnSessionChanged(const FLiveCoreState& State)
{
    if (Choice == ELiveCorePlacementChoice::DeclineCharge ||
        (Offer && (Offer->ArrivalMethods || Offer->RapidPlacement || Offer->bTwoReachable || Offer->AttachedDelivery)))
    {
        // Bound reviews belong to one delivery, even if the revision is unchanged.
        *this = FDeploymentDraft();
        return;
    }
    if (Stage == EStage::Submitted && Offer.IsSet() && State.bHasSession && !State.bHandoffPending &&
        State.SessionId.Equals(Offer->SessionId, ESearchCase::CaseSensitive) &&
        State.ViewerPlayerId.Equals(Offer->PlayerId, ESearchCase::CaseSensitive) &&
        !(State.bLastCommandHasOutcome && State.bLastCommandAccepted))
    {
        if (State.bBusy || State.bUnknown) { return; }
        if (State.Deployment.IsSet() && State.SessionRevision == Offer->Revision &&
            State.ProjectionRevision == Offer->Revision && Offer->Matches(*State.Deployment))
        {
            Edit();
            return;
        }
    }
    *this = FDeploymentDraft();
}
}
