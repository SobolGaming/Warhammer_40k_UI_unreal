#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreReturnIntegration
{
using Warhammer::LiveCore::FDeploymentDraft;
using Presentation = ELiveCoreDecisionPresentation;

// Setup and the independent verifier check A's earlier paid save and the CP ledgers.
// This session starts on A's remaining combat and leaves the Command choice untouched.
class FReturnSessionCheck final : public IAutomationLatentCommand
{
public:
    FReturnSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& Current = Session->GetState();
                Draft.OnSessionChanged(Current);
                // Capture each POST status before the following projection GET replaces it.
                if (bAwaiting && ReceiptStatus < 0 && Current.bBusy && Current.bLastCommandHasOutcome)
                { ReceiptStatus = Current.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 300.0)
        { return Finish(TEXT("Return combat timed out. Discard this disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bViewerB = Step == EStep::StayB || Step == EStep::WaitA;
        if (State.bUnknown || State.bCanReconcile || !Warhammer::LiveCore::CanInspect(State) ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) || State.RequestId.IsEmpty() ||
            !State.ViewerPlayerId.Equals(bViewerB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !DraftEmpty() || !RollsClear(State))
        { return Finish(TEXT("Expected a fresh player view with no pending rolls or earlier review.")); }
        if (bAwaiting)
        {
            if (ReceiptStatus != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != PreviousCount + 1 ||
                State.ProjectionRevision <= PreviousRevision || State.RequestId.Equals(PreviousRequest, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected one accepted and committed POST 200 followed by a new decision.")); }
            ++Committed;
            bAwaiting = false;
        }
        else if (State.AcceptedActionCount != 0 || State.bLastCommandHasOutcome)
        { return Finish(TEXT("A new player view retained a previous submission.")); }

        const auto* A = Vehicle(State, true);
        const auto* B = Vehicle(State, false);
        if (Step == EStep::WaitB && !B && State.UnplacedModelCount > 0)
        { return Finish(TEXT("B was removed after Strike. Both Stay decisions remain untested. Prepare a new game.")); }
        if (!A || !B || State.Models.Num() != 2 || State.UnplacedModelCount != 0 ||
            A->Id.Equals(B->Id, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected both vehicles and their public wounds at the post-Pile In poses.")); }
        if (Step == EStep::Activate)
        {
            RemainingA = A->Wounds->Remaining;
            RemainingB = B->Wounds->Remaining;
            if (RemainingB != 24) { return Finish(TEXT("Expected B to be undamaged before A fights.")); }
        }
        if (Step == EStep::WaitB && B->Wounds->Remaining <= RemainingB) { RemainingB = B->Wounds->Remaining; }
        if (A->Wounds->Remaining != RemainingA || B->Wounds->Remaining != RemainingB)
        { return Finish(TEXT("Public wounds changed outside the return Strike or differed between viewers.")); }
        if (Step == EStep::Command)
        {
            if (Committed != 4 || State.Melee || State.Deployment.IsSet() ||
                !State.Phase.Equals(TEXT("battle / command"), ESearchCase::CaseSensitive) ||
                !State.RequestType.Equals(TEXT("select_faction_rule_battle_round_option"), ESearchCase::CaseSensitive) ||
                State.DecisionPresentation != Presentation::FiniteOptions || State.Options.IsEmpty())
            { return Finish(TEXT("Expected A's new Command choice after four submissions.")); }
            Test->AddInfo(FString::Printf(TEXT("Activation, Strike and both Stays committed. A %d/24, B %d/24. Left %d Command choices untouched."),
                RemainingA, RemainingB, State.Options.Num()));
            return Finish(nullptr);
        }
        if (!State.Phase.Equals(TEXT("battle / fight"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("The return combat left Fight before both Stays.")); }
        if (Step == EStep::Activate) { return Activate(State, *A); }
        if (Step == EStep::Strike) { return Strike(State, *A, *B); }
        if (State.Melee || !State.Options.IsEmpty() ||
            !State.RequestType.Equals(TEXT("submit_movement_proposal"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected only a Fight movement request.")); }
        if (Step == EStep::WaitB || Step == EStep::WaitA) { return Handoff(State, Step == EStep::WaitB); }
        return Stay(State, bViewerB ? *B : *A, bViewerB);
    }

private:
    enum class EStep { Activate, Strike, WaitB, StayB, WaitA, StayA, Command };

    static const FLiveCoreModel* Vehicle(const FLiveCoreState& State, bool bA)
    {
        const int32 Index = State.Models.IndexOfByPredicate([bA](const FLiveCoreModel& Model)
        {
            return Model.OwnerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) &&
                !Model.Id.IsEmpty() && Model.Rectangle.IsSet() && Model.FacingDegrees == (bA ? 0.0 : 180.0) &&
                Model.PositionInches.Equals(FVector(bA ? 21.5 : 29.25, 57.46, 0.0), 1.e-9) &&
                Model.Wounds.IsSet() && Model.Wounds->Starting == 24 &&
                Model.Wounds->Remaining >= 1 && Model.Wounds->Remaining <= 24;
        });
        if (Index == INDEX_NONE) { return nullptr; }
        const auto& Model = State.Models[Index];
        const auto Line = FString::Printf(TEXT("\nWounds   %d of 24 remaining\n"), Model.Wounds->Remaining);
        return Warhammer::LiveCore::ModelSummary(State, Index).Contains(Line, ESearchCase::CaseSensitive) ? &Model : nullptr;
    }

    bool Activate(const FLiveCoreState& State, const FLiveCoreModel& A)
    {
        using namespace Warhammer::LiveCore;
        if (!State.RequestType.Equals(TEXT("select_fight_activation"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::FiniteOptions || State.Melee || State.Deployment.IsSet() ||
            State.Options.Num() != 1 || !State.Options[0].bAvailable || State.Options[0].Id.IsEmpty() ||
            !State.Options[0].OfferedUnit.IsSet() || !State.Options[0].OfferedUnit->bRemainingCombat)
        { return Finish(TEXT("Expected only A's remaining combat.")); }
        const auto Members = FocusMembers(State, 0);
        if (Members.Num() != 1 || !State.Models.IsValidIndex(Members[0]) || &State.Models[Members[0]] != &A ||
            FocusForModel(State, Members[0]) != 0 || FocusForModel(State, 1 - Members[0]) != INDEX_NONE)
        { return Finish(TEXT("Only A's vehicle should focus this activation.")); }
        const FString Option = State.Options[0].Id;
        Arm(State, EStep::Strike);
        Session->SelectOfferedOption(Option);
        return Dispatched(State);
    }

    bool Strike(const FLiveCoreState& State, const FLiveCoreModel& A, const FLiveCoreModel& B)
    {
        const auto Offer = State.Melee;
        if (!State.RequestType.Equals(TEXT("submit_melee_declaration"), ESearchCase::CaseSensitive) ||
            State.DecisionPresentation != Presentation::Melee || !Offer || !State.Options.IsEmpty() || State.Deployment.IsSet() ||
            !Offer->ViewerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) ||
            !Offer->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) || Offer->Revision != State.ProjectionRevision ||
            !Offer->AttackerModelId.Equals(A.Id, ESearchCase::CaseSensitive) || !Offer->TargetModelId.Equals(B.Id, ESearchCase::CaseSensitive) ||
            Offer->SourceRequestId.IsEmpty() || Offer->SourceResultId.IsEmpty() || Offer->Profiles.Num() != 2)
        { return Finish(TEXT("Expected A's current declaration targeting B.")); }
        const int32 Index = Offer->Profiles.IndexOfByPredicate([](const FLiveCoreMeleeProfile& Profile)
        { return Profile.WeaponName.Equals(TEXT("Great cleaver of Khorne - strike"), ESearchCase::CaseSensitive); });
        if (Index == INDEX_NONE || Offer->Profiles[Index].Attacks != 7 || Offer->Profiles[1 - Index].Attacks != 19 ||
            !Offer->Profiles[1 - Index].WeaponName.Equals(TEXT("Great cleaver of Khorne - sweep"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the two effective Great cleaver profiles.")); }
        Arm(State, EStep::WaitB);
        if (!Session->SubmitMelee(*Offer, Index)) { return Finish(TEXT("Return Strike did not dispatch.")); }
        return Dispatched(State);
    }

    bool Handoff(const FLiveCoreState& State, bool bToB)
    {
        if (State.DecisionPresentation != Presentation::OtherActor || State.Deployment.IsSet())
        { return Finish(TEXT("The waiting player received the other player's movement.")); }
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !Cleared(State) || !DraftEmpty() ||
            !State.HandoffTargetPlayerId.Equals(bToB ? TEXT("player-b") : TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.IsEmpty() || !State.SessionId.IsEmpty() || !State.Models.IsEmpty() ||
            !State.PublicArmyRosters.IsEmpty() || !State.MissionSummary.IsEmpty() ||
            Warhammer::LiveCore::ModelSummary(State, 0).Contains(TEXT("Wounds")))
        { return Finish(TEXT("Handoff retained a player's display.")); }
        Step = bToB ? EStep::StayB : EStep::StayA;
        Session->ContinuePlayerHandoff();
        return false;
    }

    bool Stay(const FLiveCoreState& State, const FLiveCoreModel& VehicleModel, bool bViewerB)
    {
        if (State.DecisionPresentation != Presentation::Deployment || !State.Deployment.IsSet())
        { return Finish(TEXT("Expected the next player's Consolidate offer.")); }
        const auto& Offer = State.Deployment.GetValue();
        if (!Offer.IsConsolidate() || !Offer.bOngoingConsolidation || !Offer.AllowsStay() || Offer.IsPathMove() ||
            Offer.ConsolidateLimitInches != 3.0 || Offer.ConsolidateBoardDigest.IsEmpty() || Offer.Members.Num() != 1 ||
            !Offer.PlayerId.Equals(State.ViewerPlayerId, ESearchCase::CaseSensitive) || Offer.Revision != State.ProjectionRevision ||
            !Offer.RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) ||
            !Offer.Members[0].ModelId.Equals(VehicleModel.Id, ESearchCase::CaseSensitive) ||
            FVector(Offer.Members[0].StartInches, 0.0) != VehicleModel.PositionInches ||
            Offer.Members[0].StartFacingDegrees != VehicleModel.FacingDegrees ||
            !Draft.ReviewStay(Offer, {}) || !Draft.Offer.IsSet() || !Draft.Offer->Matches(Offer) ||
            Draft.Stage != FDeploymentDraft::EStage::Review || Draft.PlacementChoice() != ELiveCorePlacementChoice::Stay ||
            !Draft.Rows.IsEmpty() || !Draft.Poses.IsEmpty() || !Draft.Error.IsEmpty())
        { return Finish(TEXT("Expected reviewed Stay for the current vehicle without paths or poses.")); }
        const auto Reviewed = Draft.Offer.GetValue();
        const auto Choice = Draft.PlacementChoice();
        Draft.Stage = FDeploymentDraft::EStage::Submitted;
        Arm(State, bViewerB ? EStep::WaitA : EStep::Command);
        if (!Session->SubmitDeployment(Reviewed, {}, Choice) || Draft.Stage != FDeploymentDraft::EStage::Submitted)
        { return Finish(TEXT("Reviewed Stay did not dispatch.")); }
        return Dispatched(State);
    }

    void Arm(const FLiveCoreState& State, EStep Next)
    {
        Step = Next;
        PreviousRequest = State.RequestId;
        PreviousRevision = State.ProjectionRevision;
        PreviousCount = State.AcceptedActionCount;
        ReceiptStatus = -1;
        bAwaiting = true;
    }

    bool Dispatched(const FLiveCoreState& State)
    {
        if (!State.bBusy || !Cleared(State) || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Dispatch failed or left controls active.")); }
        return false;
    }

    static bool RollsClear(const FLiveCoreState& State)
    {
        return !State.HitRoll.IsSet() && !State.WoundRoll.IsSet() && !State.SaveRoll.IsSet() &&
            !State.HitOutcome.IsSet() && !State.WoundOutcome.IsSet() && !State.FightStratagem.IsSet();
    }

    static bool Cleared(const FLiveCoreState& State)
    {
        return State.DecisionPresentation == Presentation::Unavailable && !State.Deployment.IsSet() && !State.Melee &&
            State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty() && RollsClear(State);
    }

    bool DraftEmpty() const
    {
        return Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
            !Draft.Offer.IsSet() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered;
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
    FDeploymentDraft Draft;
    EStep Step = EStep::Activate;
    int32 RemainingA = 0;
    int32 RemainingB = 0;
    int32 Committed = 0;
    bool bAwaiting = false;
    int32 ReceiptStatus = -1;
    FString PreviousRequest;
    int64 PreviousRevision = -1;
    int32 PreviousCount = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnRealTest,
    "Warhammer.LiveCore.Fight.ReturnSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreReturnRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P5RETURN_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p3rect-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable return combat on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreReturnIntegration::FReturnSessionCheck(this, Id));
    return true;
}
#endif
