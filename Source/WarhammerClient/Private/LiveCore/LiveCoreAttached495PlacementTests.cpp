#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "LiveCore/LiveCoreAttached495.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreAttached495Test
{
bool Documents(bool bViewerB, bool bPlaced, FString& OutMetadata, FString& OutProjection);
TArray<FLiveCoreDeploymentPose> ReviewedPoses(const FLiveCoreDeploymentRequest& Offer);

static FString PlacementReceipt(const FString& Id, const FString& Before, const FString& After)
{
    using namespace Warhammer::Migration;
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Source, Result;
    if (!E01::ParseObject(Before, Source, Error) || !E01::ParseObject(After, Result, Error)) { return {}; }
    return FString::Printf(TEXT(R"({"schema_version":"session-command-outcome-v47-contract",
        "command_id":"%s","outcome_code":"command_committed","operation":"submit_parameterized_decision",
        "committed":true,"accepted":true,"session":%s,
        "checkpoint":{"visibility_role":"player","viewer_player_id":"player-a","session_revision":%d,
        "projection_state_hash":"%s","event_cursor":"%s"},"event_range":{"from_cursor":"%s","to_cursor":"%s"}})"),
        *Id, *After, Result->GetIntegerField(TEXT("session_revision")),
        *Result->GetStringField(TEXT("projection_state_hash")), *Result->GetStringField(TEXT("event_cursor")),
        *Source->GetStringField(TEXT("event_cursor")), *Result->GetStringField(TEXT("event_cursor")));
}

