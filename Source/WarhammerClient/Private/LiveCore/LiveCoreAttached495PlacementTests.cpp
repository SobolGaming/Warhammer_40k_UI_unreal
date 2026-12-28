#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "LiveCore/LiveCoreAttached495.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace LiveCoreAttached495Test
{
bool Documents(bool bViewerB, bool bPlaced, FString& OutMetadata, FString& OutProjection);
bool Documents(bool bViewerB, bool bPlaced, FString& OutMetadata, FString& OutProjection, ELiveCoreAttachedEffect First);
TArray<FLiveCoreDeploymentPose> ReviewedPoses(const FLiveCoreDeploymentRequest& Offer);

static FString Receipt(const FString& Id, const FString& Before, const FString& After, bool bOrder = false)
{
    using namespace Warhammer::Migration;
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Source, Result;
    if (!E01::ParseObject(Before, Source, Error) || !E01::ParseObject(After, Result, Error)) { return {}; }
    return FString::Printf(TEXT(R"({"schema_version":"session-command-outcome-v47-contract",
        "command_id":"%s","outcome_code":"command_committed","operation":"%s",
        "committed":true,"accepted":true,"session":%s,
        "checkpoint":{"visibility_role":"player","viewer_player_id":"%s","session_revision":%d,
        "projection_state_hash":"%s","event_cursor":"%s"},"event_range":{"from_cursor":"%s","to_cursor":"%s"}})"),
        *Id, bOrder ? TEXT("submit_finite_decision") : TEXT("submit_parameterized_decision"), *After,
        bOrder ? TEXT("player-b") : TEXT("player-a"), Result->GetIntegerField(TEXT("session_revision")),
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

    // A bare 422 does not prove that Core rejected this particular command.
    // One explicit replay may initiate one read. Only the original view can reopen editing.
    const FString Rejection = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
        "error":{"code":"proposal_invalid","message":"Submitted proposal was invalid."}})");
    for (bool bSameProjection : {false, true})
    {
        auto Trial = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Trial->State.Endpoint = TEXT("http://127.0.0.1:19159");
        Trial->BlockedReplyForTests.Emplace();
        int32 Writes = 0, Reads = 0;
        Trial->RequestAttemptForTests = [&](const FString& Verb, const FString&, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("No admin during recovery"), bAdmin);
            TestTrue(TEXT("Only player reads and commands"), Verb == (bMutation ? TEXT("POST") : TEXT("GET")));
            if (bMutation) { ++Writes; }
            else { ++Reads; }
        };
        const auto Respond = [&](int32 Status, const FString& Text)
        {
            if (!Trial->State.bBusy || !Trial->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing recovery request.")); return false; }
            auto Callback = MoveTemp(Trial->BlockedReplyForTests.GetValue());
            Trial->State.bBusy = false;
            Trial->State.LastHttpStatus = Status;
            Callback(Status, Text);
            return true;
        };
        Trial->HandleExistingReply(200, AMeta, TEXT("session-test"));
        const auto& View = Trial->GetState();
        if (!Respond(200, AView) || !TestTrue(TEXT("Initial offer for recovery"), View.Deployment.IsSet())) { return false; }
        const auto Offer = View.Deployment.GetValue();
        const auto Inputs = ReviewedPoses(Offer);
        if (!TestTrue(TEXT("Submit once"), Trial->SubmitDeployment(Offer, Inputs) && Trial->PendingCommand)) { return false; }
        const FString Bytes = Trial->PendingCommand->Body;
        if (!Respond(422, Rejection) || !TestTrue(TEXT("No automatic retry or handoff"), View.bUnknown &&
            View.bCanReconcile && !View.Deployment && !Trial->CanBeginPlayerHandoff() && !Trial->CanRefresh() &&
            Reads == 1 && Writes == 1)) { return false; }
        Trial->ReconcileUnknown();
        if (!TestTrue(TEXT("One explicit identical replay"), Writes == 2 && Trial->PendingCommand &&
            Trial->PendingCommand->Body.Equals(Bytes, ESearchCase::CaseSensitive)) || !Respond(422, Rejection) ||
            !TestTrue(TEXT("Wait for one authenticated read"), Reads == 2 && Writes == 2 && View.bBusy &&
            View.bUnknown && !View.bCanReconcile && !View.Deployment)) { return false; }
        if (!Respond(200, bSameProjection ? AView : ABoard)) { return false; }
        Trial->ReconcileUnknown();
        TestTrue(TEXT("No third write and no accepted receipt"), Reads == 2 && Writes == 2 && !View.bCanReconcile &&
            !View.bLastCommandHasOutcome && View.AcceptedActionCount == 0 && !Trial->SubmitDeployment(Offer, Inputs));
        if (bSameProjection)
        {
            TestTrue(TEXT("Editing requires a new review of the same offer"), !View.bUnknown && View.Deployment &&
                View.Deployment->Matches(Offer) && View.Deployment->AttachedDelivery != Offer.AttachedDelivery);
        }
        else
        {
            TestTrue(TEXT("A changed projection stays unresolved"), View.bUnknown && !View.Deployment &&
                View.Models.IsEmpty() && !Trial->CanRefresh() && !Trial->CanBeginPlayerHandoff());
        }
        Trial->Shutdown();
    }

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
    const FString Success = Receipt(Id, AMeta, AResult);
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
            State.Options.IsEmpty() && State.SetupPrompt(true, false).IsSet() &&
            (State.ViewerPlayerId == TEXT("player-a") ? !State.AttachedOrder && State.RequestId.IsEmpty() :
                State.AttachedOrder && State.RequestType == TEXT("resolve_sequencing_order") && !State.RequestId.IsEmpty());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495OrderTest,
    "Warhammer.LiveCore.Unit.Attached495.Order",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FLiveCoreAttached495OrderTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    using EFirst = ELiveCoreAttachedEffect;
    FString Setup, Initial, AMeta, ABoard, BMeta, BBoard;
    if (!Documents(false, false, Setup, Initial) || !Documents(false, true, AMeta, ABoard) ||
        !Documents(true, true, BMeta, BBoard))
    { AddError(TEXT("Missing synthetic deployment or sequencing documents.")); return false; }

    enum class ECase { Commander, Shadow, Uncommitted, Bare, WrongKind, WrongViewer, StaleCursor, Oversize, Applied };
    for (const auto Trial : {ECase::Commander, ECase::Shadow, ECase::Uncommitted, ECase::Bare,
        ECase::WrongKind, ECase::WrongViewer, ECase::StaleCursor, ECase::Oversize, ECase::Applied})
    {
        const auto First = Trial == ECase::Commander ? EFirst::Commander : EFirst::Shadow;
        FString AResult, AForm, BResult, BForm;
        if (!Documents(false, true, AResult, AForm, First) || !Documents(true, true, BResult, BForm, First))
        { AddError(TEXT("Missing synthetic form documents.")); return false; }
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [this, &Posts](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("Player traffic only"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("One game command route"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Text, int32 Status = 200)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing request to answer.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = Status;
            Callback(Status, Text);
            return true;
        };
        const auto Handoff = [&](const FString& Meta, const FString& View)
        {
            if (!TestTrue(TEXT("Handoff conceals the entire previous delivery"), Client->BeginPlayerHandoff() &&
                State.bHandoffPending && !State.AttachedOrder && !State.PublicPoints && State.Models.IsEmpty() &&
                State.RequestId.IsEmpty() && !State.SetupPrompt(true, false))) { return false; }
            Client->HandleExistingReply(200, Meta, TEXT("session-test"));
            return Reply(View) && State.Error.IsEmpty() && !State.bHandoffPending;
        };
        const auto Refresh = [&](const FString& Meta, const FString& View)
        {
            Client->Refresh();
            return !State.AttachedOrder && State.RequestId.IsEmpty() && Reply(Meta) && Reply(View) && State.Error.IsEmpty();
        };
        const auto Board = [&](int32 CommandB)
        {
            return State.Models.Num() == 12 && State.UnplacedModelCount == 0 && !State.Deployment && !State.AttachedDeployment &&
                State.Options.IsEmpty() && State.PublicPoints && State.PublicPoints->CommandA == 0 &&
                State.PublicPoints->CommandB == CommandB && State.PublicPoints->ViewerPlayerId == State.ViewerPlayerId &&
                State.PublicPoints->Revision == State.ProjectionRevision && State.PublicPoints->ProjectionVersion == State.ProjectionVersion;
        };
        const auto Waiting = [&]()
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return Board(0) && State.ViewerPlayerId == TEXT("player-a") && !State.AttachedOrder &&
                State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && Prompt && FString(Prompt->Detail).Contains(TEXT("Player B"));
        };

        Client->HandleExistingReply(200, Setup, TEXT("session-test"));
        if (!Reply(Initial) || !TestTrue(TEXT("Open as A"), State.Deployment.IsSet())) { return false; }
        const auto Placement = State.Deployment.GetValue();
        if (!TestTrue(TEXT("A places all eleven"), Client->SubmitDeployment(Placement, ReviewedPoses(Placement)) &&
                Client->PendingCommand && Posts == 1) ||
            !Reply(Receipt(Client->PendingCommand->Id, Setup, AMeta)) || !Reply(ABoard) ||
            !TestTrue(TEXT("A sees a wait for B"), Waiting()) ||
            !TestTrue(TEXT("B alone sees the order"), Handoff(BMeta, BBoard) && Board(0) && State.AttachedOrder &&
                State.ViewerPlayerId == TEXT("player-b") && !State.bLastCommandHasOutcome)) { return false; }
        const auto Original = State.AttachedOrder;
        Client->SubmitOption(Original->CommanderId);
        TestEqual(TEXT("Generic option controls cannot choose an effect"), Posts, 1);
        if (!TestTrue(TEXT("Refreshing replaces the order delivery"), Refresh(BMeta, BBoard) && State.AttachedOrder &&
            State.AttachedOrder != Original && !Client->SubmitAttachedOrder(Original, First))) { return false; }
        const auto Refreshed = State.AttachedOrder;
        if (!TestTrue(TEXT("A cannot use B's offer"), Handoff(AMeta, ABoard) && Waiting() &&
                !Client->SubmitAttachedOrder(Refreshed, First)) ||
            !TestTrue(TEXT("B must use the new offer after handoff"), Handoff(BMeta, BBoard) && State.AttachedOrder &&
                !Client->SubmitAttachedOrder(Refreshed, First))) { return false; }

        const auto Current = State.AttachedOrder;
        auto Substitute = MakeShared<FLiveCoreAttachedOrder>(*Current);
        Swap(Substitute->CommanderId, Substitute->ShadowId);
        TestFalse(TEXT("No substituted choices"), Client->SubmitAttachedOrder(Substitute, First));
        Client->State.AttachedOrder = Substitute;
        TestFalse(TEXT("Replacing presentation cannot replace B's checkpoint"), Client->SubmitAttachedOrder(Substitute, First));
        Client->State.AttachedOrder = Current;
        TestFalse(TEXT("No default effect"), Client->SubmitAttachedOrder(Current, EFirst::None));
        const FString Alias = State.RequestId;
        Client->State.RequestId = TEXT("view-request-") + FString::ChrN(64, '7');
        TestFalse(TEXT("A's request alias is unusable by B"), Client->SubmitAttachedOrder(Current, First));
        Client->State.RequestId = Alias;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Stale delivery version"), Client->SubmitAttachedOrder(Current, First));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Matching display revisions cannot replace B's checkpoint"), Client->SubmitAttachedOrder(Current, First));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;
        if (!TestTrue(TEXT("One explicit order submission"), Posts == 1 && Client->SubmitAttachedOrder(Current, First) &&
            Client->PendingCommand && Posts == 2 && !State.AttachedOrder && State.Models.IsEmpty())) { return false; }
        TestFalse(TEXT("No double click"), Client->SubmitAttachedOrder(Current, First));
        const auto& Pending = Client->PendingCommand.GetValue();
        const FString Sent = Pending.Body, Id = Pending.Id;
        const auto& Issued = First == EFirst::Commander ? Current->CommanderId : Current->ShadowId;
        TSharedPtr<FJsonObject> Root;
        Warhammer::Migration::E01::FReadError Error;
        if (!TestTrue(TEXT("B's finite command uses the exact actor delivery"),
            Pending.ViewerPlayerId == TEXT("player-b") && Pending.FirstEffect == First && !Id.IsEmpty() &&
            Warhammer::Migration::E01::ParseObject(Sent, Root, Error) && Root->Values.Num() == 7 &&
            Root->GetStringField(TEXT("command_id")) == Id && Root->GetStringField(TEXT("session_id")) == TEXT("session-test") &&
            Root->GetStringField(TEXT("result_id")) == Id + TEXT("-result") && Root->GetIntegerField(TEXT("expected_session_revision")) == 81 &&
            Root->GetStringField(TEXT("request_id")) == TEXT("view-request-") + FString::ChrN(64, '8'))) { return false; }
        const auto Submission = Root->GetObjectField(TEXT("submission"));
        TestTrue(TEXT("Only the issued option, without a form or local CP change"), Submission->Values.Num() == 2 &&
            Submission->GetStringField(TEXT("submission_kind")) == TEXT("finite_option") &&
            Submission->GetStringField(TEXT("option_id")).Equals(Issued, ESearchCase::CaseSensitive));
        const FString Success = Receipt(Id, BMeta, BResult, true);
        if (Trial != ECase::Commander && Trial != ECase::Shadow)
        {
            const bool bUnsupported = Trial == ECase::Bare || Trial == ECase::Applied;
            const FString Code = bUnsupported ? TEXT("rule_path_unsupported") : TEXT("proposal_invalid");
            TSharedPtr<FJsonObject> Recorded;
            if (!Warhammer::Migration::E01::ParseObject(BResult, Recorded, Error)) { return false; }
            const auto Status = Recorded->GetObjectField(TEXT("lifecycle_status"));
            Status->SetStringField(TEXT("status_kind"), bUnsupported ? TEXT("unsupported") : TEXT("invalid"));
            Status->SetStringField(TEXT("message"), TEXT("Order refused."));
            for (const TCHAR* Field : {TEXT("actor_id"), TEXT("pending_request_id"), TEXT("decision_type")})
            { Status->SetField(Field, MakeShared<FJsonValueNull>()); }
            auto Payload = MakeShared<FJsonObject>();
            Payload->SetStringField(TEXT("violation_code"), TEXT("order_refused"));
            Status->SetObjectField(TEXT("payload"), Payload);
            FString RecordedMeta;
            if (!FJsonSerializer::Serialize(Recorded.ToSharedRef(), TJsonWriterFactory<>::Create(&RecordedMeta))) { return false; }
            const FString Refusal = Receipt(Id, BMeta, RecordedMeta, true).Replace(TEXT("command_committed"), *Code)
                .Replace(TEXT(R"("accepted":true)"), TEXT(R"("accepted":false)"));
            FString Unbound;
            switch (Trial)
            {
            case ECase::Uncommitted:
                Unbound = Receipt(Id, BMeta, BMeta, true).Replace(TEXT("command_committed"), *Code)
                    .Replace(TEXT(R"("committed":true,"accepted":true)"), TEXT(R"("committed":false,"accepted":false)"));
                break;
            case ECase::Bare:
                Unbound = TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                    "error":{"code":"rule_path_unsupported","message":"Order refused."}})");
                break;
            case ECase::WrongKind:
                Unbound = Refusal.Replace(TEXT("proposal_invalid"), TEXT("rule_path_unsupported"));
                break;
            case ECase::WrongViewer:
                Unbound = Refusal.Replace(TEXT("player-b"), TEXT("player-a"));
                break;
            case ECase::Applied:
            {
                // A transition limit can stop advancement after applying the choice.
                Payload->SetStringField(TEXT("unsupported_reason"), TEXT("transition_budget_exhausted"));
                FString AppliedMeta;
                if (!FJsonSerializer::Serialize(Recorded.ToSharedRef(), TJsonWriterFactory<>::Create(&AppliedMeta))) { return false; }
                Unbound = Receipt(Id, BMeta, AppliedMeta, true).Replace(TEXT("command_committed"), *Code)
                    .Replace(TEXT(R"("accepted":true)"), TEXT(R"("accepted":false)"));
                break;
            }
            case ECase::Oversize:
                Unbound = Refusal.Replace(TEXT("Order refused."), *FString::ChrN(4097, 'x'));
                break;
            case ECase::StaleCursor:
                Unbound = Refusal.Replace(*FString::ChrN(64, '5'), *FString::ChrN(64, 'f'));
                break;
            default: return false;
            }
            const auto Retained = [&]()
            {
                return Client->PendingCommand && Client->PendingCommand->Id == Id &&
                    Client->PendingCommand->ViewerPlayerId == TEXT("player-b") &&
                    Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive);
            };
            if (!Reply(Unbound, 422) ||
                !TestTrue(TEXT("Unbound or contradictory 422 keeps B's exact order recoverable"),
                    State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && Retained() &&
                    !State.Error.Contains(TEXT("order_refused")) &&
                    (Trial == ECase::Bare || !State.Error.Contains(TEXT("Order refused."))) &&
                    !State.bBusy && !State.AttachedOrder && State.Models.IsEmpty() && !State.PublicPoints &&
                    !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Posts == 2 &&
                    !Client->SubmitAttachedOrder(Current, First))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Only explicit replay of B's unchanged order"), Posts == 3 && Retained()) ||
                !Reply(Refusal, 422) ||
                !TestTrue(TEXT("Journaled refusal ends the attempt without opening a new decision"),
                    !State.bUnknown && !State.bCanReconcile && !State.bBusy && State.bLastCommandHasOutcome &&
                    State.bLastCommandCommitted && !State.bLastCommandAccepted && State.LastOutcomeCode == Code &&
                    State.LastHttpStatus == 422 && State.Error.Contains(TEXT("HTTP 422")) && State.Error.Contains(Code) &&
                    State.Error.Contains(TEXT("Order refused.")) && State.Error.Contains(TEXT("order_refused")) &&
                    !State.Error.Contains(TEXT("not supplied")) &&
                    State.AcceptedActionCount == 0 && !State.AttachedOrder && State.Models.IsEmpty() && !State.PublicPoints))
            { return false; }
            Client->ReconcileUnknown();
            TestTrue(TEXT("A known refusal cannot be retried"), !Client->SubmitAttachedOrder(Current, First) && Posts == 3);
            Client->Shutdown();
            continue;
        }
        const bool bRecover = First == EFirst::Shadow;
        if (bRecover)
        {
            if (!Reply(Success.Replace(*Id, TEXT("another-command"), ESearchCase::CaseSensitive)) ||
                !TestTrue(TEXT("A substituted command receipt stays unresolved"), State.bUnknown && State.bCanReconcile &&
                    !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Posts == 2 &&
                    !Client->SubmitAttachedOrder(Current, EFirst::Commander))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Only explicit replay of the same command as B"), Posts == 3 && Client->PendingCommand &&
                Client->PendingCommand->ViewerPlayerId == TEXT("player-b") && Client->PendingCommand->Id == Id &&
                Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!Reply(Success)) { return false; }
        if (bRecover)
        {
            if (!Reply(BBoard) || !TestTrue(TEXT("A stale GET cannot reopen the accepted order"), !State.Error.IsEmpty() &&
                !State.AttachedOrder && State.Models.IsEmpty() && State.AcceptedActionCount == 1 && Client->CanRefresh() &&
                !Client->CanBeginPlayerHandoff() && !Client->SubmitAttachedOrder(Current, First)) ||
                !TestTrue(TEXT("Repair by reading B's form checkpoint"), Refresh(BResult, BForm))) { return false; }
        }
        else if (!Reply(BForm)) { return false; }
        const auto Form = [&]()
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return Board(First == EFirst::Commander ? 1 : 0) && State.Error.IsEmpty() && !State.bUnknown &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedForm && !State.AttachedOrder &&
                State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && Prompt && FString(Prompt->Title).Contains(TEXT("Shadow Form"));
        };
        if (!TestTrue(TEXT("B stops before choosing a form"), Form() && State.AcceptedActionCount == 1 && !Client->PendingCommand) ||
            !TestTrue(TEXT("B refreshes the result"), Refresh(BResult, BForm) && Form()) ||
            !TestTrue(TEXT("A sees the same points and board without B's receipt"), Handoff(AResult, AForm) && Form() &&
                State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome) ||
            !TestTrue(TEXT("A refreshes and B returns to a read-only form"), Refresh(AResult, AForm) && Form() &&
                Handoff(BResult, BForm) && Form())) { return false; }
        Client->SubmitOption(TEXT("catalog-shadow-form:08a0b31ed26719ce"));
        Client->ReconcileUnknown();
        TestTrue(TEXT("No form command or repeated order"), !Client->SubmitAttachedOrder(Current, First) &&
            !Client->PendingCommand && Posts == (bRecover ? 3 : 2));
        Client->Shutdown();
    }
    return true;
}

#endif
