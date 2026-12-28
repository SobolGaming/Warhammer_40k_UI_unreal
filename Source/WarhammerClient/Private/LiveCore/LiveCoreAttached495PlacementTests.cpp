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
using LiveCoreAttached495::EStage;
bool Documents(bool bViewerB, EStage Stage, FString& OutMetadata, FString& OutProjection);
bool Documents(bool bViewerB, EStage Stage, FString& OutMetadata, FString& OutProjection, ELiveCoreAttachedEffect First);
TArray<FLiveCoreDeploymentPose> ReviewedPoses(const FLiveCoreDeploymentRequest& Offer);

FString Receipt(const FString& Id, const FString& Before, const FString& After, bool bFinite = false)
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
        *Id, bFinite ? TEXT("submit_finite_decision") : TEXT("submit_parameterized_decision"), *After,
        *Result->GetObjectField(TEXT("visibility"))->GetStringField(TEXT("player_id")), Result->GetIntegerField(TEXT("session_revision")),
        *Result->GetStringField(TEXT("projection_state_hash")), *Result->GetStringField(TEXT("event_cursor")),
        *Source->GetStringField(TEXT("event_cursor")), *Result->GetStringField(TEXT("event_cursor")));
}

static bool HasFormButtons(const FLiveCoreState& State)
{
    const auto& Offer = State.AttachedForms;
    return State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedForm &&
        State.ViewerPlayerId == TEXT("player-b") && State.RequestType == TEXT("select_faction_rule_battle_round_option") &&
        State.RequestId == TEXT("view-request-") + FString::ChrN(64, '0') && State.ProjectionRevision == 88 &&
        !State.AttachedOrder && State.Options.IsEmpty() && !State.OpeningButtonOffer() &&
        Offer && Offer->ProjectionVersion == State.ProjectionVersion && Offer->Choices.Num() == 3 &&
        Offer->Choices[0].Label.Equals(TEXT("Wreathed in Shadows (Aura, Psychic)"), ESearchCase::CaseSensitive) &&
        Offer->Choices[1].Label.Equals(TEXT("Pall of Despair (Aura, Psychic)"), ESearchCase::CaseSensitive) &&
        Offer->Choices[2].Label.Equals(TEXT("Shadow Lord (Aura, Psychic)"), ESearchCase::CaseSensitive);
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
    if (!Documents(false, EStage::Deployment, AMeta, AView) || !Documents(true, EStage::Deployment, BMeta, BView) ||
        !Documents(false, EStage::Order, AResult, ABoard) || !Documents(true, EStage::Order, BResult, BBoard))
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
            !State.AttachedForms && State.Options.IsEmpty() && State.SetupPrompt(true, false).IsSet() &&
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
    if (!Documents(false, EStage::Deployment, Setup, Initial) || !Documents(false, EStage::Order, AMeta, ABoard) ||
        !Documents(true, EStage::Order, BMeta, BBoard))
    { AddError(TEXT("Missing synthetic deployment or sequencing documents.")); return false; }

    enum class ECase { Commander, Shadow, Uncommitted, Bare, WrongKind, WrongViewer, StaleCursor, Oversize, Applied };
    for (const auto Trial : {ECase::Commander, ECase::Shadow, ECase::Uncommitted, ECase::Bare,
        ECase::WrongKind, ECase::WrongViewer, ECase::StaleCursor, ECase::Oversize, ECase::Applied})
    {
        const auto First = Trial == ECase::Commander ? EFirst::Commander : EFirst::Shadow;
        FString AResult, AForm, BResult, BForm;
        if (!Documents(false, EStage::Form, AResult, AForm, First) || !Documents(true, EStage::Form, BResult, BForm, First))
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
                State.bHandoffPending && !State.AttachedOrder && !State.AttachedForms && !State.PublicPoints && State.Models.IsEmpty() &&
                State.RequestId.IsEmpty() && !State.SetupPrompt(true, false))) { return false; }
            Client->HandleExistingReply(200, Meta, TEXT("session-test"));
            return Reply(View) && State.Error.IsEmpty() && !State.bHandoffPending;
        };
        const auto Refresh = [&](const FString& Meta, const FString& View)
        {
            Client->Refresh();
            return !State.AttachedOrder && !State.AttachedForms && State.RequestId.IsEmpty() && Reply(Meta) && Reply(View) && State.Error.IsEmpty();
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
            return Board(0) && State.ViewerPlayerId == TEXT("player-a") && !State.AttachedOrder && !State.AttachedForms &&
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
        const auto Form = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            return Board(First == EFirst::Commander ? 1 : 0) && State.Error.IsEmpty() && !State.bUnknown &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedForm && !State.AttachedOrder &&
                Prompt && FString(Prompt->Detail).Contains(TEXT("Shadow Form")) &&
                (bViewerB ? HasFormButtons(State) && FString(Prompt->Title).Contains(TEXT("Shadow Form")) :
                    State.ViewerPlayerId == TEXT("player-a") && !State.AttachedForms && State.RequestId.IsEmpty() &&
                    State.RequestType.IsEmpty() && FString(Prompt->Title).Contains(TEXT("Waiting for Player B")));
        };
        if (!TestTrue(TEXT("B stops before choosing a form"), Form(true) && State.AcceptedActionCount == 1 && !Client->PendingCommand) ||
            !TestTrue(TEXT("B refreshes the result"), Refresh(BResult, BForm) && Form(true)) ||
            !TestTrue(TEXT("A sees the same points and board without B's receipt"), Handoff(AResult, AForm) && Form(false) &&
                State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome) ||
            !TestTrue(TEXT("A refreshes and B returns to three form buttons"), Refresh(AResult, AForm) && Form(false) &&
                Handoff(BResult, BForm) && Form(true))) { return false; }
        Client->SubmitOption(TEXT("catalog-shadow-form:08a0b31ed26719ce"));
        Client->ReconcileUnknown();
        TestTrue(TEXT("No form command or repeated order"), !Client->SubmitAttachedOrder(Current, First) &&
            !Client->PendingCommand && Posts == (bRecover ? 3 : 2));
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495FormCommandTest,
    "Warhammer.LiveCore.Unit.Attached495.FormCommand",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FLiveCoreAttached495FormCommandTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    using EFirst = ELiveCoreAttachedEffect;
    FString Setup, Initial, AOrderMeta, AOrder, BOrderMeta, BOrder, AMoveMeta, AMove, BMoveMeta, BMove;
    if (!Documents(false, EStage::Deployment, Setup, Initial) ||
        !Documents(false, EStage::Order, AOrderMeta, AOrder) || !Documents(true, EStage::Order, BOrderMeta, BOrder) ||
        !Documents(false, EStage::Movement, AMoveMeta, AMove) || !Documents(true, EStage::Movement, BMoveMeta, BMove))
    { AddError(TEXT("Missing synthetic placement, order or Movement.")); return false; }

    const TCHAR* Ids[] = {TEXT("catalog-shadow-form:08a0b31ed26719ce"), TEXT("catalog-shadow-form:0a79fd4936eced08"),
        TEXT("catalog-shadow-form:201675cb390e5562")};
    const auto RunCase = [&](EFirst First, int32 Choice, const FString& AFormMeta, const FString& AForm,
        const FString& BFormMeta, const FString& BForm)
    {
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
        Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
        const auto& State = Client->GetState();
        int32 Posts = 0;
        Client->BlockedReplyForTests.Emplace();
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
        {
            TestFalse(TEXT("Only player traffic"), bAdmin);
            if (bMutation)
            {
                ++Posts;
                TestTrue(TEXT("Commands only"), Verb == TEXT("POST") && Path == TEXT("/sessions/session-test/commands"));
            }
            else { TestTrue(TEXT("Read only"), Verb == TEXT("GET")); }
        };
        const auto Reply = [&](const FString& Text)
        {
            if (!State.bBusy || !Client->BlockedReplyForTests.GetValue())
            { AddError(TEXT("Missing synthetic request.")); return false; }
            auto Callback = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = 200;
            Callback(200, Text);
            return true;
        };
        const auto NoControls = [&]()
        {
            return !State.AttachedDraught && !State.AttachedDecline && !State.AttachedHold && !State.AttachedUnit && !State.AttachedForms && !State.AttachedOrder && !State.AttachedDeployment && !State.Deployment &&
                !State.OpeningButtonOffer() && State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty();
        };
        const auto Handoff = [&](const FString& Meta, const FString& View)
        {
            if (!Client->BeginPlayerHandoff() || !State.bHandoffPending || !NoControls() ||
                !State.ViewerPlayerId.IsEmpty() || State.PublicPoints || !State.Models.IsEmpty() ||
                State.bLastCommandHasOutcome || !State.LastOutcomeCode.IsEmpty() || State.SetupPrompt(true, false)) { return false; }
            Client->HandleExistingReply(200, Meta, TEXT("session-test"));
            return Reply(View) && State.Error.IsEmpty() && !State.bHandoffPending &&
                State.AcceptedActionCount == 0 && !State.bLastCommandHasOutcome && State.LastOutcomeCode.IsEmpty();
        };
        const auto Refresh = [&](const FString& Meta, const FString& View)
        {
            Client->Refresh();
            return NoControls() && !State.PublicPoints && State.Models.IsEmpty() &&
                Reply(Meta) && Reply(View) && State.Error.IsEmpty();
        };

        Client->HandleExistingReply(200, Setup, TEXT("session-test"));
        if (!Reply(Initial) || !TestTrue(TEXT("A opens the attached placement"), State.Deployment.IsSet())) { return false; }
        const auto Placement = State.Deployment.GetValue();
        const auto Poses = ReviewedPoses(Placement);
        if (!TestTrue(TEXT("Only a committed placement opens the order"),
            Client->SubmitDeployment(Placement, Poses) && Client->PendingCommand && Posts == 1 &&
            Reply(Receipt(Client->PendingCommand->Id, Setup, AOrderMeta)) && Reply(AOrder) &&
            Handoff(BOrderMeta, BOrder) && State.AttachedOrder && !State.AttachedForms)) { return false; }
        const auto Order = State.AttachedOrder;
        if (!TestTrue(TEXT("Only a committed order opens B's form"),
            Client->SubmitAttachedOrder(Order, First) && Client->PendingCommand && Posts == 2 &&
            Reply(Receipt(Client->PendingCommand->Id, BOrderMeta, BFormMeta, true)) && Reply(BForm) &&
            HasFormButtons(State) && State.bLastCommandAccepted)) { return false; }
        const auto Original = State.AttachedForms;
        if (!TestTrue(TEXT("The previous buttons expire even at the same revision"),
            Refresh(BFormMeta, BForm) && HasFormButtons(State) && Original != State.AttachedForms &&
            !Client->SubmitAttachedForm(Original, Choice))) { return false; }
        const auto Refreshed = State.AttachedForms;
        if (!TestTrue(TEXT("A cannot act on B's captured buttons or see the order receipt"),
            Handoff(AFormMeta, AForm) && State.ViewerPlayerId == TEXT("player-a") && NoControls() &&
            !Client->SubmitAttachedForm(Refreshed, Choice)) ||
            !TestTrue(TEXT("A return to B requires a fresh click"), Handoff(BFormMeta, BForm) && HasFormButtons(State) &&
                Refreshed != State.AttachedForms && !Client->SubmitAttachedForm(Refreshed, Choice))) { return false; }

        const auto Current = State.AttachedForms;
        Client->SubmitOption(Ids[Choice]);
        TestFalse(TEXT("No invalid button index"), Client->SubmitAttachedForm(Current, INDEX_NONE) ||
            Client->SubmitAttachedForm(Current, Current->Choices.Num()));
        auto Substitute = MakeShared<FLiveCoreAttachedForms>(*Current);
        Swap(Substitute->Choices[Choice].Id, Substitute->Choices[(Choice + 1) % 3].Id);
        TestFalse(TEXT("Labels cannot be rebound to another form"), Client->SubmitAttachedForm(Substitute, Choice));
        Client->State.AttachedForms = Substitute;
        TestFalse(TEXT("A substituted presentation cannot replace the checkpoint"), Client->SubmitAttachedForm(Substitute, Choice));
        Client->State.AttachedForms = Current;
        const FString Alias = State.RequestId;
        Client->State.RequestId = TEXT("view-request-") + FString::ChrN(64, '9');
        TestFalse(TEXT("A's private alias cannot select B's form"), Client->SubmitAttachedForm(Current, Choice));
        Client->State.RequestId = Alias;
        ++Client->State.ProjectionVersion;
        TestFalse(TEXT("Stale projection version"), Client->SubmitAttachedForm(Current, Choice));
        --Client->State.ProjectionVersion;
        ++Client->State.SessionRevision;
        ++Client->State.ProjectionRevision;
        TestFalse(TEXT("Stale checkpoint despite matching display revisions"), Client->SubmitAttachedForm(Current, Choice));
        --Client->State.SessionRevision;
        --Client->State.ProjectionRevision;

        if (!TestTrue(TEXT("Dispatch once and immediately retire all three buttons"), Posts == 2 &&
            Client->SubmitAttachedForm(Current, Choice) && Posts == 3 && Client->PendingCommand &&
            State.bBusy && NoControls() && State.Models.IsEmpty() && !State.PublicPoints &&
            !Client->SubmitAttachedForm(Current, Choice) && !Client->SubmitAttachedForm(Current, (Choice + 1) % 3))) { return false; }
        const auto& Pending = Client->PendingCommand.GetValue();
        const FString Sent = Pending.Body, Id = Pending.Id;
        TSharedPtr<FJsonObject> Root;
        Warhammer::Migration::E01::FReadError Error;
        if (!TestTrue(TEXT("Capture B's exact command, request, option and visible revision"),
            !Id.IsEmpty() && Pending.ViewerPlayerId == TEXT("player-b") && Pending.ExpectedRevision == 88 &&
            Pending.FirstEffect == EFirst::None && Pending.AttachedFormId.Equals(Ids[Choice], ESearchCase::CaseSensitive) &&
            Warhammer::Migration::E01::ParseObject(Sent, Root, Error) && Root->Values.Num() == 7 &&
            Root->GetStringField(TEXT("command_id")) == Id && Root->GetStringField(TEXT("result_id")) == Id + TEXT("-result") &&
            Root->GetStringField(TEXT("session_id")) == TEXT("session-test") && Root->GetStringField(TEXT("request_id")) == Alias &&
            Root->GetIntegerField(TEXT("expected_session_revision")) == 88)) { return false; }
        const auto Submission = Root->GetObjectField(TEXT("submission"));
        TestTrue(TEXT("The sole payload is the issued finite choice"), Submission->Values.Num() == 2 &&
            Submission->GetStringField(TEXT("submission_kind")) == TEXT("finite_option") &&
            Submission->GetStringField(TEXT("option_id")).Equals(Ids[Choice], ESearchCase::CaseSensitive));

        const FString Success = Receipt(Id, BFormMeta, BMoveMeta, true);
        const bool bRecover = First == EFirst::Shadow && Choice == 2;
        if (bRecover)
        {
            const FString Wrong = Receipt(Id, AFormMeta, BMoveMeta, true);
            if (!Reply(Wrong) || !TestTrue(TEXT("A receipt starting at A's cursor stays unresolved"),
                State.bUnknown && State.bCanReconcile && !State.bLastCommandHasOutcome && NoControls() &&
                !Client->CanBeginPlayerHandoff() && !Client->CanRefresh() && Posts == 3 &&
                !Client->SubmitAttachedForm(Current, Choice))) { return false; }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Only an explicit identical replay as B"), Posts == 4 && Client->PendingCommand &&
                Client->PendingCommand->ViewerPlayerId == TEXT("player-b") && Client->PendingCommand->Id == Id &&
                Client->PendingCommand->Body.Equals(Sent, ESearchCase::CaseSensitive))) { return false; }
        }
        if (!Reply(Success) || !TestTrue(TEXT("Wait for the board after the verified form receipt"),
            State.bLastCommandHasOutcome && State.bLastCommandAccepted && State.bLastCommandCommitted &&
            State.AcceptedActionCount == 1 && State.bBusy && NoControls() && !Client->PendingCommand)) { return false; }
        if (bRecover)
        {
            if (!Reply(BForm) || !TestTrue(TEXT("A stale GET cannot reopen a committed form"), !State.Error.IsEmpty() &&
                State.Models.IsEmpty() && NoControls() && Client->CanRefresh() && !Client->CanBeginPlayerHandoff() &&
                !Client->SubmitAttachedForm(Current, Choice) && Refresh(BMoveMeta, BMove))) { return false; }
        }
        else if (!Reply(BMove)) { return false; }

        const auto Movement = [&](bool bViewerB)
        {
            const auto Prompt = State.SetupPrompt(true, false);
            const bool bUnitOnly = State.AttachedUnit && State.AttachedUnit->UnitId == Placement.UnitId &&
                State.AttachedUnit->ProjectionVersion == State.ProjectionVersion && !State.RequestId.IsEmpty() &&
                State.RequestType == TEXT("select_movement_unit") && State.Options.IsEmpty() && !State.OpeningButtonOffer() &&
                !State.AttachedForms && !State.AttachedOrder && !State.AttachedDeployment && !State.Deployment;
            return State.Error.IsEmpty() && !State.bUnknown && !State.bCanReconcile && (bViewerB ? NoControls() : bUnitOnly) &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::AttachedMovement &&
                State.Phase == TEXT("battle / movement") && Prompt && FString(Prompt->Title).Contains(TEXT("Movement")) &&
                FString(Prompt->Detail).Contains(TEXT("Player A")) && FString(Prompt->Detail).Contains(TEXT("Leader")) &&
                State.ViewerPlayerId == (bViewerB ? TEXT("player-b") : TEXT("player-a")) &&
                State.ProjectionRevision == (bViewerB ? 99 : 114) && State.Models.Num() == 12 && !State.UnplacedModelCount &&
                State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 2 &&
                !State.PublicPoints->VictoryA && !State.PublicPoints->VictoryB;
        };
        if (!TestTrue(TEXT("B refreshes the read-only Movement stop"), Movement(true) && Refresh(BMoveMeta, BMove) && Movement(true)) ||
            !TestTrue(TEXT("A gets the same board without B's form receipt"), Handoff(AMoveMeta, AMove) && Movement(false) &&
                Refresh(AMoveMeta, AMove) && Movement(false))) { return false; }
        Client->SubmitOption(Placement.UnitId);
        Client->ReconcileUnknown();
        TestTrue(TEXT("No Movement command, replay, repeated order or form"), Handoff(BMoveMeta, BMove) && Movement(true) &&
            !Client->SubmitAttachedOrder(Order, First) && !Client->SubmitAttachedForm(Current, Choice) &&
            !Client->PendingCommand && Posts == (bRecover ? 4 : 3));
        Client->Shutdown();
        return true;
    };
    for (const auto First : {EFirst::Commander, EFirst::Shadow})
    {
        FString AFormMeta, AForm, BFormMeta, BForm;
        if (!Documents(false, EStage::Form, AFormMeta, AForm, First) || !Documents(true, EStage::Form, BFormMeta, BForm, First))
        { AddError(TEXT("Missing synthetic Shadow Form choice.")); return false; }
        for (int32 Choice = 0; Choice < 3; ++Choice)
        {
            if (!RunCase(First, Choice, AFormMeta, AForm, BFormMeta, BForm)) { return false; }
        }
    }
    return true;
}

#endif