static bool MatchesPlacement(const FString& Body, const FLiveCoreDeploymentRequest& Issue,
    const TArray<FLiveCoreDeploymentPose>& Poses)
{
    using namespace Warhammer::Migration;
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Body, Root, Error) || Poses.Num() != 11 || Issue.Members.Num() != Poses.Num()) { return false; }
    const auto Payload = Root->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("context"));
    const auto& Rows = Payload->GetArrayField(TEXT("model_placements"));
    if (Root->GetIntegerField(TEXT("expected_session_revision")) != Issue.Revision ||
        Root->GetStringField(TEXT("request_id")) != Issue.RequestId ||
        Payload->GetStringField(TEXT("proposal_request_id")) != Issue.RequestId ||
        Payload->GetStringField(TEXT("unit_instance_id")) != Issue.UnitId ||
        !Context->GetBoolField(TEXT("is_attached_rules_unit")) ||
        Context->GetStringField(TEXT("source_rule_id")) != TEXT("core_rules_deploy_armies") ||
        Rows.Num() != 11) { return false; }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const auto Row = Rows[Index]->AsObject();
        const auto Pose = Row->GetObjectField(TEXT("pose"));
        const auto Position = Pose->GetObjectField(TEXT("position"));
        const auto& Expected = Poses[Index];
        if (Row->GetStringField(TEXT("model_instance_id")) != Expected.ModelId ||
            Row->GetStringField(TEXT("army_id")) != Issue.ArmyId ||
            Row->GetStringField(TEXT("player_id")) != TEXT("player-a") ||
            Row->GetStringField(TEXT("unit_instance_id")) != Issue.Members[Index].PhysicalUnitId ||
            Row->GetStringField(TEXT("unit_instance_id")) == Issue.UnitId ||
            Position->GetNumberField(TEXT("x")) != Expected.PositionInches.X ||
            Position->GetNumberField(TEXT("y")) != Expected.PositionInches.Y ||
            Position->GetNumberField(TEXT("z")) != 0 ||
            Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) != Expected.FacingDegrees) { return false; }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495PlacementTest,
    "Warhammer.LiveCore.Unit.Attached495.ReviewAndReceipt",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FLiveCoreAttached495PlacementTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FString AMeta, AView, BMeta, BView, AResult, ABoard, BResult, BBoard;
    if (!Documents(false, false, AMeta, AView) || !Documents(true, false, BMeta, BView) ||
        !Documents(false, true, AResult, ABoard) || !Documents(true, true, BResult, BBoard))
    { AddError(TEXT("Could not construct attached player checkpoints.")); return false; }

    auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
    const auto& State = Client->GetState();
    int32 Posts = 0;
    Client->BlockedReplyForTests.Emplace();
    Client->RequestAttemptForTests = [this, &Posts](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
    {
        TestFalse(TEXT("Player requests only"), bAdmin);
        if (bMutation)
        {
            ++Posts;
            TestTrue(TEXT("Only the placement command"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
        }
        else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
    };
    const auto Reply = [&](const FString& Text)
    {
        if (!State.bBusy || !Client->BlockedReplyForTests.GetValue()) { AddError(TEXT("No request to answer.")); return false; }
        auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
        Client->State.bBusy = false;
        Client->State.LastHttpStatus = 200;
        Callback(200, Text);
        return true;
    };
    const auto Visit = [&](const FString& Meta, const FString& View)
    {
        Client->HandleExistingReply(200, Meta, TEXT("session-test"));
        return Reply(View) && State.Error.IsEmpty() && !State.bHandoffPending;
    };

    Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
    if (!Visit(AMeta, AView) || !State.Deployment) { AddError(TEXT("Missing initial placement.")); return false; }
    const auto Old = State.Deployment.GetValue();
    const auto Poses = ReviewedPoses(Old);
    if (!TestTrue(TEXT("Both physical components"), Old.IsAttachedDeployment() && Poses.Num() == 11)) { return false; }
    if (!Client->BeginPlayerHandoff() || !Visit(BMeta, BView)) { AddError(TEXT("Initial B visit failed.")); return false; }
    TestFalse(TEXT("B cannot place A's unit"), State.Deployment.IsSet() || Client->SubmitDeployment(Old, Poses));
    if (!Client->BeginPlayerHandoff() || !Visit(AMeta, AView) || !State.Deployment)
    { AddError(TEXT("A could not return to the offer.")); return false; }
    const auto Current = State.Deployment.GetValue();
    TestFalse(TEXT("A stale review cannot be used after handoff"), Client->SubmitDeployment(Old, Poses));
    auto Swapped = Current;
    Swapped.Members.Last().PhysicalUnitId = Swapped.Members[0].PhysicalUnitId;
    TestFalse(TEXT("No substituted physical unit"), Client->SubmitDeployment(Swapped, Poses));
    auto Invalid = Poses;
    Invalid.Pop();
    TestTrue(TEXT("No partial command"), LiveCoreProtocol::MakeDeploymentCommand(Current, TEXT("test"), Invalid).IsEmpty());
    Invalid = Poses;
    Invalid[0].FacingDegrees = 360.0;
    TestTrue(TEXT("No invalid facing"), LiveCoreProtocol::MakeDeploymentCommand(Current, TEXT("test"), Invalid).IsEmpty());
    TestEqual(TEXT("No premature command"), Posts, 0);
    if (!Client->SubmitDeployment(Current, Poses) || !Client->PendingCommand)
    { AddError(TEXT("Reviewed placement was unavailable.")); return false; }
    const FString Sent = Client->PendingCommand->Body;
    const FString Id = Client->PendingCommand->Id;
    TestTrue(TEXT("Ordered poses and physical joins"), MatchesPlacement(Sent, Current, Poses));
    TestFalse(TEXT("No double confirm"), Client->SubmitDeployment(Current, Poses));
    TestTrue(TEXT("One submission hides all previews"), Posts == 1 && State.Models.IsEmpty() && !State.Deployment);
    const FString Success = PlacementReceipt(Id, AMeta, AResult);
    if (Success.IsEmpty() || !Reply(Success.Replace(*FString::ChrN(64, 'c'), *FString::ChrN(64, 'd'), ESearchCase::CaseSensitive)))
    { return false; }
    TestTrue(TEXT("Wrong starting cursor remains unresolved"), State.bUnknown && State.bCanReconcile &&
        !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Posts == 1);
    Client->ReconcileUnknown();
    if (!TestTrue(TEXT("Explicit reconciliation retains bytes and ID"), Posts == 2 && Client->PendingCommand &&
        Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive) && Client->PendingCommand->Id == Id)) { return false; }
    if (!Reply(Success) || !Reply(AView)) { return false; }
    TestTrue(TEXT("A stale GET cannot reopen an accepted deployment"), State.AcceptedActionCount == 1 &&
        !State.Error.IsEmpty() && !State.Deployment && State.Models.IsEmpty() && Client->CanRefresh() &&
        !Client->CanBeginPlayerHandoff() && !Client->SubmitDeployment(Current, Poses));
    Client->Refresh();
    if (!Reply(AResult) || !Reply(ABoard)) { return false; }
    const auto Placed = [&]()
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedPlaced && State.Error.IsEmpty() &&
            State.Models.Num() == 12 && !State.UnplacedModelCount && !State.Deployment && !State.AttachedDeployment &&
            State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.SetupPrompt(true, false).IsSet();
    };
    if (!TestTrue(TEXT("Refreshed A board is read-only"), Placed()) || !Client->BeginPlayerHandoff()) { return false; }
    Client->HandleExistingReply(200, BMeta, TEXT("session-test"));
    TestTrue(TEXT("B must advance from B's own previous view"), State.bHandoffPending && !State.bBusy &&
        !State.Error.IsEmpty() && State.Models.IsEmpty());
    TestTrue(TEXT("B sees the confirmed board without A's receipt"),
        Visit(BResult, BBoard) && Placed() && !State.bLastCommandHasOutcome && State.AcceptedActionCount == 0);
    TestTrue(TEXT("Returning to A keeps sequencing unanswered"),
        Client->BeginPlayerHandoff() && Visit(AResult, ABoard) && Placed() && Posts == 2);
    Client->Shutdown();
    return true;
}

#endif
