#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreBattleFocusIntegration
{
using Presentation = ELiveCoreDecisionPresentation;

class FBattleFocusSessionCheck final : public IAutomationLatentCommand
{
public:
    FBattleFocusSessionCheck(FAutomationTestBase* InTest, FString InId)
        : Test(InTest), Id(MoveTemp(InId)), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (!Session)
        {
            Session = FLiveCoreSession::Create();
            Session->OnChanged.BindLambda([this]()
            {
                const auto& State = Session->GetState();
                if (Step == EStep::NextA && Receipt < 0 && State.bBusy && State.bLastCommandHasOutcome)
                { Receipt = State.LastHttpStatus; }
            });
            Session->OpenExistingSession(TEXT("http://127.0.0.1:19159"), Id);
            return false;
        }
        if (FPlatformTime::Seconds() - Started > 240.0)
        { return Finish(TEXT("Battle Focus check timed out. Discard the disposable game.")); }
        const auto& State = Session->GetState();
        if (State.bBusy) { return false; }
        const bool bA = Step != EStep::OpenB;
        const bool bAfter = Step == EStep::NextA;
        if (!Warhammer::LiveCore::CanInspect(State) || State.bUnknown || State.bCanReconcile || State.bHandoffPending ||
            State.LastHttpStatus != 200 || !State.Error.IsEmpty() || !State.RecordedCommandError.IsEmpty() ||
            !State.SessionId.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.ViewerPlayerId.Equals(bA ? TEXT("player-a") : TEXT("player-b"), ESearchCase::CaseSensitive) ||
            State.SessionRevision != State.ProjectionRevision || State.RequestId.IsEmpty() ||
            !State.RequestType.Equals(bAfter ? TEXT("submit_movement_proposal") : TEXT("select_movement_action_grant"), ESearchCase::CaseSensitive) ||
            !State.Phase.Equals(TEXT("battle / movement"), ESearchCase::CaseSensitive) ||
            State.Models.Num() != 6 || State.UnplacedModelCount != 0 || !State.PublicPoints || State.Deployment.IsSet() != bAfter)
        { return Finish(TEXT("Expected six placed models and a path editor only after choosing the grant.")); }
        const auto& Points = State.PublicPoints.GetValue();
        if (Step == EStep::OpenA) { Opening = Points; }
        if (Points.CommandA != Opening.CommandA || Points.CommandB != Opening.CommandB ||
            Points.VictoryA != Opening.VictoryA || Points.VictoryB != Opening.VictoryB)
        { return Finish(TEXT("Unexpected command or victory point change.")); }
        if (!bAfter && (State.AcceptedActionCount || State.bLastCommandHasOutcome ||
            State.bLastCommandAccepted || State.bLastCommandCommitted))
        { return Finish(TEXT("Unexpected command outcome.")); }
        if (!bA)
        {
            if (State.BattleFocus || !State.Options.IsEmpty() || State.DecisionPresentation != Presentation::OtherActor)
            { return Finish(TEXT("B received A's grant controls.")); }
            return Handoff(State, EStep::ReturnA);
        }
        if (!State.BattleFocus || State.BattleFocus->bPathPending != bAfter ||
            !State.BattleFocus->UnitId.Equals(TEXT("rangers-a:rangers-1"), ESearchCase::CaseSensitive))
        { return Finish(TEXT("Missing the acting Ranger unit.")); }
        const auto& Focus = State.BattleFocus.GetValue();
        TSet<FString> Members;
        for (const auto& Model : State.Models)
        {
            if (Model.PlacedUnitId.Equals(Focus.UnitId, ESearchCase::CaseSensitive) &&
                Model.OwnerPlayerId.Equals(TEXT("player-a"), ESearchCase::CaseSensitive))
            { Members.Add(Model.Id); }
        }
        if (Members.Num() != 5) { return Finish(TEXT("A's Ranger unit must have five members.")); }
        if (Step == EStep::OpenA)
        {
            Original = Focus;
            OriginalMembers = Members;
            Request = State.RequestId;
            Revision = State.ProjectionRevision;
            Delivery = State.ProjectionVersion;
        }
        for (const auto& Member : Members)
        {
            const FString* Prior = OriginalMembers.Find(Member);
            if (!Prior || !Member.Equals(*Prior, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Grant changed target membership.")); }
        }
        if (!Focus.ActionRequest.Equals(Original.ActionRequest, ESearchCase::CaseSensitive) ||
            !Focus.ActionResult.Equals(Original.ActionResult, ESearchCase::CaseSensitive) || Focus.ShadowsDigest.IsEmpty() ||
            !Focus.ShadowsDigest.Equals(Original.ShadowsDigest, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Grant lost its movement source or changed its effect.")); }
        if (bAfter)
        {
            if (Receipt != 200 || !State.bLastCommandHasOutcome || !State.bLastCommandAccepted ||
                !State.bLastCommandCommitted || State.AcceptedActionCount != 1 || State.ProjectionRevision <= Revision ||
                State.RequestId.Equals(Request, ESearchCase::CaseSensitive) || !State.Options.IsEmpty() ||
                !Focus.SwiftDigest.IsEmpty() || State.DecisionPresentation != Presentation::Deployment ||
                !State.Deployment->IsFlittingShadows() || State.Deployment->Members.Num() != 5 ||
                !State.Deployment->FlittingGrantDigest.Equals(Original.ShadowsDigest, ESearchCase::CaseSensitive) ||
                !State.Deployment->UnitId.Equals(Original.UnitId, ESearchCase::CaseSensitive))
            { return Finish(TEXT("Expected one accepted Flitting Shadows grant and a distinct unanswered path.")); }
            Test->AddInfo(TEXT("A selected Flitting Shadows once. The matching Normal Move path is unanswered."));
            return Finish(nullptr);
        }
        if (State.Options.Num() != 3 || State.DecisionPresentation != Presentation::FiniteOptions ||
            Focus.SwiftDigest.IsEmpty() || !Focus.SwiftDigest.Equals(Original.SwiftDigest, ESearchCase::CaseSensitive) ||
            State.ProjectionRevision != Revision || !State.RequestId.Equals(Request, ESearchCase::CaseSensitive))
        { return Finish(TEXT("Expected the same three issued options and revision.")); }
        const TArray<FString> Expected = {TEXT("decline_movement_action_grant"),
            TEXT("warhammer_40000_11th:aeldari:army_rule:flitting_shadows"),
            TEXT("warhammer_40000_11th:aeldari:army_rule:swift_as_the_wind")};
        const TArray<FString> Labels = {TEXT("Decline Battle Focus"), TEXT("Flitting Shadows"), TEXT("Swift as the Wind")};
        for (int32 Index = 0; Index < 3; ++Index)
        {
            if (!State.Options[Index].bAvailable || !State.Options[Index].Id.Equals(Expected[Index], ESearchCase::CaseSensitive) ||
                !State.FiniteOptionLabel(Index).Equals(Labels[Index], ESearchCase::CaseSensitive))
            { return Finish(TEXT("Missing or changed issued option.")); }
        }
        if (Step == EStep::OpenA)
        {
            Step = EStep::RefreshA;
            Session->Refresh();
        }
        else if (Step == EStep::RefreshA)
        {
            if (State.ProjectionVersion <= Delivery) { return Finish(TEXT("Expected a fresh delivery.")); }
            return Handoff(State, EStep::OpenB);
        }
        else
        {
            const FString Issued = State.Options[1].Id;
            Step = EStep::NextA;
            Session->SelectOfferedOption(Issued);
        }
        if (!State.bBusy || State.BattleFocus || State.PublicPoints || !State.Options.IsEmpty() ||
            !State.RequestId.IsEmpty() || State.DecisionPresentation != Presentation::Unavailable || Session->CanBeginPlayerHandoff())
        { return Finish(TEXT("Busy state retained the offer.")); }
        return false;
    }

private:
    enum class EStep { OpenA, RefreshA, OpenB, ReturnA, NextA };

    bool Handoff(const FLiveCoreState& State, EStep Next)
    {
        if (!Session->BeginPlayerHandoff() || !State.bHandoffPending || !State.Models.IsEmpty() ||
            !State.SessionId.IsEmpty() || !State.ViewerPlayerId.IsEmpty() || !State.RequestId.IsEmpty() ||
            State.BattleFocus || !State.Options.IsEmpty() || !State.PublicArmyRosters.IsEmpty() ||
            State.PublicPoints.IsSet() || !Warhammer::LiveCore::PublicPointsSummary(State).IsEmpty())
        { return Finish(TEXT("The privacy screen retained a player's display.")); }
        Step = Next;
        Session->ContinuePlayerHandoff();
        return false;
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
    FString Request;
    FLiveCoreBattleFocus Original;
    TSet<FString> OriginalMembers;
    int64 Revision = -1;
    uint64 Delivery = 0;
    int32 Receipt = -1;
    FLiveCorePublicPoints Opening;
    EStep Step = EStep::OpenA;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBattleFocusRealTest,
    "Warhammer.LiveCore.Movement.BattleFocusSession", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLiveCoreBattleFocusRealTest::RunTest(const FString& Parameters)
{
    const FString Id = FPlatformMisc::GetEnvironmentVariable(TEXT("WH_P4FOCUS_DISPOSABLE_SESSION"));
    const FString Prefix = TEXT("session-p4focus-");
    FGuid Suffix;
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() != Prefix.Len() + 32 ||
        !FGuid::ParseExact(Id.Right(32), EGuidFormats::Digits, Suffix) ||
        !Id.Equals(Prefix + Suffix.ToString(EGuidFormats::Digits).ToLower(), ESearchCase::CaseSensitive))
    { AddError(TEXT("Prepare a disposable Battle Focus session on loopback port 19159.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(LiveCoreBattleFocusIntegration::FBattleFocusSessionCheck(this, Id));
    return true;
}
#endif
