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
    if (Rows.IsEmpty() || Rows.Num() > FLiveCoreDeploymentRequest::MaxMembers ||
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

bool FDeploymentDraft::Review(const FLiveCoreDeploymentRequest& Current, TArray<FDeploymentRow> InRows)
{
    if (Stage != EStage::Editing) { return false; }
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
        auto Coordinate = [&](const FString& Value, const TCHAR* Axis, double& Inches)
        {
            if (ReadDecimal(Value, Inches) && FMath::Abs(Inches) <= 1.e6) { return true; }
            Error = FString::Printf(TEXT("Row %d needs %s in decimal inches between -1000000 and 1000000."), Index + 1, Axis);
            return false;
        };
        if (!Coordinate(Row.X, TEXT("X"), Pose.PositionInches.X) ||
            !Coordinate(Row.Y, TEXT("Y"), Pose.PositionInches.Y)) { return false; }
        // Keep an untouched Scout facing exact, even for a small angle whose
        // round-trip display uses scientific notation. Typed edits stay decimal.
        const double StartFacing = Current.Members[Index].StartFacingDegrees;
        if (Current.IsScoutMove() && Row.Facing.Equals(FString::Printf(TEXT("%.17g"), StartFacing), ESearchCase::CaseSensitive))
        {
            Pose.FacingDegrees = StartFacing;
        }
        else if (!ReadDecimal(Row.Facing, Pose.FacingDegrees) || Pose.FacingDegrees < 0.0 || Pose.FacingDegrees >= 360.0)
        {
            Error = FString::Printf(TEXT("Row %d needs a facing of at least 0 and less than 360 degrees."), Index + 1);
            return false;
        }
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
    Offer.Reset();
    Poses.Reset();
    Error.Reset();
}

void FDeploymentDraft::OnSessionChanged(const FLiveCoreState& State)
{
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
