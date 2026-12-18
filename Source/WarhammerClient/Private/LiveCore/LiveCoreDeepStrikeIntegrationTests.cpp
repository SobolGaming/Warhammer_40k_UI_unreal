#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p4_ingress.py leaves A's round-two placement pending. A recorded
// failed Ingress returns to unit selection before Core offers a fresh placement.
class FIngressSessionCheck final : public IAutomationLatentCommand
{
public:
    FIngressSessionCheck(FAutomationTestBase* InTest, FString InId, bool bInStrategic)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()), bStrategic(bInStrategic) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Ingress test timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        if (!State.bHasSession || State.bHandoffPending || State.bUnknown || State.bCanReconcile ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.SessionRevision != State.ProjectionRevision ||
            State.ViewerPlayerId != TEXT("player-a") || State.Phase != TEXT("battle / movement") || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected A's current Movement projection and no uncertain command.")); }

        switch (Step)
        {
        case EStep::Open:
        {
            if (!State.Error.IsEmpty() || State.bLastCommandHasOutcome || State.AcceptedActionCount != 0 ||
                !HasOffer(State) || State.Models.Num() != 5 || State.UnplacedModelCount != 7)
            { return Finish(TEXT("Expected the prepared Ingress offer with five placed and seven unplaced.")); }
            Originals = State.Models;
            FirstOffer = State.Deployment.GetValue();
            for (const auto& Member : FirstOffer.Members)
            {
                const FVector2D Point = bStrategic ? FVector2D(7, 57) : FVector2D(2 + 2 * Poses.Num(), 56);
                Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, Point, 0});
            }
            if (!BoardMatches(State, false)) { return Finish(TEXT("Expected all arriving models to be unplaced.")); }
            auto Invalid = Poses;
            if (bStrategic) { Invalid[0].PositionInches.Y = 55; }
            else { Invalid[1].PositionInches.X = 2; }
            Step = EStep::Rejected;
            if (!Session->SubmitDeployment(FirstOffer, Invalid))
            { return Finish(TEXT("The invalid arrival did not dispatch.")); }
            return false;
        }
        case EStep::Rejected:
        {
            // The projection GET supersedes the POST's HTTP status. Check the
            // recorded command diagnostic before testing the expired control.
            const TCHAR* Violation = bStrategic ? TEXT("strategic_reserves_edge_distance") : TEXT("end_on_model_overlap");
            if (!State.bLastCommandHasOutcome || State.bLastCommandAccepted || !State.bLastCommandCommitted ||
                State.AcceptedActionCount != 0 || State.LastOutcomeCode != TEXT("proposal_invalid") ||
                !State.RecordedCommandError.Contains(TEXT("HTTP 422")) ||
                !State.RecordedCommandError.Contains(Violation, ESearchCase::CaseSensitive) ||
                State.Error != State.RecordedCommandError)
            { return Finish(TEXT("Expected the recorded HTTP 422 Ingress violation without an accepted action.")); }
            if (!BoardMatches(State, false) || !UnitOptions(State, 3) || !ExpiredControlBlocked(State))
            { return Finish(TEXT("Expected the unchanged board, a blocked placement and fresh unit choices.")); }
            const auto* Unit = Choice(State, FirstOffer.UnitId);
            if (!Unit) { return Finish(TEXT("The original reserve unit was unavailable for reselection.")); }
            const FString SelectedUnit = Unit->Id;
            Step = EStep::Action;
            Session->SelectOfferedOption(SelectedUnit);
            return false;
        }
        case EStep::Action:
        {
            if (!Accepted(State, 1) || !BoardMatches(State, false) || State.RequestType != TEXT("select_movement_action"))
            { return Finish(TEXT("Expected movement actions for the reselected reserve unit.")); }
            const auto* Ingress = bStrategic ? nullptr : Choice(State, TEXT("ingress:deep_strike"));
            if (!Ingress) { Ingress = Choice(State, TEXT("ingress")); }
            if (!Ingress) { return Finish(TEXT("The reselected unit has no issued Ingress choice.")); }
            const FString SelectedAction = Ingress->Id;
            Step = EStep::FreshPlacement;
            Session->SelectOfferedOption(SelectedAction);
            return false;
        }
        case EStep::FreshPlacement:
        {
            if (!Accepted(State, 2) || !BoardMatches(State, false) || !HasOffer(State) ||
                State.RequestId.Equals(FirstOffer.RequestId, ESearchCase::CaseSensitive) ||
                State.Deployment->Matches(FirstOffer) || State.Deployment->Members != FirstOffer.Members)
            { return Finish(TEXT("Expected a new Ingress request for the same ordered reserve models.")); }
            const auto Fresh = State.Deployment.GetValue();
            if (!ExpiredControlBlocked(State) || !State.Deployment.IsSet() || !State.Deployment->Matches(Fresh))
            { return Finish(TEXT("The stale control dispatched or disrupted the new placement.")); }
            Step = EStep::Arrived;
            if (!Session->SubmitDeployment(Fresh, Poses))
            { return Finish(TEXT("The corrected Ingress placement did not dispatch.")); }
            return false;
        }
        case EStep::Arrived:
            if (!Accepted(State, 3) || !BoardMatches(State, true) || !UnitOptions(State, 2))
            { return Finish(TEXT("Expected the reviewed arrivals, five unchanged models and A's two remaining unit choices.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Ingress test stage."));
    }

