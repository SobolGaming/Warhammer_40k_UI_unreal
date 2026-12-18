#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
// prepare_p5_shooting.py supplies the fresh game and independently checks
// both event histories for the two choices and completion without attacks.
class FShootingSelectionSessionCheck final : public IAutomationLatentCommand
{
public:
    FShootingSelectionSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 150.0)
        { return Finish(TEXT("Shooting selection timed out. Discard this disposable game.")); }

        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const TCHAR* Viewer = Step == EStep::OtherViewer ? TEXT("player-b") : TEXT("player-a");
        const TCHAR* Phase = Step == EStep::Movement ? TEXT("battle / movement") : TEXT("battle / shooting");
        if (!Warhammer::LiveCore::CanInspect(State) || State.bCanReconcile || State.LastHttpStatus != 200 ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || !State.Error.IsEmpty() ||
            !State.RecordedCommandError.IsEmpty() || !State.ViewerPlayerId.Equals(Viewer, ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(Phase, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty())
        { return Finish(TEXT("Expected a verified current player view in the requested phase.")); }
        if (State.Models.Num() != 5 || State.UnplacedModelCount != 7 || !BoardMatches(State))
        { return Finish(TEXT("Expected five unchanged Scouts and seven unplaced models.")); }
        if (Step != EStep::Type && Step != EStep::Movement &&
            (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome))
        { return Finish(TEXT("Local focus, refresh and handoff must leave the game untouched.")); }

        switch (Step)
        {
        case EStep::Open:
            if (!CheckUnitFocus(State)) { return Finish(TEXT("Expected only the Scout option to focus all five models.")); }
            Originals = State.Models;
            RevisionA = State.ProjectionRevision;
            DeliveryA = State.ProjectionVersion;
            RequestA = State.RequestId;
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                bCleared = Current.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable &&
                    Current.RequestId.IsEmpty() && Current.Options.IsEmpty() && !Warhammer::LiveCore::CanInspect(Current) &&
                    NoFocus(Current);
            });
            Step = EStep::Refreshed;
            Session->Refresh();
            if (!State.bBusy || !bCleared) { return Finish(TEXT("Refresh retained stale shooter focus.")); }
            return false;

        case EStep::Refreshed:
            if (State.ProjectionVersion <= DeliveryA || !SameOffer(State))
            { return Finish(TEXT("Expected fresh focus bindings for the same Shooting request after refresh.")); }
            return Handoff(TEXT("player-b"), EStep::OtherViewer);

        case EStep::OtherViewer:
            if (!State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor ||
                !State.Options.IsEmpty() || !NoFocus(State))
            { return Finish(TEXT("B must see the board without A's Shooting controls or focus.")); }
            return Handoff(TEXT("player-a"), EStep::Returned);

        case EStep::Returned:
            if (!SameOffer(State)) { return Finish(TEXT("Expected A's original Shooting choices on return.")); }
            return Select(State.Options[0].Id, EStep::Type);

        case EStep::Type:
            if (!Accepted(State, 1) || !State.RequestType.Equals(TEXT("select_shooting_type"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
                State.Options.Num() != 1 || !Offered(State.Options[0], TEXT("normal")))
            { return Finish(TEXT("Expected one accepted shooter selection and a separate Normal choice.")); }
            RevisionA = State.ProjectionRevision;
            RequestA = State.RequestId;
            return Select(State.Options[0].Id, EStep::Movement);

        case EStep::Movement:
            if (!Accepted(State, 2) || !State.RequestType.Equals(TEXT("select_movement_unit"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != ELiveCoreDecisionPresentation::OtherActor || !State.Options.IsEmpty())
            { return Finish(TEXT("Expected two accepted choices and B's Movement with no controls for A.")); }
            return Finish(nullptr);
        }
        return Finish(TEXT("Unexpected Shooting selection test stage."));
    }

private:
    enum class EStep { Open, Refreshed, OtherViewer, Returned, Type, Movement };

    static bool Offered(const FLiveCoreOption& Item, const TCHAR* Expected)
    {
        return Item.bAvailable && !Item.Label.IsEmpty() && Item.Id.Equals(Expected, ESearchCase::CaseSensitive);
    }

    static bool CheckUnitFocus(const FLiveCoreState& State)
    {
        using namespace Warhammer::LiveCore;
        if (!State.RequestType.Equals(TEXT("select_shooting_unit"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            !Offered(State.Options[0], TEXT("army-alpha:scout-redeploy-unit")) ||
            !Offered(State.Options[1], TEXT("complete_shooting_phase")) ||
            State.Options[1].OfferedUnit.IsSet() || !FocusMembers(State, 1).IsEmpty()) { return false; }
        const auto& Squad = State.Options[0].OfferedUnit;
        const auto Members = FocusMembers(State, 0);
        if (!Squad.IsSet() || Squad->Location != ELiveCoreUnitLocation::Battlefield ||
            Squad->ModelIds.Num() != 5 || Members.Num() != 5) { return false; }
        for (int32 Index = 0; Index < State.Models.Num(); ++Index)
        {
            const auto& Model = State.Models[Index];
            const FVector Centre = DisplayPoint(Model.PositionInches, State.BoardBoundsInches.GetCenter());
            const int32 Picked = PickModel(State, Centre + FVector::UpVector * 100.0, FVector::DownVector);
            if (!Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
                !Members.Contains(Index) || Picked != Index || FocusForModel(State, Picked) != 0) { return false; }
        }
        return true;
    }

    bool SameOffer(const FLiveCoreState& State) const
    {
        return State.ProjectionRevision == RevisionA && State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) &&
            CheckUnitFocus(State);
    }

    bool NoFocus(const FLiveCoreState& State) const
    {
        for (const auto& Option : State.Options)
        {
            if (Option.OfferedUnit.IsSet()) { return false; }
        }
        for (int32 Index = 0; Index < Originals.Num(); ++Index)
        {
            if (Warhammer::LiveCore::FocusForModel(State, Index) != INDEX_NONE) { return false; }
        }
        return Warhammer::LiveCore::FocusMembers(State, 0).IsEmpty();
    }

    bool Handoff(const TCHAR* Target, EStep Next)
    {
        bCleared = false;
        if (!Session->BeginPlayerHandoff()) { return Finish(TEXT("Could not start player handoff.")); }
        const auto& Curtain = Session->GetState();
        if (!bCleared || !Curtain.bHandoffPending || !Curtain.HandoffTargetPlayerId.Equals(Target, ESearchCase::CaseSensitive) ||
            !Curtain.ViewerPlayerId.IsEmpty() || !Curtain.Models.IsEmpty() || Curtain.UnplacedModelCount != 0)
        { return Finish(TEXT("Former viewer state survived the handoff curtain.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
    }

    // Copy the issued ID before dispatch invalidates the options array.
    bool Select(FString OfferedId, EStep Next)
    {
        Step = Next;
        bCleared = false;
        Session->SelectOfferedOption(OfferedId);
        if (!Session->GetState().bBusy || !bCleared) { return Finish(TEXT("Selection retained stale focus or options.")); }
        return false;
    }

    bool Accepted(const FLiveCoreState& State, int32 Count) const
    {
        return State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == Count && State.ProjectionRevision > RevisionA &&
            !State.RequestId.Equals(RequestA, ESearchCase::CaseSensitive) && NoFocus(State);
    }

    bool BoardMatches(const FLiveCoreState& State) const
    {
        for (const auto& Start : Originals)
        {
            const auto* Model = State.Models.FindByPredicate([&Start](const FLiveCoreModel& Item)
                { return Item.Id.Equals(Start.Id, ESearchCase::CaseSensitive); });
            if (!Model || !Model->OwnerPlayerId.Equals(Start.OwnerPlayerId, ESearchCase::CaseSensitive) ||
                Model->RadiusInches != Start.RadiusInches ||
                Model->FacingDegrees != Start.FacingDegrees || Model->PositionInches != Start.PositionInches)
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

    FAutomationTestBase* Test;
    FString Id;
    double Started;
    TSharedPtr<FLiveCoreSession> Session;
    EStep Step = EStep::Open;
    TArray<FLiveCoreModel> Originals;
    int64 RevisionA = -1;
    uint64 DeliveryA = 0;
    FString RequestA;
    bool bCleared = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingSelectionRealTest,
    "Warhammer.LiveCore.Shooting.SelectionSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreShootingSelectionRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5SH_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p5sh-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a fresh disposable Shooting game on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FShootingSelectionSessionCheck(this, Id));
    return true;
}
#endif
