#include "LiveCore/LiveCoreDeploymentDraft.h"

namespace Warhammer::LiveCore
{
namespace
{
// Explicit decimal syntax. Never turn partial input, exponents, overflow or
// locale-specific punctuation into a different pose via a prefix conversion.
bool ReadDecimal(const FString& Text, double& Value)
{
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
}

bool FDeploymentDraft::Review(const FLiveCoreDeploymentRequest& Current,
    FString InX, FString InY, FString InFacing)
{
    if (Stage != EStage::Editing) { return false; }
    X = InX.TrimStartAndEnd();
    Y = InY.TrimStartAndEnd();
    Facing = InFacing.TrimStartAndEnd();
    FVector2D Position;
    double Degrees;
    if (!ReadDecimal(X, Position.X) || !ReadDecimal(Y, Position.Y) ||
        FMath::Abs(Position.X) > 1.e6 || FMath::Abs(Position.Y) > 1.e6)
    {
        Error = TEXT("Enter X and Y as decimal inches between -1000000 and 1000000.");
        return false;
    }
    if (!ReadDecimal(Facing, Degrees) || Degrees < 0.0 || Degrees >= 360.0)
    {
        Error = TEXT("Enter facing in decimal degrees from 0 up to, but excluding, 360.");
        return false;
    }
    Error.Reset();
    Offer = Current;
    PositionInches = Position;
    FacingDegrees = Degrees;
    Stage = EStage::Review;
    return true;
}

void FDeploymentDraft::Edit()
{
    Stage = EStage::Editing;
    Offer.Reset();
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
        if (State.Deployment.IsSet() && Offer->Matches(*State.Deployment))
        {
            Edit();
            return;
        }
    }
    *this = FDeploymentDraft();
}
}