private:
    static constexpr const TCHAR* DeepUnit = TEXT("army-alpha:deep-strike-unit");
    static constexpr const TCHAR* Vehicle = TEXT("army-alpha:strategic-reserve-unit");

    bool HasOffer(const FLiveCoreState& State) const
    {
        return State.RequestType == TEXT("submit_placement_proposal") && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Deployment.IsSet() &&
            (bStrategic ? State.Deployment->IsStrategicReserves() : State.Deployment->IsDeepStrike()) &&
            State.Deployment->Members.Num() == (bStrategic ? 1 : 3) &&
            State.Deployment->UnitId.Equals(bStrategic ? Vehicle : DeepUnit, ESearchCase::CaseSensitive) &&
            State.Deployment->PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) &&
            State.Deployment->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive);
    }

    static const FLiveCoreOption* Choice(const FLiveCoreState& State, const FString& OptionId)
    {
        if (State.Deployment.IsSet() || State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions)
        { return nullptr; }
        return State.Options.FindByPredicate([&OptionId](const FLiveCoreOption& Item)
            { return Item.bAvailable && Item.Id.Equals(OptionId, ESearchCase::CaseSensitive); });
    }

    bool UnitOptions(const FLiveCoreState& State, int32 Count) const
    {
        return State.RequestType == TEXT("select_movement_unit") && State.Options.Num() == Count &&
            Choice(State, TEXT("army-alpha:scout-redeploy-unit")) && Choice(State, bStrategic ? DeepUnit : Vehicle);
    }

    static bool Accepted(const FLiveCoreState& State, int32 Count)
    {
        return State.LastHttpStatus == 200 && State.Error.IsEmpty() && State.RecordedCommandError.IsEmpty() &&
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count;
    }

    bool ExpiredControlBlocked(const FLiveCoreState& State) const
    {
        // A local refusal can set transient Error. It must preserve the last
        // recorded outcome and the current projection used by the next action.
        const FString Request = State.RequestId;
        const uint64 Version = State.ProjectionVersion;
        const int64 Revision = State.SessionRevision;
        const FString RecordedError = State.RecordedCommandError;
        return !Session->SubmitDeployment(FirstOffer, Poses) && !State.bBusy && !State.bUnknown &&
            State.RequestId.Equals(Request, ESearchCase::CaseSensitive) && State.ProjectionVersion == Version &&
            State.SessionRevision == Revision && State.RecordedCommandError == RecordedError;
    }

    bool BoardMatches(const FLiveCoreState& State, bool bArrived) const
    {
        const int32 Arrivals = bArrived ? Poses.Num() : 0;
        if (State.Models.Num() != 5 + Arrivals || State.UnplacedModelCount != 7 - Arrivals) { return false; }
        const auto Find = [&State](const FString& ModelId)
        {
            return State.Models.FindByPredicate([&ModelId](const FLiveCoreModel& Item)
                { return Item.Id.Equals(ModelId, ESearchCase::CaseSensitive); });
        };
        for (const auto& Start : Originals)
        {
            const auto* Model = Find(Start.Id);
            if (!Model || Model->OwnerPlayerId != FirstOffer.PlayerId || Model->PositionInches != Start.PositionInches ||
                Model->RadiusInches != Start.RadiusInches || Model->FacingDegrees != Start.FacingDegrees) { return false; }
        }
        for (int32 Index = 0; Index < Poses.Num(); ++Index)
        {
            const auto& Pose = Poses[Index];
            const auto* Model = Find(Pose.ModelId);
            if (!bArrived)
            {
                if (Model) { return false; }
                continue;
            }
            if (!Model || Model->OwnerPlayerId != FirstOffer.PlayerId ||
                Model->RadiusInches != FirstOffer.Members[Index].RadiusInches ||
                Model->PositionInches != FVector(Pose.PositionInches, 0) || Model->FacingDegrees != Pose.FacingDegrees)
            { return false; }
        }
        return true;
    }

    bool Finish(const TCHAR* Error)
    {
        if (Error) { Test->AddError(Error); }
        Session->Shutdown();
        return true;
    }

    enum class EStep { Open, Rejected, Action, FreshPlacement, Arrived };
    FAutomationTestBase* Test;
    FString Id;
    double Started;
    bool bStrategic;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Open;
    TArray<FLiveCoreModel> Originals;
    FLiveCoreDeploymentRequest FirstOffer;
    TArray<FLiveCoreDeploymentPose> Poses;
};

bool StartIngressTest(FAutomationTestBase* Test, ELiveCoreGroundAction Action)
{
    const bool bStrategic = Action == ELiveCoreGroundAction::StrategicReserves;
    const FString Id = FPlatformMisc::GetEnvironmentVariable(
        bStrategic ? TEXT("WH_P4SR_DISPOSABLE_SESSION") : TEXT("WH_P4IN_DISPOSABLE_SESSION"));
    const FString Prefix = bStrategic ? TEXT("session-p4sr-") : TEXT("session-p4in-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix))
    {
        Test->AddError(bStrategic ? TEXT("Prepare a fresh disposable Strategic Reserves game on loopback port 19159.") :
            TEXT("Prepare a fresh disposable Deep Strike game on loopback port 19159."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FIngressSessionCheck(Test, Id, bStrategic));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeRealTest,
    "Warhammer.LiveCore.Placement.DeepStrikeSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreDeepStrikeRealTest::RunTest(const FString& Parameters)
{
    return StartIngressTest(this, ELiveCoreGroundAction::DeepStrike);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreStrategicRealTest,
    "Warhammer.LiveCore.Placement.StrategicSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreStrategicRealTest::RunTest(const FString& Parameters)
{
    return StartIngressTest(this, ELiveCoreGroundAction::StrategicReserves);
}
#endif
