#include "LiveCore/LiveCoreSession.h"
#include "LiveCore/LiveCoreHttpTimeouts.h"
#include "LiveCore/LiveCoreStratagemReview.h"
#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreDeploymentDraft.h"
#include "LiveCore/LiveCoreDeploymentAim.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreTestJson.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
namespace E01 = Warhammer::Migration::E01;
constexpr EAutomationTestFlags LiveSessionTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
FString FixturePath(const TCHAR* Relative)
{
    return FPaths::Combine(FPaths::ProjectDir(), TEXT("tests/migration/fixtures/5f509724da25a2f6ded0c2739a8e7c84bdf59c91"), Relative);
}
bool LoadHistorical(FAutomationTestBase& Test, const TCHAR* Relative, FString& Out)
{
    if (!FFileHelper::LoadFileToString(Out, *FixturePath(Relative)))
    { Test.AddError(TEXT("Required committed Core fixture could not be read.")); return false; }
    return true;
}
FString Serialize(const TSharedRef<FJsonObject>& Object)
{
    FString Out; const auto Writer = TJsonWriterFactory<>::Create(&Out); FJsonSerializer::Serialize(Object, Writer); return Out;
}
bool Load(FAutomationTestBase& Test, const TCHAR* Relative, FString& Out)
{
    if (!LoadHistorical(Test, Relative, Out)) { return false; }
    // Preserve historical bytes on disk. Only derived parser controls opt into
    // the 49.3 schemas; these are not observations from the selected runtime.
    if (FString(Relative).StartsWith(TEXT("wire/")))
    {
        E01::FReadError Error; TSharedPtr<FJsonObject> Root;
        if (!E01::ParseObject(Out, Root, Error)) { Test.AddError(TEXT("Historical control is invalid.")); return false; }
        const TSharedPtr<FJsonObject>* Projection = nullptr;
        if (Root->TryGetObjectField(TEXT("projection"), Projection))
        {
            Root->SetStringField(TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities"));
            (*Projection)->SetStringField(TEXT("projection_schema"), TEXT("game-view-v14-viewer-identities"));
            const TSharedPtr<FJsonObject>* Pending = nullptr;
            if ((*Projection)->TryGetObjectField(TEXT("pending_decision"), Pending))
            { (*Pending)->SetStringField(TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities")); }
            Out = Serialize(Root.ToSharedRef());
            Test.AddInfo(TEXT("Synthetic 49.3 projection parser control derived from historical wire; not a 49.3 runtime result."));
        }
    }
    return true;
}
bool LoadSelected(FAutomationTestBase& Test, const TCHAR* Relative, FString& Out)
{
    const FString Path = FPaths::Combine(FPaths::ProjectDir(),
        TEXT("tests/migration/fixtures/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1"), Relative);
    if (!FFileHelper::LoadFileToString(Out, *Path))
    { Test.AddError(TEXT("Required selected Core example could not be read.")); return false; }
    return true;
}
// The published example deliberately uses a fixed sample ID. Only synthetic
// positive controls derive 49.4 metadata from this historical example.
bool LoadRuntimeMetadataControl(FAutomationTestBase& Test, FString& Out)
{
    FString Example;
    if (!LoadSelected(Test, TEXT("contracts/examples/sessions/session-metadata-created.json"), Example)) { return false; }
    Example.ReplaceInline(TEXT("49.3.0"), TEXT("49.4.0"), ESearchCase::CaseSensitive);
    LiveCoreProtocol::FMetadata Metadata;
    FString Error;
    if (!Test.TestFalse(TEXT("Illustrative example build cannot authenticate a live session"),
        LiveCoreProtocol::ReadCreatedSession(Example, Metadata, Error))) { return false; }
    Out = Example.Replace(TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:730bd603be5fa6d67b3b9460ce47902c57da9639759263b892c67810e4b21051"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"), ESearchCase::CaseSensitive);
    return Test.TestTrue(TEXT("Only the known example build was substituted"), !Out.Equals(Example, ESearchCase::CaseSensitive));
}
bool LoadReceiptControl(FAutomationTestBase& Test, const TCHAR* Relative, FString& Out)
{
    // Historical wire bytes remain unchanged on disk. These are derived parser
    // controls only: replacing metadata identity does not create 49.4 wire proof.
    FString Historical;
    if (!LoadHistorical(Test, Relative, Historical)) { return false; }
    E01::FReadError Error; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Historical, Root, Error)) { Test.AddError(TEXT("Historical receipt control is invalid.")); return false; }
    const auto Metadata = Root->GetObjectField(TEXT("session"));
    Root->SetStringField(TEXT("schema_version"), TEXT("session-command-outcome-v47-contract"));
    Metadata->SetStringField(TEXT("schema_version"), TEXT("session-metadata-v47-contract"));
    Metadata->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Metadata->SetStringField(TEXT("engine_build_id"), TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    Metadata->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
    Out = Serialize(Root.ToSharedRef());
    Test.AddInfo(TEXT("Synthetic parser control derived from historical44.3.33 wire fields; this is not a 49.4 runtime observation."));
    return true;
}

// Synthetic end-of-Movement reaction on the committed player B projection.
bool LoadOverwatchControl(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    FString Text;
    if (!Load(Test, TEXT("wire/view_initial/playerB.json"), Text)) { return false; }
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Pending;
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-b",
        "request_id":"viewer-B:Rx.41","decision_type":"submit_stratagem_target_proposal","is_parameterized":true,
        "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
            "payload":{"submission_kind":"parameterized"}}],
        "interaction":{
            "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "proposal_kind":"stratagem_target_binding","submission_kind":"parameterized",
            "selected_entity_ids":[],"required_inputs":["selected_entities"],
            "display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
            "constraints":{
                "candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["target"],
                "minimum_selections":1,"maximum_selections":1,"maximum_distance_in":null,
                "minimum_enemy_distance_in":null,"exact_model_count":null,"must_preserve_coherency":null,
                "may_enter_engagement_range":null,"placement_kinds":[],
                "submission_schema_ref":"parameterized-submission.schema.json",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/stratagem_target_binding"
            },
            "submission_variants":[{"variant_id":"stratagem_target_binding","interaction_kind":"entity_selection",
                "required_inputs":["selected_entities"],"display_label":"Confirm Selection",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/stratagem_target_binding"}]
        },
        "payload":{
            "declinable":true,"handler_payload":{"declinable":true},"interrupts_parent":true,
            "parent":{"phase":"movement","step":"end_movement_phase_reactions","resume_token":"resume-1"},
            "reaction_window":{"eligible_player_ids":["player-b"],"blocks_parent":true,"timing_window":{
                "window_id":"window-1","game_id":"game-1","battle_round":1,"phase":"movement","active_player_id":"player-a",
                "descriptor":{"descriptor_id":"core-fire-overwatch-end-opponent-movement","trigger_kind":"end_phase",
                    "phase":"movement","source_rule_id":"core:fire-overwatch","source_step":"end_movement_phase_reactions",
                    "metadata":{"timing_window_id":"window-1","trigger_window":"end_opponent_movement_phase"}}
            }},
            "proposal_request":{
                "request_id":"viewer-B:Rx.41","decision_type":"submit_stratagem_target_proposal","actor_id":"player-b",
                "proposal_kind":"stratagem_target_binding","target_binding":null,"effect_selection":null,
                "catalog_record":{"disabled":false,"definition":{"stratagem_id":"fire-overwatch","handler_id":"core:fire-overwatch",
                    "target_spec":{"enumerable":false,"target_kind":"friendly_unit","target_policy_id":"out_of_phase_shooting_unit"},
                    "timing":{"trigger_kind":"end_phase","phase":"movement","timing_window_id":null}}},
                "context":{"game_id":"game-1","battle_round":1,"phase":"movement","active_player_id":"player-a",
                    "player_id":"player-b","trigger_kind":"end_phase","timing_window_id":"window-1",
                    "trigger_payload":{"timing_window_id":"window-1","trigger_window":"end_opponent_movement_phase"}}
            }
        }
    })");
    if (!E01::ParseObject(Text, Root, Error) || !E01::ParseObject(Decision, Pending, Error))
    { Test.AddError(TEXT("Invalid synthetic Overwatch control.")); return false; }
    Root->SetNumberField(TEXT("session_revision"), 83);
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("stage"), TEXT("battle"));
    View->SetField(TEXT("current_setup_step"), MakeShared<FJsonValueNull>());
    View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    View->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    View->SetNumberField(TEXT("battle_round"), 1);
    View->SetObjectField(TEXT("pending_decision"), Pending);
    // Share until serialization so a context mutation reaches every copy.
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Proposal = Payload->GetObjectField(TEXT("proposal_request"));
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    Payload->GetObjectField(TEXT("handler_payload"))->SetObjectField(TEXT("proposal_request"), Proposal);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHttpTimeoutTest, "Warhammer.LiveCore.Unit.HttpTimeouts", LiveSessionTestFlags)
bool FLiveCoreHttpTimeoutTest::RunTest(const FString& Parameters)
{
    struct FTimeoutRecorder
    {
        float Total = -1.0f;
        float Idle = -1.0f;
        void SetTimeout(float Seconds) { Total = Seconds; }
        void SetActivityTimeout(float Seconds) { Idle = Seconds; }
    };
    FTimeoutRecorder Mutation, Read, History;
    LiveCoreProtocol::ConfigureTimeouts(Mutation, true, false);
    LiveCoreProtocol::ConfigureTimeouts(Read, false, false);
    LiveCoreProtocol::ConfigureTimeouts(History, false, true);
    TestEqual(TEXT("Total mutation budget"), Mutation.Total, 120.0f);
    TestEqual(TEXT("Silent work can use the full mutation budget"), Mutation.Idle, Mutation.Total);
    TestEqual(TEXT("Regular read budget"), Read.Total, 30.0f);
    TestEqual(TEXT("Optional history budget"), History.Total, 5.0f);
    TestEqual(TEXT("Regular read keeps engine activity setting"), Read.Idle, -1.0f);
    TestEqual(TEXT("History keeps engine activity setting"), History.Idle, -1.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEndpointTest, "Warhammer.LiveCore.Unit.Endpoint", LiveSessionTestFlags)
bool FLiveCoreEndpointTest::RunTest(const FString& Parameters)
{
    FString Endpoint, Error;
    TestTrue(TEXT("Explicit development endpoint"), LiveCoreProtocol::ValidateEndpoint(TEXT("http://127.0.0.1:8765/"), Endpoint, Error));
    TestEqual(TEXT("Canonical endpoint"), Endpoint, FString(TEXT("http://127.0.0.1:8765")));
    for (const TCHAR* Invalid : {TEXT("http://127.0.0.1:0"), TEXT("http://127.0.0.1:65536"), TEXT("http://127.0.0.1:8765/path"),
        TEXT("http://127.0.0.1:8765?token=x"), TEXT("http://user@127.0.0.1:8765"), TEXT("https://127.0.0.1:8765"), TEXT("http://example.com:8765")})
    { TestFalse(TEXT("Out-of-scope endpoint rejected"), LiveCoreProtocol::ValidateEndpoint(Invalid, Endpoint, Error)); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEnvelopeTest, "Warhammer.LiveCore.Unit.Envelope", LiveSessionTestFlags)
bool FLiveCoreEnvelopeTest::RunTest(const FString& Parameters)
{
    E01::FCommandEnvelope Envelope; E01::FReadError Error;
    const FString Start = LiveCoreProtocol::MakeStartCommand(TEXT("session-test"), TEXT("start-test"));
    TestTrue(TEXT("Canonical 49.3 start envelope accepted by opt-in strict reader"), E01::ReadCommandEnvelope(Start, Envelope, Error, E01::EWireProfile::Contract49));
    TestFalse(TEXT("Historical envelope reader does not silently adopt 49.3"), E01::ReadCommandEnvelope(Start, Envelope, Error));
    TestTrue(TEXT("Historical start envelope remains valid in historical proof mode"), E01::ReadCommandEnvelope(
        Start.Replace(TEXT("session-command-envelope-v3-viewer-identities"), TEXT("session-command-envelope-v2-weapon-instances")), Envelope, Error));
    TestEqual(TEXT("Start submission"), Envelope.SubmissionKind, FString(TEXT("start_session")));
    TestFalse(TEXT("Lifecycle request ID remains null"), Envelope.RequestId.IsSet());
    TestFalse(TEXT("Lifecycle result ID remains null"), Envelope.ResultId.IsSet());
    const FString Option(TEXT("offered:\"quoted\\identifier"));
    const FString Finite = LiveCoreProtocol::MakeFiniteCommand(TEXT("session-test"), TEXT("choice-test"), 7, TEXT("request-test"), Option);
    TestTrue(TEXT("Finite envelope is contract-shaped 49.3 JSON"), E01::ReadCommandEnvelope(Finite, Envelope, Error, E01::EWireProfile::Contract49));
    TestEqual(TEXT("Exact revision"), Envelope.ExpectedSessionRevision, int64(7));
    TestEqual(TEXT("Original request identity"), Envelope.RequestId.GetValue(), FString(TEXT("request-test")));
    TestEqual(TEXT("Stable result identity"), Envelope.ResultId.GetValue(), FString(TEXT("choice-test-result")));
    TestEqual(TEXT("Typed finite submission"), Envelope.SubmissionKind, FString(TEXT("finite_option")));
    TestEqual(TEXT("Escaped option identity roundtrips"), Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")), Option);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCreatedIdentityTest, "Warhammer.LiveCore.Unit.CreatedIdentity", LiveSessionTestFlags)
bool FLiveCoreCreatedIdentityTest::RunTest(const FString& Parameters)
{
    FString Text, Error; if (!LoadRuntimeMetadataControl(*this, Text)) { return false; }
    LiveCoreProtocol::FMetadata Metadata;
    TestTrue(TEXT("Exact selected Core metadata"), LiveCoreProtocol::ReadCreatedSession(Text, Metadata, Error));
    TestEqual(TEXT("Created revision"), Metadata.Revision, int64(0));
    FString Wrong = Text.Replace(TEXT("49.4.0"), TEXT("44.5.0"));
    TestFalse(TEXT("Different contract refused"), LiveCoreProtocol::ReadCreatedSession(Wrong, Metadata, Error));
    Wrong = Text.Replace(TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"), TEXT("0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba"));
    TestFalse(TEXT("Different runtime build refused"), LiveCoreProtocol::ReadCreatedSession(Wrong, Metadata, Error));
    Wrong = Text.Replace(TEXT("\"session_revision\": 0"), TEXT("\"session_revision\": 0, \"Session_Revision\": 0"));
    TestFalse(TEXT("Case-colliding JSON fields refused before map loss"), LiveCoreProtocol::ReadCreatedSession(Wrong, Metadata, Error));
    if (!Load(*this, TEXT("contracts/examples/sessions/session-metadata-created.json"), Wrong)) { return false; }
    TestFalse(TEXT("Original previous-Core metadata is not relabelled as compatible"), LiveCoreProtocol::ReadCreatedSession(Wrong, Metadata, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreExistingIdentityTest, "Warhammer.LiveCore.Unit.ExistingSessionIdentity", LiveSessionTestFlags)
bool FLiveCoreExistingIdentityTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!LoadRuntimeMetadataControl(*this, Text)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Selected metadata example is invalid.")); return false; }
    AddInfo(TEXT("Synthetic active-player parser controls derive from the selected committed metadata example; no runtime transition is claimed."));
    const FString SessionId = Root->GetStringField(TEXT("session_id"));
    Root->SetStringField(TEXT("session_state"), TEXT("active")); Root->SetNumberField(TEXT("session_revision"), 7);
    Root->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
    const auto Visibility = Root->GetObjectField(TEXT("visibility"));
    Visibility->SetStringField(TEXT("role"), TEXT("player")); Visibility->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Visibility->SetNumberField(TEXT("delay_revisions"), 0); Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), false);
    Visibility->SetBoolField(TEXT("may_submit_decision"), true); Visibility->SetBoolField(TEXT("omniscient"), false);
    LiveCoreProtocol::FMetadata Metadata;
    const FString Valid = Serialize(Root.ToSharedRef());
    if (!TestTrue(TEXT("Active selected-Core player metadata is compatible"), LiveCoreProtocol::ReadExistingSession(Valid, SessionId, Metadata, Error))) { return false; }
    TestEqual(TEXT("Existing nonzero revision is retained"), Metadata.Revision, int64(7));
    TestEqual(TEXT("Exact existing identity is retained"), Metadata.SessionId, SessionId);
    TestFalse(TEXT("Created-session parser is not relaxed for opening"), LiveCoreProtocol::ReadCreatedSession(Valid, Metadata, Error));
    TestFalse(TEXT("Metadata must match the requested session"), LiveCoreProtocol::ReadExistingSession(Valid, TEXT("different-session"), Metadata, Error));
    TestFalse(TEXT("Wrong build is not accepted because envelopes overlap"), LiveCoreProtocol::ReadExistingSession(
        Valid.Replace(TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"), TEXT("0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba")), SessionId, Metadata, Error));
    TestFalse(TEXT("Wrong contract is rejected"), LiveCoreProtocol::ReadExistingSession(Valid.Replace(TEXT("49.4.0"), TEXT("44.5.0")), SessionId, Metadata, Error));
    TestFalse(TEXT("Wrong metadata schema is rejected"), LiveCoreProtocol::ReadExistingSession(Valid.Replace(TEXT("session-metadata-v47-contract"), TEXT("session-metadata-v44-contract")), SessionId, Metadata, Error));
    Root->SetStringField(TEXT("last_activity_at"), TEXT("2026-11-16T00:00:00Z"));
    TestFalse(TEXT("Player activity timestamp must remain redacted null"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Root->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
    for (const TCHAR* State : {TEXT("created"), TEXT("terminal"), TEXT("closed"), TEXT("unknown")})
    {
        Root->SetStringField(TEXT("session_state"), State);
        TestFalse(TEXT("Opening does not start or reinterpret another lifecycle"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
        TestEqual(TEXT("Failed parse publishes no partial metadata"), Metadata.Revision, int64(7));
    }
    Root->SetStringField(TEXT("session_state"), TEXT("active"));
    for (double RevisionValue : {-1.0, 1.5, 9007199254740992.0})
    {
        Root->SetNumberField(TEXT("session_revision"), RevisionValue);
        TestFalse(TEXT("Malformed revision is not rounded, clamped or accepted"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    }
    Root->SetNumberField(TEXT("session_revision"), 7);
    Visibility->SetStringField(TEXT("role"), TEXT("administrator"));
    TestFalse(TEXT("Administrator scope cannot become player display"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetStringField(TEXT("role"), TEXT("player")); Visibility->SetStringField(TEXT("player_id"), TEXT("player-b"));
    TestFalse(TEXT("Foreign player scope cannot become display"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetStringField(TEXT("player_id"), TEXT("player-a")); Visibility->SetNumberField(TEXT("delay_revisions"), 1);
    TestFalse(TEXT("Delayed scope cannot become live player state"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetNumberField(TEXT("delay_revisions"), 0); Visibility->SetBoolField(TEXT("omniscient"), true);
    TestFalse(TEXT("Omniscient scope is refused"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetBoolField(TEXT("omniscient"), false); Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), true);
    TestFalse(TEXT("Lifecycle authority cannot become player scope"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), false); Visibility->SetBoolField(TEXT("may_submit_decision"), false);
    TestFalse(TEXT("A non-submitting role is not relabelled as this player slice"), LiveCoreProtocol::ReadExistingSession(Serialize(Root.ToSharedRef()), SessionId, Metadata, Error));
    Visibility->SetBoolField(TEXT("may_submit_decision"), true);
    const FString Colliding = Serialize(Root.ToSharedRef()).Replace(TEXT("\"session_revision\": 7"), TEXT("\"session_revision\": 7, \"Session_Revision\": 7"));
    TestFalse(TEXT("Case-colliding metadata fields fail before map loss"), LiveCoreProtocol::ReadExistingSession(Colliding, SessionId, Metadata, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreProjectionTest, "Warhammer.LiveCore.Unit.ProjectionPrivacyAndGeometry", LiveSessionTestFlags)
bool FLiveCoreProjectionTest::RunTest(const FString& Parameters)
{
    FString Text, Error; if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Committed projection fixture is not valid JSON.")); return false; }
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    if (!TestTrue(TEXT("Real player-a projection parsed"), LiveCoreProtocol::ReadProjection(Text, Session, State, Error))) { return false; }
    TestEqual(TEXT("Initial revision"), State.SessionRevision, int64(1));
    TestEqual(TEXT("Actual width inches"), State.BoardBoundsInches.GetSize().X, 44.0);
    TestEqual(TEXT("Actual length inches"), State.BoardBoundsInches.GetSize().Y, 60.0);
    TestEqual(TEXT("Actual objective count"), State.Objectives.Num(), 6);
    TestEqual(TEXT("Actual terrain count"), State.Terrain.Num(), 30);
    TestEqual(TEXT("No fabricated undeployed model poses"), State.Models.Num(), 0);
    TestEqual(TEXT("Real decision family"), State.RequestType, FString(TEXT("select_secondary_missions")));
    TestEqual(TEXT("Only actual offered choices"), State.Options.Num(), 4);
    TestFalse(TEXT("Foreign session is refused"), LiveCoreProtocol::ReadProjection(Text, TEXT("different-session"), State, Error));
    FString Other; if (!Load(*this, TEXT("wire/view_initial/playerB.json"), Other)) { return false; }
    TestFalse(TEXT("Opposing player projection cannot become display state"), LiveCoreProtocol::ReadProjection(Other, Session, State, Error));
    State.SessionRevision = 2;
    TestFalse(TEXT("Older asynchronous projection cannot replace current revision"), LiveCoreProtocol::ReadProjection(Text, Session, State, Error));
    State.SessionRevision = 1;
    Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("bounds"))->RemoveField(TEXT("max_x_inches"));
    TestFalse(TEXT("Missing dimensions fail without defaults"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    TestEqual(TEXT("Failed parse preserves previously valid board"), State.BoardBoundsInches.GetSize().X, 44.0);
    return true;
}

namespace
{
struct FPublicPointsControl
{
    TSharedPtr<FJsonObject> Root;
    TSharedPtr<FJsonObject> View;
    FLiveCoreState State;

    bool Initialize(FAutomationTestBase& Test)
    {
        FString Text;
        E01::FReadError Error;
        if (!Load(Test, TEXT("wire/view_initial/playerA.json"), Text) || !E01::ParseObject(Text, Root, Error))
        { Test.AddError(TEXT("Invalid public points control.")); return false; }
        View = Root->GetObjectField(TEXT("projection"));
        State.bHasSession = true;
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        return true;
    }

    bool Read(const TCHAR* Expected = TEXT("player-a"))
    {
        FString Error;
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error, Expected);
    }
};
}

namespace
{
// A synthetic reaction on A's turn. Both viewers see B as the decision actor.
struct FPlayerHeaderControl
{
    TSharedPtr<FJsonObject> Root, View, Pending, Interaction;
    FLiveCoreState State;

    bool Initialize(FAutomationTestBase& Test)
    {
        if (!LoadOverwatchControl(Test, Root)) { return false; }
        Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
        View = Root->GetObjectField(TEXT("projection"));
        Pending = View->GetObjectField(TEXT("pending_decision"));
        Interaction = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
        Interaction->SetStringField(TEXT("request_id"), Pending->GetStringField(TEXT("request_id")));
        State.bHasSession = true;
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        return true;
    }

    bool Read(const TCHAR* Viewer = TEXT("player-a"),
        LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494)
    {
        FString Error;
        View->SetStringField(TEXT("viewer_player_id"), Viewer);
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            Viewer, TEXT("game-1"), nullptr, nullptr, Profile);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlayerHeaderTest,
    "Warhammer.LiveCore.Unit.Inspection.PlayerHeader", LiveSessionTestFlags)
bool FLiveCorePlayerHeaderTest::RunTest(const FString&)
{
    for (auto Profile : {LiveCoreProtocol::ECoreProfile::Core493, LiveCoreProtocol::ECoreProfile::Core494})
    {
        FPlayerHeaderControl C;
        if (!C.Initialize(*this) || !TestTrue(TEXT("A waits for B"), C.Read(TEXT("player-a"), Profile) &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && C.State.Options.IsEmpty()))
        { return false; }
        TestEqual(TEXT("Viewer owns the turn but cannot act"), C.State.PlayerHeader(),
            FString(TEXT("PLAYER A   /   R1   /   TURN A   /   ACT B")));
        C.State.SessionRevision = -1;
        if (!TestTrue(TEXT("B's own reaction"), C.Read(TEXT("player-b"), Profile))) { return false; }
        TestEqual(TEXT("Viewer acts on the opponent's turn"), C.State.PlayerHeader(),
            FString(TEXT("PLAYER B   /   R1   /   TURN A   /   ACT B")));
        C.View->SetStringField(TEXT("stage"), TEXT("setup"));
        TestTrue(TEXT("A setup projection always clears turn details"), C.Read(TEXT("player-b"), Profile) &&
            !C.State.BattleTurn && C.State.PlayerHeader() == TEXT("PLAYER B"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlayerHeaderMetadataTest,
    "Warhammer.LiveCore.Unit.Inspection.PlayerHeaderMetadata", LiveSessionTestFlags)
bool FLiveCorePlayerHeaderMetadataTest::RunTest(const FString&)
{
    FPlayerHeaderControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("Known turn"), C.Read() && C.State.BattleTurn)) { return false; }
    const auto ViewerOnly = [&]()
    {
        return C.Read() && !C.State.BattleTurn && C.State.PlayerHeader() == TEXT("PLAYER A") && C.State.Options.IsEmpty();
    };
    for (const TCHAR* Key : {TEXT("battle_round"), TEXT("active_player_id"), TEXT("player_ids"),
                             TEXT("current_setup_step"), TEXT("current_battle_phase")})
    {
        const auto Saved = C.View->TryGetField(Key);
        C.View->RemoveField(Key);
        TestTrue(TEXT("Missing turn metadata leaves the waiting view intact"), ViewerOnly() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
        C.View->SetField(Key, Saved);
    }
    for (double Invalid : {-1.0, 0.0, 1.5, 100.0})
    {
        C.View->SetNumberField(TEXT("battle_round"), Invalid);
        TestTrue(TEXT("No invalid or over-wide round"), ViewerOnly());
    }
    C.View->SetStringField(TEXT("battle_round"), TEXT("1"));
    TestTrue(TEXT("No string coercion"), ViewerOnly());
    C.View->SetNumberField(TEXT("battle_round"), 1);
    C.View->SetStringField(TEXT("active_player_id"), TEXT("Player-A"));
    TestTrue(TEXT("Do not infer the owner from a reaction"), ViewerOnly());
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    C.View->SetStringField(TEXT("current_battle_phase"), TEXT("unknown"));
    TestTrue(TEXT("Unknown phase"), ViewerOnly());
    C.View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    C.View->SetStringField(TEXT("current_setup_step"), TEXT("deploy_armies"));
    TestTrue(TEXT("Contradictory setup and battle"), ViewerOnly());
    C.View->SetField(TEXT("current_setup_step"), MakeShared<FJsonValueNull>());
    const auto Players = C.View->GetArrayField(TEXT("player_ids"));
    C.View->SetArrayField(TEXT("player_ids"), {Players[0], Players[0]});
    TestTrue(TEXT("Duplicate players"), ViewerOnly());
    C.View->SetArrayField(TEXT("player_ids"), {Players[1], Players[0]});
    C.Root->SetStringField(TEXT("game_id"), TEXT("other-game"));
    TestTrue(TEXT("Conflicting envelope"), ViewerOnly());
    C.Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    C.Interaction->SetStringField(TEXT("request_id"), TEXT("earlier"));
    TestTrue(TEXT("Stale board"), ViewerOnly());
    C.Interaction->SetStringField(TEXT("request_id"), C.Pending->GetStringField(TEXT("request_id")));
    const auto Proposal = C.View->GetObjectField(TEXT("pending_proposal"));
    Proposal->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Conflicting proposal actor"), ViewerOnly());
    Proposal->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Consistent fresh projection restores turn with reversed player order"), C.Read() && C.State.BattleTurn);
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Reaction still belongs to A's turn"), ViewerOnly());
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    C.View->SetNumberField(TEXT("battle_round"), 2);
    TestTrue(TEXT("Reaction still belongs to round one"), ViewerOnly());
    C.View->SetNumberField(TEXT("battle_round"), 1);
    const auto Payload = C.Pending->GetObjectField(TEXT("payload"));
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    Timing->SetStringField(TEXT("game_id"), TEXT("other-game"));
    TestTrue(TEXT("Wrong timing game"), ViewerOnly());
    Timing->SetStringField(TEXT("game_id"), TEXT("game-1"));
    Context->SetStringField(TEXT("phase"), TEXT("charge"));
    TestTrue(TEXT("Conflicting context phase"), ViewerOnly());
    Context->SetStringField(TEXT("phase"), TEXT("movement"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    Trigger->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Conflicting trigger owner"), ViewerOnly());
    Trigger->RemoveField(TEXT("active_player_id"));
    TestTrue(TEXT("Valid reaction restored"), C.Read() && C.State.BattleTurn);
    const auto Reaction = Payload->GetObjectField(TEXT("reaction_window"));
    const auto WrongEligibility = [&]()
    {
        return ViewerOnly() && C.Read(TEXT("player-b")) && !C.State.BattleTurn &&
            C.State.PlayerHeader() == TEXT("PLAYER B");
    };
    Reaction->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-a"))});
    TestTrue(TEXT("Neither viewer sees an ineligible actor"), WrongEligibility());
    Reaction->SetStringField(TEXT("eligible_player_ids"), TEXT("player-b"));
    TestTrue(TEXT("Neither viewer trusts malformed eligibility"), WrongEligibility());
    Reaction->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-b"))});
    FPlayerHeaderControl Acting;
    if (!Acting.Initialize(*this) || !TestTrue(TEXT("Reacting viewer"),
        Acting.Read(TEXT("player-b")) && Acting.State.BattleTurn)) { return false; }
    Acting.View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("No false turn on the acting path"), Acting.Read(TEXT("player-b")) &&
        !Acting.State.BattleTurn && Acting.State.PlayerHeader() == TEXT("PLAYER B"));
    Acting.View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    Acting.View->SetNumberField(TEXT("battle_round"), 2);
    TestTrue(TEXT("No false round on the acting path"), Acting.Read(TEXT("player-b")) &&
        !Acting.State.BattleTurn && Acting.State.PlayerHeader() == TEXT("PLAYER B"));
    // Switch to a finite decision. The new turn and actor come from the projection alone.
    C.View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    C.View->SetNumberField(TEXT("battle_round"), 2);
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_movement_unit"));
    C.Pending->SetBoolField(TEXT("is_parameterized"), false);
    C.Pending->SetArrayField(TEXT("options"), {});
    C.Pending->SetObjectField(TEXT("payload"), MakeShared<FJsonObject>());
    C.Pending->SetField(TEXT("interaction"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("B acts on B's new turn"), C.Read() &&
        C.State.PlayerHeader() == TEXT("PLAYER A   /   R2   /   TURN B   /   ACT B"));
    // A roll in Shooting can be offered during Movement. The two copies
    // still need to agree on who owns the turn and which round it is.
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("use_stratagem"));
    const auto Finite = C.Pending->GetObjectField(TEXT("payload"));
    const auto Window = MakeShared<FJsonObject>();
    const auto RollTiming = MakeShared<FJsonObject>(*Timing);
    RollTiming->SetStringField(TEXT("phase"), TEXT("shooting"));
    Window->SetObjectField(TEXT("timing_window"), RollTiming);
    Window->SetStringField(TEXT("acting_player_id"), TEXT("player-a"));
    Window->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-b"))});
    Window->SetStringField(TEXT("window_id"), TEXT("window-1"));
    Finite->SetStringField(TEXT("opportunity_window_id"), TEXT("window-1"));
    Finite->SetObjectField(TEXT("opportunity_window"), Window);
    Finite->SetObjectField(TEXT("stratagem_context"), Context);
    C.View->SetNumberField(TEXT("battle_round"), 1);
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Finite offer during Movement"), C.Read() &&
        C.State.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN A   /   ACT B"));
    C.View->SetNumberField(TEXT("battle_round"), 2);
    TestTrue(TEXT("Stale opportunity"), ViewerOnly());
    C.View->SetNumberField(TEXT("battle_round"), 1);
    Context->SetStringField(TEXT("player_id"), TEXT("player-a"));
    TestTrue(TEXT("Wrong context player"), ViewerOnly());
    Context->SetStringField(TEXT("player_id"), TEXT("player-b"));
    RollTiming->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Conflicting roll timing"), ViewerOnly());
    C.Pending->SetObjectField(TEXT("payload"), MakeShared<FJsonObject>());
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_movement_unit"));
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("other"));
    TestTrue(TEXT("Unknown decision actor"), ViewerOnly());
    C.Pending->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Undisclosed actor"), ViewerOnly());
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("hidden_decision"));
    TestTrue(TEXT("Hidden request cannot disclose a supplied actor"), ViewerOnly() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden);
    C.View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("No actor without a pending decision"), ViewerOnly() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::NoPending);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlayerHeaderLifetimeTest,
    "Warhammer.LiveCore.Unit.Inspection.PlayerHeaderLifetime", LiveSessionTestFlags)
bool FLiveCorePlayerHeaderLifetimeTest::RunTest(const FString&)
{
    FPlayerHeaderControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("First delivery"), C.Read() && C.State.BattleTurn)) { return false; }
    const auto Old = C.State.BattleTurn;
    if (!TestTrue(TEXT("Same revision refresh"), C.Read() && C.State.BattleTurn)) { return false; }
    const FString Viewer(TEXT("PLAYER A"));
    auto Stale = C.State;
    Stale.BattleTurn = Old;
    TestEqual(TEXT("Earlier delivery"), Stale.PlayerHeader(), Viewer);
    Stale = C.State;
    ++Stale.SessionRevision;
    TestEqual(TEXT("Receipt ahead of board"), Stale.PlayerHeader(), Viewer);
    ++Stale.ProjectionRevision;
    TestEqual(TEXT("Earlier revision"), Stale.PlayerHeader(), Viewer);
    for (auto Field : {&FLiveCoreState::SessionId, &FLiveCoreState::RequestId,
                       &FLiveCoreState::RequestType, &FLiveCoreState::Phase})
    {
        Stale = C.State;
        Stale.*Field = TEXT("changed");
        TestEqual(TEXT("Other session, request or phase"), Stale.PlayerHeader(), Viewer);
    }
    for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bUnknown,
                      &FLiveCoreState::bCanReconcile, &FLiveCoreState::bDisplayDeclineSnapshot})
    {
        Stale = C.State;
        Stale.*Flag = true;
        TestEqual(TEXT("No turn during uncertainty or refresh"), Stale.PlayerHeader(), Viewer);
    }
    Stale = C.State;
    Stale.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden;
    TestEqual(TEXT("Hidden presentation"), Stale.PlayerHeader(), Viewer);
    Stale = C.State;
    Stale.ViewerPlayerId = TEXT("player-b");
    TestEqual(TEXT("New viewer cannot use old turn"), Stale.PlayerHeader(), FString(TEXT("PLAYER B")));
    Stale.bHandoffPending = true;
    TestEqual(TEXT("Private handoff"), Stale.PlayerHeader(), FString(TEXT("LOCAL PLAY")));
    TestEqual(TEXT("Disconnected"), FLiveCoreState().PlayerHeader(), FString(TEXT("LOCAL PLAY")));
    LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
    TestTrue(TEXT("Drop turn with request"), !C.State.BattleTurn && C.State.PlayerHeader() == Viewer);
    if (!TestTrue(TEXT("Recover current turn"), C.Read() && C.State.BattleTurn)) { return false; }
    LiveCoreProtocol::InvalidateProjectionPresentation(C.State);
    TestTrue(TEXT("Drop turn with projection"), !C.State.BattleTurn && C.State.PlayerHeader() == Viewer);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePublicPointsTest,
    "Warhammer.LiveCore.Unit.Inspection.PublicPoints", LiveSessionTestFlags)
bool FLiveCorePublicPointsTest::RunTest(const FString& Parameters)
{
    using Warhammer::LiveCore::PublicPointsSummary;
    FPublicPointsControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("Projection with both public ledger pairs"), C.Read())) { return false; }
    TestEqual(TEXT("Zero points are distinct from unknown points"), PublicPointsSummary(C.State),
        FString(TEXT("A   0 CP   0 VP      B   0 CP   0 VP")));
    const auto CP = C.View->GetArrayField(TEXT("public_command_point_ledgers"));
    auto VP = C.View->GetArrayField(TEXT("public_victory_point_ledgers"));
    if (!TestTrue(TEXT("The fixture has two rows for both balances"), CP.Num() == 2 && VP.Num() == 2)) { return false; }
    CP[0]->AsObject()->SetNumberField(TEXT("command_points"), 2);
    CP[1]->AsObject()->SetNumberField(TEXT("command_points"), 1);
    VP[0]->AsObject()->SetNumberField(TEXT("victory_points"), 3);
    VP[1]->AsObject()->SetNumberField(TEXT("victory_points"), 8);
    // The redacted transaction contents must never become text or replace an explicit balance.
    const auto PrivateEntry = MakeShared<FJsonObject>();
    PrivateEntry->SetBoolField(TEXT("hidden"), true);
    PrivateEntry->SetStringField(TEXT("source_id"), TEXT("synthetic-hidden"));
    VP[1]->AsObject()->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(PrivateEntry)});
    VP.Swap(0, 1);
    C.View->SetArrayField(TEXT("public_victory_point_ledgers"), VP);
    if (!TestTrue(TEXT("Valid reversed VP rows"), C.Read() && C.State.PublicPoints.IsSet())) { return false; }
    TestEqual(TEXT("Join by player, never by array position"), PublicPointsSummary(C.State),
        FString(TEXT("A   2 CP   3 VP      B   1 CP   8 VP")));

    auto Omitted = [&C]()
    {
        return C.Read() && !C.State.PublicPoints.IsSet() && Warhammer::LiveCore::PublicPointsSummary(C.State).IsEmpty()
            && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && C.State.Options.Num() == 4;
    };
    for (bool bVictory : {false, true})
    {
        const TCHAR* FieldName = bVictory ? TEXT("public_victory_point_ledgers") : TEXT("public_command_point_ledgers");
        const TCHAR* Balance = bVictory ? TEXT("victory_points") : TEXT("command_points");
        const auto Rows = C.View->GetArrayField(FieldName);
        const auto Row = Rows[0]->AsObject();
        const auto Good = Row->TryGetField(Balance);
        const FString Player = Row->GetStringField(TEXT("player_id"));
        C.View->RemoveField(FieldName);
        TestTrue(TEXT("Missing pair clears the earlier score without disabling actions"), Omitted());
        C.View->SetField(FieldName, MakeShared<FJsonValueNull>());
        TestTrue(TEXT("Explicit null is unavailable"), Omitted());
        C.View->SetArrayField(FieldName, {Rows[0]});
        TestTrue(TEXT("A partial pair is unavailable"), Omitted());
        C.View->SetArrayField(FieldName, {Rows[0], Rows[1], Rows[0]});
        TestTrue(TEXT("Extra players are unavailable"), Omitted());
        C.View->SetArrayField(FieldName, {Rows[0], Rows[0]});
        TestTrue(TEXT("Duplicate players are unavailable"), Omitted());
        C.View->SetArrayField(FieldName, {Rows[1], MakeShared<FJsonValueNull>()});
        TestTrue(TEXT("Non-object ledger row is unavailable"), Omitted());
        C.View->SetArrayField(FieldName, Rows);
        Row->SetStringField(TEXT("player_id"), Player.ToUpper());
        TestTrue(TEXT("Player IDs are case sensitive"), Omitted());
        Row->SetStringField(TEXT("player_id"), TEXT("player-c"));
        TestTrue(TEXT("Only A and B have display rows"), Omitted());
        Row->SetStringField(TEXT("player_id"), Player);
        Row->SetBoolField(TEXT("hidden"), true);
        TestTrue(TEXT("Unsupported row disclosure is unavailable"), Omitted());
        Row->RemoveField(TEXT("hidden"));
        const auto Transactions = Row->TryGetField(TEXT("transactions"));
        Row->SetField(TEXT("transactions"), MakeShared<FJsonValueNull>());
        TestTrue(TEXT("Incomplete ledger shape is unavailable"), Omitted());
        Row->SetField(TEXT("transactions"), Transactions);
        Row->RemoveField(Balance);
        TestTrue(TEXT("Do not infer a missing balance from transactions"), Omitted());
        Row->SetStringField(Balance, TEXT("12"));
        TestTrue(TEXT("String balances are unavailable"), Omitted());
        Row->SetBoolField(Balance, true);
        TestTrue(TEXT("Boolean balances are unavailable"), Omitted());
        for (double Invalid : {-1.0, 1.25, 2147483648.0})
        {
            Row->SetNumberField(Balance, Invalid);
            TestTrue(TEXT("Require nonnegative integer balances within display range"), Omitted());
        }
        Row->SetField(Balance, Good);
        TestTrue(TEXT("A new complete delivery recovers both totals"), C.Read() && C.State.PublicPoints.IsSet());
    }
    return true;
}

namespace
{
// Synthetic transaction rows on the existing two-viewer reaction control.
struct FTurnEndAwardsControl : FPlayerHeaderControl
{
    TSharedPtr<FJsonObject> Ledger, Primary, Secondary, Card, Choice, Assignment;

    bool Initialize(FAutomationTestBase& Test)
    {
        if (!FPlayerHeaderControl::Initialize(Test)) { return false; }
        View->SetNumberField(TEXT("battle_round"), 2);
        const auto Payload = Pending->GetObjectField(TEXT("payload"));
        Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"))->
            SetNumberField(TEXT("battle_round"), 2);
        Payload->GetObjectField(TEXT("proposal_request"))->GetObjectField(TEXT("context"))->
            SetNumberField(TEXT("battle_round"), 2);

        const auto Missions = View->GetObjectField(TEXT("mission_setup"))->GetArrayField(TEXT("primary_mission_assignments"));
        auto Ledgers = View->GetArrayField(TEXT("public_victory_point_ledgers"));
        if (!Test.TestTrue(TEXT("Expected two synthetic players"), Missions.Num() == 2 && Ledgers.Num() == 2))
        { return false; }
        Assignment = Missions[1]->AsObject();
        Assignment->SetStringField(TEXT("force_disposition_id"), TEXT("disruption"));
        Assignment->SetStringField(TEXT("primary_mission_id"), TEXT("primary-outmaneuver"));
        Ledger = Ledgers[1]->AsObject();
        Ledgers.Swap(0, 1);
        View->SetArrayField(TEXT("public_victory_point_ledgers"), Ledgers);

        E01::FReadError Error;
        TSharedPtr<FJsonObject> Data;
        if (!E01::ParseObject(TEXT(R"({
            "choice":{"player_id":"player-b","selected":true,"hidden":false,"mode":"fixed",
                "fixed_mission_ids":["bring_it_down","assassination"]},
            "card":{"player_id":"player-b","hidden":false,"mode":"fixed","status":"active",
                "secondary_mission_id":"bring-it-down","battle_round":1},
            "primary":{"transaction_id":"tx-primary","player_id":"player-b","battle_round":1,"phase":"fight",
                "amount":4,"source_kind":"primary","source_id":"primary-outmaneuver","scoring_timing":"turn_end",
                "hidden":false,"metadata":{"marker":"do-not-render"}},
            "secondary":{"transaction_id":"tx-secondary","player_id":"player-b","battle_round":1,"phase":"fight",
                "amount":2,"source_kind":"fixed_secondary","source_id":"bring-it-down","scoring_timing":"turn_end",
                "hidden":false,"metadata":null}
        })"), Data, Error)) { Test.AddError(TEXT("Invalid synthetic turn-end award data.")); return false; }
        Choice = Data->GetObjectField(TEXT("choice"));
        Card = Data->GetObjectField(TEXT("card"));
        Primary = Data->GetObjectField(TEXT("primary"));
        Secondary = Data->GetObjectField(TEXT("secondary"));
        View->SetArrayField(TEXT("public_secondary_mission_choices"), {MakeShared<FJsonValueObject>(Choice)});
        View->SetArrayField(TEXT("public_secondary_mission_card_states"), {MakeShared<FJsonValueObject>(Card)});
        Ledger->SetNumberField(TEXT("victory_points"), 6);
        Ledger->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(Secondary), MakeShared<FJsonValueObject>(Primary)});
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTurnEndAwardsTest,
    "Warhammer.LiveCore.Unit.Inspection.TurnEndAwards", LiveSessionTestFlags)
bool FLiveCoreTurnEndAwardsTest::RunTest(const FString&)
{
    using Warhammer::LiveCore::TurnEndAwardsSummary;
    const FString PrimaryOnly = TEXT("Recent turn-end awards\nB   +4 VP   /   R1   /   Outmanoeuvre");
    const FString Both = PrimaryOnly + TEXT("\nB   +2 VP   /   R1   /   Bring It Down");
    for (auto Profile : {LiveCoreProtocol::ECoreProfile::Core493, LiveCoreProtocol::ECoreProfile::Core494})
    {
        FTurnEndAwardsControl C;
        if (!C.Initialize(*this) || !TestTrue(TEXT("Waiting A sees B's disclosed awards, newest first"),
            C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State) == Both &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && C.State.Options.IsEmpty()))
        { return false; }
        const auto Previous = C.State.PublicPoints;
        C.Secondary->SetBoolField(TEXT("hidden"), true);
        TestTrue(TEXT("Even a named hidden row is omitted on a same-revision refresh"),
            C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State) == PrimaryOnly);
        FLiveCoreState Stale = C.State;
        Stale.PublicPoints = Previous;
        TestTrue(TEXT("The previous delivery cannot republish a hidden award"), TurnEndAwardsSummary(Stale).IsEmpty());
        const auto VisibleRows = C.Ledger->GetArrayField(TEXT("transactions"));
        const auto Redacted = MakeShared<FJsonObject>();
        for (const TCHAR* Name : {TEXT("player_id"), TEXT("transaction_id"), TEXT("battle_round"),
                                  TEXT("phase"), TEXT("amount"), TEXT("hidden")})
        { Redacted->SetField(Name, C.Secondary->TryGetField(Name)); }
        C.Ledger->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(Redacted), VisibleRows[1]});
        TestTrue(TEXT("A source-free redacted row preserves the independently visible award"),
            C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State) == PrimaryOnly);
        C.Ledger->SetArrayField(TEXT("transactions"), VisibleRows);
        C.Secondary->SetBoolField(TEXT("hidden"), false);
        for (const auto& Row : {C.Card, C.Choice})
        {
            Row->SetBoolField(TEXT("hidden"), true);
            TestTrue(TEXT("A secondary needs a disclosed card and choice"),
                C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State) == PrimaryOnly);
            Row->SetBoolField(TEXT("hidden"), false);
        }
        C.Secondary->SetNumberField(TEXT("amount"), 0);
        C.Ledger->SetNumberField(TEXT("victory_points"), 4);
        TestTrue(TEXT("Zero applied VP leaves only the primary award"),
            C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State) == PrimaryOnly);
        C.Assignment->SetStringField(TEXT("primary_mission_id"), TEXT("another-mission"));
        TestTrue(TEXT("No title from conflicting assignments"),
            C.Read(TEXT("player-a"), Profile) && TurnEndAwardsSummary(C.State).IsEmpty());
        C.Assignment->SetStringField(TEXT("primary_mission_id"), TEXT("primary-outmaneuver"));
        C.State.SessionRevision = -1;
        TestTrue(TEXT("B sees a fresh copy in B's own projection"),
            C.Read(TEXT("player-b"), Profile) && TurnEndAwardsSummary(C.State) == PrimaryOnly);
        for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bUnknown, &FLiveCoreState::bCanReconcile,
                          &FLiveCoreState::bHandoffPending, &FLiveCoreState::bDisplayDeclineSnapshot})
        {
            Stale = C.State;
            Stale.*Flag = true;
            TestTrue(TEXT("Sync, handoff and uncertainty hide awards"), TurnEndAwardsSummary(Stale).IsEmpty());
        }
        Stale = C.State;
        Stale.ViewerPlayerId = TEXT("player-a");
        TestTrue(TEXT("Viewer change hides awards"), TurnEndAwardsSummary(Stale).IsEmpty());
        Stale = C.State;
        Stale.SessionId = TEXT("another-session");
        TestTrue(TEXT("A new game hides the previous awards"), TurnEndAwardsSummary(Stale).IsEmpty());
        Stale = C.State;
        ++Stale.SessionRevision;
        TestTrue(TEXT("A command receipt alone cannot advance awards"), TurnEndAwardsSummary(Stale).IsEmpty());
        Stale = C.State;
        Stale.DecisionPresentation = ELiveCoreDecisionPresentation::GameComplete;
        TestTrue(TEXT("A terminal result never mixes with running awards"), TurnEndAwardsSummary(Stale).IsEmpty());
        LiveCoreProtocol::InvalidateProjectionPresentation(C.State);
        TestTrue(TEXT("Projection invalidation drops awards"), !C.State.PublicPoints && TurnEndAwardsSummary(C.State).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMalformedAwardsTest,
    "Warhammer.LiveCore.Unit.Inspection.MalformedAwards", LiveSessionTestFlags)
bool FLiveCoreMalformedAwardsTest::RunTest(const FString&)
{
    using namespace Warhammer::LiveCore;
    FTurnEndAwardsControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("Initial visible awards"), C.Read() && !TurnEndAwardsSummary(C.State).IsEmpty()))
    { return false; }
    const FString Balances = PublicPointsSummary(C.State);
    const auto Reject = [&](const TCHAR* FieldName, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = C.Primary->TryGetField(FieldName);
        if (Bad) { C.Primary->SetField(FieldName, Bad); }
        else { C.Primary->RemoveField(FieldName); }
        TestTrue(TEXT("Inconsistent detail must not replace totals or affect the pending request"),
            C.Read() && TurnEndAwardsSummary(C.State).IsEmpty() && PublicPointsSummary(C.State) == Balances &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && C.State.Options.IsEmpty());
        C.Primary->SetField(FieldName, Saved);
    };
    Reject(TEXT("hidden"), nullptr);
    Reject(TEXT("hidden"), MakeShared<FJsonValueString>(TEXT("false")));
    Reject(TEXT("transaction_id"), MakeShared<FJsonValueString>(TEXT("tx-secondary")));
    Reject(TEXT("player_id"), MakeShared<FJsonValueString>(TEXT("player-a")));
    Reject(TEXT("battle_round"), MakeShared<FJsonValueNumber>(3));
    Reject(TEXT("amount"), MakeShared<FJsonValueString>(TEXT("4")));
    for (double Invalid : {-1.0, 1.25, 3.0, 2147483648.0})
    { Reject(TEXT("amount"), MakeShared<FJsonValueNumber>(Invalid)); }
    TestTrue(TEXT("A fresh valid ledger restores the display"), C.Read() && !TurnEndAwardsSummary(C.State).IsEmpty());
    C.Primary->SetStringField(TEXT("source_id"), TEXT("unknown-source"));
    TestTrue(TEXT("Titles come only from explicitly supported mission pairs"),
        C.Read() && TurnEndAwardsSummary(C.State) == TEXT("Recent turn-end awards\nB   +2 VP   /   R1   /   Bring It Down"));
    C.Secondary->SetStringField(TEXT("scoring_timing"), TEXT("another-window"));
    TestTrue(TEXT("Unrelated timing is omitted"), C.Read() && TurnEndAwardsSummary(C.State).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePublicPointsLifetimeTest,
    "Warhammer.LiveCore.Unit.Inspection.PublicPointsLifetime", LiveSessionTestFlags)
bool FLiveCorePublicPointsLifetimeTest::RunTest(const FString& Parameters)
{
    using Warhammer::LiveCore::PublicPointsSummary;
    FPublicPointsControl C;
    if (!C.Initialize(*this)) { return false; }
    const auto PlayerB = C.View->GetArrayField(TEXT("public_victory_point_ledgers"))[1]->AsObject();
    PlayerB->SetNumberField(TEXT("victory_points"), 4);
    if (!TestTrue(TEXT("Initial A view"), C.Read() && C.State.PublicPoints.IsSet())) { return false; }
    const auto Previous = C.State.PublicPoints;
    PlayerB->SetNumberField(TEXT("victory_points"), 8);
    TestTrue(TEXT("Refresh replaces balances even at the same revision"), C.Read() &&
        PublicPointsSummary(C.State).Equals(TEXT("A   0 CP   0 VP      B   0 CP   8 VP"), ESearchCase::CaseSensitive));
    FLiveCoreState Stale = C.State;
    Stale.PublicPoints = Previous;
    TestTrue(TEXT("Old delivery remains hidden"), PublicPointsSummary(Stale).IsEmpty());
    Stale = C.State;
    ++Stale.SessionRevision;
    TestTrue(TEXT("A receipt cannot refresh the prior balances"), PublicPointsSummary(Stale).IsEmpty());
    ++Stale.ProjectionRevision;
    TestTrue(TEXT("Balances are bound to their own revision"), PublicPointsSummary(Stale).IsEmpty());
    Stale = C.State;
    Stale.SessionId = TEXT("other-session");
    TestTrue(TEXT("Different session hides balances"), PublicPointsSummary(Stale).IsEmpty());
    Stale = C.State;
    Stale.ViewerPlayerId = TEXT("player-b");
    TestTrue(TEXT("Viewer change cannot reuse A's balances"), PublicPointsSummary(Stale).IsEmpty());
    for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bUnknown, &FLiveCoreState::bCanReconcile,
                      &FLiveCoreState::bDisplayDeclineSnapshot, &FLiveCoreState::bHandoffPending})
    {
        Stale = C.State;
        Stale.*Flag = true;
        TestTrue(TEXT("No points while syncing, uncertain or behind the curtain"), PublicPointsSummary(Stale).IsEmpty());
    }
    LiveCoreProtocol::InvalidateProjectionPresentation(C.State);
    TestTrue(TEXT("Invalidation drops the DTO and hides its line"), !C.State.PublicPoints.IsSet() &&
        PublicPointsSummary(C.State).IsEmpty());
    TestFalse(TEXT("A's old response cannot supply B's totals"), C.Read(TEXT("player-b")));
    C.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    PlayerB->SetNumberField(TEXT("victory_points"), 9);
    C.State.SessionRevision = -1;
    if (!TestTrue(TEXT("Waiting B view with its own delivery"), C.Read(TEXT("player-b")) &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor)) { return false; }
    TestEqual(TEXT("Same A/B labels in the opposite view"), PublicPointsSummary(C.State),
        FString(TEXT("A   0 CP   0 VP      B   0 CP   9 VP")));
    return true;
}

namespace
{
// Synthetic complete game derived from the historical 49.3 examples. The lifecycle
// payload contains the public fields the client consumes. No service is contacted.
struct FFinalScoreControl
{
    TSharedPtr<FJsonObject> Metadata, Envelope, View, Payload, OriginalRequest;
    FString Viewer, GameId, Error;
    LiveCoreProtocol::FMetadata Parsed;
    TOptional<LiveCoreProtocol::FCompletedView> Completed;
    FLiveCoreState State;

    bool Initialize(FAutomationTestBase& Test, const TCHAR* Player = TEXT("player-a"))
    {
        FString Text;
        E01::FReadError ReadError;
        const FString Draw = TEXT(R"({
            "result_id":"final-scoring:ui-contract-initial:round-05","game_id":"ui-contract-initial",
            "battle_round":5,"game_length_battle_rounds":5,
            "final_scores":[{"player_id":"player-a","victory_points":0},{"player_id":"player-b","victory_points":0}],
            "scoring_audit":{"player_scores":[
                {"player_id":"player-b","victory_points":0,"raw_victory_points":0},
                {"player_id":"player-a","victory_points":0,"raw_victory_points":0}]},
            "winner_player_ids":["player-a","player-b"],"is_draw":true
        })");
        if (!LoadRuntimeMetadataControl(Test, Text) || !E01::ParseObject(Text, Metadata, ReadError) ||
            !LoadSelected(Test, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text) ||
            !E01::ParseObject(Text, View, ReadError) || !E01::ParseObject(Draw, Payload, ReadError))
        { Test.AddError(TEXT("Invalid synthetic final score control.")); return false; }
        Test.AddInfo(TEXT("Synthetic 49.4 player metadata and completed projection parser control."));
        Viewer = Player;
        GameId = View->GetStringField(TEXT("game_id"));
        State.bHasSession = true;
        State.SessionId = Metadata->GetStringField(TEXT("session_id"));
        State.ViewerPlayerId = Viewer;
        Metadata->SetStringField(TEXT("game_id"), GameId);
        Metadata->SetStringField(TEXT("session_state"), TEXT("terminal"));
        Metadata->SetNumberField(TEXT("session_revision"), 407);
        Metadata->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
        Metadata->SetField(TEXT("projection_state_hash"), View->TryGetField(TEXT("projection_state_hash")));
        const auto Visibility = Metadata->GetObjectField(TEXT("visibility"));
        Visibility->SetStringField(TEXT("role"), TEXT("player"));
        Visibility->SetStringField(TEXT("player_id"), Viewer);
        Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), false);
        Visibility->SetBoolField(TEXT("may_submit_decision"), true);
        Visibility->SetBoolField(TEXT("omniscient"), false);
        const auto Reason = MakeShared<FJsonObject>();
        Reason->SetStringField(TEXT("code"), TEXT("game_complete"));
        Reason->SetStringField(TEXT("message"), TEXT("Game ended after configured battle rounds."));
        Metadata->SetObjectField(TEXT("terminal_reason"), Reason);
        const auto Status = Metadata->GetObjectField(TEXT("lifecycle_status"));
        Status->SetStringField(TEXT("stage"), TEXT("complete"));
        Status->SetStringField(TEXT("status_kind"), TEXT("terminal"));
        Status->SetField(TEXT("message"), Reason->TryGetField(TEXT("message")));
        Status->SetObjectField(TEXT("payload"), Payload);

        OriginalRequest = View->GetObjectField(TEXT("pending_decision"));
        View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetField(
            TEXT("request_id"), MakeShared<FJsonValueNull>());
        View->SetStringField(TEXT("viewer_player_id"), Viewer);
        View->SetStringField(TEXT("stage"), TEXT("complete"));
        View->SetNumberField(TEXT("battle_round"), 5);
        View->SetField(TEXT("current_setup_step"), MakeShared<FJsonValueNull>());
        View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
        Envelope = MakeShared<FJsonObject>();
        Envelope->SetStringField(TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities"));
        Envelope->SetStringField(TEXT("visibility_role"), TEXT("player"));
        Envelope->SetNumberField(TEXT("retention_limit"), 4096);
        Envelope->SetNumberField(TEXT("revision_retention_limit"), 128);
        for (const TCHAR* Key : {TEXT("session_id"), TEXT("game_id"), TEXT("session_revision"),
                                 TEXT("projection_state_hash"), TEXT("event_cursor")})
        { Envelope->SetField(Key, Metadata->TryGetField(Key)); }
        Envelope->SetObjectField(TEXT("projection"), View);
        return true;
    }

    bool ReadMetadata()
    {
        return LiveCoreProtocol::ReadExistingSession(Serialize(Metadata.ToSharedRef()), State.SessionId, Parsed, Error, Viewer);
    }

    bool ReadView()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Envelope.ToSharedRef()), State.SessionId, State, Error,
            Viewer, GameId, nullptr, &Completed);
    }

    bool Bind()
    {
        return Completed.IsSet() && Parsed.FinalResult.IsSet() &&
            LiveCoreProtocol::BindFinalResult(State, Completed.GetValue(), Parsed.FinalResult.GetValue(), Error);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFinalBoardTest,
    "Warhammer.LiveCore.Unit.Core49.FinalBoard", LiveSessionTestFlags)
bool FLiveCoreFinalBoardTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FString Text;
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Root;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text) ||
        !E01::ParseObject(Text, Root, Error)) { AddError(TEXT("Missing model fixture.")); return false; }
    const auto Battle = Root->GetObjectField(TEXT("projection"));
    const auto Models = Battle->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const FString Id(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Card = Battle->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Id);
    const auto Unit = Battle->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Card->GetStringField(TEXT("unit_instance_id")));
    Card->SetNumberField(TEXT("wounds_remaining"), 1);
    for (const TCHAR* Viewer : {TEXT("player-a"), TEXT("player-b")})
    {
        FFinalScoreControl C;
        if (!C.Initialize(*this, Viewer)) { return false; }
        C.View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->SetObjectField(TEXT("models_by_id"), Models);
        for (const TCHAR* Key : {TEXT("model_display_by_id"), TEXT("unit_display_by_id")})
        { C.View->SetObjectField(Key, Battle->GetObjectField(Key)); }
        auto Inspect = [&]()
        {
            if (!C.ReadView()) { AddError(C.Error); return FString(); }
            TestTrue(TEXT("A terminal projection alone exposes no inspector or units"),
                !CanInspect(C.State) && PlacedUnitRows(C.State).IsEmpty());
            if (!C.ReadMetadata() || !C.Bind()) { AddError(C.Error); return FString(); }
            const int32 Index = C.State.Models.IndexOfByPredicate([&](const FLiveCoreModel& M)
            { return M.Id.Equals(Id, ESearchCase::CaseSensitive); });
            return ModelSummary(C.State, Index);
        };
        TestTrue(TEXT("Final viewer sees public wounds"), Inspect().Contains(TEXT("Wounds   1 of 2 remaining")));
        TestTrue(TEXT("Both final squads can be inspected without offering an action"),
            PlacedUnitRows(C.State).Num() == 2 && C.State.Options.IsEmpty() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete);
        for (const auto& Row : {Unit, Card})
        {
            const auto Redaction = Row->GetObjectField(TEXT("redaction"));
            Redaction->SetBoolField(TEXT("hidden"), true);
            TestFalse(TEXT("Redacted final card discloses no wounds"), Inspect().Contains(TEXT("Wounds")));
            TestTrue(TEXT("Incomplete final membership suppresses the roster"), PlacedUnitRows(C.State).IsEmpty());
            Redaction->SetBoolField(TEXT("hidden"), false);
        }
        TestTrue(TEXT("A new verified result restores both rows"), !Inspect().IsEmpty() && PlacedUnitRows(C.State).Num() == 2);
        C.State.bHandoffPending = true;
        TestTrue(TEXT("Curtain conceals completed units"), !CanInspect(C.State) && PlacedUnitRows(C.State).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFinalScoresTest,
    "Warhammer.LiveCore.Unit.Core49.FinalScores", LiveSessionTestFlags)
bool FLiveCoreFinalScoresTest::RunTest(const FString& Parameters)
{
    using Warhammer::LiveCore::FinalResultSummary;
    using Warhammer::LiveCore::PublicPointsSummary;
    for (bool bPlayerB : {false, true})
    {
        FFinalScoreControl C;
        if (!C.Initialize(*this, bPlayerB ? TEXT("player-b") : TEXT("player-a"))) { return false; }
        C.State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
        C.State.RequestId = C.OriginalRequest->GetStringField(TEXT("request_id"));
        C.State.RequestType = C.OriginalRequest->GetStringField(TEXT("decision_type"));
        C.State.Options.AddDefaulted();
        if (!TestTrue(TEXT("A draw binds to the player's completed board"), C.ReadMetadata() && C.ReadView() &&
            C.Bind() && C.State.FinalResult.IsSet())) { return false; }
        TestTrue(TEXT("No actionable decision remains"), C.State.DecisionPresentation == ELiveCoreDecisionPresentation::GameComplete &&
            C.State.Options.IsEmpty() && C.State.RequestId.IsEmpty() && C.State.RequestType.IsEmpty() &&
            Warhammer::LiveCore::CanInspect(C.State));
        TestEqual(TEXT("Final result leaves the player heading unchanged"), C.State.PlayerHeader(),
            FString(bPlayerB ? TEXT("PLAYER B") : TEXT("PLAYER A")));
        TestTrue(TEXT("Core supplies both player IDs on a draw"), C.State.FinalResult->bDraw &&
            C.State.FinalResult->WinnerPlayerIds.Num() == 2 && C.State.FinalResult->BattleRound == 5);
        TestEqual(TEXT("Zero final scores are available"), FinalResultSummary(C.State), FString(TEXT("Draw    /    Final VP    A 0    B 0")));

        // Give the viewer the larger raw ledger balance and the opponent the win.
        const auto Ledgers = C.View->GetArrayField(TEXT("public_victory_point_ledgers"));
        auto Scores = C.Payload->GetArrayField(TEXT("final_scores"));
        if (!TestTrue(TEXT("Both players have a VP row"), Ledgers.Num() == 2 && Scores.Num() == 2)) { return false; }
        const FString Winner = bPlayerB ? TEXT("player-a") : TEXT("player-b");
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const bool bWinner = Scores[Index]->AsObject()->GetStringField(TEXT("player_id")) == Winner;
            Ledgers[Index]->AsObject()->SetNumberField(TEXT("victory_points"), bWinner ? 48 : 54);
            Scores[Index]->AsObject()->SetNumberField(TEXT("victory_points"), bWinner ? 48 : 40);
        }
        const auto Audit = C.Payload->GetObjectField(TEXT("scoring_audit"))->GetArrayField(TEXT("player_scores"));
        for (const auto& Entry : Audit)
        {
            const bool bWinner = Entry->AsObject()->GetStringField(TEXT("player_id")) == Winner;
            Entry->AsObject()->SetNumberField(TEXT("victory_points"), bWinner ? 48 : 40);
            Entry->AsObject()->SetNumberField(TEXT("raw_victory_points"), bWinner ? 48 : 54);
        }
        Scores.Swap(0, 1);
        C.Payload->SetArrayField(TEXT("final_scores"), Scores);
        C.Payload->SetArrayField(TEXT("winner_player_ids"), {MakeShared<FJsonValueString>(Winner)});
        C.Payload->SetBoolField(TEXT("is_draw"), false);
        if (!TestTrue(TEXT("A new delivery drops the old result before binding"), C.ReadView() &&
            !C.State.FinalResult.IsSet() && PublicPointsSummary(C.State).IsEmpty() && C.ReadMetadata() && C.Bind()))
        { return false; }
        const FString Expected = bPlayerB ? TEXT("Player A wins    /    Final VP    A 48    B 40")
                                          : TEXT("Player B wins    /    Final VP    A 40    B 48");
        TestEqual(TEXT("Match final score rows by player ID"), FinalResultSummary(C.State), Expected);
        TestEqual(TEXT("The HUD replaces raw VP with the final result"), PublicPointsSummary(C.State), Expected);
        for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bUnknown, &FLiveCoreState::bCanReconcile,
                          &FLiveCoreState::bDisplayDeclineSnapshot, &FLiveCoreState::bHandoffPending})
        {
            C.State.*Flag = true;
            TestTrue(TEXT("No final or raw score during uncertainty or handoff"), PublicPointsSummary(C.State).IsEmpty());
            C.State.*Flag = false;
        }
        C.State.ViewerPlayerId = Winner;
        TestTrue(TEXT("Switching players hides the previous result"), PublicPointsSummary(C.State).IsEmpty());
        C.State.ViewerPlayerId = C.Viewer;
        ++C.State.SessionRevision;
        TestTrue(TEXT("A newer receipt hides the previous result"), PublicPointsSummary(C.State).IsEmpty());
        --C.State.SessionRevision;
        ++C.State.ProjectionVersion;
        TestTrue(TEXT("A different delivery hides the old result"), PublicPointsSummary(C.State).IsEmpty());
        LiveCoreProtocol::InvalidateProjectionPresentation(C.State);
        TestTrue(TEXT("Invalidation clears the completed game"), !C.State.FinalResult.IsSet() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && PublicPointsSummary(C.State).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFinalMetadataTest,
    "Warhammer.LiveCore.Unit.Core49.FinalMetadata", LiveSessionTestFlags)
bool FLiveCoreFinalMetadataTest::RunTest(const FString& Parameters)
{
    FFinalScoreControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("Initial final metadata"), C.ReadMetadata() && C.Parsed.FinalResult.IsSet()))
    { return false; }
    auto Reject = [&](const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Invalid)
    {
        const auto Good = Object->TryGetField(Key);
        if (Invalid.IsValid()) { Object->SetField(Key, Invalid); } else { Object->RemoveField(Key); }
        LiveCoreProtocol::FMetadata Unexpected;
        FString Error;
        TestTrue(FString(TEXT("Reject malformed final metadata field ")) + Key,
            !LiveCoreProtocol::ReadExistingSession(Serialize(C.Metadata.ToSharedRef()), C.State.SessionId, Unexpected, Error) &&
            !Error.IsEmpty() && !Unexpected.FinalResult.IsSet());
        Object->SetField(Key, Good);
    };
    const auto Status = C.Metadata->GetObjectField(TEXT("lifecycle_status"));
    const auto Reason = C.Metadata->GetObjectField(TEXT("terminal_reason"));
    const auto Scores = C.Payload->GetArrayField(TEXT("final_scores"));
    const auto Row = Scores[0]->AsObject();
    const auto Winners = C.Payload->GetArrayField(TEXT("winner_player_ids"));
    for (const TCHAR* Wrong : {TEXT("active"), TEXT("closed"), TEXT("created")})
    { Reject(C.Metadata, TEXT("session_state"), MakeShared<FJsonValueString>(Wrong)); }
    Reject(C.Metadata->GetObjectField(TEXT("visibility")), TEXT("player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Reject(C.Metadata, TEXT("projection_state_hash"), MakeShared<FJsonValueString>(TEXT("not-a-checkpoint")));
    Reject(C.Metadata, TEXT("terminal_reason"), nullptr);
    Reject(Reason, TEXT("code"), MakeShared<FJsonValueString>(TEXT("session_closed")));
    Reject(Reason, TEXT("message"), MakeShared<FJsonValueString>(TEXT("Different terminal reason")));
    Reject(Status, TEXT("status_kind"), MakeShared<FJsonValueString>(TEXT("unsupported")));
    Reject(Status, TEXT("stage"), MakeShared<FJsonValueString>(TEXT("battle")));
    for (const TCHAR* Key : {TEXT("actor_id"), TEXT("decision_type"), TEXT("pending_request_id")})
    { Reject(Status, Key, MakeShared<FJsonValueString>(TEXT("still-pending"))); }
    Reject(Status, TEXT("payload"), MakeShared<FJsonValueNull>());
    Reject(C.Payload, TEXT("game_id"), MakeShared<FJsonValueString>(C.GameId.ToUpper()));
    Reject(C.Payload, TEXT("battle_round"), MakeShared<FJsonValueNumber>(4));
    Reject(C.Payload, TEXT("game_length_battle_rounds"), nullptr);
    Reject(C.Payload, TEXT("is_draw"), MakeShared<FJsonValueBoolean>(false));
    Reject(C.Payload, TEXT("is_draw"), MakeShared<FJsonValueNumber>(1));
    Reject(C.Payload, TEXT("winner_player_ids"), nullptr);
    Reject(C.Payload, TEXT("winner_player_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Winners[0], Winners[0]}));
    Reject(C.Payload, TEXT("winner_player_ids"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{Winners[0], MakeShared<FJsonValueString>(TEXT("player-c"))}));
    const auto Audit = C.Payload->GetObjectField(TEXT("scoring_audit"));
    const auto Lines = Audit->GetArrayField(TEXT("player_scores"));
    Reject(C.Payload, TEXT("result_id"), MakeShared<FJsonValueString>(TEXT(" ")));
    Reject(C.Payload, TEXT("scoring_audit"), nullptr);
    Reject(Audit, TEXT("player_scores"), nullptr);
    Reject(Audit, TEXT("player_scores"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Lines[1], Lines[1]}));
    Reject(Lines[0]->AsObject(), TEXT("victory_points"), MakeShared<FJsonValueNumber>(1));
    Reject(Lines[1]->AsObject(), TEXT("raw_victory_points"), nullptr);
    Reject(C.Payload, TEXT("final_scores"), nullptr);
    Reject(C.Payload, TEXT("final_scores"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Scores[0]}));
    Reject(C.Payload, TEXT("final_scores"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Scores[0], Scores[0]}));
    Reject(Row, TEXT("player_id"), MakeShared<FJsonValueString>(TEXT("PLAYER-A")));
    Reject(Row, TEXT("victory_points"), nullptr);
    Reject(Row, TEXT("victory_points"), MakeShared<FJsonValueString>(TEXT("0")));
    Reject(Row, TEXT("victory_points"), MakeShared<FJsonValueNumber>(1)); // Not a draw
    Reject(Row, TEXT("victory_points"), MakeShared<FJsonValueBoolean>(true));
    for (double Invalid : {-1.0, 0.5, 2147483648.0})
    { Reject(Row, TEXT("victory_points"), MakeShared<FJsonValueNumber>(Invalid)); }
    Row->SetNumberField(TEXT("victory_points"), 1);
    C.Payload->SetBoolField(TEXT("is_draw"), false);
    C.Payload->SetArrayField(TEXT("winner_player_ids"), {Winners[0]});
    TestFalse(TEXT("Changed winner and scores disagree with unchanged audit"), C.ReadMetadata());
    Lines[1]->AsObject()->SetNumberField(TEXT("victory_points"), 1);
    TestFalse(TEXT("Final VP cannot exceed the raw balance"), C.ReadMetadata());
    Lines[1]->AsObject()->SetNumberField(TEXT("raw_victory_points"), 1);
    TestTrue(TEXT("A legitimate one point win"), C.ReadMetadata());
    C.Metadata->SetStringField(TEXT("session_state"), TEXT("active"));
    C.Metadata->SetField(TEXT("terminal_reason"), MakeShared<FJsonValueNull>());
    TestFalse(TEXT("An active label cannot disguise a terminal status"), C.ReadMetadata());
    Status->SetStringField(TEXT("stage"), TEXT("setup"));
    Status->SetStringField(TEXT("status_kind"), TEXT("advanced"));
    Status->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
    Status->SetField(TEXT("payload"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Active metadata remains supported and replaces old results"), C.ReadMetadata() && !C.Parsed.FinalResult.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFinalProjectionTest,
    "Warhammer.LiveCore.Unit.Core49.FinalProjection", LiveSessionTestFlags)
bool FLiveCoreFinalProjectionTest::RunTest(const FString& Parameters)
{
    FFinalScoreControl C;
    if (!C.Initialize(*this) || !TestTrue(TEXT("Final metadata"), C.ReadMetadata() && C.Parsed.FinalResult.IsSet()))
    { return false; }
    TestFalse(TEXT("The ordinary projection reader cannot publish an unpaired result"), LiveCoreProtocol::ReadProjection(
        Serialize(C.Envelope.ToSharedRef()), C.State.SessionId, C.State, C.Error, C.Viewer, C.GameId));
    auto Reject = [&](const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Invalid)
    {
        const auto Good = Object->TryGetField(Key);
        Object->SetField(Key, Invalid);
        TestTrue(FString(TEXT("Reject inconsistent complete projection field ")) + Key,
            !C.ReadView() && !C.Error.IsEmpty() && !C.State.FinalResult.IsSet() && C.State.ProjectionVersion == 0);
        Object->SetField(Key, Good);
    };
    Reject(C.Envelope, TEXT("game_id"), MakeShared<FJsonValueString>(C.GameId.ToUpper()));
    Reject(C.View, TEXT("projection_state_hash"), MakeShared<FJsonValueString>(FString::ChrN(64, TEXT('1'))));
    Reject(C.View, TEXT("viewer_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Reject(C.View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-a")));
    Reject(C.View, TEXT("current_setup_step"), MakeShared<FJsonValueString>(TEXT("select_secondary_missions")));
    Reject(C.View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("fight")));
    Reject(C.View, TEXT("pending_decision"), MakeShared<FJsonValueObject>(C.OriginalRequest));
    Reject(C.View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction")),
        TEXT("request_id"), C.OriginalRequest->TryGetField(TEXT("request_id")));
    Reject(C.View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Reject(C.View, TEXT("nested_interaction_requests"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(C.OriginalRequest)}));
    Reject(C.View, TEXT("player_ids"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueString>(TEXT("player-a")), MakeShared<FJsonValueString>(TEXT("player-a"))}));
    if (!TestTrue(TEXT("Completed board stays unavailable until paired"), C.ReadView() && C.Completed.IsSet() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable && !C.State.FinalResult.IsSet() &&
        !Warhammer::LiveCore::CanInspect(C.State) && Warhammer::LiveCore::PublicPointsSummary(C.State).IsEmpty()))
    { return false; }
    const auto Valid = C.Parsed.FinalResult.GetValue();
    auto Mismatch = [&](const TCHAR* Label, const FLiveCoreFinalResult& Other)
    {
        TestTrue(Label, !LiveCoreProtocol::BindFinalResult(C.State, C.Completed.GetValue(), Other, C.Error) &&
            !C.Error.IsEmpty() && !C.State.FinalResult.IsSet() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
    };
    auto Changed = Valid;
    ++Changed.RawVictoryA; Mismatch(TEXT("Raw A score differs from the projected ledger"), Changed);
    Changed = Valid; ++Changed.RawVictoryB; Mismatch(TEXT("Raw B score differs from the projected ledger"), Changed);
    C.State.PublicPoints.Reset();
    Mismatch(TEXT("Missing public ledger"), Valid);
    if (!TestTrue(TEXT("Restore current board"), C.ReadView())) { return false; }
    Changed = Valid; Changed.SessionId = Valid.SessionId.ToUpper(); Mismatch(TEXT("Different session"), Changed);
    Changed = Valid; Changed.ViewerPlayerId = TEXT("player-b"); Mismatch(TEXT("Different viewer"), Changed);
    Changed = Valid; Changed.GameId = Valid.GameId.ToUpper(); Mismatch(TEXT("Different game"), Changed);
    Changed = Valid; ++Changed.Revision; Mismatch(TEXT("Different revision"), Changed);
    Changed = Valid; --Changed.BattleRound; Mismatch(TEXT("Different round"), Changed);
    Changed = Valid; Changed.ProjectionHash = FString::ChrN(64, TEXT('1')); Mismatch(TEXT("Different hash"), Changed);
    Changed = Valid; Changed.ProjectionVersion = C.State.ProjectionVersion; Mismatch(TEXT("Already bound result"), Changed);
    ++C.State.ProjectionVersion;
    Mismatch(TEXT("Stale board delivery"), Valid);
    TestTrue(TEXT("Matching fresh reads recover"), C.ReadView() && C.Bind());
    C.View->SetStringField(TEXT("stage"), TEXT("battle"));
    C.View->SetStringField(TEXT("current_battle_phase"), TEXT("fight"));
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("No pending decision during battle does not imply completion"), C.ReadView() &&
        !C.Completed.IsSet() && !C.State.FinalResult.IsSet() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::NoPending);
    C.View->SetStringField(TEXT("stage"), TEXT("setup"));
    C.View->SetField(TEXT("current_battle_phase"), MakeShared<FJsonValueNull>());
    C.View->SetField(TEXT("active_player_id"), MakeShared<FJsonValueNull>());
    C.View->SetStringField(TEXT("current_setup_step"), TEXT("select_secondary_missions"));
    C.View->SetNumberField(TEXT("battle_round"), 0);
    C.View->SetObjectField(TEXT("pending_decision"), C.OriginalRequest);
    C.View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetField(
        TEXT("request_id"), C.OriginalRequest->TryGetField(TEXT("request_id")));
    TestTrue(TEXT("An ordinary setup projection still offers the supplied controls"), C.ReadView() &&
        !C.Completed.IsSet() && !C.State.FinalResult.IsSet() && !C.State.Options.IsEmpty() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        Warhammer::LiveCore::FinalResultSummary(C.State).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInspectorWoundsTest,
    "Warhammer.LiveCore.Unit.Inspection.VisibleWounds", LiveSessionTestFlags)
bool FLiveCoreInspectorWoundsTest::RunTest(const FString& Parameters)
{
    using Warhammer::LiveCore::ModelSummary;
    FString Text, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto P = Root->GetObjectField(TEXT("projection"));
    const FString Id(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Token = P->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(Id);
    const auto Detail = P->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Id);
    const auto Unit = P->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Token->GetStringField(TEXT("unit_instance_id")));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    auto Summary = [&]()
    {
        if (!LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error))
        { AddError(Error); return FString(); }
        const int32 Index = State.Models.IndexOfByPredicate([&](const FLiveCoreModel& M)
        { return M.Id.Equals(Id, ESearchCase::CaseSensitive); });
        return ModelSummary(State, Index);
    };
    Detail->SetNumberField(TEXT("wounds_remaining"), 1);
    TestTrue(TEXT("Placed opponent shows both public values"), Summary().Contains(TEXT("Wounds   1 of 2 remaining")));
    State.bHandoffPending = true;
    TestFalse(TEXT("Handoff suppresses inspection"), Summary().Contains(TEXT("Wounds")));
    State.bHandoffPending = false;
    P->SetStringField(TEXT("stage"), TEXT("setup"));
    TestFalse(TEXT("Setup values can be masked"), Summary().Contains(TEXT("Wounds")));
    P->SetStringField(TEXT("stage"), TEXT("battle"));
    for (const auto& Row : {Unit, Detail})
    {
        const auto Redaction = Row->GetObjectField(TEXT("redaction"));
        Redaction->SetBoolField(TEXT("hidden"), true);
        TestFalse(TEXT("Redaction clears an earlier value"), Summary().Contains(TEXT("Wounds")));
        Redaction->SetBoolField(TEXT("hidden"), false);
    }
    Detail->SetStringField(TEXT("model_instance_id"), Id.ToUpper());
    TestFalse(TEXT("Case changes break the join"), Summary().Contains(TEXT("Wounds")));
    Detail->SetStringField(TEXT("model_instance_id"), Id);
    for (double Value : {0.0, 1.5, 3.0})
    {
        Detail->SetNumberField(TEXT("wounds_remaining"), Value);
        TestFalse(TEXT("Invalid live count is omitted"), Summary().Contains(TEXT("Wounds")));
    }
    Detail->SetNumberField(TEXT("wounds_remaining"), 2);
    TestTrue(TEXT("Refresh replaces the count"), Summary().Contains(TEXT("Wounds   2 of 2 remaining")));
    Token->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestFalse(TEXT("A retained pose supplies no inspector values"), Summary().Contains(TEXT("Wounds")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreObjectiveProjectionTest,
    "Warhammer.LiveCore.Unit.Inspection.ObjectiveProjection", LiveSessionTestFlags)
bool FLiveCoreObjectiveProjectionTest::RunTest(const FString& Parameters)
{
    // Selected public objective inventory inside a synthetic session envelope.
    FString Text, Error;
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root, Example;
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text) || !E01::ParseObject(Text, Root, ReadError) ||
        !LoadSelected(*this, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text) ||
        !E01::ParseObject(Text, Example, ReadError))
    { AddError(TEXT("Invalid objective projection control.")); return false; }
    const auto Markers = Example->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("objectives_by_id"));
    Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))
        ->GetObjectField(TEXT("authoritative"))->SetObjectField(TEXT("objectives_by_id"), Markers);
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Id(TEXT("take-and-hold-vs-purge-the-foe-layout-3-attacker-home-01"));
    const auto Marker = Markers->GetObjectField(Id);
    FLiveCoreState State;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error); };
    if (!TestTrue(TEXT("Six projected markers and no placed models"),
        Read() && State.Objectives.Num() == 6 && State.Models.IsEmpty())) { return false; }
    const auto* Home = State.Objectives.FindByPredicate([&](const FLiveCoreObjective& Row)
        { return Row.Id.Equals(Id, ESearchCase::CaseSensitive); });
    if (!TestTrue(TEXT("Exact role and position with radius from the issued diameter"),
        Home && Home->Role.Equals(TEXT("attacker_home"), ESearchCase::CaseSensitive) &&
        Home->PositionInches.Equals(FVector(10.74, 49.92, 0), 1.e-9) &&
        FMath::IsNearlyEqual(Home->RadiusInches, 20.0 / 25.4, 1.e-9))) { return false; }

    const uint64 Delivery = State.ProjectionVersion;
    auto Reject = [&](const TCHAR* Field, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Original = Marker->TryGetField(Field);
        if (Value.IsValid()) { Marker->SetField(Field, Value); } else { Marker->RemoveField(Field); }
        TestTrue(Field, !Read() && !Error.IsEmpty() && State.ProjectionVersion == Delivery && State.Objectives.Num() == 6);
        Marker->SetField(Field, Original);
    };
    Reject(TEXT("entity_kind"), MakeShared<FJsonValueString>(TEXT("model")));
    Reject(TEXT("objective_id"), MakeShared<FJsonValueString>(Id.ToUpper()));
    Reject(TEXT("objective_role"), nullptr);
    Reject(TEXT("objective_role"), MakeShared<FJsonValueBoolean>(true));
    Reject(TEXT("objective_role"), MakeShared<FJsonValueString>(TEXT("central\nspoof")));
    Reject(TEXT("position"), MakeShared<FJsonValueNull>());
    Reject(TEXT("marker_diameter_inches"), MakeShared<FJsonValueBoolean>(true));
    Reject(TEXT("marker_diameter_inches"), MakeShared<FJsonValueNumber>(0.0));
    Reject(TEXT("marker_diameter_inches"), MakeShared<FJsonValueNumber>(-1.0));
    Markers->SetObjectField(TEXT("another-key"), Marker);
    TestTrue(TEXT("A second key cannot claim the same issued ID"), !Read() && State.ProjectionVersion == Delivery);
    Markers->RemoveField(TEXT("another-key"));
    TestTrue(TEXT("Restoring the control publishes one new delivery"), Read() && State.ProjectionVersion == Delivery + 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlacedUnitProjectionTest,
    "Warhammer.LiveCore.Unit.Inspection.PlacedUnitProjection", LiveSessionTestFlags)
bool FLiveCorePlacedUnitProjectionTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FString Text, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto P = Root->GetObjectField(TEXT("projection"));
    const FString Id(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Model = P->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(Id);
    const auto Detail = P->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Id);
    const FString UnitId = Model->GetStringField(TEXT("unit_instance_id"));
    const auto Unit = P->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(UnitId);
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    auto Read = [&]()
    {
        if (!LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error))
        { AddError(Error); return TArray<FPlacedUnitRow>(); }
        return PlacedUnitRows(State);
    };
    const auto Rows = Read();
    if (!TestTrue(TEXT("Two placed units, no reserve rows"), Rows.Num() == 2 && Rows[0].Members.Num() == 5 &&
        Rows[1].Members.Num() == 5 && State.UnplacedModelCount == 4)) { return false; }
    TestEqualSensitive(TEXT("First owner"), Rows[0].OwnerPlayerId, FString(TEXT("player-a")));
    TestEqualSensitive(TEXT("Other player's exact unit"), Rows[1].UnitId, UnitId);
    TestEqualSensitive(TEXT("Exact first member"), Rows[1].ModelIds[0], Id);
    auto Members = Unit->GetArrayField(TEXT("model_instance_ids"));
    Members.Add(MakeShared<FJsonValueString>(Rows[0].ModelIds[0]));
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    TestTrue(TEXT("A second unit claiming a visible model hides all rows"), Read().IsEmpty() && State.Models.Num() == 10);
    Members.Last() = MakeShared<FJsonValueString>(Id + TEXT("BAD_SUFFIX"));
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    const FString WithZero = Serialize(Root.ToSharedRef()).Replace(TEXT("BAD_SUFFIX"), TEXT("\\u0000extra"));
    TestTrue(TEXT("Embedded zero cannot alias a real model"),
        LiveCoreProtocol::ReadProjection(WithZero, State.SessionId, State, Error) &&
        PlacedUnitRows(State).IsEmpty() && State.Models.Num() == 10);
    Members.RemoveAt(Members.Num() - 1);
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    const auto Reserve = P->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("army-alpha:deep-strike-unit"));
    auto ReserveMembers = Reserve->GetArrayField(TEXT("model_instance_ids"));
    if (!TestFalse(TEXT("Reserve fixture has members"), ReserveMembers.IsEmpty())) { return false; }
    const FString ReserveId = ReserveMembers[0]->AsString();
    const auto ReserveCard = P->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(ReserveId);
    ReserveCard->SetStringField(TEXT("model_instance_id"), Id);
    TestTrue(TEXT("A second visible model card claiming a placed ID hides all rows"),
        Read().IsEmpty() && State.Models.Num() == 10);
    ReserveCard->SetStringField(TEXT("model_instance_id"), ReserveId);
    const FString ReserveUnitId = ReserveCard->GetStringField(TEXT("unit_instance_id"));
    ReserveCard->SetStringField(TEXT("unit_instance_id"), UnitId);
    TestTrue(TEXT("Reserve card claiming a placed unit"), Read().IsEmpty() && State.Models.Num() == 10);
    ReserveCard->SetStringField(TEXT("unit_instance_id"), ReserveUnitId);
    const auto ReserveToken = P->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(ReserveId);
    ReserveToken->SetStringField(TEXT("unit_instance_id"), UnitId);
    TestTrue(TEXT("Unplaced battlefield member claiming a placed unit"), Read().IsEmpty() && State.Models.Num() == 10);
    ReserveToken->SetStringField(TEXT("unit_instance_id"), ReserveUnitId);
    const FString ReserveRules = ReserveToken->GetStringField(TEXT("rules_unit_instance_id"));
    ReserveToken->SetStringField(TEXT("rules_unit_instance_id"), Rows[0].UnitId);
    TestTrue(TEXT("Reserve rules member claiming a placed squad"), Read().IsEmpty() && State.Models.Num() == 10);
    ReserveToken->SetStringField(TEXT("rules_unit_instance_id"), ReserveRules);
    TestEqual(TEXT("Restored reserve identity restores both squads"), Read().Num(), 2);
    ReserveMembers.Add(MakeShared<FJsonValueString>(Rows[0].ModelIds[0]));
    Reserve->SetArrayField(TEXT("model_instance_ids"), ReserveMembers);
    TestTrue(TEXT("Reserve claim on a placed member also hides all rows"), Read().IsEmpty() && State.Models.Num() == 10);
    ReserveMembers.RemoveAt(ReserveMembers.Num() - 1);
    Reserve->SetArrayField(TEXT("model_instance_ids"), ReserveMembers);
    TestTrue(TEXT("Same revision refresh drops the old indices"),
        Read().Num() == 2 && InspectPlacedUnit(State, Rows[1], INDEX_NONE) == INDEX_NONE);

    Model->SetStringField(TEXT("state"), TEXT("destroyed"));
    const auto Reduced = Read();
    TestTrue(TEXT("Destroyed member with retained pose is excluded"), Reduced.Num() == 2 &&
        Reduced[1].Members.Num() == 4 && !Reduced[1].ModelIds.Contains(Id));
    auto Aliased = Members;
    const int32 Lost = Aliased.IndexOfByPredicate([&](const auto& Entry)
        { return Entry->AsString().Equals(Id, ESearchCase::CaseSensitive); });
    if (!TestTrue(TEXT("Destroyed member was listed"), Lost != INDEX_NONE)) { return false; }
    Aliased[Lost] = MakeShared<FJsonValueString>(Id.ToUpper());
    Unit->SetArrayField(TEXT("model_instance_ids"), Aliased);
    TestTrue(TEXT("Destroyed member listed with different case"), Read().IsEmpty() && State.Models.Num() == 9);
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    const auto Cards = P->GetObjectField(TEXT("model_display_by_id"));
    Cards->RemoveField(Id);
    Detail->SetStringField(TEXT("model_instance_id"), Id.ToUpper());
    Cards->SetObjectField(Id.ToUpper(), Detail);
    TestTrue(TEXT("Destroyed member card and key with different case"), Read().IsEmpty() && State.Models.Num() == 9);
    Cards->RemoveField(Id.ToUpper());
    Detail->SetStringField(TEXT("model_instance_id"), Id);
    Cards->SetObjectField(Id, Detail);
    TestEqual(TEXT("Restoring exact case restores both units"), Read().Num(), 2);
    Detail->SetStringField(TEXT("unit_instance_id"), ReserveUnitId);
    TestTrue(TEXT("Destroyed member now claims another unit on its card"), Read().IsEmpty() && State.Models.Num() == 9);
    Detail->SetStringField(TEXT("unit_instance_id"), UnitId);
    Members.RemoveAll([&](const auto& Entry) { return Entry->AsString() == Id; });
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    TestTrue(TEXT("Destroyed member missing from its unit"), Read().IsEmpty() && State.Models.Num() == 9);
    Members.Add(MakeShared<FJsonValueString>(Id));
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    Model->SetStringField(TEXT("state"), TEXT("placed"));
    TestTrue(TEXT("Restoring both directions restores the list"), Read().Num() == 2);
    for (const auto& Row : {Detail, Unit})
    {
        const auto Redaction = Row->GetObjectField(TEXT("redaction"));
        Redaction->SetBoolField(TEXT("hidden"), true);
        TestTrue(TEXT("Redaction prevents a partial unit list"), Read().IsEmpty() && State.Models.Num() == 10);
        Redaction->SetBoolField(TEXT("hidden"), false);
        Row->SetStringField(TEXT("visible_status"), TEXT("hidden"));
        TestTrue(TEXT("Display must be visible"), Read().IsEmpty());
        Row->SetStringField(TEXT("visible_status"), TEXT("visible"));
    }
    Unit->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Conflicting owner"), Read().IsEmpty());
    Unit->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Model->SetStringField(TEXT("rules_unit_instance_id"), UnitId.ToUpper());
    TestTrue(TEXT("No case, component or attached alias"), Read().IsEmpty());
    Model->SetStringField(TEXT("rules_unit_instance_id"), UnitId);
    Model->SetObjectField(TEXT("split_origin"), MakeShared<FJsonObject>());
    TestTrue(TEXT("No split alias"), Read().IsEmpty());
    Model->RemoveField(TEXT("split_origin"));
    const auto Placement = Model->GetObjectField(TEXT("state_context"));
    Placement->SetStringField(TEXT("transport_unit_instance_id"), TEXT("transport"));
    TestTrue(TEXT("Contradictory transport identity"), Read().IsEmpty());
    Placement->SetField(TEXT("transport_unit_instance_id"), MakeShared<FJsonValueNull>());
    for (const TCHAR* Kind : {TEXT("reserves"), TEXT("deep_strike"), TEXT("strategic_reserves")})
    {
        Placement->SetStringField(TEXT("reserve_kind"), Kind);
        const auto Arrived = Read();
        TestTrue(TEXT("Retained arrival kind keeps placed model inspectable"),
            Arrived.Num() == 2 && Arrived[1].ModelIds.Contains(Id));
    }
    Placement->SetStringField(TEXT("reserve_kind"), TEXT("unrecognized"));
    TestTrue(TEXT("Unsupported reserve kind"), Read().IsEmpty());
    Placement->SetField(TEXT("reserve_kind"), MakeShared<FJsonValueNull>());
    P->SetStringField(TEXT("stage"), TEXT("setup"));
    TestTrue(TEXT("Masked setup is outside battle inspection"), Read().IsEmpty());
    P->SetStringField(TEXT("stage"), TEXT("battle"));
    TestEqual(TEXT("Restored disclosure restores both unit rows"), Read().Num(), 2);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("No list on invalidation"), PlacedUnitRows(State).IsEmpty() &&
        !State.Models.ContainsByPredicate([](const FLiveCoreModel& Item) { return !Item.PlacedUnitId.IsEmpty(); }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlacedUnitNamesTest,
    "Warhammer.LiveCore.Unit.Inspection.PlacedUnitNames", LiveSessionTestFlags)
bool FLiveCorePlacedUnitNamesTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FString Text, Error;
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text) ||
        !E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto Units = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("unit_display_by_id"));
    const auto Own = Units->GetObjectField(TEXT("army-alpha:scout-redeploy-unit"));
    const auto Other = Units->GetObjectField(TEXT("army-beta:scout-redeploy-unit"));
    const FString Name(TEXT("Éclaireurs"));
    for (const auto& Card : {Own, Other}) { Card->SetStringField(TEXT("unit_display_name"), Name); }
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    auto Read = [&]()
    {
        if (!LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error))
        { AddError(Error); return TArray<FPlacedUnitRow>(); }
        return PlacedUnitRows(State);
    };
    const auto Rows = Read();
    if (!TestTrue(TEXT("Equal names leave distinct rows"), Rows.Num() == 2 && Rows[0].UnitId != Rows[1].UnitId))
    { return false; }
    for (const auto& Row : Rows)
    {
        TestEqualSensitive(TEXT("Exact name and ID"), Row.Label, Name + TEXT("\n") + Row.UnitId);
        TestEqual(TEXT("All placed members retained"), Row.Members.Num(), 5);
        for (int32 Index : Row.Members)
        {
            TestEqual(TEXT("Keep the selected member"), InspectPlacedUnit(State, Row, Index), Index);
            TestTrue(TEXT("Selected model identifies the unit"), ModelSummary(State, Index).Contains(Name, ESearchCase::CaseSensitive));
        }
    }
    const int32 Pick = InspectPlacedUnit(State, Rows[1], INDEX_NONE);
    State.bHandoffPending = true;
    TestTrue(TEXT("Curtain hides both surfaces"), PlacedUnitRows(State).IsEmpty() && !ModelSummary(State, Pick).Contains(Name));
    State.bHandoffPending = false;
    auto ExpectId = [&]()
    {
        const auto Fresh = Read();
        TestTrue(TEXT("Unsafe or absent name falls back to ID without affecting the other unit"),
            Fresh.Num() == 2 && Fresh[0].Label == Rows[0].Label && Fresh[1].Label == Rows[1].UnitId &&
            ModelSummary(State, InspectPlacedUnit(State, Fresh[1], INDEX_NONE)).Contains(TEXT("Unit   ") + Rows[1].UnitId) &&
            InspectPlacedUnit(State, Rows[1], Pick) == INDEX_NONE);
    };
    Other->RemoveField(TEXT("unit_display_name")); ExpectId();
    Other->SetField(TEXT("unit_display_name"), MakeShared<FJsonValueNull>()); ExpectId();
    Other->SetNumberField(TEXT("unit_display_name"), 7); ExpectId();
    for (const FString& Invalid : {FString(TEXT(" ")), FString(TEXT("Line\nbreak")), FString::ChrN(129, TEXT('a'))})
    { Other->SetStringField(TEXT("unit_display_name"), Invalid); ExpectId(); }
    Other->SetStringField(TEXT("unit_display_name"), Name);
    Other->GetObjectField(TEXT("redaction"))->SetBoolField(TEXT("hidden"), true);
    TestTrue(TEXT("A failed join leaves no retained names"), Read().IsEmpty() && State.Models.Num() == 10 &&
        !State.Models.ContainsByPredicate([](const auto& Model) { return !Model.PlacedUnitName.IsEmpty(); }));
    Other->GetObjectField(TEXT("redaction"))->SetBoolField(TEXT("hidden"), false);
    TestEqual(TEXT("A fresh disclosed delivery restores both rows"), Read().Num(), 2);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Invalidation clears names with IDs"),
        State.Models.ContainsByPredicate([](const auto& Model) { return !Model.PlacedUnitName.IsEmpty(); }));
    TestEqual(TEXT("Inspection never submits"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePlacedUnitFocusTest,
    "Warhammer.LiveCore.Unit.Inspection.PlacedUnitFocus", LiveSessionTestFlags)
bool FLiveCorePlacedUnitFocusTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-A");
    State.ViewerPlayerId = TEXT("player-a");
    State.SessionRevision = State.ProjectionRevision = 3;
    State.ProjectionVersion = 7;
    State.BoardBoundsInches = FBox2D(FVector2D::ZeroVector, FVector2D(60.0, 44.0));
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    State.RequestType = TEXT("select_movement_unit");
    State.RequestId = TEXT("choice");
    auto Add = [&](const TCHAR* Owner, const TCHAR* UnitId, const TCHAR* ModelId)
    {
        auto& Model = State.Models.AddDefaulted_GetRef();
        Model.OwnerPlayerId = Owner;
        Model.PlacedUnitId = UnitId;
        Model.Id = ModelId;
        Model.RadiusInches = 0.5;
    };
    Add(TEXT("player-b"), TEXT("Enemy"), TEXT("m4"));
    Add(TEXT("player-a"), TEXT("Unit"), TEXT("m2"));
    Add(TEXT("player-a"), TEXT("unit"), TEXT("m3"));
    Add(TEXT("player-a"), TEXT("Unit"), TEXT("m1"));
    State.Models[1].PlacedUnitName = State.Models[3].PlacedUnitName = TEXT("Scouts");
    auto& Option = State.Options.AddDefaulted_GetRef();
    Option.Label = TEXT("Scouts");
    Option.Id = TEXT("issued");
    Option.OfferedUnit.Emplace();
    Option.OfferedUnit->ModelIds = {TEXT("m1"), TEXT("m2")};
    const auto Rows = PlacedUnitRows(State);
    if (!TestTrue(TEXT("Stable exact groups"), Rows.Num() == 3 && Rows[0].Members == TArray<int32>{3, 1} &&
        Rows[1].Members == TArray<int32>{2} && Rows[2].Members == TArray<int32>{0})) { return false; }
    const auto& Row = Rows[0];
    const int32 Pick = InspectPlacedUnit(State, Row, 0);
    TestEqual(TEXT("Stable representative by ID"), Pick, 3);
    TestEqual(TEXT("Retain existing inspection"), InspectPlacedUnit(State, Row, 1), 1);
    TestEqual(TEXT("Same action row as a board pick"), FocusForModel(State, Pick), 0);
    TestTrue(TEXT("Show the name once when the option already supplies it"),
        ModelSummary(State, Pick).Contains(TEXT("Unit   Scouts")) && !ModelSummary(State, Pick, 0).Contains(TEXT("Scouts")));
    Option.Label = TEXT("Move");
    TestTrue(TEXT("Distinct action text keeps the unit name"), ModelSummary(State, Pick, 0).Contains(TEXT("Unit   Scouts")));
    TestTrue(TEXT("Same action members"), FocusMembers(State, 0) == Row.Members);
    TestEqual(TEXT("Other player can be inspected without offering a command"),
        FocusForModel(State, InspectPlacedUnit(State, Rows[2], Pick)), INDEX_NONE);
    TestEqual(TEXT("No local acceptance"), State.AcceptedActionCount, 0);
    FLiveCoreState Other = State;
    Other.DecisionPresentation = ELiveCoreDecisionPresentation::OtherActor;
    Other.Options.Reset();
    TestEqual(TEXT("Waiting viewer can inspect"), InspectPlacedUnit(Other, Row, INDEX_NONE), 3);
    TestEqual(TEXT("No action focus while waiting"), FocusForModel(Other, Pick), INDEX_NONE);
    auto Reject = [&](const TCHAR* Label)
    {
        TestEqual(Label, InspectPlacedUnit(Other, Row, Pick), INDEX_NONE);
        Other = State;
    };
    Other.bBusy = true; Reject(TEXT("Busy"));
    Other.bUnknown = true; Reject(TEXT("Unknown"));
    Other.bCanReconcile = true; Reject(TEXT("Reconciliation"));
    Other.bDisplayDeclineSnapshot = true; Reject(TEXT("Previous snapshot"));
    Other.bHandoffPending = true; Reject(TEXT("Curtain"));
    Other.ViewerPlayerId = TEXT("player-b"); Reject(TEXT("Changed viewer"));
    Other.SessionId = TEXT("session-a"); Reject(TEXT("Changed session"));
    ++Other.ProjectionVersion; Reject(TEXT("Changed delivery"));
    ++Other.ProjectionRevision; ++Other.SessionRevision; Reject(TEXT("Changed revision"));
    Other.Models.Swap(1, 3); Reject(TEXT("Cached index no longer valid"));
    Other.Models[1].Id = TEXT("M2"); Reject(TEXT("Member identity changed"));
    Other.Models[2].Id = TEXT("m1"); Reject(TEXT("Duplicate ID"));
    Other.Models[2].PlacedUnitId = TEXT("Unit"); Reject(TEXT("Membership grew"));
    Other.Models[3].OwnerPlayerId = TEXT("player-b"); Reject(TEXT("Owner changed"));
    Other.Models[1].PlacedUnitId.Reset(); Reject(TEXT("Incomplete identity"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreModelInventoryTest, "Warhammer.LiveCore.Unit.ModelInventory", LiveSessionTestFlags)
bool FLiveCoreModelInventoryTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto Entities = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))
        ->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error); };
    if (!TestTrue(TEXT("Mixed placement fixture parses"), Read())) { return false; }
    TestEqual(TEXT("Only placed models have display poses"), State.Models.Num(), 10);
    TestEqual(TEXT("Reserve rows are explicitly unplaced"), State.UnplacedModelCount, 4);

    const FString Key(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Model = Entities->GetObjectField(Key);
    const auto Pose = Model->GetObjectField(TEXT("pose"));
    auto Shape = Model->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    const auto Center = Shape->GetObjectField(TEXT("center"));
    Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("z_inches"), 2.5);
    if (!TestTrue(TEXT("A supplied elevated position is preserved"), Read())) { return false; }
    const auto* Token = State.Models.FindByPredicate([&](const FLiveCoreModel& Item) { return Item.Id.Equals(Key, ESearchCase::CaseSensitive); });
    if (!TestNotNull(TEXT("Exact model identity retained"), Token)) { return false; }
    TestEqual(TEXT("Owner comes from the projection"), Token->OwnerPlayerId, FString(TEXT("player-b")));
    TestEqual(TEXT("Original nonzero Z in inches"), Token->PositionInches.Z, 2.5);
    TestEqual(TEXT("Unplaced count is replaced on each delivery"), State.UnplacedModelCount, 4);

    for (const TCHAR* Placement : {TEXT("destroyed"), TEXT("removed")})
    {
        Model->SetStringField(TEXT("state"), Placement);
        TestTrue(TEXT("A historical pose cannot make a non-placed row pickable"), Read() &&
            State.Models.Num() == 9 && State.UnplacedModelCount == 5);
    }
    Model->SetField(TEXT("pose"), MakeShared<FJsonValueNull>());
    Model->SetStringField(TEXT("state"), TEXT("embarked"));
    TestTrue(TEXT("Embarked model contributes only to the count"), Read() && State.Models.Num() == 9 && State.UnplacedModelCount == 5);
    const uint64 Version = State.ProjectionVersion;
    Model->SetStringField(TEXT("model_instance_id"), Key.ToUpper());
    TestFalse(TEXT("Case-mismatched key refused even for an unplaced row"), Read());
    Model->SetStringField(TEXT("model_instance_id"), Key);
    Model->SetStringField(TEXT("state"), TEXT("unknown"));
    TestFalse(TEXT("An unknown state is not silently counted as unplaced"), Read());
    Model->SetStringField(TEXT("state"), TEXT("placed"));
    TestFalse(TEXT("Placed token requires a pose"), Read());
    Model->SetObjectField(TEXT("pose"), Pose);
    Center->SetNumberField(TEXT("x_inches"), 1.0);
    TestFalse(TEXT("Off-center supports cannot use the centered token picker"), Read());
    Center->SetNumberField(TEXT("x_inches"), 0.0);
    Shape->SetNumberField(TEXT("radius_inches"), 0.0);
    TestFalse(TEXT("Zero radius cannot produce a token"), Read());
    TestTrue(TEXT("Invalid data never publishes a partial inventory"), State.ProjectionVersion == Version &&
        State.Models.Num() == 9 && State.UnplacedModelCount == 5);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestEqual(TEXT("Invalidation clears the prior count without a new delivery"), State.UnplacedModelCount, 0);
    Entities->Values.Reset();
    TestTrue(TEXT("No inferred models from absent rows"), Read() && State.Models.IsEmpty() && State.UnplacedModelCount == 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectangularSupportTest,
    "Warhammer.LiveCore.Unit.Inspection.RectangularSupport", LiveSessionTestFlags)
bool FLiveCoreRectangularSupportTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto Entities = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))
        ->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const FString Key(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Model = Entities->GetObjectField(Key);
    const auto Pose = Model->GetObjectField(TEXT("pose"));
    Pose->SetNumberField(TEXT("facing_degrees"), 345.25);
    Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("z_inches"), 2.75);
    // Change just one support in the mixed inventory. The measurement geometry stays untouched.
    auto Shape = Model->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    Shape->SetStringField(TEXT("kind"), TEXT("rectangle"));
    Shape->SetField(TEXT("radius_inches"), MakeShared<FJsonValueNull>());
    Shape->SetNumberField(TEXT("length_inches"), 7.5);
    Shape->SetNumberField(TEXT("width_inches"), 5.0);
    Shape->SetNumberField(TEXT("rotation_degrees"), 59.75);
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error); };
    auto FindHull = [&]()
    {
        return State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
            { return Item.Id.Equals(Key, ESearchCase::CaseSensitive); });
    };
    if (!TestTrue(TEXT("A rectangle and nine circles share the same projection"), Read() && State.Models.Num() == 10 &&
        State.UnplacedModelCount == 4 && State.Models[0].RadiusInches > 0 && !State.Models[0].Rectangle.IsSet())) { return false; }
    const auto* Token = FindHull();
    if (!TestTrue(TEXT("Exact identity has a rectangle and no substitute radius"),
        Token && Token->Rectangle.IsSet() && Token->RadiusInches == 0.0)) { return false; }
    TestTrue(TEXT("Full support dimensions and separate rotations survive delivery"),
        Token->OwnerPlayerId == TEXT("player-b") && Token->PositionInches.Z == 2.75 && Token->FacingDegrees == 345.25 &&
        Token->Rectangle->LengthInches == 7.5 && Token->Rectangle->WidthInches == 5.0 && Token->Rectangle->RotationDegrees == 59.75);

    const uint64 Version = State.ProjectionVersion;
    auto Reject = [&](const TCHAR* Label, const TCHAR* Field, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Good = Shape->TryGetField(Field);
        if (Bad.IsValid()) { Shape->SetField(Field, Bad); }
        else { Shape->RemoveField(Field); }
        const bool bPublished = Read();
        const auto* Retained = FindHull();
        TestTrue(Label, !bPublished && !Error.IsEmpty() && State.ProjectionVersion == Version &&
            State.Models.Num() == 10 && State.UnplacedModelCount == 4 && Retained && Retained->Rectangle.IsSet());
        if (Good.IsValid()) { Shape->SetField(Field, Good); }
        else { Shape->RemoveField(Field); }
    };
    Reject(TEXT("Unsupported shape"), TEXT("kind"), MakeShared<FJsonValueString>(TEXT("oval")));
    Reject(TEXT("Unexpected shape field"), TEXT("depth_inches"), MakeShared<FJsonValueNumber>(1));
    Reject(TEXT("Missing length"), TEXT("length_inches"), nullptr);
    Reject(TEXT("Zero length"), TEXT("length_inches"), MakeShared<FJsonValueNumber>(0));
    Reject(TEXT("Negative width"), TEXT("width_inches"), MakeShared<FJsonValueNumber>(-1));
    Reject(TEXT("Width must be numeric"), TEXT("width_inches"), MakeShared<FJsonValueString>(TEXT("5")));
    Reject(TEXT("Missing local rotation"), TEXT("rotation_degrees"), nullptr);
    Reject(TEXT("Negative local rotation"), TEXT("rotation_degrees"), MakeShared<FJsonValueNumber>(-1));
    Reject(TEXT("Exclusive upper angle bound"), TEXT("rotation_degrees"), MakeShared<FJsonValueNumber>(360));
    Reject(TEXT("Radius must be explicitly null"), TEXT("radius_inches"), nullptr);
    Reject(TEXT("Ambiguous radius"), TEXT("radius_inches"), MakeShared<FJsonValueNumber>(1));
    Reject(TEXT("Missing vertices"), TEXT("vertices"), nullptr);
    const auto Center = Shape->GetObjectField(TEXT("center"));
    Reject(TEXT("No polygon vertices"), TEXT("vertices"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Center)}));
    Center->SetNumberField(TEXT("y_inches"), 0.125);
    TestTrue(TEXT("Offset rectangle rejected atomically"), !Read() && State.ProjectionVersion == Version);
    Center->SetNumberField(TEXT("y_inches"), 0);

    // Corrupt a different (circular) row while leaving the rectangle intact.
    Shape = Entities->GetObjectField(State.Models[0].Id)->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    Reject(TEXT("Circle cannot carry length"), TEXT("length_inches"), MakeShared<FJsonValueNumber>(7.5));
    Reject(TEXT("Circle cannot carry width"), TEXT("width_inches"), MakeShared<FJsonValueNumber>(5));
    Reject(TEXT("Circle requires rotation"), TEXT("rotation_degrees"), nullptr);
    Reject(TEXT("Circle requires a normalized angle"), TEXT("rotation_degrees"), MakeShared<FJsonValueNumber>(360));
    Reject(TEXT("Circle cannot carry unknown fields"), TEXT("extra"), MakeShared<FJsonValueNull>());
    Reject(TEXT("Circle cannot carry vertices"), TEXT("vertices"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Center)}));
    Model->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("A retained hull pose stays out of the visible inventory"),
        Read() && !FindHull() && State.Models.Num() == 9 && State.UnplacedModelCount == 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEllipticalSupportTest,
    "Warhammer.LiveCore.Unit.Inspection.EllipticalSupport", LiveSessionTestFlags)
bool FLiveCoreEllipticalSupportTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Invalid movement control.")); return false; }
    const auto Models = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("battlefield_view"))
        ->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const FString Id(TEXT("army-beta:scout-redeploy-unit:core-intercessor-like:001"));
    const auto Model = Models->GetObjectField(Id);
    const auto Pose = Model->GetObjectField(TEXT("pose"));
    Pose->SetNumberField(TEXT("facing_degrees"), 345.25);
    Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("z_inches"), 2.75);
    // Only the support changes. Leave the circular measurement geometry in place.
    const auto Shape = Model->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    Shape->SetStringField(TEXT("kind"), TEXT("ellipse"));
    Shape->SetField(TEXT("radius_inches"), MakeShared<FJsonValueNull>());
    Shape->SetNumberField(TEXT("length_inches"), 4.75);
    Shape->SetNumberField(TEXT("width_inches"), 3.625);
    Shape->SetNumberField(TEXT("rotation_degrees"), 59.75);
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error); };
    auto Find = [&]()
    {
        return State.Models.FindByPredicate([&](const FLiveCoreModel& Item)
            { return Item.Id.Equals(Id, ESearchCase::CaseSensitive); });
    };
    if (!TestTrue(TEXT("One ellipse alongside the original circles"), Read() && State.Models.Num() == 10 &&
        State.UnplacedModelCount == 4 && State.Models[0].RadiusInches > 0 && !State.Models[0].Ellipse)) { return false; }
    const auto* Token = Find();
    TestTrue(TEXT("Full dimensions, local rotation and pose survive without a rectangle or radius"),
        Token && Token->Ellipse && *Token->Ellipse == FLiveCoreEllipse{4.75, 3.625, 59.75} &&
        !Token->Rectangle && Token->RadiusInches == 0 && Token->FacingDegrees == 345.25 &&
        Token->PositionInches.Z == 2.75 && Token->OwnerPlayerId == TEXT("player-b"));

    const uint64 Version = State.ProjectionVersion;
    auto Reject = [&](const TCHAR* Field, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Good = Shape->TryGetField(Field);
        if (Bad) { Shape->SetField(Field, Bad); }
        else { Shape->RemoveField(Field); }
        const bool bPublished = Read();
        const auto* Retained = Find();
        TestTrue(Field, !bPublished && !Error.IsEmpty() && State.ProjectionVersion == Version &&
            State.Models.Num() == 10 && State.UnplacedModelCount == 4 && Retained && Retained->Ellipse &&
            *Retained->Ellipse == FLiveCoreEllipse{4.75, 3.625, 59.75});
        if (Good) { Shape->SetField(Field, Good); }
        else { Shape->RemoveField(Field); }
    };
    Reject(TEXT("kind"), MakeShared<FJsonValueString>(TEXT("Ellipse")));
    Reject(TEXT("length_inches"), nullptr);
    Reject(TEXT("length_inches"), MakeShared<FJsonValueNumber>(0));
    Reject(TEXT("width_inches"), MakeShared<FJsonValueNumber>(-1));
    Reject(TEXT("width_inches"), MakeShared<FJsonValueString>(TEXT("3.625")));
    Reject(TEXT("length_inches"), MakeShared<FJsonValueNumber>(3.0));
    Reject(TEXT("rotation_degrees"), nullptr);
    Reject(TEXT("rotation_degrees"), MakeShared<FJsonValueNumber>(360));
    Reject(TEXT("radius_inches"), nullptr);
    Reject(TEXT("radius_inches"), MakeShared<FJsonValueNumber>(1));
    Reject(TEXT("extra"), MakeShared<FJsonValueNull>());
    const auto Center = Shape->GetObjectField(TEXT("center"));
    Reject(TEXT("vertices"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Center)}));
    Center->SetNumberField(TEXT("x_inches"), 0.125);
    TestTrue(TEXT("An offset ellipse cannot replace the current projection"), !Read() && State.ProjectionVersion == Version);
    Center->SetNumberField(TEXT("x_inches"), 0);
    Shape->SetNumberField(TEXT("length_inches"), 3.625);
    TestTrue(TEXT("Equal elliptical axes are valid"), Read() && Find() && Find()->Ellipse.IsSet());
    Shape->SetStringField(TEXT("kind"), TEXT("rectangle"));
    Shape->SetNumberField(TEXT("length_inches"), 3.0);
    TestTrue(TEXT("A rectangle may be wider than its length"), Read() && Find() && Find()->Rectangle.IsSet());
    Shape->SetStringField(TEXT("kind"), TEXT("ellipse"));
    Shape->SetNumberField(TEXT("length_inches"), 4.75);
    Model->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("A historical ellipse pose stays off the board"),
        Read() && !Find() && State.Models.Num() == 9 && State.UnplacedModelCount == 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSetupGuidanceTest, "Warhammer.LiveCore.Unit.SetupGuidance", LiveSessionTestFlags)
bool FLiveCoreSetupGuidanceTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionRevision = State.ProjectionRevision = 3;
    State.RequestId = TEXT("request");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::FiniteOptions;
    State.RequestType = TEXT("select_secondary_missions");
    State.Phase = TEXT("setup / select_secondary_missions");
    State.Options = {{TEXT("fixed:assassination:bring_it_down"), TEXT("Fixed assassination bring_it_down")},
        {TEXT("tactical"), TEXT("Tactical")}};
    auto Detail = [&](bool bHandOff = true, bool bZones = true)
    {
        const auto Prompt = State.SetupPrompt(bHandOff, bZones);
        return Prompt ? FString(Prompt->Detail) : FString();
    };
    TestTrue(TEXT("Own choice distinguishes Fixed and Tactical"), Detail().Contains(TEXT("Fixed")) && Detail().Contains(TEXT("Tactical")));
    TestEqual(TEXT("Readable pair"), State.FiniteOptionLabel(0), FString(TEXT("Fixed   /   Assassination and Bring It Down")));
    TestEqual(TEXT("Original ID retained"), State.Options[0].Id, FString(TEXT("fixed:assassination:bring_it_down")));
    State.RequestType = TEXT("select_deployment_unit");
    State.Phase = TEXT("setup / deploy_armies");
    State.Options = {{TEXT("deploy:unit"), TEXT("Deploy unit")}};
    TestTrue(TEXT("Offer the zone control only when available"), Detail().Contains(TEXT("Session > Show zones")) &&
        !Detail(true, false).Contains(TEXT("Show zones")));
    State.RequestType = TEXT("select_redeploy_unit");
    State.Phase = TEXT("setup / redeploy_units");
    TestFalse(TEXT("Never invent a completion choice"), Detail().Contains(TEXT("Complete Redeploys")));
    State.Options[0].Id = TEXT("complete_redeploys");
    TestTrue(TEXT("Explain issued redeploy completion"), Detail().Contains(TEXT("Complete Redeploys")));
    State.RequestType = TEXT("select_prebattle_action");
    State.Phase = TEXT("setup / resolve_prebattle_actions");
    State.Options[0].Id = TEXT("complete_prebattle_actions");
    TestTrue(TEXT("Explain issued pre-battle completion"), Detail().Contains(TEXT("Complete Pre-battle Actions")));
    State.bBusy = true;
    TestTrue(TEXT("Busy hides the prompt"), Detail().IsEmpty());
    State.bBusy = false;
    State.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden;
    const FString Waiting = Detail();
    TestTrue(TEXT("Private handoff guidance contains no actor or action"), Waiting.Contains(TEXT("Hand off")) &&
        Waiting.Contains(TEXT("Ready")) && !Waiting.Contains(TEXT("player-")) && !Waiting.Contains(TEXT("pre-battle")));
    State.DecisionPresentation = ELiveCoreDecisionPresentation::OtherActor;
    TestEqual(TEXT("Visible other actor gets the same waiting guidance"), Detail(), Waiting);
    TestTrue(TEXT("No instruction to use a disabled handoff"), Detail(false).IsEmpty());
    State.bHandoffPending = true;
    TestTrue(TEXT("Privacy screen has no prompt"), Detail().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveFiguresTest, "Warhammer.LiveCore.Unit.SetupReserveFigures", LiveSessionTestFlags)
bool FLiveCoreReserveFiguresTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    E01::FReadError ReadError;
    TSharedPtr<FJsonObject> Root, Pending;
    // Synthetic owner-only offer in the existing projection control.
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text) || !E01::ParseObject(Text, Root, ReadError)) { return false; }
    FString Offer = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"@request",
        "actor_id":"player-a","decision_type":"select_reserve_declaration","is_parameterized":false,
        "payload":{"secret":true,"reserve_declaration_request":{
            "request_id":"@request","decision_type":"select_reserve_declaration","actor_id":"player-a",
            "available_declaration_count":2,@common}},
        "options":[
            {"option_id":"declare_strategic_reserves:army-alpha:strategic-reserve-unit",
             "label":"Declare Strategic Reserves army-alpha:strategic-reserve-unit",
             "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"declare_reserve",
                "reserve_kind":"strategic_reserves","reserve_origin":"declare_battle_formations","source_rule_id":"strategic_reserves",
                "unit_instance_id":"army-alpha:strategic-reserve-unit","unit_points":75,"embarked_unit_points":0,
                "points_contribution":75,"points_after_declaration":125,"source_ids":["source"],"embarked_unit_instance_ids":[]}},
            {"option_id":"declare_deep_strike:army-alpha:deep-strike-unit","label":"Declare Deep Strike army-alpha:deep-strike-unit",
             "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"declare_reserve",
                "reserve_kind":"deep_strike","reserve_origin":"declare_battle_formations","source_rule_id":"deep_strike",
                "unit_instance_id":"army-alpha:deep-strike-unit","unit_points":0,"embarked_unit_points":0,
                "points_contribution":0,"points_after_declaration":50,"source_ids":["source"],"embarked_unit_instance_ids":[]}},
            {"option_id":"complete_reserve_declarations","label":"Complete Reserve Declarations",
             "payload":{@common,"submission_kind":"select_reserve_declaration","action_kind":"complete_reserve_declarations",
                "reserve_kind":null,"reserve_origin":null,"source_rule_id":null,"unit_instance_id":null,
                "unit_points":0,"embarked_unit_points":0,"points_contribution":0,"points_after_declaration":50,
                "source_ids":[],"embarked_unit_instance_ids":[]}}
        ]})");
    Offer.ReplaceInline(TEXT("@common"), TEXT(R"("game_id":"game-1","player_id":"player-a","setup_step":"declare_battle_formations",
        "ruleset_descriptor_hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "strategic_reserves_points_limit":500,"current_strategic_reserves_points":50)"));
    Offer.ReplaceInline(TEXT("@request"), TEXT("view-request-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
    if (!E01::ParseObject(Offer, Pending, ReadError)) { AddError(TEXT("Invalid reserve control")); return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("current_setup_step"), TEXT("declare_battle_formations"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    using EProfile = LiveCoreProtocol::ECoreProfile;
    auto Read = [&](EProfile Profile = EProfile::Core493)
    {
        return TestTrue(TEXT("Read synthetic setup view"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()),
            State.SessionId, State, Error, TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile));
    };
    for (const auto Profile : {EProfile::Core493, EProfile::Core494})
    {
        if (!Read(Profile) || !TestEqual(TEXT("All offered choices retained"), State.Options.Num(), 3)) { return false; }
        const auto Prompt = State.SetupPrompt(true, false);
        TestTrue(TEXT("Explain completion"), Prompt && FString(Prompt->Detail).Contains(TEXT("Complete Reserve Declarations")));
        TestTrue(TEXT("Contribution, total and limit from the offer"), State.FiniteOptionLabel(0).Contains(TEXT("+75 pts\n50 now   /   125 of 500 pts after")));
        TestTrue(TEXT("Zero contribution remains visible"), State.FiniteOptionLabel(1).Contains(TEXT("+0 pts\n50 now   /   50 of 500 pts after")));
        TestEqual(TEXT("Completion has no extra cost text"), State.FiniteOptionLabel(2), State.Options[2].Label);
    }
    State.ViewerPlayerId = TEXT("player-b");
    TestEqual(TEXT("Stale viewer never receives figures"), State.FiniteOptionLabel(0), State.Options[0].Label);
    State.ViewerPlayerId = TEXT("player-a");
    auto Unadorned = [&]()
    {
        return Read() && State.Options.Num() == 3 && State.Options[0].bAvailable &&
            State.FiniteOptionLabel(0) == State.Options[0].Label && State.FiniteOptionLabel(1) == State.Options[1].Label;
    };
    // The fixture already redacts B's formation. A's own model must still resolve.
    const auto Vehicle = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(TEXT("army-alpha:strategic-reserve-unit:core-vehicle-monster:001"));
    Vehicle->SetField(TEXT("rules_unit_instance_id"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A redacted own unit cannot support reserve figures"), Unadorned());
    Vehicle->SetStringField(TEXT("rules_unit_instance_id"), TEXT("army-alpha:strategic-reserve-unit"));
    const auto Choice = Pending->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
    Choice->SetStringField(TEXT("player_id"), TEXT("player-b"));
    TestTrue(TEXT("One foreign row suppresses every annotation"), Unadorned());
    Choice->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Choice->SetStringField(TEXT("unit_instance_id"), TEXT("army-alpha:strategic-reserve-unit"));
    TestTrue(TEXT("Mismatched unit and issued option"), Unadorned());
    Choice->SetStringField(TEXT("unit_instance_id"), TEXT("army-alpha:deep-strike-unit"));
    Choice->SetNumberField(TEXT("strategic_reserves_points_limit"), 501);
    TestTrue(TEXT("Conflicting limits"), Unadorned());
    Choice->SetNumberField(TEXT("strategic_reserves_points_limit"), 500);
    Choice->SetNumberField(TEXT("points_after_declaration"), 50.5);
    TestTrue(TEXT("No rounding"), Unadorned());
    Choice->SetNumberField(TEXT("points_after_declaration"), 51);
    TestTrue(TEXT("Inconsistent totals fall back"), Unadorned());
    Choice->SetNumberField(TEXT("points_contribution"), 1);
    Choice->SetNumberField(TEXT("unit_points"), 1);
    TestTrue(TEXT("Even balanced positive Deep Strike figures suppress all annotations"), Unadorned());
    Choice->SetNumberField(TEXT("unit_points"), 0);
    Choice->SetNumberField(TEXT("points_after_declaration"), 50);
    Choice->RemoveField(TEXT("points_contribution"));
    TestTrue(TEXT("No missing value defaults"), Unadorned());
    Choice->SetNumberField(TEXT("points_contribution"), 0);
    const auto Request = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("reserve_declaration_request"));
    const auto& Rows = Pending->GetArrayField(TEXT("options"));
    const auto Strategic = Rows[0]->AsObject()->GetObjectField(TEXT("payload"));
    Strategic->SetArrayField(TEXT("source_ids"), {});
    TestTrue(TEXT("Strategic points require sources"), Unadorned());
    Strategic->SetArrayField(TEXT("source_ids"), {MakeShared<FJsonValueString>(TEXT("source"))});
    Strategic->SetArrayField(TEXT("embarked_unit_instance_ids"),
        {MakeShared<FJsonValueString>(TEXT("army-alpha:strategic-reserve-unit"))});
    TestTrue(TEXT("The declaring unit cannot also be its cargo"), Unadorned());
    Strategic->SetArrayField(TEXT("embarked_unit_instance_ids"), {});
    Strategic->SetNumberField(TEXT("unit_points"), 74);
    TestTrue(TEXT("Contribution differs from the supplied components"), Unadorned());
    Strategic->SetNumberField(TEXT("embarked_unit_points"), 1);
    TestTrue(TEXT("Embarked points require a cargo manifest"), Unadorned());
    Strategic->SetNumberField(TEXT("unit_points"), 75);
    Strategic->SetNumberField(TEXT("embarked_unit_points"), 0);
    auto SetLimit = [&](int32 Value)
    {
        Request->SetNumberField(TEXT("strategic_reserves_points_limit"), Value);
        for (const auto& Row : Rows)
        {
            Row->AsObject()->GetObjectField(TEXT("payload"))->SetNumberField(TEXT("strategic_reserves_points_limit"), Value);
        }
    };
    SetLimit(100);
    TestTrue(TEXT("Even a consistent limit cannot be exceeded"), Unadorned());
    SetLimit(125);
    TestTrue(TEXT("Exactly at the limit is consistent"), Read() && State.FiniteOptionLabel(0).Contains(TEXT("125 of 125 pts")));
    SetLimit(500);
    Request->SetStringField(TEXT("request_id"), TEXT("different"));
    TestTrue(TEXT("Mismatched request identity"), Unadorned());
    Request->SetStringField(TEXT("request_id"), Pending->GetStringField(TEXT("request_id")));
    TestTrue(TEXT("A fresh complete view recovers figures"), Read() && State.FiniteOptionLabel(0).Contains(TEXT("+75 pts")));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Other actor clears the figures"), Read() && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
    Pending->SetStringField(TEXT("decision_type"), TEXT("hidden_decision"));
    TestTrue(TEXT("No private options or request when hidden"), Read() && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDecisionPresentationTest, "Warhammer.LiveCore.Unit.DecisionPresentationTransitions", LiveSessionTestFlags)
bool FLiveCoreDecisionPresentationTest::RunTest(const FString& Parameters)
{
    FString Text, HiddenText, Error;
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text) || !Load(*this, TEXT("wire/view_initial/playerB.json"), HiddenText)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root, HiddenRoot;
    if (!E01::ParseObject(Text, Root, ReadError) || !E01::ParseObject(HiddenText, HiddenRoot, ReadError)) { AddError(TEXT("Committed projection fixture is invalid.")); return false; }
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const auto Projection = Root->GetObjectField(TEXT("projection"));
    const auto Finite = Projection->GetObjectField(TEXT("pending_decision"));
    const auto Hidden = HiddenRoot->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const FString OfferedRequest = Finite->GetStringField(TEXT("request_id"));
    FLiveCoreState State;
    auto ReadPending = [&](const TCHAR* Label, const TSharedPtr<FJsonValue>& Pending)
    {
        // Derived parser controls use the real projection envelope/geometry, not
        // fabricated gameplay or a claim about reachable live Core transitions.
        Projection->SetField(TEXT("pending_decision"), Pending);
        return TestTrue(Label, LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    };
    if (!ReadPending(TEXT("Own real finite request parsed"), MakeShared<FJsonValueObject>(Finite))) { return false; }
    TestTrue(TEXT("Own finite request has its explicit presentation"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions);
    TestEqual(TEXT("Own original request ID retained"), State.RequestId, OfferedRequest);
    TestEqual(TEXT("Only actual finite options retained"), State.Options.Num(), 4);

    if (!ReadPending(TEXT("Actual Core-redacted pending shape parsed"), MakeShared<FJsonValueObject>(Hidden))) { return false; }
    TestTrue(TEXT("Hidden differs from no pending"), State.DecisionPresentation == ELiveCoreDecisionPresentation::Hidden);
    TestTrue(TEXT("Hidden placeholder does not expose a request ID"), State.RequestId.IsEmpty());
    TestEqual(TEXT("Hidden exposes only the public hidden type"), State.RequestType, FString(TEXT("hidden_decision")));
    TestEqual(TEXT("Hidden clears previous own options"), State.Options.Num(), 0);

    if (!ReadPending(TEXT("Explicit null pending parsed"), MakeShared<FJsonValueNull>())) { return false; }
    TestTrue(TEXT("Null pending has its own presentation"), State.DecisionPresentation == ELiveCoreDecisionPresentation::NoPending);
    TestTrue(TEXT("No pending clears prior request identity and type"), State.RequestId.IsEmpty() && State.RequestType.IsEmpty());
    TestEqual(TEXT("No pending has no stale options"), State.Options.Num(), 0);

    for (bool bParameterized : { false, true })
    {
        const auto Other = MakeShared<FJsonObject>(*Finite);
        Other->SetStringField(TEXT("actor_id"), TEXT("player-b"));
        Other->SetBoolField(TEXT("is_parameterized"), bParameterized);
        if (!ReadPending(TEXT("Visible other-actor request parsed"), MakeShared<FJsonValueObject>(Other))) { return false; }
        TestTrue(TEXT("Visible other actor is neither hidden nor an own editor request"), State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
        TestEqual(TEXT("Other actor never offers this preview submission controls"), State.Options.Num(), 0);
        TestEqual(TEXT("Visible public request identity is not replaced"), State.RequestId, OfferedRequest);
    }
    const auto Parameterized = MakeShared<FJsonObject>(*Finite);
    Parameterized->SetBoolField(TEXT("is_parameterized"), true);
    if (!ReadPending(TEXT("Own parameterized request parsed as unsupported presentation"), MakeShared<FJsonValueObject>(Parameterized))) { return false; }
    TestTrue(TEXT("Own editor absence is explicit"), State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    TestEqual(TEXT("Parameterized request never exposes finite submit buttons"), State.Options.Num(), 0);

    const auto NoActor = MakeShared<FJsonObject>(*Finite);
    NoActor->SetField(TEXT("actor_id"), MakeShared<FJsonValueNull>());
    if (!ReadPending(TEXT("Public nullable actor accepted without inventing an owner"), MakeShared<FJsonValueObject>(NoActor))) { return false; }
    TestTrue(TEXT("Null actor is not described as another actor"), State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedActor);
    TestEqual(TEXT("Null actor has no submission controls"), State.Options.Num(), 0);

    const auto EmptyFinite = MakeShared<FJsonObject>(*Finite);
    EmptyFinite->SetArrayField(TEXT("options"), TArray<TSharedPtr<FJsonValue>>());
    if (!ReadPending(TEXT("Schema-valid empty finite inventory parsed"), MakeShared<FJsonValueObject>(EmptyFinite))) { return false; }
    TestTrue(TEXT("Empty inventory remains a visible finite request"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions);
    TestEqual(TEXT("No available option is invented for an empty inventory"), State.Options.Num(), 0);
    if (!ReadPending(TEXT("Fresh own finite request recovers presentation"), MakeShared<FJsonValueObject>(Finite))) { return false; }
    TestTrue(TEXT("Own finite presentation recovers after unsupported requests"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions);
    TestEqual(TEXT("Fresh finite inventory replaces the empty inventory"), State.Options.Num(), 4);
    return true;
}

namespace
{
bool LoadUnitSelectionControl(FAutomationTestBase& Test, const FString& Decision, const TCHAR* Phase,
    TSharedPtr<FJsonObject>& Root, TSharedPtr<FJsonObject>& Pending)
{
    FString Text;
    E01::FReadError ParseError;
    if (!Load(Test, TEXT("wire/view_initial/playerA.json"), Text) || !E01::ParseObject(Text, Root, ParseError) ||
        !E01::ParseObject(Decision, Pending, ParseError)) { Test.AddError(TEXT("Invalid synthetic unit selection control")); return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("stage"), TEXT("battle"));
    View->SetStringField(TEXT("current_battle_phase"), Phase);
    View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    View->SetNumberField(TEXT("battle_round"), 1);
    View->SetField(TEXT("current_setup_step"), MakeShared<FJsonValueNull>());
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"));
    const auto Models = MakeShared<FJsonObject>();
    Board->SetObjectField(TEXT("models_by_id"), Models);
    auto AddMember = [&](const TCHAR* Id, const TCHAR* Unit, const TCHAR* Location)
    {
        auto Model = MakeShared<FJsonObject>();
        Model->SetStringField(TEXT("entity_kind"), TEXT("model"));
        Model->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
        Model->SetStringField(TEXT("model_instance_id"), Id);
        Model->SetStringField(TEXT("unit_instance_id"), Unit);
        Model->SetStringField(TEXT("rules_unit_instance_id"), Unit);
        Model->SetStringField(TEXT("state"), Location);
        Model->SetField(TEXT("pose"), MakeShared<FJsonValueNull>());
        auto Context = MakeShared<FJsonObject>();
        Context->SetField(TEXT("reserve_kind"), MakeShared<FJsonValueNull>());
        Context->SetField(TEXT("transport_unit_instance_id"), MakeShared<FJsonValueNull>());
        Model->SetObjectField(TEXT("state_context"), Context);
        if (FString(Location) == TEXT("placed"))
        {
            TSharedPtr<FJsonObject> Geometry, Pose;
            if (!E01::ParseObject(TEXT(R"({"support_shape":{"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"radius_inches":1,"center":{"x_inches":0,"y_inches":0}}})"), Geometry, ParseError) ||
                !E01::ParseObject(TEXT(R"({"position":{"x_inches":2,"y_inches":4,"z_inches":0},"facing_degrees":0})"), Pose, ParseError))
            { Test.AddError(TEXT("Invalid synthetic unit selection geometry")); }
            Model->SetObjectField(TEXT("geometry"), Geometry);
            Model->SetObjectField(TEXT("pose"), Pose);
        }
        Models->SetObjectField(Id, Model);
        return Model;
    };
    AddMember(TEXT("m1"), TEXT("Alpha"), TEXT("placed"));
    AddMember(TEXT("m2"), TEXT("Alpha"), TEXT("placed"));
    AddMember(TEXT("m3"), TEXT("Bravo"), TEXT("reserves"))->GetObjectField(TEXT("state_context"))->SetStringField(TEXT("reserve_kind"), TEXT("deep_strike"));
    const auto Cargo = AddMember(TEXT("m4"), TEXT("Charlie"), TEXT("embarked"))->GetObjectField(TEXT("state_context"));
    Cargo->SetStringField(TEXT("transport_unit_instance_id"), TEXT("carrier"));
    AddMember(TEXT("m5"), TEXT("carrier"), TEXT("placed"));
    AddMember(TEXT("m6"), TEXT("Alpha"), TEXT("destroyed"));
    return true;
}
}

namespace
{
// Synthetic Core 49.3 decisions over the committed Movement board. Reuse its
// two visible five-model squads to exercise both directions of membership.
// No local eligibility test, roll or path is performed here.
struct FRangerReactionControl
{
    const FString Unit = TEXT("army-beta:scout-redeploy-unit");
    const FString SourceId = TEXT("data-package:core-v2:court-of-slaughter-anvanth-bridge:2026-08:Datasheets_abilities:000000592:4");
    const FString Selection = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    const FString PathRequest = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    TSharedPtr<FJsonObject> Root, Projection, Pending, BoardUI;
    FLiveCoreState State;

    bool Build(FAutomationTestBase& Test)
    {
        FString Text;
        E01::FReadError Error;
        if (!Load(Test, TEXT("wire/movement_before/playerA.json"), Text) ||
            !Test.TestTrue(TEXT("Synthetic movement board"), E01::ParseObject(Text, Root, Error))) { return false; }
        Projection = Root->GetObjectField(TEXT("projection"));
        Projection->SetStringField(TEXT("game_id"), TEXT("game-1"));
        Projection->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
        Projection->SetArrayField(TEXT("nested_interaction_requests"), {});
        Projection->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Unit)->SetStringField(TEXT("datasheet_id"), TEXT("000000592"));
        BoardUI = Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
        BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        State.bHasSession = true;
        return Install(Test, false);
    }

    bool Install(FAutomationTestBase& Test, bool bPath)
    {
        FString Decision;
        if (bPath)
        {
            Decision = TEXT(R"({
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-b","request_id":"@path",
                "decision_type":"submit_movement_proposal","is_parameterized":true,
                "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
                    "payload":{"submission_kind":"parameterized"}}],
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"path_editor",
                    "submission_kind":"parameterized","proposal_kind":"surge_move","selected_entity_ids":["@unit"],
                    "required_inputs":["model_paths","final_poses"],"display_hints":{"confirm_label":"Submit Paths","decline_label":null},
                    "submission_variants":[{"variant_id":"surge_move","interaction_kind":"path_editor","display_label":"Submit Paths",
                        "required_inputs":["model_paths","final_poses"],"proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement"}],
                    "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                        "minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                        "must_preserve_coherency":true,"may_enter_engagement_range":false,
                        "submission_schema_ref":"parameterized-submission.schema.json",
                        "proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement"}},
                "payload":{"proposal_request":{
                    "request_id":"@path","decision_type":"submit_movement_proposal","actor_id":"player-b",
                    "game_id":"game-1","battle_round":1,"phase":"movement","unit_instance_id":"@unit",
                    "proposal_kind":"surge_move","movement_phase_action":"surge_move","placement_kinds":[],
                    "source_decision_request_id":"@selection","source_decision_result_id":"@result",
                    "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                    "context":{"context_kind":"triggered_movement","selection_request_id":"@selection","selection_result_id":"@result",
                        "selection_option_id":"triggered:@unit","take_to_the_skies":false,"descriptor":@descriptor,"selected_unit":@eligible}
                }}})");
        }
        else
        {
            Decision = TEXT(R"({
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-b","request_id":"@selection",
                "decision_type":"select_triggered_movement","is_parameterized":false,
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
                    "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
                    "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
                    "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                        "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
                    "constraints":{"candidate_option_ids":["decline_triggered_movement","triggered:@unit"],"entity_kinds":[],"placement_kinds":[],
                        "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json",
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                        "must_preserve_coherency":null,"may_enter_engagement_range":null,"proposal_schema_ref":null}},
                "payload":{"game_id":"game-1","battle_round":1,"active_player_id":"player-a","current_phase":"movement",
                    "player_id":"player-b","descriptor":@descriptor,"triggered_movement_kind":"triggered","source_rule_id":"@source",
                    "trigger_timing":@timing,"requires_movement_proposal":true,"movement_phase_action":"surge_move","eligible_units":[@eligible]},
                "options":[
                    {"option_id":"decline_triggered_movement","label":"Decline Triggered Movement","payload":{
                        "triggered_movement_kind":"triggered","displacement_kind":"triggered_move","descriptor":@descriptor,
                        "source_rule_id":"@source","trigger_timing":@timing,"requires_movement_proposal":false,
                        "movement_phase_action":null,"declined":true}},
                    {"option_id":"triggered:@unit","label":"Triggered @unit","payload":{
                        "triggered_movement_kind":"triggered","displacement_kind":"triggered_move","descriptor":@descriptor,
                        "source_rule_id":"@source","trigger_timing":@timing,"requires_movement_proposal":true,
                        "movement_phase_action":"surge_move","unit_instance_id":"@unit","eligible_unit":@eligible,
                        "take_to_the_skies":false,"flight_penalty_inches":0.0,"flying_model_instance_ids":[]}}]
            })");
        }
        Decision.ReplaceInline(TEXT("@descriptor"), TEXT(R"({
            "movement_kind":"triggered","source_rule_id":"@source","trigger_timing":@timing,"max_distance_inches":4,
            "movement_mode":"normal","allow_battle_shocked":true,"allow_within_engagement_range":false,
            "one_per_phase":false,"optional":true})"));
        Decision.ReplaceInline(TEXT("@eligible"), TEXT(R"({
            "unit_instance_id":"@unit","hook_id":"@hook","source_id":"@source","decision_effect_payload":null,
            "distance_reroll_permission":null,"distance_roll_state":null,"distance_roll_bonus_inches":0,
            "replay_payload":{"consumer_id":"@hook","trigger_event_id":"@event","movement_phase_action":"normal_move",
                "triggering_unit_instance_id":"army-alpha:scout-redeploy-unit","source_component_unit_instance_id":"@unit",
                "source_rules_unit_instance_id":"@unit","distance_bonus_inches":0,"trigger_distance_inches":8,
                "distance_spec":{"kind":"dice","fixed_distance_inches":null,"dice_expression":{"quantity":1,"sides":6,"modifier":0}}}})"));
        Decision.ReplaceInline(TEXT("@timing"), TEXT(R"({"phase":"movement","source_step":"after_enemy_unit_ends_move",
            "window_kind":"rule_trigger","source_event_id":"@event"})"));
        Decision.ReplaceInline(TEXT("@hook"), TEXT("catalog-ir:movement-end-reactive-normal-move"));
        Decision.ReplaceInline(TEXT("@source"), *SourceId);
        Decision.ReplaceInline(TEXT("@unit"), *Unit);
        Decision.ReplaceInline(TEXT("@selection"), *Selection);
        Decision.ReplaceInline(TEXT("@path"), *PathRequest);
        Decision.ReplaceInline(TEXT("@event"), *(TEXT("view-event-") + FString::ChrN(64, TEXT('c'))));
        Decision.ReplaceInline(TEXT("@result"), *(TEXT("view-result-") + FString::ChrN(64, TEXT('d'))));
        E01::FReadError Error;
        if (!Test.TestTrue(TEXT("Synthetic Ranger request"), E01::ParseObject(Decision, Pending, Error))) { return false; }
        Root->SetNumberField(TEXT("session_revision"), bPath ? 94 : 91);
        Projection->SetObjectField(TEXT("pending_decision"), Pending);
        BoardUI->SetStringField(TEXT("request_id"), bPath ? PathRequest : Selection);
        BoardUI->SetField(TEXT("selected_or_acting_entity_ids"), Pending->GetObjectField(TEXT("interaction"))->TryGetField(TEXT("selected_entity_ids")));
        if (bPath)
        { Projection->SetObjectField(TEXT("pending_proposal"), Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"))); }
        else { Projection->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>()); }
        return true;
    }

    bool Read()
    {
        FString Error;
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error, TEXT("player-b"), TEXT("game-1"));
    }
};
}

namespace
{
// Reuse the two-sided board and the common finite and path descriptors.
// Here the five Rangers are the turn owner's squad, without a reaction.
struct FBattleFocusControl : FRangerReactionControl
{
    const FString Shadows = TEXT("warhammer_40000_11th:aeldari:army_rule:flitting_shadows");
    const FString Swift = TEXT("warhammer_40000_11th:aeldari:army_rule:swift_as_the_wind");
    const FString Decline = TEXT("decline_movement_action_grant");
    const FString Action = TEXT("view-request-") + FString::ChrN(64, TEXT('e'));
    const FString Result = TEXT("view-result-") + FString::ChrN(64, TEXT('f'));

    FString Grant(bool bShadows) const
    {
        FString Json = TEXT(R"({
            "hook_id":"@hook","label":"Battle Focus: @name","source_id":"phase17f:phase17e:aeldari:army-rule",
            "granted_ranged_weapon_keywords":[],"movement_bonus_inches":@bonus,"movement_bonus_dice_expression":null,
            "fixed_advance_inches":null,"ignores_vertical_distance":false,"automatic":false,"rule_frequency_usage":null,
            "unit_effect_expiration":"@expiration",
            "replay_payload":{"effect_kind":"aeldari_agile_manoeuvre",@identity,"movement_phase_action":"normal_move"},
            "decision_effect_payload":{"effect_kind":"aeldari_battle_focus_token_spent",@identity,
                "turn_player_id":"player-b","battle_focus_token_cost":1},
            "unit_effect_payload":{"effect_kind":"aeldari_agile_manoeuvre",@identity,@effect}
        })");
        Json.ReplaceInline(TEXT("@hook"), bShadows ? *Shadows : *Swift);
        Json.ReplaceInline(TEXT("@name"), bShadows ? TEXT("Flitting Shadows") : TEXT("Swift as the Wind"));
        Json.ReplaceInline(TEXT("@bonus"), bShadows ? TEXT("0") : TEXT("2"));
        Json.ReplaceInline(TEXT("@expiration"), bShadows ? TEXT("end_turn") : TEXT("end_phase"));
        Json.ReplaceInline(TEXT("@identity"), TEXT(R"("maneuver":"@maneuver","unit_instance_id":"@unit",
            "movement_action_request_id":"@request","movement_action_result_id":"@result")"));
        Json.ReplaceInline(TEXT("@maneuver"), bShadows ? TEXT("flitting_shadows") : TEXT("swift_as_the_wind"));
        Json.ReplaceInline(TEXT("@effect"), bShadows ? TEXT("\"fire_overwatch_forbidden\":true") : TEXT("\"movement_bonus_inches\":2"));
        return Json;
    }

    bool DiscloseArmy(FAutomationTestBase& Test)
    {
        FString Text;
        TSharedPtr<FJsonObject> Example;
        E01::FReadError Error;
        if (!LoadSelected(Test, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text) ||
            !Test.TestTrue(TEXT("Public roster example"), E01::ParseObject(Text, Example, Error))) { return false; }
        Projection->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
        return true;
    }

    bool Setup(FAutomationTestBase& Test, bool bPath = false)
    {
        if (!Build(Test) || (bPath && !Install(Test, true))) { return false; }
        Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
        Projection->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        FString Json = TEXT(R"({
            "payload":{"game_id":"game-1","battle_round":1,"phase":"movement","active_player_id":"player-b",@fields,
                "available_grants":[@first,@second],"timing_participant_id":"@timing"},
            "options":[
                {"option_id":"decline_movement_action_grant","label":"Decline Movement Action Grant",
                    "payload":{@choice,"selected_movement_action_grants":[]}},
                {"option_id":"@shadows","label":"Battle Focus: Flitting Shadows",
                    "payload":{@choice,"selected_movement_action_grants":[@first]}},
                {"option_id":"@swift","label":"Battle Focus: Swift as the Wind",
                    "payload":{@choice,"selected_movement_action_grants":[@second]}}],
            "context":{"source_selected_option_id":"normal_move","movement_mode":"normal",
                "selected_movement_action_grant_hook_ids":["@shadows"],"selected_movement_action_grants":[@first]}
        })");
        Json.ReplaceInline(TEXT("@choice"), TEXT(R"("submission_kind":"select_movement_action_grant",@fields)"));
        Json.ReplaceInline(TEXT("@fields"), TEXT(R"("unit_instance_id":"@unit","movement_phase_action":"normal_move",
            "movement_mode":"normal","source_decision_request_id":"@request","source_decision_result_id":"@result")"));
        Json.ReplaceInline(TEXT("@first"), *Grant(true));
        Json.ReplaceInline(TEXT("@second"), *Grant(false));
        Json.ReplaceInline(TEXT("@shadows"), *Shadows);
        Json.ReplaceInline(TEXT("@swift"), *Swift);
        Json.ReplaceInline(TEXT("@request"), *Action);
        Json.ReplaceInline(TEXT("@result"), *Result);
        Json.ReplaceInline(TEXT("@unit"), *Unit);
        Json.ReplaceInline(TEXT("@timing"), *(TEXT("movement-grant:") + FString::ChrN(64, TEXT('6'))));
        TSharedPtr<FJsonObject> Data;
        E01::FReadError Error;
        if (!Test.TestTrue(TEXT("Synthetic grant"), E01::ParseObject(Json, Data, Error))) { return false; }
        const auto UI = Pending->GetObjectField(TEXT("interaction"));
        if (bPath)
        {
            const auto Proposal = Projection->GetObjectField(TEXT("pending_proposal"));
            Proposal->SetStringField(TEXT("proposal_kind"), TEXT("normal_move"));
            Proposal->SetStringField(TEXT("movement_phase_action"), TEXT("normal_move"));
            Proposal->SetStringField(TEXT("source_decision_request_id"), Action);
            Proposal->SetStringField(TEXT("source_decision_result_id"), Result);
            Proposal->SetObjectField(TEXT("context"), Data->GetObjectField(TEXT("context")));
            UI->SetStringField(TEXT("proposal_kind"), TEXT("normal_move"));
            UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject()->SetStringField(TEXT("variant_id"), TEXT("normal_move"));
        }
        else
        {
            Pending->SetStringField(TEXT("decision_type"), TEXT("select_movement_action_grant"));
            Pending->SetObjectField(TEXT("payload"), Data->GetObjectField(TEXT("payload")));
            Pending->SetField(TEXT("options"), Data->TryGetField(TEXT("options")));
            UI->SetArrayField(TEXT("selected_entity_ids"), {MakeShared<FJsonValueString>(Unit)});
            BoardUI->SetField(TEXT("selected_or_acting_entity_ids"), UI->TryGetField(TEXT("selected_entity_ids")));
            UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), {
                MakeShared<FJsonValueString>(Decline), MakeShared<FJsonValueString>(Shadows), MakeShared<FJsonValueString>(Swift)});
        }
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBattleFocusOfferTest, "Warhammer.LiveCore.Unit.Movement.BattleFocusOffer", LiveSessionTestFlags)
bool FLiveCoreBattleFocusOfferTest::RunTest(const FString& Parameters)
{
    FBattleFocusControl C;
    const auto& S = C.State;
    if (!C.Setup(*this) || !TestTrue(TEXT("Three issued options"), C.Read() && S.BattleFocus.IsSet() &&
        !S.BattleFocus->bPathPending && S.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        S.Options.Num() == 3 && !S.Deployment)) { return false; }
    TestEqualSensitive(TEXT("Target unit"), S.BattleFocus->UnitId, C.Unit);
    const TArray<FString> Keys = {C.Decline, C.Shadows, C.Swift};
    const TArray<FString> Labels = {TEXT("Decline Battle Focus"), TEXT("Flitting Shadows"), TEXT("Swift as the Wind")};
    for (int32 Index = 0; Index < S.Options.Num(); ++Index)
    {
        TestTrue(TEXT("Available"), S.Options[Index].bAvailable);
        TestEqualSensitive(TEXT("Offered order"), S.Options[Index].Id, Keys[Index]);
        TestEqualSensitive(TEXT("Readable button"), S.FiniteOptionLabel(Index), Labels[Index]);
        const FString Body = LiveCoreProtocol::MakeFiniteCommand(S.SessionId, TEXT("choice-test"), S.SessionRevision, S.RequestId, S.Options[Index].Id);
        E01::FCommandEnvelope Envelope;
        E01::FReadError Error;
        if (!TestTrue(TEXT("Issued finite command"), E01::ReadCommandEnvelope(Body, Envelope, Error, E01::EWireProfile::Contract49) &&
            Envelope.SubmissionKind == TEXT("finite_option") && Envelope.RequestId.IsSet())) { return false; }
        TestEqualSensitive(TEXT("Same request"), Envelope.RequestId.GetValue(), C.Selection);
        TestEqual(TEXT("Same revision"), Envelope.ExpectedSessionRevision, int64(91));
        TestEqualSensitive(TEXT("Issued ID"), Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")), Keys[Index]);
    }
    LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
    TestTrue(TEXT("Refresh clears offer"), !S.BattleFocus && S.Options.IsEmpty() && S.RequestId.IsEmpty());
    C.Root->SetNumberField(TEXT("session_revision"), 90);
    TestFalse(TEXT("A stale offer cannot return"), C.Read());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBattleFocusScopeTest, "Warhammer.LiveCore.Unit.Movement.BattleFocusScope", LiveSessionTestFlags)
bool FLiveCoreBattleFocusScopeTest::RunTest(const FString& Parameters)
{
    FBattleFocusControl C;
    const auto& S = C.State;
    if (!C.Setup(*this) || !C.Read() || !S.BattleFocus) { return false; }
    auto Blocked = [&](ELiveCoreDecisionPresentation Expected = ELiveCoreDecisionPresentation::UnsupportedBattleFocus)
    {
        return C.Read() && S.DecisionPresentation == Expected && S.Options.IsEmpty() && !S.BattleFocus && !S.Deployment;
    };
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Other player has no controls"), Blocked(ELiveCoreDecisionPresentation::OtherActor));
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_movement_action"));
    TestTrue(TEXT("Wrong type cannot expose raw option IDs"), Blocked());
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_movement_action_grant"));
    C.Projection->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Wrong turn"), Blocked());
    C.Projection->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    const auto Payload = C.Pending->GetObjectField(TEXT("payload"));
    const auto& Grants = Payload->GetArrayField(TEXT("available_grants"));
    const auto Unit = C.Projection->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(C.Unit);
    const auto& Choices = C.Pending->GetArrayField(TEXT("options"));
    auto Generic = [&]()
    {
        return C.Read() && !S.BattleFocus && S.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            S.Options.Num() == 3 && S.Options[0].Id == C.Decline && S.Options[1].Id == C.Shadows && S.Options[2].Id == C.Swift &&
            S.Options[0].bAvailable && S.Options[1].bAvailable && S.Options[2].bAvailable;
    };
    Unit->SetStringField(TEXT("datasheet_id"), TEXT("other-aeldari-unit"));
    TestTrue(TEXT("Non-Ranger unit keeps all issued controls"), Generic());
    Payload->SetStringField(TEXT("unit_instance_id"), TEXT("other-unit"));
    TestTrue(TEXT("An inconsistent unit cannot escape through the generic route"), Blocked());
    Payload->SetStringField(TEXT("unit_instance_id"), C.Unit);
    Unit->SetStringField(TEXT("datasheet_id"), TEXT("000000592"));
    auto SetAction = [&](const TCHAR* Action, const TCHAR* Mode, bool bUpdateCopies)
    {
        auto SetFields = [&](const TSharedPtr<FJsonObject>& Row)
        {
            Row->SetStringField(TEXT("movement_phase_action"), Action);
            Row->SetStringField(TEXT("movement_mode"), Mode);
        };
        SetFields(Payload);
        if (!bUpdateCopies) { return; }
        auto SetReplay = [&](const TSharedPtr<FJsonValue>& Row)
        {
            Row->AsObject()->GetObjectField(TEXT("replay_payload"))->SetStringField(TEXT("movement_phase_action"), Action);
        };
        for (const auto& Grant : Grants) { SetReplay(Grant); }
        for (const auto& Choice : Choices)
        {
            const auto Fields = Choice->AsObject()->GetObjectField(TEXT("payload"));
            SetFields(Fields);
            for (const auto& Grant : Fields->GetArrayField(TEXT("selected_movement_action_grants"))) { SetReplay(Grant); }
        }
    };
    for (const TCHAR* Mode : {TEXT("advance"), TEXT("fall_back")})
    {
        SetAction(Mode, Mode, false);
        TestTrue(TEXT("Outer action disagrees with choices"), Blocked());
        SetAction(Mode, Mode, true);
        TestTrue(TEXT("Matching other movement keeps all issued controls"), Generic());
        Grants[0]->AsObject()->GetObjectField(TEXT("replay_payload"))->SetStringField(TEXT("movement_phase_action"), TEXT("normal_move"));
        TestTrue(TEXT("Stale replay cannot restore generic controls"), Blocked());
        SetAction(TEXT("normal_move"), TEXT("normal"), true);
    }
    Unit->SetStringField(TEXT("datasheet_id"), TEXT("000000600"));
    for (const TCHAR* Action : {TEXT("normal_move"), TEXT("advance"), TEXT("fall_back")})
    {
        SetAction(Action, TEXT("fly_take_to_skies"), false);
        TestTrue(TEXT("Flight disagrees with ground or previous action"), Blocked());
        SetAction(Action, TEXT("fly_take_to_skies"), true);
        TestTrue(TEXT("Flying unit keeps matching choices"), Generic());
    }
    const auto SpendOffer = Grants[0]->AsObject()->GetObjectField(TEXT("decision_effect_payload"));
    const auto SpendCopy = Choices[1]->AsObject()->GetObjectField(TEXT("payload"))
        ->GetArrayField(TEXT("selected_movement_action_grants"))[0]->AsObject()->GetObjectField(TEXT("decision_effect_payload"));
    TSharedPtr<FJsonObject> Refund;
    E01::FReadError Error;
    if (!E01::ParseObject(TEXT(R"({"amount":1,"operation":"gain","resource_kind":"battle_focus_token",
        "roll_expression":"D6","success_threshold":3,"descriptor_id":"catalog-ir:faction-resource-refund-roll",
        "source_effect_id":"leader-effect","source_rule_id":"leader-rule"})"), Refund, Error)) { return false; }
    SpendOffer->SetObjectField(TEXT("faction_resource_refund_roll"), Refund);
    TestTrue(TEXT("A missing refund copy blocks the response"), Blocked());
    SpendCopy->SetObjectField(TEXT("faction_resource_refund_roll"), Refund);
    TestTrue(TEXT("Matching refund keeps the original finite controls"), Generic());
    {
        // The Wayleaper and its five-model bodyguard have individual cards.
        // The issued grant and both interactions name the combined rules unit.
        FBattleFocusControl Group;
        if (!Group.Setup(*this)) { return false; }
        const FString Joined = TEXT("attached-unit:army-beta:hawks");
        const FString Leader = TEXT("army-beta:wayleaper");
        const FString LeaderModel = Leader + TEXT(":model-1");
        const FString Decision = Serialize(C.Pending.ToSharedRef()).Replace(*C.Unit, *Joined);
        if (!E01::ParseObject(Decision, Group.Pending, Error)) { return false; }
        Group.Projection->SetObjectField(TEXT("pending_decision"), Group.Pending);
        Group.BoardUI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {MakeShared<FJsonValueString>(Joined)});
        const auto FormedUnits = Group.Projection->GetObjectField(TEXT("unit_display_by_id"));
        const auto FormedCards = Group.Projection->GetObjectField(TEXT("model_display_by_id"));
        const auto FormedRows = Group.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        const auto Bodyguard = FormedUnits->GetObjectField(Group.Unit);
        Bodyguard->SetStringField(TEXT("datasheet_id"), TEXT("000000600"));
        const auto& BodyguardIds = Bodyguard->GetArrayField(TEXT("model_instance_ids"));
        for (const auto& Member : BodyguardIds)
        { FormedRows->GetObjectField(Member->AsString())->SetStringField(TEXT("rules_unit_instance_id"), Joined); }
        const auto LeaderUnit = MakeShared<FJsonObject>(*Bodyguard);
        LeaderUnit->SetStringField(TEXT("unit_instance_id"), Leader);
        LeaderUnit->SetStringField(TEXT("datasheet_id"), TEXT("000002759"));
        LeaderUnit->SetArrayField(TEXT("model_instance_ids"), {MakeShared<FJsonValueString>(LeaderModel)});
        FormedUnits->SetObjectField(Leader, LeaderUnit);
        for (const auto& Rows : {FormedCards, FormedRows})
        {
            const auto Extra = MakeShared<FJsonObject>(*Rows->GetObjectField(BodyguardIds[0]->AsString()));
            Extra->SetStringField(TEXT("model_instance_id"), LeaderModel);
            Extra->SetStringField(TEXT("unit_instance_id"), Leader);
            Rows->SetObjectField(LeaderModel, Extra);
        }
        const auto& State = Group.State;
        TestTrue(TEXT("Attached flight and refund retain all choices including decline"),
            Group.Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            !State.BattleFocus && !State.Deployment && State.Options.Num() == 3 &&
            State.Options[0].Id == Group.Decline && State.Options[0].bAvailable && State.Options[1].bAvailable && State.Options[2].bAvailable);
        const auto LeaderRow = FormedRows->GetObjectField(LeaderModel);
        LeaderRow->SetStringField(TEXT("rules_unit_instance_id"), Leader);
        TestTrue(TEXT("A stale leader link cannot authorize a combined grant"), Group.Read() && State.Options.IsEmpty() && !State.BattleFocus);
        LeaderRow->SetStringField(TEXT("rules_unit_instance_id"), Joined);
        FormedRows->GetObjectField(BodyguardIds[0]->AsString())->SetStringField(TEXT("rules_unit_instance_id"), Group.Unit);
        TestTrue(TEXT("A stale bodyguard link also blocks the grant"), Group.Read() && State.Options.IsEmpty() && !State.BattleFocus);
    }
    SpendCopy->RemoveField(TEXT("faction_resource_refund_roll"));
    SpendOffer->RemoveField(TEXT("faction_resource_refund_roll"));
    SetAction(TEXT("normal_move"), TEXT("normal"), true);
    Unit->SetStringField(TEXT("datasheet_id"), TEXT("000000592"));

    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Cards = C.Projection->GetObjectField(TEXT("model_display_by_id"));
    const auto Members = Unit->GetArrayField(TEXT("model_instance_ids"));
    auto Larger = Members;
    for (const auto& Member : Members)
    {
        const FString Id = Member->AsString() + TEXT("-extra");
        for (const auto& Rows : {Models, Cards})
        {
            auto Copy = MakeShared<FJsonObject>(*Rows->GetObjectField(Member->AsString()));
            Copy->SetStringField(TEXT("model_instance_id"), Id);
            Rows->SetObjectField(Id, Copy);
        }
        Larger.Add(MakeShared<FJsonValueString>(Id));
    }
    Unit->SetArrayField(TEXT("model_instance_ids"), Larger);
    TestTrue(TEXT("Ten Rangers retain finite controls"), Generic());
    Unit->SetArrayField(TEXT("model_instance_ids"), Members);
    TestTrue(TEXT("Undeclared models cannot give a five-model offer"), Blocked());
    for (const auto& Member : Members)
    {
        Models->RemoveField(Member->AsString() + TEXT("-extra"));
        Cards->RemoveField(Member->AsString() + TEXT("-extra"));
    }
    TestTrue(TEXT("Restored Normal Move"), C.Read() && S.BattleFocus.IsSet());
    const auto Spend = Grants[0]->AsObject()->GetObjectField(TEXT("decision_effect_payload"));
    Spend->SetNumberField(TEXT("battle_focus_token_cost"), 2);
    TestTrue(TEXT("Invalid spend"), Blocked());
    Spend->SetNumberField(TEXT("battle_focus_token_cost"), 1);
    const auto Bonus = Grants[1]->AsObject()->GetObjectField(TEXT("unit_effect_payload"));
    Bonus->SetNumberField(TEXT("movement_bonus_inches"), 3);
    TestTrue(TEXT("Unsupported bonus"), Blocked());
    Bonus->SetNumberField(TEXT("movement_bonus_inches"), 2);
    Payload->SetStringField(TEXT("source_decision_request_id"), C.PathRequest);
    TestTrue(TEXT("Movement request disagrees"), Blocked());
    Payload->SetStringField(TEXT("source_decision_request_id"), C.Action);
    TestTrue(TEXT("Original costs and effects restored"), C.Read() && S.BattleFocus.IsSet());
    const auto Copied = C.Pending->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"))
        ->GetArrayField(TEXT("selected_movement_action_grants"))[0]->AsObject();
    Copied->GetObjectField(TEXT("unit_effect_payload"))->SetBoolField(TEXT("fire_overwatch_forbidden"), false);
    TestTrue(TEXT("Option disagrees with the offer"), Blocked());
    Copied->GetObjectField(TEXT("unit_effect_payload"))->SetBoolField(TEXT("fire_overwatch_forbidden"), true);
    C.Projection->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(C.Unit)->SetArrayField(TEXT("model_instance_ids"), {});
    TestTrue(TEXT("Missing unit membership"), Blocked());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreBattleFocusPathTest, "Warhammer.LiveCore.Unit.Movement.BattleFocusPath", LiveSessionTestFlags)
bool FLiveCoreBattleFocusPathTest::RunTest(const FString& Parameters)
{
    FBattleFocusControl C;
    const auto& S = C.State;
    if (!C.Setup(*this) || !C.Read() || !S.BattleFocus) { return false; }
    const FString Digest = S.BattleFocus->ShadowsDigest;
    if (!C.Setup(*this, true) || !TestTrue(TEXT("Undisclosed army has no editor"), C.Read() && S.BattleFocus &&
        S.BattleFocus->bPathPending && !S.Deployment && S.Options.IsEmpty() &&
        S.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported)) { return false; }
    if (!C.DiscloseArmy(*this) || !TestTrue(TEXT("The same request opens after army disclosure"),
        C.Read() && S.BattleFocus && S.BattleFocus->bPathPending && S.Deployment && S.Deployment->IsFlittingShadows() &&
        S.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && S.Options.IsEmpty())) { return false; }
    TestEqualSensitive(TEXT("Selection and path name the same effect"), S.Deployment->FlittingGrantDigest, Digest);
    TestEqualSensitive(TEXT("Original movement request"), S.BattleFocus->ActionRequest, C.Action);
    TestEqualSensitive(TEXT("Original movement result"), S.BattleFocus->ActionResult, C.Result);
    TestEqualSensitive(TEXT("Exact chosen effect"), S.BattleFocus->ShadowsDigest, Digest);
    const auto Proposal = C.Projection->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Swift)});
    TestTrue(TEXT("Conflicting grant has no editor or label"), C.Read() && !S.BattleFocus && !S.Deployment && S.Options.IsEmpty());
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Shadows)});
    Proposal->SetStringField(TEXT("source_decision_request_id"), C.Selection);
    TestTrue(TEXT("Conflicting request has no editor or label"), C.Read() && !S.BattleFocus && !S.Deployment && S.Options.IsEmpty());
    return true;
}

namespace
{
struct FBattleFocusPathControl : FBattleFocusControl
{
    bool OpenPath(FAutomationTestBase& Test)
    {
        return Setup(Test, true) && DiscloseArmy(Test) &&
            Test.TestTrue(TEXT("Current Flitting Shadows editor"), Read() && State.Deployment && State.BattleFocus &&
                State.BattleFocus->bPathPending && State.Deployment->IsFlittingShadows() &&
                State.Deployment->HasPlacementContext() && State.Deployment->Members.Num() == 5 &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty());
    }

    bool OpenSwift(FAutomationTestBase& Test)
    {
        if (!Setup(Test) || !Test.TestTrue(TEXT("Swift offered for the original action"),
            Read() && State.BattleFocus && !State.BattleFocus->bPathPending && !State.BattleFocus->SwiftDigest.IsEmpty()))
        { return false; }
        const auto Selected = Pending->GetObjectField(TEXT("payload"))->GetArrayField(TEXT("available_grants"))[1];
        const FString Digest = State.BattleFocus->SwiftDigest;
        if (!Setup(Test, true) || !DiscloseArmy(Test)) { return false; }
        const auto Context = Projection->GetObjectField(TEXT("pending_proposal"))->GetObjectField(TEXT("context"));
        Context->SetArrayField(TEXT("selected_movement_action_grants"), {Selected});
        Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(Swift)});
        return Test.TestTrue(TEXT("The current path binds the original Swift grant alone"),
            Read() && State.Deployment && State.Deployment->IsSwiftAsTheWind() && !State.Deployment->IsFlittingShadows() &&
            State.Deployment->HasPlacementContext() && State.Deployment->Members.Num() == 5 &&
            State.Deployment->SwiftGrantDigest.Equals(Digest, ESearchCase::CaseSensitive) &&
            State.Deployment->FlittingGrantDigest.IsEmpty() && State.BattleFocus && State.BattleFocus->bPathPending &&
            State.BattleFocus->SwiftDigest.Equals(Digest, ESearchCase::CaseSensitive) && State.BattleFocus->ShadowsDigest.IsEmpty() &&
            State.BattleFocus->ActionRequest.Equals(Action, ESearchCase::CaseSensitive) &&
            State.BattleFocus->ActionResult.Equals(Result, ESearchCase::CaseSensitive) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty());
    }

    static TArray<Warhammer::LiveCore::FDeploymentRow> Destinations(const FLiveCoreDeploymentRequest& Offer)
    {
        TArray<Warhammer::LiveCore::FDeploymentRow> Rows;
        for (const auto& Member : Offer.Members)
        {
            Rows.Add(Warhammer::LiveCore::FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.3f"), Member.StartInches.X + 0.25),
                FString::Printf(TEXT("%.3f"), Member.StartInches.Y), TEXT("178.5")});
        }
        return Rows;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFlittingShadowsCommandTest,
    "Warhammer.LiveCore.Unit.Movement.FlittingShadowsCommand", LiveSessionTestFlags)
bool FLiveCoreFlittingShadowsCommandTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FBattleFocusPathControl C;
    if (!C.OpenPath(*this)) { return false; }
    const auto& State = C.State;
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("Five direct paths for the active player's granted Normal Move"), Offer.IsPathMove() &&
        Offer.IsNormalMove() && !Offer.AllowsStay() && !Offer.SupportsWaypoints() && !Offer.BattleFocusBoardDigest.IsEmpty() &&
        Offer.FlittingGrantDigest.Equals(State.BattleFocus->ShadowsDigest, ESearchCase::CaseSensitive) &&
        Offer.PlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Offer.UnitId.Equals(C.Unit, ESearchCase::CaseSensitive) && Offer.RequestId.Equals(C.PathRequest, ESearchCase::CaseSensitive));
    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    const auto Rows = C.Destinations(Offer);
    E01::FReadError Error;
    TestFalse(TEXT("No Stay"), Draft.ReviewStay(Offer, Rows));
    TestFalse(TEXT("No waypoint pick"), Aim.Arm(State, 0, 0));
    auto Indirect = Rows;
    Indirect[0].Waypoints.Add(FWaypointRow{TEXT("40"), TEXT("10"), TEXT("180")});
    TestFalse(TEXT("No intermediate point in the preview"), Draft.Review(Offer, Indirect));
    if (!TestTrue(TEXT("Review binds all five endpoints"), Draft.Review(Offer, Rows) && Draft.Offer.IsSet() &&
        Draft.Offer->Matches(Offer) && Draft.Poses.Num() == 5)) { return false; }

    const FString CommandId = TEXT("cmd-flitting");
    const auto Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, CommandId, Draft.Poses);
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Current viewer request and revision"), E01::ReadCommandEnvelope(Wire, Envelope, Error,
        E01::EWireProfile::Contract49) && Envelope.RequestId.IsSet() && Envelope.ExpectedSessionRevision == 94 &&
        Envelope.RequestId->Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Envelope.CommandId.Equals(CommandId, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("The witness includes the issued mode and never repeats the grant"), Body->Values.Num() == 6 &&
        !Wire.Contains(TEXT("movement_action_grant")) && !Wire.Contains(C.Shadows) && !Wire.Contains(C.Action) &&
        !Wire.Contains(C.Result) && !Wire.Contains(TEXT("battle_focus_token")) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("normal"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("normal_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("normal_move"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto Witness = Body->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("One path per Ranger"), Witness->Values.Num() == 1 && Paths.Num() == 5)) { return false; }
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const auto& Member = Offer.Members[Index];
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        auto At = [&](int32 Point, double Offset, double Facing)
        {
            const auto Pose = Poses[Point]->AsObject();
            const auto Position = Pose->GetObjectField(TEXT("position"));
            return FMath::IsNearlyEqual(Position->GetNumberField(TEXT("x")), Member.StartInches.X + Offset, 1.e-9) &&
                FMath::IsNearlyEqual(Position->GetNumberField(TEXT("y")), Member.StartInches.Y, 1.e-9) &&
                Position->GetNumberField(TEXT("z")) == 0.0 &&
                Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Facing;
        };
        TestTrue(TEXT("Exact member, original start and reviewed destination"), Path->Values.Num() == 2 &&
            Path->GetStringField(TEXT("model_id")).Equals(Member.ModelId, ESearchCase::CaseSensitive) &&
            Poses.Num() == 2 && At(0, 0.0, Member.StartFacingDegrees) && At(1, 0.25, 178.5));
    }

    auto Bad = Draft.Poses;
    Bad[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(40, 10), 180});
    TestTrue(TEXT("Reject an injected waypoint"), LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, Bad).IsEmpty());
    Bad = Draft.Poses;
    Bad[0].ModelId = Bad[1].ModelId;
    TestTrue(TEXT("Reject duplicate member"), LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, Bad).IsEmpty());
    auto Changed = Offer;
    Changed.BattleFocusBoardDigest.Reset();
    TestTrue(TEXT("No detached board"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Draft.Poses).IsEmpty());
    Changed = Offer;
    Changed.FlittingGrantDigest.Reset();
    TestTrue(TEXT("No detached grant"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Draft.Poses).IsEmpty());
    Changed = Offer;
    Changed.Action = ELiveCoreGroundAction::NormalMove;
    TestTrue(TEXT("Cannot promote a granted path to the ordinary editor"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Draft.Poses).IsEmpty());
    Changed = Offer;
    Changed.Members.Pop();
    Bad = Draft.Poses;
    Bad.Pop();
    TestTrue(TEXT("Cannot remove a member and its matching row"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Bad).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSwiftAsTheWindCommandTest,
    "Warhammer.LiveCore.Unit.Movement.SwiftAsTheWindCommand", LiveSessionTestFlags)
bool FLiveCoreSwiftAsTheWindCommandTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FBattleFocusPathControl C;
    if (!C.OpenSwift(*this)) { return false; }
    const auto Offer = *C.State.Deployment;
    const auto Rows = C.Destinations(Offer);
    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    TestTrue(TEXT("Direct Normal Move only"), Offer.IsNormalMove() && Offer.IsPathMove() && !Offer.IsAdvance() &&
        !Offer.AllowsStay() && !Offer.SupportsWaypoints() && !Aim.Arm(C.State, 0, 0));
    auto Indirect = Rows;
    Indirect[0].Waypoints.Add(FWaypointRow{TEXT("40"), TEXT("10"), TEXT("180")});
    TestFalse(TEXT("No waypoint review"), Draft.Review(Offer, Indirect));
    if (!TestTrue(TEXT("Review the five Rangers together"),
        Draft.Review(Offer, Rows) && Draft.Offer && Draft.Offer->Matches(Offer) && Draft.Poses.Num() == 5)) { return false; }
    const FString Id = TEXT("cmd-swift");
    const FString Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, Id, Draft.Poses);
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("Only the current path request is answered"),
        E01::ReadCommandEnvelope(Wire, Envelope, Error, E01::EWireProfile::Contract49) &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Envelope.ExpectedSessionRevision == 94 && Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Normal movement witness without grants, bonus, Overwatch effects or token spend"),
        Body->Values.Num() == 6 && Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("normal_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("normal_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("normal"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Body->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths")).Num() == 5 &&
        !Wire.Contains(C.Swift) && !Wire.Contains(C.Shadows) && !Wire.Contains(TEXT("movement_bonus")) &&
        !Wire.Contains(TEXT("battle_focus_token")) && !Wire.Contains(TEXT("fire_overwatch")));
    auto Invalid = Draft.Poses;
    Invalid[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(40, 10), 180});
    TestTrue(TEXT("No waypoint on the wire"), LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, Invalid).IsEmpty());
    auto Reject = [&](const FLiveCoreDeploymentRequest& Altered)
    {
        return !Altered.HasPlacementContext() && !Offer.Matches(Altered) &&
            LiveCoreProtocol::MakeDeploymentCommand(Altered, Id, Draft.Poses).IsEmpty();
    };
    auto Changed = Offer;
    Changed.Action = ELiveCoreGroundAction::FlittingShadows;
    TestTrue(TEXT("A Swift grant cannot suppress Overwatch"), Reject(Changed));
    Changed = Offer;
    Changed.FlittingGrantDigest = Offer.SwiftGrantDigest;
    TestTrue(TEXT("No second grant on a reviewed path"), Reject(Changed));
    Changed = Offer;
    Changed.SwiftGrantDigest.Reset();
    TestTrue(TEXT("No detached Swift grant"), Reject(Changed));
    Changed = Offer;
    Changed.BattleFocusBoardDigest.Reset();
    TestTrue(TEXT("No detached board"), Reject(Changed));

    // Keep the same viewer, revision, request and starts. Only the selected grant changes.
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    if (!C.OpenPath(*this)) { return false; }
    const auto& Shadows = *C.State.Deployment;
    TestTrue(TEXT("Switching grants invalidates the reviewed path"),
        Shadows.Revision == Offer.Revision && Shadows.RequestId.Equals(Offer.RequestId, ESearchCase::CaseSensitive) &&
        Shadows.Members == Offer.Members && !Offer.Matches(Shadows));
    TestEqualSensitive(TEXT("Both grants use the same ordinary witness for identical inputs"), Wire,
        LiveCoreProtocol::MakeDeploymentCommand(Shadows, Id, Draft.Poses));
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Discard the stale Swift draft"), !Draft.Offer && Draft.Poses.IsEmpty() && Draft.Rows.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSwiftAsTheWindScopeTest,
    "Warhammer.LiveCore.Unit.Movement.SwiftAsTheWindScope", LiveSessionTestFlags)
bool FLiveCoreSwiftAsTheWindScopeTest::RunTest(const FString& Parameters)
{
    FBattleFocusPathControl C;
    if (!C.OpenSwift(*this)) { return false; }
    const auto& State = C.State;
    const auto Offer = *State.Deployment;
    const auto Proposal = C.Projection->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Grant = Context->GetArrayField(TEXT("selected_movement_action_grants"))[0]->AsObject();
    const auto Effect = Grant->GetObjectField(TEXT("unit_effect_payload"));
    const auto Spend = Grant->GetObjectField(TEXT("decision_effect_payload"));
    auto Blocked = [&]()
    {
        return C.Read() && !State.BattleFocus && !State.Deployment && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    const FString Unknown = C.Swift + TEXT("_other");
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(Unknown)});
    Grant->SetStringField(TEXT("hook_id"), Unknown);
    TestTrue(TEXT("An unknown hook cannot borrow the Swift effect"), Blocked());
    Grant->SetStringField(TEXT("hook_id"), C.Swift);
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Shadows)});
    TestTrue(TEXT("The hook list and selected grant must match"), Blocked());
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Swift)});
    Grant->SetNumberField(TEXT("movement_bonus_inches"), 0);
    TestTrue(TEXT("Wrong grant bonus"), Blocked());
    Grant->SetNumberField(TEXT("movement_bonus_inches"), 2);
    Effect->SetNumberField(TEXT("movement_bonus_inches"), 3);
    TestTrue(TEXT("Wrong unit bonus"), Blocked());
    Effect->SetNumberField(TEXT("movement_bonus_inches"), 2);
    Effect->SetBoolField(TEXT("fire_overwatch_forbidden"), true);
    TestTrue(TEXT("Swift cannot include Flitting Shadows protection"), Blocked());
    Effect->RemoveField(TEXT("fire_overwatch_forbidden"));
    Grant->SetStringField(TEXT("unit_effect_expiration"), TEXT("end_turn"));
    TestTrue(TEXT("Wrong duration"), Blocked());
    Grant->SetStringField(TEXT("unit_effect_expiration"), TEXT("end_phase"));
    Spend->SetNumberField(TEXT("battle_focus_token_cost"), 0);
    TestTrue(TEXT("Wrong token cost"), Blocked());
    Spend->SetNumberField(TEXT("battle_focus_token_cost"), 1);
    Spend->SetStringField(TEXT("turn_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Wrong payer"), Blocked());
    Spend->SetStringField(TEXT("turn_player_id"), TEXT("player-b"));
    Spend->SetStringField(TEXT("movement_action_request_id"), C.Selection);
    TestTrue(TEXT("Wrong source request"), Blocked());
    Spend->SetStringField(TEXT("movement_action_request_id"), C.Action);
    const auto Hints = C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("display_hints"));
    Hints->SetStringField(TEXT("confirm_label"), TEXT("Submit Placement"));
    TestTrue(TEXT("Wrong interaction"), Blocked());
    Hints->SetStringField(TEXT("confirm_label"), TEXT("Submit Paths"));
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("The other viewer has no controls"), C.Read() && !State.Deployment && !State.BattleFocus &&
        State.Options.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    if (!TestTrue(TEXT("Restoring the matching request restores the path"),
        C.Read() && State.Deployment && Offer.Matches(*State.Deployment))) { return false; }
    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    Models->GetObjectField(Offer.Members[0].ModelId)->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("Five placed Rangers required"), Blocked());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFlittingShadowsScopeTest,
    "Warhammer.LiveCore.Unit.Movement.FlittingShadowsScope", LiveSessionTestFlags)
bool FLiveCoreFlittingShadowsScopeTest::RunTest(const FString& Parameters)
{
    FBattleFocusPathControl C;
    if (!C.Setup(*this)) { return false; }
    const auto SwiftGrant = C.Pending->GetObjectField(TEXT("payload"))->GetArrayField(TEXT("available_grants"))[1];
    if (!C.OpenPath(*this)) { return false; }
    const auto& State = C.State;
    const auto Proposal = C.Projection->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Shadows = Context->GetArrayField(TEXT("selected_movement_action_grants"))[0];
    const auto Grant = Shadows->AsObject();
    const auto Replay = Grant->GetObjectField(TEXT("replay_payload"));
    auto Blocked = [&]()
    {
        return C.Read() && !State.Deployment && State.Options.IsEmpty() && !State.BattleFocus &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Other player receives no controls"), C.Read() && !State.Deployment && State.Options.IsEmpty() &&
        !State.BattleFocus && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    C.Projection->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Wrong active player"), Blocked());
    C.Projection->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    Context->SetStringField(TEXT("movement_mode"), TEXT("advance"));
    TestTrue(TEXT("Conflicting mode"), Blocked());
    Context->SetStringField(TEXT("movement_mode"), TEXT("normal"));
    Replay->SetStringField(TEXT("movement_action_request_id"), C.Selection);
    TestTrue(TEXT("Wrong replay action"), Blocked());
    Replay->SetStringField(TEXT("movement_action_request_id"), C.Action);
    Replay->SetStringField(TEXT("unit_instance_id"), TEXT("army-alpha:scout-redeploy-unit"));
    TestTrue(TEXT("Wrong replay unit"), Blocked());
    Replay->SetStringField(TEXT("unit_instance_id"), C.Unit);
    Grant->GetObjectField(TEXT("decision_effect_payload"))->SetNumberField(TEXT("battle_focus_token_cost"), 2);
    TestTrue(TEXT("Wrong spend"), Blocked());
    Grant->GetObjectField(TEXT("decision_effect_payload"))->SetNumberField(TEXT("battle_focus_token_cost"), 1);
    Grant->SetStringField(TEXT("unit_effect_expiration"), TEXT("end_phase"));
    TestTrue(TEXT("Wrong expiration"), Blocked());
    Grant->SetStringField(TEXT("unit_effect_expiration"), TEXT("end_turn"));
    Context->SetArrayField(TEXT("selected_movement_action_grants"), {Shadows, SwiftGrant});
    TestTrue(TEXT("Additional grant"), Blocked());
    Context->SetArrayField(TEXT("selected_movement_action_grants"), {SwiftGrant});
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Swift)});
    TestTrue(TEXT("Swift as the Wind has its own editor"), C.Read() && State.Deployment && State.BattleFocus &&
        State.BattleFocus->bPathPending && State.Deployment->IsSwiftAsTheWind() && !State.Deployment->IsFlittingShadows() &&
        State.Deployment->SwiftGrantDigest.Equals(State.BattleFocus->SwiftDigest, ESearchCase::CaseSensitive) &&
        State.Deployment->FlittingGrantDigest.IsEmpty() && State.BattleFocus->ShadowsDigest.IsEmpty() &&
        State.Options.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment);
    Context->SetArrayField(TEXT("selected_movement_action_grants"), {Shadows});
    Context->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {MakeShared<FJsonValueString>(C.Shadows)});

    // A stripped nested copy cannot reach the ordinary Normal Move fallback.
    TSharedPtr<FJsonObject> Plain;
    E01::FReadError Error;
    if (!E01::ParseObject(Serialize(Proposal.ToSharedRef()), Plain, Error)) { return false; }
    const auto Inner = C.Pending->GetObjectField(TEXT("payload"));
    Plain->GetObjectField(TEXT("context"))->SetArrayField(TEXT("selected_movement_action_grants"), {});
    Plain->GetObjectField(TEXT("context"))->SetArrayField(TEXT("selected_movement_action_grant_hook_ids"), {});
    Inner->SetObjectField(TEXT("proposal_request"), Plain);
    TestTrue(TEXT("Outer proposal retains the grant"), Blocked());
    Inner->SetObjectField(TEXT("proposal_request"), Proposal);
    C.Projection->SetObjectField(TEXT("pending_proposal"), Plain);
    TestTrue(TEXT("Nested proposal retains the grant"), Blocked());
    C.Projection->SetObjectField(TEXT("pending_proposal"), Proposal);
    if (!TestTrue(TEXT("Consistent copies restore the editor"), C.Read() && State.Deployment && State.Deployment->IsFlittingShadows()))
    { return false; }
    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Row = Models->GetObjectField(State.Deployment->Members[0].ModelId);
    Row->SetStringField(TEXT("rules_unit_instance_id"), TEXT("army-alpha:scout-redeploy-unit"));
    TestTrue(TEXT("Attached or substituted rules member"), Blocked());
    Row->SetStringField(TEXT("rules_unit_instance_id"), C.Unit);
    Row->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("Missing Ranger"), Blocked());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFlittingShadowsRecoveryTest,
    "Warhammer.LiveCore.Unit.Movement.FlittingShadowsRecovery", LiveSessionTestFlags)
bool FLiveCoreFlittingShadowsRecoveryTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FBattleFocusPathControl C;
    if (!C.OpenPath(*this)) { return false; }
    const auto& State = C.State;
    const auto Original = *State.Deployment;
    FDeploymentDraft Draft;
    const auto Rows = C.Destinations(Original);
    if (!TestTrue(TEXT("Reviewed before board drift"), Draft.Review(Original, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    bool bChangedOpponent = false;
    for (const auto& Entry : Models->Values)
    {
        const auto Model = Entry.Value->AsObject();
        if (!Model->GetStringField(TEXT("owner_player_id")).Equals(TEXT("player-a"), ESearchCase::CaseSensitive) ||
            !Model->GetStringField(TEXT("state")).Equals(TEXT("placed"), ESearchCase::CaseSensitive)) { continue; }
        const auto Pose = Model->GetObjectField(TEXT("pose"));
        const double OldFacing = Pose->GetNumberField(TEXT("facing_degrees"));
        Pose->SetNumberField(TEXT("facing_degrees"), OldFacing >= 359.0 ? OldFacing - 1 : OldFacing + 1);
        bChangedOpponent = Pose->GetNumberField(TEXT("facing_degrees")) != OldFacing;
        break;
    }
    if (!TestTrue(TEXT("Rotated a placed opponent"), bChangedOpponent) ||
        !TestTrue(TEXT("Fresh board retains the issued path"), C.Read() && State.Deployment.IsSet()) ||
        !TestTrue(TEXT("Unchanged revision and proposal"), Original.Revision == State.Deployment->Revision &&
            Original.ProposalDigest.Equals(State.Deployment->ProposalDigest, ESearchCase::CaseSensitive)) ||
        !TestTrue(TEXT("Opponent rotation changes the board digest"),
            !Original.BattleFocusBoardDigest.Equals(State.Deployment->BattleFocusBoardDigest, ESearchCase::CaseSensitive)) ||
        !TestFalse(TEXT("Board drift at the same revision invalidates the reviewed offer"),
            Original.Matches(*State.Deployment))) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Stale paths cleared"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty());
    const auto Prior = *State.Deployment;
    if (!TestTrue(TEXT("Review fresh delivery"), Draft.Review(Prior, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    LiveCoreProtocol::FOutcome Rejection;
    Rejection.Code = TEXT("proposal_invalid");
    Rejection.bCommitted = true;
    Rejection.Revision = 97;
    TestTrue(TEXT("Recorded rejection"), LiveCoreProtocol::ApplyKnownCommandOutcome(Rejection, 422, true, C.State));
    const FString Reissued = TEXT("view-request-") + FString::ChrN(64, TEXT('2'));
    const FString Failed = TEXT("view-result-") + FString::ChrN(64, TEXT('3'));
    const auto Proposal = C.Projection->GetObjectField(TEXT("pending_proposal"));
    C.Root->SetNumberField(TEXT("session_revision"), 97);
    C.Pending->SetStringField(TEXT("request_id"), Reissued);
    C.BoardUI->SetStringField(TEXT("request_id"), Reissued);
    Proposal->SetStringField(TEXT("request_id"), Reissued);
    // A recorded invalid Normal Move keeps the action and grant but replaces the path request.
    if (!TestTrue(TEXT("Reissued editor retains the same grant and recorded rejection"), C.Read() &&
        State.Deployment && State.Deployment->IsFlittingShadows() && State.BattleFocus &&
        State.Deployment->FlittingGrantDigest.Equals(Prior.FlittingGrantDigest, ESearchCase::CaseSensitive) &&
        State.Error.Contains(TEXT("HTTP 422")) && !State.AcceptedActionCount && !Prior.Matches(*State.Deployment)))
    { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Reissue discards the previous paths"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty());
    if (!TestTrue(TEXT("Review the corrected paths separately"), Draft.Review(*State.Deployment, Rows))) { return false; }
    const FString Correction = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, TEXT("correction"), Draft.Poses);
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    TestTrue(TEXT("Only the reissued request may receive the correction"),
        E01::ReadCommandEnvelope(Correction, Envelope, Error, E01::EWireProfile::Contract49) &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(Reissued, ESearchCase::CaseSensitive) &&
        Envelope.ExpectedSessionRevision == 97 && !Correction.Contains(C.PathRequest));
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    Proposal->SetStringField(TEXT("source_decision_result_id"), Failed);
    TestTrue(TEXT("A changed source result cannot silently reuse an old grant"), C.Read() &&
        !State.Deployment && !State.BattleFocus && State.Options.IsEmpty() && State.Error.Contains(TEXT("HTTP 422")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported && !State.AcceptedActionCount);
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("No stale submission"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty());
    C.Root->SetNumberField(TEXT("session_revision"), 94);
    TestFalse(TEXT("Reject a stale delivery"), C.Read());
    TestTrue(TEXT("No fallback controls"), !State.Deployment && !State.BattleFocus && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerOfferTest, "Warhammer.LiveCore.Unit.Movement.RangerOffer", LiveSessionTestFlags)
bool FLiveCoreRangerOfferTest::RunTest(const FString& Parameters)
{
    FRangerReactionControl C;
    if (!C.Build(*this)) { return false; }
    const auto& State = C.State;
    if (!TestTrue(TEXT("B has both issued choices during A's Movement"), C.Read() && State.RangerReaction.IsSet() &&
        !State.RangerReaction->bPathPending && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 2 && !State.Deployment.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Visible reacting unit"), State.RangerReaction->UnitId, C.Unit);
    TestEqual(TEXT("Core supplied allowance"), State.RangerReaction->DistanceInches, 4);
    TestEqualSensitive(TEXT("Issued selection request"), State.RequestId, C.Selection);
    TestEqualSensitive(TEXT("First option declines"), State.Options[0].Id, FString(TEXT("decline_triggered_movement")));
    TestEqualSensitive(TEXT("Second option selects"), State.Options[1].Id, TEXT("triggered:") + C.Unit);
    TestEqualSensitive(TEXT("Readable decline"), State.FiniteOptionLabel(0), FString(TEXT("Decline reaction")));
    TestEqualSensitive(TEXT("Readable selection"), State.FiniteOptionLabel(1), FString(TEXT("Choose Rangers")));
    for (const auto& Option : State.Options)
    {
        TestTrue(TEXT("Enabled issued option"), Option.bAvailable);
        const FString Body = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("choice-test"), State.SessionRevision, State.RequestId, Option.Id);
        E01::FCommandEnvelope Envelope;
        E01::FReadError Error;
        if (!TestTrue(TEXT("Finite submission"), E01::ReadCommandEnvelope(Body, Envelope, Error, E01::EWireProfile::Contract49) &&
            Envelope.SubmissionKind == TEXT("finite_option") && Envelope.RequestId.IsSet())) { return false; }
        TestEqualSensitive(TEXT("Current viewer alias"), Envelope.RequestId.GetValue(), C.Selection);
        TestEqual(TEXT("Exact revision"), Envelope.ExpectedSessionRevision, int64(91));
        TestEqualSensitive(TEXT("No rewritten option"),
            Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")), Option.Id);
    }
    LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
    TestTrue(TEXT("Dispatch or refresh clears the reaction and both buttons"),
        !State.RangerReaction.IsSet() && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    C.Root->SetNumberField(TEXT("session_revision"), 90);
    TestFalse(TEXT("Older delivery cannot restore the reaction"), C.Read());
    TestTrue(TEXT("No stale submission"), !State.RangerReaction.IsSet() && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerScopeTest, "Warhammer.LiveCore.Unit.Movement.RangerScope", LiveSessionTestFlags)
bool FLiveCoreRangerScopeTest::RunTest(const FString& Parameters)
{
    using Presentation = ELiveCoreDecisionPresentation;
    FRangerReactionControl C;
    if (!C.Build(*this) || !TestTrue(TEXT("Initial offer"), C.Read() && C.State.RangerReaction.IsSet())) { return false; }
    auto Blocked = [&](Presentation Expected = Presentation::UnsupportedRangerReaction)
    {
        return C.Read() && C.State.DecisionPresentation == Expected && C.State.Options.IsEmpty() &&
            !C.State.RangerReaction.IsSet() && !C.State.Deployment.IsSet();
    };
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Another actor owns this delivery"), Blocked(Presentation::OtherActor));
    C.Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("SELECT_TRIGGERED_MOVEMENT"));
    TestTrue(TEXT("Wrong decision type cannot bypass Ranger validation"), Blocked());
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_prebattle_action"));
    TestTrue(TEXT("Unrelated type with a Ranger payload has no raw buttons"), Blocked());
    C.Pending->SetStringField(TEXT("decision_type"), TEXT("select_triggered_movement"));
    C.BoardUI->SetStringField(TEXT("request_id"), C.PathRequest);
    TestTrue(TEXT("Different viewer request alias on board"), Blocked());
    C.BoardUI->SetStringField(TEXT("request_id"), C.Selection);
    const auto Request = C.Pending->GetObjectField(TEXT("payload"));
    const auto Options = C.Pending->GetArrayField(TEXT("options"));
    const auto Decline = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Choose = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    Request->SetStringField(TEXT("source_rule_id"), TEXT("different"));
    TestTrue(TEXT("Inconsistent ability never falls back to generic options"), Blocked());
    Request->SetStringField(TEXT("source_rule_id"), C.SourceId);
    Decline->SetBoolField(TEXT("declined"), false);
    TestTrue(TEXT("Malformed decline blocks both controls"), Blocked());
    Decline->SetBoolField(TEXT("declined"), true);
    Choose->SetStringField(TEXT("unit_instance_id"), C.Unit.ToUpper());
    TestTrue(TEXT("Selected unit is case sensitive"), Blocked());
    Choose->SetStringField(TEXT("unit_instance_id"), C.Unit);
    Choose->SetBoolField(TEXT("take_to_the_skies"), true);
    TestTrue(TEXT("Flight choice is outside this reaction"), Blocked());
    Choose->SetBoolField(TEXT("take_to_the_skies"), false);
    const auto Descriptor = Choose->GetObjectField(TEXT("descriptor"));
    Descriptor->SetNumberField(TEXT("max_distance_inches"), 5);
    TestTrue(TEXT("Conflicting distance in one option"), Blocked());
    Descriptor->SetNumberField(TEXT("max_distance_inches"), 4);
    const auto Card = C.Projection->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(C.Unit);
    Card->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    TestTrue(TEXT("Contradictory membership"), Blocked());
    Card->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Restoring the supported request"), C.Read() && C.State.RangerReaction.IsSet());
    FString Error;
    const FString Valid = Serialize(C.Root.ToSharedRef());
    for (const auto& Invalid : TArray<FString>{FString(), TEXT("   "), C.SourceId.ToUpper()})
    {
        const FString InvalidSource = Valid.Replace(*C.SourceId, *Invalid);
        TestTrue(TEXT("Missing, blank or case-drifted source cannot expose untyped controls"),
            LiveCoreProtocol::ReadProjection(InvalidSource, C.State.SessionId, C.State, Error, TEXT("player-b"), TEXT("game-1")) &&
            C.State.DecisionPresentation == Presentation::UnsupportedRangerReaction && C.State.Options.IsEmpty() && !C.State.RangerReaction);
    }
    for (const TCHAR* Action : {TEXT("advance"), TEXT("fall_back")})
    {
        const FString Changed = Valid.Replace(TEXT("normal_move"), Action, ESearchCase::CaseSensitive);
        TestTrue(TEXT("Other enemy move endings keep both choices"),
            LiveCoreProtocol::ReadProjection(Changed, C.State.SessionId, C.State, Error, TEXT("player-b"), TEXT("game-1")) &&
            C.State.DecisionPresentation == Presentation::FiniteOptions && C.State.Options.Num() == 2 && C.State.RangerReaction);
    }
    const auto Replay = Choose->GetObjectField(TEXT("eligible_unit"))->GetObjectField(TEXT("replay_payload"));
    Replay->SetStringField(TEXT("movement_phase_action"), TEXT("advance"));
    TestTrue(TEXT("Mismatched move endings hide the reaction"), Blocked());
    Replay->SetStringField(TEXT("movement_phase_action"), TEXT("normal_move"));
    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    for (const auto& Entry : Models->Values)
    {
        const auto Member = Entry.Value->AsObject();
        if (Member->GetStringField(TEXT("owner_player_id")) == TEXT("player-a") && Member->GetStringField(TEXT("state")) == TEXT("placed"))
        {
            Member->SetStringField(TEXT("split_origin"), TEXT("unrelated-component"));
            TestTrue(TEXT("A split outside the reacting unit does not remove the choice"),
                C.Read() && C.State.Options.Num() == 2 && C.State.RangerReaction &&
                C.State.Models[0].PlacedUnitId.IsEmpty());
            Member->RemoveField(TEXT("split_origin"));
            break;
        }
    }
    const FString Other = Valid.Replace(*C.SourceId, TEXT("another-triggered-rule"));
    TestTrue(TEXT("An unrelated trigger retains generic finite labels"),
        LiveCoreProtocol::ReadProjection(Other, C.State.SessionId, C.State, Error, TEXT("player-b"), TEXT("game-1")) &&
        C.State.DecisionPresentation == Presentation::FiniteOptions && !C.State.RangerReaction.IsSet() &&
        C.State.Options.Num() == 2 && C.State.FiniteOptionLabel(1).Equals(TEXT("Triggered ") + C.Unit, ESearchCase::CaseSensitive));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerPathPendingTest, "Warhammer.LiveCore.Unit.Movement.RangerPathPending", LiveSessionTestFlags)
bool FLiveCoreRangerPathPendingTest::RunTest(const FString& Parameters)
{
    FRangerReactionControl C;
    if (!C.Build(*this) || !TestTrue(TEXT("Finite reaction first"), C.Read() && C.State.Options.Num() == 2) ||
        !C.Install(*this, true)) { return false; }
    const auto& State = C.State;
    auto ReadOnly = [&]()
    {
        return C.Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.Deployment.IsSet() && State.Options.IsEmpty();
    };
    TestTrue(TEXT("Fresh proposal supersedes selection with a read-only Normal Move"),
        ReadOnly() && State.RangerReaction.IsSet() && State.RangerReaction->bPathPending &&
        State.RangerReaction->UnitId.Equals(C.Unit, ESearchCase::CaseSensitive) && State.RangerReaction->DistanceInches == 4 &&
        State.RequestId.Equals(C.PathRequest, ESearchCase::CaseSensitive) && State.Models.Num() == 10);
    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    for (const auto& Entry : Models->Values)
    {
        const auto Member = Entry.Value->AsObject();
        if (Member->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive))
        {
            Member->SetStringField(TEXT("state"), TEXT("destroyed"));
            break;
        }
    }
    if (!C.Install(*this, false)) { return false; }
    C.Root->SetNumberField(TEXT("session_revision"), 95);
    TestTrue(TEXT("A casualty does not suppress an issued choice or decline"), C.Read() &&
        State.Models.Num() == 9 && State.RangerReaction && !State.RangerReaction->bPathPending && State.Options.Num() == 2);
    if (!C.Install(*this, true)) { return false; }
    C.Root->SetNumberField(TEXT("session_revision"), 98);
    TestTrue(TEXT("Surviving Rangers still have a pending path"), ReadOnly() &&
        State.Models.Num() == 9 && State.RangerReaction && State.RangerReaction->bPathPending);
    const auto Proposal = C.Projection->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    Context->SetStringField(TEXT("selection_request_id"), C.PathRequest);
    TestTrue(TEXT("Proposal cannot be its own source"), ReadOnly() && !State.RangerReaction.IsSet());
    Context->SetStringField(TEXT("selection_request_id"), C.Selection);
    TestTrue(TEXT("Recovery requires a new valid snapshot"), ReadOnly() && State.RangerReaction.IsSet());
    C.Projection->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Missing proposal copy removes old preview"), ReadOnly() && !State.RangerReaction.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerPathCommandTest,
    "Warhammer.LiveCore.Unit.Movement.RangerPathCommand", LiveSessionTestFlags)
bool FLiveCoreRangerPathCommandTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FRangerReactionControl C;
    FString RosterText;
    TSharedPtr<FJsonObject> Example;
    E01::FReadError Error;
    if (!C.Build(*this) || !C.Install(*this, true) ||
        !LoadSelected(*this, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), RosterText) ||
        !TestTrue(TEXT("Public roster example"), E01::ParseObject(RosterText, Example, Error))) { return false; }

    // The historical board alone lacks the army disclosure needed by the editor.
    C.Projection->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
    const auto& State = C.State;
    auto Opens = [&](int32 Count)
    {
        return C.Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment &&
            State.Options.IsEmpty() && State.Deployment.IsSet() && State.Deployment->IsRangerMove() &&
            State.Deployment->HasPlacementContext() && State.Deployment->Members.Num() == Count;
    };
    if (!TestTrue(TEXT("B can enter five direct paths during A's turn"), Opens(5))) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("The issued path binds the reacting army, limit and board"), Offer.IsPathMove() &&
        !Offer.AllowsStay() && !Offer.SupportsWaypoints() && !Offer.RangerBoardDigest.IsEmpty() &&
        Offer.RangerLimitInches == 4 && Offer.PlayerId.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Offer.ArmyId.Equals(TEXT("army-beta"), ESearchCase::CaseSensitive) &&
        Offer.UnitId.Equals(C.Unit, ESearchCase::CaseSensitive) && Offer.RequestId.Equals(C.PathRequest, ESearchCase::CaseSensitive));

    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    TArray<FDeploymentRow> Rows;
    for (const auto& Member : Offer.Members)
    {
        Rows.Add(FDeploymentRow{Member.ModelId, FString::Printf(TEXT("%.3f"), Member.StartInches.X + 0.25),
            FString::Printf(TEXT("%.3f"), Member.StartInches.Y), TEXT("178.5")});
    }
    TestFalse(TEXT("No Stay"), Draft.ReviewStay(Offer, Rows));
    TestFalse(TEXT("No waypoint pick"), Aim.Arm(State, 0, 0));
    auto Indirect = Rows;
    Indirect[0].Waypoints.Add(FWaypointRow{TEXT("40"), TEXT("10"), TEXT("180")});
    TestFalse(TEXT("No intermediate point in the preview"), Draft.Review(Offer, Indirect));
    if (!TestTrue(TEXT("Review binds all five endpoints"), Draft.Review(Offer, Rows) && Draft.Offer.IsSet() &&
        Draft.Offer->Matches(Offer) && Draft.Poses.Num() == 5)) { return false; }

    const FString CommandId = TEXT("cmd-ranger");
    const auto Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, CommandId, Draft.Poses);
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Current viewer request and revision"), E01::ReadCommandEnvelope(Wire, Envelope, Error,
        E01::EWireProfile::Contract49) && Envelope.RequestId.IsSet() && Envelope.ExpectedSessionRevision == 94 &&
        Envelope.RequestId->Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Envelope.CommandId.Equals(CommandId, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("The mode belongs to Core's descriptor only"), Body->Values.Num() == 5 &&
        !Body->HasField(TEXT("movement_mode")) &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.PathRequest, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("surge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("surge_move"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto Witness = Body->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("One path per Ranger"), Witness->Values.Num() == 1 && Paths.Num() == 5)) { return false; }
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const auto& Member = Offer.Members[Index];
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        auto At = [&](int32 Point, double Offset, double Facing)
        {
            const auto Pose = Poses[Point]->AsObject();
            const auto Position = Pose->GetObjectField(TEXT("position"));
            return FMath::IsNearlyEqual(Position->GetNumberField(TEXT("x")), Member.StartInches.X + Offset, 1.e-9) &&
                FMath::IsNearlyEqual(Position->GetNumberField(TEXT("y")), Member.StartInches.Y, 1.e-9) &&
                Position->GetNumberField(TEXT("z")) == 0.0 &&
                Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Facing;
        };
        TestTrue(TEXT("Exact member, original start and reviewed destination"), Path->Values.Num() == 2 &&
            Path->GetStringField(TEXT("model_id")).Equals(Member.ModelId, ESearchCase::CaseSensitive) &&
            Poses.Num() == 2 && At(0, 0.0, Member.StartFacingDegrees) && At(1, 0.25, 178.5));
    }

    auto Bad = Draft.Poses;
    Bad[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(40, 10), 180});
    TestTrue(TEXT("Reject an injected waypoint"), LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, Bad).IsEmpty());
    Bad = Draft.Poses;
    Bad[0].ModelId = Bad[1].ModelId;
    TestTrue(TEXT("Reject duplicate member"), LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, Bad).IsEmpty());
    // Core keeps the selection on a recorded invalid path and issues a different
    // request with the rejected result as its source. No stale UI can resubmit.
    {
        FRangerReactionControl Retry;
        if (!Retry.Build(*this) || !Retry.Install(*this, true)) { return false; }
        Retry.Projection->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
        if (!TestTrue(TEXT("Initial editable path"), Retry.Read() && Retry.State.Deployment.IsSet())) { return false; }
        const auto Previous = *Retry.State.Deployment;
        FDeploymentDraft Submitted;
        auto TooFar = Rows;
        TooFar[0].X = TEXT("21");
        if (!TestTrue(TEXT("Reviewed an implausible destination"), Submitted.Review(Previous, TooFar))) { return false; }
        Submitted.Stage = FDeploymentDraft::EStage::Submitted;
        LiveCoreProtocol::FOutcome Rejection;
        Rejection.Code = TEXT("proposal_invalid");
        Rejection.bCommitted = true;
        Rejection.Revision = 97;
        TestTrue(TEXT("Recorded 422"), LiveCoreProtocol::ApplyKnownCommandOutcome(Rejection, 422, true, Retry.State));
        const FString Fresh = TEXT("view-request-") + FString::ChrN(64, TEXT('e'));
        const FString Failed = TEXT("view-result-") + FString::ChrN(64, TEXT('f'));
        auto Reissued = Retry.Projection->GetObjectField(TEXT("pending_proposal"));
        Retry.Root->SetNumberField(TEXT("session_revision"), 97);
        Retry.Pending->SetStringField(TEXT("request_id"), Fresh);
        Retry.BoardUI->SetStringField(TEXT("request_id"), Fresh);
        Reissued->SetStringField(TEXT("request_id"), Fresh);
        Reissued->SetStringField(TEXT("source_decision_result_id"), Failed);
        if (!TestTrue(TEXT("New editor, original context and no acceptance"), Retry.Read() && Retry.State.Deployment &&
            Retry.State.Error.Contains(TEXT("HTTP 422")) && !Retry.State.AcceptedActionCount &&
            !Previous.Matches(*Retry.State.Deployment))) { return false; }
        Submitted.OnSessionChanged(Retry.State);
        TestTrue(TEXT("No retained submission"), !Submitted.Offer && Submitted.Rows.IsEmpty() && Submitted.Poses.IsEmpty());
        TestTrue(TEXT("Review correction separately"), Submitted.Review(*Retry.State.Deployment, Rows));
        const auto Corrected = LiveCoreProtocol::MakeDeploymentCommand(*Retry.State.Deployment, TEXT("correction"), Submitted.Poses);
        E01::FCommandEnvelope NewEnvelope;
        TestTrue(TEXT("Only the new path reference is submitted"), E01::ReadCommandEnvelope(Corrected, NewEnvelope, Error,
            E01::EWireProfile::Contract49) && NewEnvelope.RequestId.IsSet() && NewEnvelope.ExpectedSessionRevision == 97 &&
            NewEnvelope.RequestId->Equals(Fresh, ESearchCase::CaseSensitive) && !Corrected.Contains(Retry.PathRequest));
        const auto Rebound = *Retry.State.Deployment;
        Reissued->SetStringField(TEXT("source_decision_result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('1')));
        TestTrue(TEXT("Source-only drift also invalidates review"), Retry.Read() && Retry.State.Deployment &&
            !Rebound.Matches(*Retry.State.Deployment));
        Reissued->GetObjectField(TEXT("context"))->SetStringField(TEXT("selection_result_id"), TEXT("invalid"));
        TestTrue(TEXT("Both result aliases are still required"), Retry.Read() && !Retry.State.Deployment);
    }
    auto Changed = Offer;
    Changed.RangerBoardDigest.Reset();
    TestTrue(TEXT("No unbound board"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Draft.Poses).IsEmpty());
    Changed = Offer;
    Changed.RangerLimitInches = 0;
    TestTrue(TEXT("No missing allowance"), !Changed.Matches(Offer) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, Draft.Poses).IsEmpty());

    const auto Models = C.Projection->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Enemy = Models->GetObjectField(TEXT("army-alpha:scout-redeploy-unit:core-intercessor-like:001"));
    TestTrue(TEXT("Destination picking is available before refresh"), Aim.Arm(State, 0));
    Enemy->GetObjectField(TEXT("pose"))->SetNumberField(TEXT("facing_degrees"), 15);
    if (!TestTrue(TEXT("An opposing pose change invalidates the same-revision offer"), Opens(5) &&
        !State.Deployment->Matches(Offer))) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("No stale review or active pick"), Draft.Poses.IsEmpty() && Draft.Rows.IsEmpty() &&
        !Draft.Offer.IsSet() && Aim.ActiveRow(State) == INDEX_NONE);
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Models->GetObjectField(Offer.Members[Index].ModelId)->SetStringField(TEXT("state"), TEXT("destroyed"));
        if (!TestTrue(TEXT("Only surviving Rangers receive paths"), Opens(4 - Index) &&
            State.Deployment->Members[0].ModelId.Equals(Offer.Members[Index + 1].ModelId, ESearchCase::CaseSensitive)))
        { return false; }
    }
    C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->RemoveField(TEXT("may_enter_engagement_range"));
    TestTrue(TEXT("Incomplete interaction cannot open an editor"),
        C.Read() && !State.Deployment.IsSet() && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMovementUnitProjectionTest, "Warhammer.LiveCore.Unit.Movement.UnitProjection", LiveSessionTestFlags)
bool FLiveCoreMovementUnitProjectionTest::RunTest(const FString& Parameters)
{
    FString Error;
    TSharedPtr<FJsonObject> Root, Pending;
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a","request_id":"request-A",
        "decision_type":"select_movement_unit","is_parameterized":false,
        "payload":{"game_id":"game-1","battle_round":1,"phase":"movement","active_player_id":"player-a",
            "source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step"},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "submission_kind":"finite","proposal_kind":null,
            "constraints":{"entity_kinds":["unit"],"candidate_option_ids":["Alpha","Bravo","Charlie"]}},
        "options":[
            {"option_id":"Alpha","label":"Same label","payload":{"unit_instance_id":"Alpha","unit_location":"battlefield",
                "component_unit_instance_ids":["Alpha"],"model_instance_ids":["m2","m1"]}},
            {"option_id":"Bravo","label":"Same label","payload":{"unit_instance_id":"Bravo","unit_location":"strategic_reserves",
                "component_unit_instance_ids":["Bravo"],"model_instance_ids":["m3"]}},
            {"option_id":"Charlie","label":"Riders","payload":{"unit_instance_id":"Charlie","unit_location":"embarked",
                "component_unit_instance_ids":["Charlie"],"model_instance_ids":["m4"],"transport_unit_instance_id":"carrier"}}
        ]})");
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("movement"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Member = Models->GetObjectField(TEXT("m1"));
    const auto Cargo = Models->GetObjectField(TEXT("m4"))->GetObjectField(TEXT("state_context"));
    TSharedPtr<FJsonObject> Units, Cards;
    E01::FReadError ParseError;
    if (!E01::ParseObject(TEXT(R"({"Bravo":{"unit_instance_id":"Bravo","visible_status":"visible","owner_player_id":"player-a",
        "model_instance_ids":["m3"],"redaction":{"hidden":false,"reason":null}}})"), Units, ParseError) ||
        !E01::ParseObject(TEXT(R"({"m3":{"model_instance_id":"m3","unit_instance_id":"Bravo",
        "visible_status":"visible","redaction":{"hidden":false,"reason":null}}})"), Cards, ParseError))
    { AddError(TEXT("Invalid reserve display fixture")); return false; }
    View->SetObjectField(TEXT("unit_display_by_id"), Units);
    View->SetObjectField(TEXT("model_display_by_id"), Cards);
    FLiveCoreState State;
    const FString Session = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    State.SessionId = Session;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-a"), TEXT("game-1")); };
    using Location = ELiveCoreUnitLocation;
    if (!TestTrue(TEXT("Bind exact options despite shared labels, keeping issued order and unplaced members off-board"),
        Read() && State.Options.Num() == 3 && State.Models.Num() == 3 &&
        State.Options[0].OfferedUnit && State.Options[0].OfferedUnit->Location == Location::Battlefield &&
        State.Options[0].OfferedUnit->ModelIds == TArray<FString>{TEXT("m2"), TEXT("m1")} &&
        State.Options[1].OfferedUnit && State.Options[1].OfferedUnit->Location == Location::Reserve &&
        State.Options[2].OfferedUnit && State.Options[2].OfferedUnit->Location == Location::Embarked)) { return false; }

    const auto& Options = Pending->GetArrayField(TEXT("options"));
    const auto Payload = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value, int32 Index = 0)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 3 && State.Options[0].Id == TEXT("Alpha") && !State.Options[Index].OfferedUnit);
        if (Saved) { Source->SetField(Key, Saved); } else { Source->RemoveField(Key); }
    };
    auto StringValue = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Other phase"), View, TEXT("current_battle_phase"), StringValue(TEXT("charge")));
    Block(TEXT("Other turn"), View, TEXT("active_player_id"), StringValue(TEXT("player-b")));
    Block(TEXT("Different game"), Pending->GetObjectField(TEXT("payload")), TEXT("game_id"), StringValue(TEXT("game-2")));
    Block(TEXT("Other finite decision"), Pending, TEXT("decision_type"), StringValue(TEXT("select_movement_action")));
    Block(TEXT("Blank label"), Options[0]->AsObject(), TEXT("label"), StringValue(TEXT(" ")));
    Block(TEXT("Case mismatch"), Payload, TEXT("unit_instance_id"), StringValue(TEXT("alpha")));
    Block(TEXT("Location mismatch"), Payload, TEXT("unit_location"), StringValue(TEXT("strategic_reserves")));
    Block(TEXT("Different carrier"), Cargo, TEXT("transport_unit_instance_id"), StringValue(TEXT("other")), 2);
    Block(TEXT("Wrong owner"), Member, TEXT("owner_player_id"), StringValue(TEXT("player-b")));
    Block(TEXT("Different rules unit"), Member, TEXT("rules_unit_instance_id"), StringValue(TEXT("group")));
    Block(TEXT("Split member"), Member, TEXT("split_origin"), StringValue(TEXT("split")));
    auto Ids = [&](const TCHAR* Id) { return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{StringValue(Id)}); };
    const auto Unit = Units->GetObjectField(TEXT("Bravo"));
    const auto Card = Cards->GetObjectField(TEXT("m3"));
    const auto Inspectable = [&]() { return Warhammer::LiveCore::ReserveUnitRows(State).Num() == 1; };
    TestTrue(TEXT("Reserve is visible from this player's matched unit and model cards"), Read() && Inspectable());
    for (const auto& Row : {Unit, Card})
    {
        Block(TEXT("Hidden card"), Row, TEXT("visible_status"), StringValue(TEXT("hidden")), 1);
        Block(TEXT("Redaction flag"), Row->GetObjectField(TEXT("redaction")), TEXT("hidden"), MakeShared<FJsonValueBoolean>(true), 1);
        Block(TEXT("Redaction reason"), Row->GetObjectField(TEXT("redaction")), TEXT("reason"), StringValue(TEXT("private")), 1);
        Block(TEXT("Wrong unit"), Row, TEXT("unit_instance_id"), StringValue(TEXT("bravo")), 1);
    }
    Block(TEXT("Wrong reserve owner"), Unit, TEXT("owner_player_id"), StringValue(TEXT("player-b")), 1);
    Block(TEXT("Different displayed member"), Unit, TEXT("model_instance_ids"), Ids(TEXT("m4")), 1);
    Block(TEXT("Card identity mismatch"), Card, TEXT("model_instance_id"), StringValue(TEXT("M3")), 1);
    Block(TEXT("Missing unit map"), View, TEXT("unit_display_by_id"), MakeShared<FJsonValueNull>(), 1);
    Block(TEXT("Missing model map"), View, TEXT("model_display_by_id"), MakeShared<FJsonValueNull>(), 1);
    Units->RemoveField(TEXT("Bravo"));
    TestTrue(TEXT("No unit card keeps both other options and no reserve inspector"),
        Read() && State.Options.Num() == 3 && State.Options[0].OfferedUnit && State.Options[2].OfferedUnit && !Inspectable());
    Units->SetObjectField(TEXT("Bravo"), Unit);
    Cards->RemoveField(TEXT("m3"));
    TestTrue(TEXT("No member card keeps the finite choice without inspection"),
        Read() && State.Options.Num() == 3 && State.Options[1].Id == TEXT("Bravo") && !Inspectable());
    Cards->SetObjectField(TEXT("m3"), Card);
    Block(TEXT("Additional unit claim"), Units, TEXT("extra"), MakeShared<FJsonValueObject>(Unit), 1);
    const auto Conflict = MakeShared<FJsonObject>();
    Conflict->SetArrayField(TEXT("model_instance_ids"), {StringValue(TEXT("m3")), StringValue(TEXT("m3"))});
    Block(TEXT("Malformed lists still conflict"), Units, TEXT("extra"), MakeShared<FJsonValueObject>(Conflict), 1);
    Block(TEXT("Additional member claim"), Cards, TEXT("extra"), MakeShared<FJsonValueObject>(Card), 1);
    TestTrue(TEXT("Restoring the cards restores inspection"), Read() && Inspectable());
    Block(TEXT("Incomplete inventory"), Payload, TEXT("model_instance_ids"), Ids(TEXT("m1")));
    Block(TEXT("Wrong component"), Payload, TEXT("component_unit_instance_ids"), Ids(TEXT("Bravo")));
    Block(TEXT("A later claim also invalidates the first join"), Options[1]->AsObject()->GetObjectField(TEXT("payload")),
        TEXT("model_instance_ids"), Ids(TEXT("m1")));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("No other actor options"), Read() && State.Options.IsEmpty());
    Pending->SetStringField(TEXT("decision_type"), TEXT("hidden_decision"));
    TestTrue(TEXT("No hidden option or request survives"), Read() && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveMovementTest,
    "Warhammer.LiveCore.Unit.Movement.ReserveAction494", LiveSessionTestFlags)
bool FLiveCoreReserveMovementTest::RunTest(const FString& Parameters)
{
    // Synthetic finite decisions over the committed Movement board. No preceding unit selection.
    FString Text, Error;
    E01::FReadError ParseError;
    TSharedPtr<FJsonObject> Root, Pending;
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "decision_type":"select_movement_action","is_parameterized":false,
        "payload":{"game_id":"game-1","battle_round":1,"phase":"movement","active_player_id":"player-a",
            "source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step"},
        "options":[{"option_id":"remain_stationary","label":"Remain Stationary",
            "payload":{"movement_phase_action":"remain_stationary","unit_location":"strategic_reserves",
                "movement_inches":0,"model_movements":[],"witness":null}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"finite_option_list",
            "submission_kind":"finite","proposal_kind":null,"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Confirm Option","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"finite_option_list",
                "display_label":"Confirm Option","required_inputs":["selected_option"],"proposal_schema_ref":null}],
            "constraints":{"candidate_option_ids":["remain_stationary"],"entity_kinds":[],
                "minimum_selections":1,"maximum_selections":1,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                "must_preserve_coherency":null,"may_enter_engagement_range":null,
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null}}})");
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Text) ||
        !E01::ParseObject(Text, Root, ParseError) || !E01::ParseObject(Decision, Pending, ParseError))
    { AddError(TEXT("Invalid synthetic reserve action control")); return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Request = Pending->GetObjectField(TEXT("payload"));
    const auto Option = Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    const auto Choice = Option->GetObjectField(TEXT("payload"));
    Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    View->SetNumberField(TEXT("battle_round"), 1);
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    View->SetArrayField(TEXT("nested_interaction_requests"), {});
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});

    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    using EProfile = LiveCoreProtocol::ECoreProfile;
    auto Read = [&](EProfile Profile = EProfile::Core494)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    auto Str = [](const FString& Id) { return MakeShared<FJsonValueString>(Id); };
    auto Select = [&](const FString& Id, TCHAR Suffix)
    {
        const FString Alias = TEXT("view-request-") + FString::ChrN(64, Suffix);
        Pending->SetStringField(TEXT("request_id"), Alias);
        BoardUI->SetStringField(TEXT("request_id"), Alias);
        Request->SetStringField(TEXT("unit_instance_id"), Id);
        Choice->SetStringField(TEXT("unit_instance_id"), Id);
        BoardUI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {Str(Id)});
        UI->SetArrayField(TEXT("selected_entity_ids"), {Str(Id)});
        Units->GetObjectField(Id)->SetStringField(TEXT("unit_display_name"), TEXT("Same name"));
    };
    auto PlainAction = [&]()
    {
        return State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 1 && State.Options[0].bAvailable && !State.Options[0].OfferedUnit &&
            State.Options[0].Id.Equals(TEXT("remain_stationary"), ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(0).Equals(TEXT("Remain Stationary"), ESearchCase::CaseSensitive);
    };
    const FString Strategic = TEXT("army-alpha:strategic-reserve-unit");
    const FString Deep = TEXT("army-alpha:deep-strike-unit");
    Select(Strategic, TEXT('a'));
    if (!TestTrue(TEXT("The single Strategic Reserves model stays off the board"),
        Read() && PlainAction() && State.Models.Num() == 10 && State.UnplacedModelCount == 4 &&
        State.ReserveMovementSummary().Equals(TEXT("Same name\n") + Strategic +
            TEXT("\nStrategic Reserves   /   1 model\nRemain Stationary leaves this unit off-board."), ESearchCase::CaseSensitive)))
    { return false; }
    Select(Deep, TEXT('b'));
    const FString Expected = TEXT("Same name\n") + Deep + TEXT("\nDeep Strike   /   3 models\nRemain Stationary leaves this unit off-board.");
    if (!TestTrue(TEXT("The latest request and model records distinguish the other reserve despite identical labels"),
        Read() && PlainAction() && State.ReserveMovementSummary().Equals(Expected, ESearchCase::CaseSensitive))) { return false; }
    const FString Wire = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("cmd-stay"), State.SessionRevision,
        State.RequestId, State.Options[0].Id);
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Only the current request and untouched option go to Core"),
        E01::ReadCommandEnvelope(Wire, Envelope, ParseError, E01::EWireProfile::Contract49) && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(State.RequestId, ESearchCase::CaseSensitive) &&
        Envelope.Json->GetObjectField(TEXT("submission"))->Values.Num() == 2 &&
        Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(
            TEXT("remain_stationary"), ESearchCase::CaseSensitive))) { return false; }

    auto Stale = [&](const TCHAR* Label, auto Change)
    {
        auto Copy = State;
        Change(Copy);
        TestTrue(Label, Copy.ReserveMovementSummary().IsEmpty());
    };
    Stale(TEXT("Refresh"), [](auto& S) { S.bBusy = true; });
    Stale(TEXT("Uncertain command"), [](auto& S) { S.bUnknown = true; });
    Stale(TEXT("Handoff curtain"), [](auto& S) { S.bHandoffPending = true; });
    Stale(TEXT("New viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Stale(TEXT("Different session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Stale(TEXT("Other phase"), [](auto& S) { S.Phase = TEXT("battle / shooting"); });
    Stale(TEXT("New request"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Stale(TEXT("Receipt before projection"), [](auto& S) { ++S.SessionRevision; });
    Stale(TEXT("Same-revision redelivery"), [](auto& S) { ++S.ProjectionVersion; });
    Stale(TEXT("Stale button"), [](auto& S) { S.Options[0].Id = TEXT("ingress"); });
    Stale(TEXT("Dispatch clears details"), [](auto& S) { LiveCoreProtocol::InvalidateDecisionPresentation(S); });

    auto Omit = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Field,
        const TSharedPtr<FJsonValue>& Replacement)
    {
        const auto Saved = Row->TryGetField(Field);
        Row->SetField(Field, Replacement);
        TestTrue(Label, Read() && PlainAction() && State.ReserveMovementSummary().IsEmpty());
        if (Saved) { Row->SetField(Field, Saved); } else { Row->RemoveField(Field); }
    };
    const auto Card = Units->GetObjectField(Deep);
    const auto& Members = Card->GetArrayField(TEXT("model_instance_ids"));
    if (!TestEqual(TEXT("Synthetic squad size"), Members.Num(), 3)) { return false; }
    const auto Member = Models->GetObjectField(Members[0]->AsString());
    const auto Detail = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Members[0]->AsString());
    const auto Context = Member->GetObjectField(TEXT("state_context"));
    Omit(TEXT("Other game"), Root, TEXT("game_id"), Str(TEXT("game-2")));
    Omit(TEXT("Inactive viewer"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Omit(TEXT("Round disagreement"), Request, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Omit(TEXT("Unrelated rule"), Request, TEXT("source_rule_id"), Str(TEXT("other")));
    Omit(TEXT("Stale board"), BoardUI, TEXT("request_id"), Str(TEXT("previous")));
    Omit(TEXT("Board selected a different unit"), BoardUI, TEXT("selected_or_acting_entity_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(Strategic)}));
    Omit(TEXT("Different candidate"), UI->GetObjectField(TEXT("constraints")), TEXT("candidate_option_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("ingress"))}));
    Omit(TEXT("Case-sensitive unit identity"), Choice, TEXT("unit_instance_id"), Str(Deep.ToUpper()));
    Omit(TEXT("Embarked stationary action"), Choice, TEXT("unit_location"), Str(TEXT("embarked")));
    Omit(TEXT("Nonstationary payload"), Choice, TEXT("movement_inches"), MakeShared<FJsonValueNumber>(1));
    Omit(TEXT("Hidden unit"), Card, TEXT("visible_status"), Str(TEXT("hidden")));
    Omit(TEXT("Redacted member"), Detail->GetObjectField(TEXT("redaction")), TEXT("hidden"), MakeShared<FJsonValueBoolean>(true));
    Omit(TEXT("Partial membership"), Card, TEXT("model_instance_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Members[0]}));
    Omit(TEXT("Opponent member"), Member, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Omit(TEXT("Different rules unit"), Member, TEXT("rules_unit_instance_id"), Str(Strategic));
    Omit(TEXT("Split group"), Member, TEXT("split_origin"), MakeShared<FJsonValueNull>());
    Omit(TEXT("Mixed locations"), Member, TEXT("state"), Str(TEXT("undeployed")));
    Omit(TEXT("Mixed reserve types"), Context, TEXT("reserve_kind"), Str(TEXT("strategic_reserves")));
    Omit(TEXT("Unexpected carrier"), Context, TEXT("transport_unit_instance_id"), Str(TEXT("carrier")));

    const auto Original = Pending->GetArrayField(TEXT("options"));
    const auto Ingress = MakeShared<FJsonObject>();
    Ingress->SetStringField(TEXT("option_id"), TEXT("ingress"));
    Ingress->SetStringField(TEXT("label"), TEXT("Ingress"));
    Pending->SetArrayField(TEXT("options"), {Original[0], MakeShared<FJsonValueObject>(Ingress)});
    TestTrue(TEXT("An incomplete alternative leaves the buttons intact without the description"),
        Read() && State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[1].Id == TEXT("ingress") && State.ReserveMovementSummary().IsEmpty());
    const auto IngressChoice = MakeShared<FJsonObject>();
    IngressChoice->SetStringField(TEXT("unit_instance_id"), Deep);
    IngressChoice->SetStringField(TEXT("unit_location"), TEXT("strategic_reserves"));
    IngressChoice->SetStringField(TEXT("reserve_kind"), TEXT("deep_strike"));
    IngressChoice->SetStringField(TEXT("reserve_origin"), TEXT("declare_battle_formations"));
    IngressChoice->SetStringField(TEXT("movement_phase_action"), TEXT("ingress"));
    Ingress->SetObjectField(TEXT("payload"), IngressChoice);
    const auto Constraints = UI->GetObjectField(TEXT("constraints"));
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("remain_stationary")), Str(TEXT("ingress"))});
    TestTrue(TEXT("Stationary first retains the description and the alternative"),
        Read() && State.Options.Num() == 2 && State.Options[0].ReserveMovement && State.Options[1].bAvailable &&
        !State.Options[1].ReserveMovement && State.ReserveMovementSummary() == Expected);
    Pending->SetArrayField(TEXT("options"), {MakeShared<FJsonValueObject>(Ingress), Original[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("ingress")), Str(TEXT("remain_stationary"))});
    if (!TestTrue(TEXT("An issued Ingress before Remain Stationary keeps its order and the correct summary"),
        Read() && State.Options.Num() == 2 && State.Options[0].Id == TEXT("ingress") && State.Options[0].bAvailable &&
        !State.Options[0].ReserveMovement && State.Options[1].ReserveMovement && State.ReserveMovementSummary() == Expected))
    { return false; }
    Stale(TEXT("Stale alternative"), [](auto& S) { S.Options[0].Id = TEXT("other"); });
    Stale(TEXT("Lost alternative"), [](auto& S) { S.Options.RemoveAt(0); });
    IngressChoice->SetStringField(TEXT("unit_instance_id"), Strategic);
    TestTrue(TEXT("Unrelated Ingress suppresses description"), Read() && State.ReserveMovementSummary().IsEmpty());
    IngressChoice->SetStringField(TEXT("unit_instance_id"), Deep);
    IngressChoice->SetStringField(TEXT("reserve_kind"), TEXT("strategic_reserves"));
    TestTrue(TEXT("Conflicting reserve kinds suppress description"), Read() && State.ReserveMovementSummary().IsEmpty());
    Pending->SetArrayField(TEXT("options"), Original);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("remain_stationary"))});
    TestTrue(TEXT("Fresh view recovers"), Read() && State.ReserveMovementSummary() == Expected);
    TestTrue(TEXT("49.3 keeps the original presentation"),
        Read(EProfile::Core493) && PlainAction() && State.ReserveMovementSummary().IsEmpty());
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Waiting clears details"), Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        State.Options.IsEmpty() && State.ReserveMovementSummary().IsEmpty());
    Pending->SetStringField(TEXT("decision_type"), TEXT("hidden_decision"));
    TestTrue(TEXT("Hidden request reveals nothing"), Read() && State.RequestId.IsEmpty() && State.ReserveMovementSummary().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingUnitProjectionTest, "Warhammer.LiveCore.Unit.Shooting.UnitProjection", LiveSessionTestFlags)
bool FLiveCoreShootingUnitProjectionTest::RunTest(const FString& Parameters)
{
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a","request_id":"request-A",
        "decision_type":"select_shooting_unit","is_parameterized":false,
        "payload":{"game_id":"game-1","battle_round":1,"phase":"shooting","active_player_id":"player-a"},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "submission_kind":"finite","proposal_kind":null,
            "selected_entity_ids":[],"required_inputs":["selected_entities"],
            "display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"entity_selection",
                "required_inputs":["selected_entities"],"proposal_schema_ref":null,"display_label":"Confirm Selection"}],
            "constraints":{"entity_kinds":["unit"],"candidate_option_ids":["Alpha","Bravo","complete_shooting_phase"],
                "minimum_selections":1,"maximum_selections":1,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                "exact_model_count":null,"must_preserve_coherency":null,"may_enter_engagement_range":null,"placement_kinds":[],
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null}},
        "options":[
            {"option_id":"Alpha","label":"Same label","payload":{"unit_instance_id":"Alpha"}},
            {"option_id":"Bravo","label":"Same label","payload":{"unit_instance_id":"Bravo"}},
            {"option_id":"complete_shooting_phase","label":"Alpha","payload":{"submission_kind":"complete_shooting_phase",
                "game_id":"game-1","battle_round":1,"phase":"shooting","active_player_id":"player-a",
                "phase_body_status":"shooting_phase_complete","skipped_unit_ids":["Alpha","Bravo"]}}
        ]})");
    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("shooting"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Member = Models->GetObjectField(TEXT("m1"));
    const auto& Options = Pending->GetArrayField(TEXT("options"));
    const auto Payload = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Request = Pending->GetObjectField(TEXT("payload"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
        TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493); };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 3 && State.Options[0].Id == TEXT("Alpha") && State.Options[1].Id == TEXT("Bravo") &&
            State.Options[2].Id == TEXT("complete_shooting_phase") && !State.Options[1].OfferedUnit && !State.Options[2].OfferedUnit;
    };
    if (!TestTrue(TEXT("Only live placed members of the offered shooter bind, never reserves or completion"),
        Finite() && State.Options[0].OfferedUnit && State.Options[0].OfferedUnit->Location == ELiveCoreUnitLocation::Battlefield &&
        State.Options[0].OfferedUnit->ModelIds == TArray<FString>{TEXT("m1"), TEXT("m2")})) { return false; }
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.Options[0].OfferedUnit);
        if (Saved) { Source->SetField(Key, Saved); } else { Source->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Other phase"), View, TEXT("current_battle_phase"), Str(TEXT("movement")));
    Block(TEXT("Other turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Different game"), Request, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Different round"), Request, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Unsupported context"), Request, TEXT("extra"), Str(TEXT("other")));
    Block(TEXT("Shooting type has no unit focus"), Pending, TEXT("decision_type"), Str(TEXT("select_shooting_type")));
    Block(TEXT("Candidate order"), Constraints, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{Str(TEXT("Bravo")), Str(TEXT("Alpha")), Str(TEXT("complete_shooting_phase"))}));
    Block(TEXT("Wrong option case"), Payload, TEXT("unit_instance_id"), Str(TEXT("alpha")));
    Block(TEXT("Malformed payload"), Options[0]->AsObject(), TEXT("payload"), MakeShared<FJsonValueNull>());
    Block(TEXT("Unexpected member claim"), Payload, TEXT("model_instance_ids"), Str(TEXT("m1")));
    Block(TEXT("Later duplicate claim"), Options[1]->AsObject()->GetObjectField(TEXT("payload")), TEXT("unit_instance_id"), Str(TEXT("Alpha")));
    Block(TEXT("Wrong owner"), Member, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other physical unit"), Member, TEXT("unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Other rules unit"), Member, TEXT("rules_unit_instance_id"), Str(TEXT("alpha")));
    Block(TEXT("Attached component"), Models->GetObjectField(TEXT("m5")), TEXT("rules_unit_instance_id"), Str(TEXT("Alpha")));
    Block(TEXT("Split member"), Member, TEXT("split_origin"), Str(TEXT("split")));
    Block(TEXT("Partly unplaced"), Member, TEXT("state"), Str(TEXT("undeployed")));
    Block(TEXT("Transport mismatch"), Member->GetObjectField(TEXT("state_context")), TEXT("transport_unit_instance_id"), Str(TEXT("carrier")));
    const auto OriginalOptions = Options;
    const auto Complete = OriginalOptions[2];
    const auto Alpha = OriginalOptions[0];
    const auto Bravo = OriginalOptions[1];
    const auto CompletionId = Str(TEXT("complete_shooting_phase"));
    const auto AlphaId = Str(TEXT("Alpha"));
    const auto BravoId = Str(TEXT("Bravo"));

    Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    View->SetArrayField(TEXT("nested_interaction_requests"), {});
    auto Read494 = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494);
    };
    TestTrue(TEXT("49.3 retains issued labels without a skip preview"), Finite() && State.Options[2].bAvailable &&
        State.Options[2].SkippedShootingUnitIds.IsEmpty() && State.FiniteOptionLabel(2) == TEXT("Alpha"));
    if (!TestTrue(TEXT("Same names and misleading completion label cannot displace exact IDs or confer board focus"),
        Read494() && State.Options.Num() == 3 && State.Options[0].OfferedUnit && !State.Options[1].OfferedUnit &&
        !State.Options[2].OfferedUnit && State.Options[2].bAvailable &&
        State.Options[2].SkippedShootingUnitIds == TArray<FString>{TEXT("Alpha"), TEXT("Bravo")} &&
        State.FiniteOptionLabel(0) == TEXT("Same label\nAlpha") && State.FiniteOptionLabel(1) == TEXT("Same label\nBravo") &&
        State.FiniteOptionLabel(2) == TEXT("End Shooting and skip 2 units\nAlpha\nBravo"))) { return false; }
    const auto Done = Complete->AsObject()->GetObjectField(TEXT("payload"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    auto NoSkip = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Read494() && State.Options.Num() == 3 && State.Options[0].bAvailable &&
            State.Options[1].bAvailable && !State.Options[2].bAvailable && State.Options[2].SkippedShootingUnitIds.IsEmpty() &&
            State.FiniteOptionLabel(2).Contains(TEXT("Cannot verify")));
        Source->SetField(Key, Saved);
    };
    auto List = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    const FString SkipId = TEXT("complete_shooting_phase");
    TestTrue(TEXT("The verified completion passes the submission guard"), State.HasAvailableOption(SkipId));
    Pending->SetStringField(TEXT("decision_type"), TEXT("select_shooting_type"));
    TestTrue(TEXT("A different finite family cannot submit a disguised Shooting completion"),
        Read494() && State.Options.IsEmpty() && !State.HasAvailableOption(SkipId));
    Complete->AsObject()->SetStringField(TEXT("option_id"), TEXT("end"));
    TestTrue(TEXT("The payload alone also blocks dispatch under another decision type"),
        Read494() && State.Options.IsEmpty() && !State.HasAvailableOption(TEXT("end")));
    Complete->AsObject()->SetStringField(TEXT("option_id"), SkipId);
    Pending->SetStringField(TEXT("decision_type"), TEXT("select_shooting_unit"));
    TestTrue(TEXT("The original verified selection is usable again"), Read494() && State.HasAvailableOption(SkipId));
    NoSkip(TEXT("No skipped list"), Done, TEXT("skipped_unit_ids"), MakeShared<FJsonValueNull>());
    NoSkip(TEXT("Omitted shooter"), Done, TEXT("skipped_unit_ids"), List({AlphaId}));
    NoSkip(TEXT("Repeated shooter"), Done, TEXT("skipped_unit_ids"), List({AlphaId, AlphaId}));
    NoSkip(TEXT("Wrong case"), Done, TEXT("skipped_unit_ids"), List({AlphaId, Str(TEXT("bravo"))}));
    NoSkip(TEXT("Unissued unit"), Done, TEXT("skipped_unit_ids"), List({AlphaId, Str(TEXT("Charlie"))}));
    NoSkip(TEXT("Completion cannot fall back to a generic button"), Complete->AsObject(), TEXT("option_id"), Str(TEXT("end")));
    NoSkip(TEXT("Reordered skipped units"), Done, TEXT("skipped_unit_ids"), List({BravoId, AlphaId}));
    NoSkip(TEXT("Wrong shooter payload"), Payload, TEXT("unit_instance_id"), BravoId);
    NoSkip(TEXT("Other envelope"), Root, TEXT("game_id"), Str(TEXT("other")));
    NoSkip(TEXT("Wrong active player"), Done, TEXT("active_player_id"), Str(TEXT("player-b")));
    NoSkip(TEXT("Wrong round"), Done, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    NoSkip(TEXT("Wrong completion"), Done, TEXT("phase_body_status"), Str(TEXT("complete")));
    NoSkip(TEXT("Other finite family"), UI, TEXT("interaction_kind"), Str(TEXT("finite_option_list")));
    NoSkip(TEXT("Other variant"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("variant_id"), Str(TEXT("other")));
    NoSkip(TEXT("Candidate mismatch"), Constraints, TEXT("candidate_option_ids"), List({AlphaId, CompletionId, BravoId}));
    Pending->SetArrayField(TEXT("options"), {Complete, Alpha});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {CompletionId, AlphaId});
    Done->SetArrayField(TEXT("skipped_unit_ids"), {AlphaId});
    TestTrue(TEXT("Completion before a single shooter replaces the previous list"),
        Read494() && State.Options.Num() == 2 && State.Options[0].bAvailable && !State.Options[0].OfferedUnit &&
        State.Options[1].OfferedUnit && State.FiniteOptionLabel(0) == TEXT("End Shooting and skip 1 unit\nAlpha"));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Refresh clears the list and blocks the stale submission"), State.Options.IsEmpty() &&
        State.FiniteOptionLabel(0).IsEmpty() && !State.HasAvailableOption(SkipId));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Other actor cannot see the skip control"), Read494() && State.Options.IsEmpty());
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    Done->SetArrayField(TEXT("skipped_unit_ids"), {AlphaId, BravoId});

    Pending->SetArrayField(TEXT("options"), {Complete, Alpha, Bravo});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {CompletionId, AlphaId, BravoId});
    TestTrue(TEXT("Completion first retains issued order and only the live shooter can focus"),
        Read() && State.Options.Num() == 3 && State.Options[0].Id == TEXT("complete_shooting_phase") &&
        !State.Options[0].OfferedUnit && State.Options[1].OfferedUnit && State.Options[1].Id == TEXT("Alpha") &&
        !State.Options[2].OfferedUnit);
    Pending->SetArrayField(TEXT("options"), {Alpha, Complete, Bravo});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {AlphaId, CompletionId, BravoId});
    TestTrue(TEXT("Completion between units remains unfocused"),
        Read() && State.Options.Num() == 3 && State.Options[0].OfferedUnit && !State.Options[1].OfferedUnit &&
        State.Options[1].Id == TEXT("complete_shooting_phase") && !State.Options[2].OfferedUnit);
    Pending->SetArrayField(TEXT("options"), {Alpha, Bravo});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {AlphaId, BravoId});
    TestTrue(TEXT("Missing completion withholds focus while retaining finite commands"),
        Read() && State.Options.Num() == 2 && !State.Options[0].OfferedUnit && !State.Options[1].OfferedUnit);
    Pending->SetArrayField(TEXT("options"), OriginalOptions);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {AlphaId, BravoId, CompletionId});
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Other actor has no selectable shooter"), Read() && State.Options.IsEmpty());
    return true;
}

namespace
{
void PopulateChargeRoll(const TSharedPtr<FJsonObject>& Proposal, const TSharedPtr<FJsonObject>& Payload)
{
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Roll = Payload->GetObjectField(TEXT("charge_roll"));
    const auto Dice = Roll->GetObjectField(TEXT("roll_state"));
    const auto Request = Roll->GetObjectField(TEXT("request"));
    const auto Budget = Payload->GetObjectField(TEXT("movement_budget"));
    Dice->GetObjectField(TEXT("original_result"))->SetObjectField(TEXT("spec"), Request->GetObjectField(TEXT("spec")));
    Budget->SetObjectField(TEXT("modified_roll"), Roll->GetObjectField(TEXT("modified_roll")));
    for (const TCHAR* Key : {TEXT("source_decision_request_id"), TEXT("source_decision_result_id")})
    { Proposal->SetField(Key, Request->TryGetField(Key)); }
    for (const TCHAR* Key : {TEXT("movement_budget"), TEXT("reachable_target_distances_inches")})
    {
        Roll->SetField(Key, Payload->TryGetField(Key));
        Context->SetField(Key, Payload->TryGetField(Key));
    }
    Context->SetObjectField(TEXT("charge_roll"), Roll);
}

FString ChargeMoveDecisionFixture()
{
    return TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "request_id":"view-request-Move","decision_type":"submit_movement_proposal","is_parameterized":true,
        "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
            "payload":{"submission_kind":"parameterized"}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"path_editor",
            "submission_kind":"parameterized","proposal_kind":"charge_move","selected_entity_ids":["Alpha"],
            "required_inputs":["model_paths","final_poses"],"display_hints":{"confirm_label":"Submit Paths","decline_label":null},
            "submission_variants":[{"variant_id":"charge_move","interaction_kind":"path_editor","display_label":"Submit Paths",
                "required_inputs":["model_paths","final_poses"],"proposal_schema_ref":"proposal-payload.schema.json#/$defs/charge_move"}],
            "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                "must_preserve_coherency":true,"may_enter_engagement_range":true,
                "submission_schema_ref":"parameterized-submission.schema.json",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/charge_move"}},
        "payload":{"proposal_request":{
            "request_id":"view-request-Move","decision_type":"submit_movement_proposal","actor_id":"player-a",
            "game_id":"game-1","battle_round":1,"phase":"charge","unit_instance_id":"Alpha",
            "proposal_kind":"charge_move","movement_phase_action":"charge_move","placement_kinds":[],
            "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            "context":{"source_selected_option_id":"Alpha","movement_mode":"charge","maximum_distance_inches":7,
                "reachable_target_unit_instance_ids":["carrier"],"charge_move_required_target_unit_instance_ids":[],
                "target_selection":{"unit_instance_id":"Alpha","request_id":"view-request-Targets",
                    "result_id":"view-result-Targets","target_ids":["carrier"]}}
        }}})");
}

FString ChargeTargetDecisionFixture()
{
    return TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a","request_id":"view-request-Targets",
        "decision_type":"select_charge_targets","is_parameterized":false,
        "payload":{"source_rule_id":"gw-11e-core-charge:modified-charge-targets-faq","game_id":"game-1",
            "battle_round":1,"phase":"charge","action_id":"charge-roll:Result-A","unit_instance_id":"Alpha",
            "charge_roll":{"value":7,"move_available":true,"status":"move_pending",
                "request":{"request_id":"view-request-Roll","game_id":"game-1","battle_round":1,
                    "player_id":"player-a","unit_instance_id":"Alpha","take_to_the_skies":false,"roll_modifiers":[],
                    "source_decision_request_id":"view-request-Select","source_decision_result_id":"view-result-A",
                    "spec":{"roll_type":"charge_roll","actor_id":"player-a","reason":"Charge distance for Alpha",
                        "expression":{"quantity":2,"sides":6,"modifier":0},"reroll_forbidden_rule_ids":[]}},
                "roll_state":{"original_result":{"roll_id":"view-roll-A","values":[3,4],"total":7,"source":"rng"},
                    "current_values":[3,4],"current_total":7,"rerolls":[],"result_override":null},
                "modified_roll":{"unmodified":{"roll_id":"view-roll-A","roll_type":"charge_roll","value":7,
                        "component_values":[3,4],"result_override":null},"intrinsic_offset":0,"modifiers":[],
                    "unbounded_value":7,"modified_value":7,"final_value":7,"applied_modifier_ids":[]}},
            "movement_budget":{"maximum_distance_inches":7,"distance_modifiers":[],"roll_limit":null},
            "reachable_target_distances_inches":{"carrier":6.25}},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"finite_option_list",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":["Alpha"],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Confirm Option","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"finite_option_list",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Confirm Option"}],
            "constraints":{"candidate_option_ids":["charge-targets:0000","decline_charge_targets"],"entity_kinds":[],
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                "must_preserve_coherency":null,"may_enter_engagement_range":null,"placement_kinds":[],"proposal_schema_ref":null,
                "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json"}},
        "options":[
            {"option_id":"charge-targets:0000","label":"carrier","payload":{"target_ids":["carrier"]}},
            {"option_id":"decline_charge_targets","label":"Do not make a Charge move","payload":{"target_ids":null}}
        ]})");
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeMoveProjectionTest, "Warhammer.LiveCore.Unit.Charge.MoveProjection", LiveSessionTestFlags)
bool FLiveCoreChargeMoveProjectionTest::RunTest(const FString& Parameters)
{
    // Reuse the settled roll, source identities and enemy from target selection.
    TSharedPtr<FJsonObject> Root, Targets, Pending, Example;
    FString RosterText, Error;
    E01::FReadError ParseError;
    if (!LoadUnitSelectionControl(*this, ChargeTargetDecisionFixture(), TEXT("charge"), Root, Targets) ||
        !LoadSelected(*this, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), RosterText) ||
        !TestTrue(TEXT("Public roster example"), E01::ParseObject(RosterText, Example, ParseError))) { return false; }
    const FString Decision = ChargeMoveDecisionFixture();
    if (!TestTrue(TEXT("Synthetic Charge Move decision"), E01::ParseObject(Decision, Pending, ParseError))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Selection = Context->GetObjectField(TEXT("target_selection"));
    const auto Payload = Targets->GetObjectField(TEXT("payload"));
    const auto Roll = Payload->GetObjectField(TEXT("charge_roll"));
    const auto Dice = Roll->GetObjectField(TEXT("roll_state"));
    const auto Request = Roll->GetObjectField(TEXT("request"));
    PopulateChargeRoll(Proposal, Payload);
    View->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);

    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Extra = Models->GetObjectField(TEXT("m2"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Charger = Models->GetObjectField(TEXT("m1"));
    const auto Enemy = Models->GetObjectField(TEXT("m5"));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    for (const auto& Model : {Charger, Enemy})
    {
        const auto Shape = Model->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
        Shape->SetStringField(TEXT("kind"), TEXT("rectangle"));
        Shape->SetField(TEXT("radius_inches"), MakeShared<FJsonValueNull>());
        Shape->SetNumberField(TEXT("length_inches"), 7.5);
        Shape->SetNumberField(TEXT("width_inches"), 5.0);
        const auto Pose = Model->GetObjectField(TEXT("pose"));
        Pose->SetNumberField(TEXT("facing_degrees"), Model == Charger ? 180.0 : 0.0);
        const auto Position = Pose->GetObjectField(TEXT("position"));
        Position->SetNumberField(TEXT("x_inches"), Model == Charger ? 20.25 : 6.5);
        Position->SetNumberField(TEXT("y_inches"), 12.5);
    }

    using Presentation = ELiveCoreDecisionPresentation;
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-a"), TEXT("game-1")); };
    if (!TestTrue(TEXT("One ordinary Charge Move editor"), Read() && State.DecisionPresentation == Presentation::Deployment &&
        State.Options.IsEmpty() && !State.ChargeTarget.IsSet() && !State.ChargeRoll.IsSet() && State.Deployment.IsSet() &&
        State.Deployment->Members.Num() == 1)) { return false; }
    const auto Offer = *State.Deployment;
    const auto& Member = Offer.Members[0];
    TestTrue(TEXT("Issued target, movement limit and placed rectangular member"),
        Offer.IsChargeMove() && Offer.IsPathMove() && Offer.HasPlacementContext() &&
        Offer.UnitId.Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
        Offer.ChargeTargetId.Equals(TEXT("carrier"), ESearchCase::CaseSensitive) && Offer.ChargeLimitInches == 7.0 &&
        Member.ModelId.Equals(TEXT("m1"), ESearchCase::CaseSensitive) && Member.StartInches == FVector2D(20.25, 12.5) &&
        Member.StartFacingDegrees == 180.0 && Member.Rectangle.IsSet() && Member.Rectangle->LengthInches == 7.5 &&
        Member.Rectangle->WidthInches == 5.0 && Member.Rectangle->RotationDegrees == 0.0);

    const TArray<FLiveCoreDeploymentPose> End = {{Member.ModelId, FVector2D(14.5, 12.5), 180.0}};
    auto Encode = [&](const FLiveCoreDeploymentRequest& Candidate)
    { return LiveCoreProtocol::MakeDeploymentCommand(Candidate, TEXT("cmd-charge"), End); };
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Viewer-bound v3 command"), E01::ReadCommandEnvelope(Encode(Offer), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.CommandId.Equals(TEXT("cmd-charge"), ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(Session, ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == State.ProjectionRevision &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(TEXT("view-request-Move"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("A committed target list and path witness are mandatory"),
        Body->HasTypedField<EJson::Array>(TEXT("charge_target_unit_instance_ids")) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto& Ids = Body->GetArrayField(TEXT("charge_target_unit_instance_ids"));
    const auto Witness = Body->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("Only seven Charge fields with the selected enemy and one path"),
        Body->Values.Num() == 7 &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(TEXT("view-request-Move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("charge"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
        Ids.Num() == 1 && Ids[0]->Type == EJson::String && Ids[0]->AsString().Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
        Witness->Values.Num() == 1 && Paths.Num() == 1 && Paths[0]->Type == EJson::Object)) { return false; }
    const auto Path = Paths[0]->AsObject();
    const auto& Poses = Path->GetArrayField(TEXT("poses"));
    if (!TestTrue(TEXT("Only the issued model and two poses"), Path->Values.Num() == 2 &&
        Path->GetStringField(TEXT("model_id")).Equals(TEXT("m1"), ESearchCase::CaseSensitive) && Poses.Num() == 2)) { return false; }
    auto GroundPose = [&](int32 Index, double X)
    {
        if (Poses[Index]->Type != EJson::Object) { return false; }
        const auto Pose = Poses[Index]->AsObject();
        if (!Pose->HasTypedField<EJson::Object>(TEXT("position")) || !Pose->HasTypedField<EJson::Object>(TEXT("facing")))
        { return false; }
        const auto Point = Pose->GetObjectField(TEXT("position"));
        const auto Facing = Pose->GetObjectField(TEXT("facing"));
        return Pose->Values.Num() == 2 && Point->Values.Num() == 3 && Facing->Values.Num() == 1 &&
            Point->HasTypedField<EJson::Number>(TEXT("x")) && Point->HasTypedField<EJson::Number>(TEXT("y")) &&
            Point->HasTypedField<EJson::Number>(TEXT("z")) && Facing->HasTypedField<EJson::Number>(TEXT("degrees")) &&
            Point->GetNumberField(TEXT("x")) == X && Point->GetNumberField(TEXT("y")) == 12.5 &&
            Point->GetNumberField(TEXT("z")) == 0.0 && Facing->GetNumberField(TEXT("degrees")) == 180.0;
    };
    TestTrue(TEXT("Original start and reviewed end in order"), GroundPose(0, 20.25) && GroundPose(1, 14.5));

    auto Changed = Offer;
    Changed.ChargeTargetId = TEXT("Carrier");
    TestFalse(TEXT("Target case binds the draft"), Changed.Matches(Offer));
    Changed.ChargeTargetId.Reset();
    TestTrue(TEXT("No empty-target submission"), Encode(Changed).IsEmpty());
    Changed = Offer;
    Changed.ChargeLimitInches = 6.0;
    TestFalse(TEXT("Issued limit binds the draft"), Changed.Matches(Offer));
    Changed.ChargeLimitInches = 0.0;
    TestTrue(TEXT("No missing movement limit"), Encode(Changed).IsEmpty());
    Changed = Offer;
    if (Changed.Members[0].Rectangle.IsSet())
    {
        Changed.Members[0].Rectangle->WidthInches += 0.5;
        TestFalse(TEXT("Support changes invalidate review"), Changed.Matches(Offer));
    }
    TestTrue(TEXT("No missing or substituted path"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), {}).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), {{TEXT("M1"), FVector2D(14.5, 12.5), 180.0}}).IsEmpty());

    // Change both proposal copies together, except for the explicit stale-copy case.
    auto Unsupported = [&]() { return Read() && State.DecisionPresentation == Presentation::ParameterizedUnsupported &&
        State.Options.IsEmpty() && !State.Deployment.IsSet(); };
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, Unsupported());
        Object->SetField(Key, Saved);
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto List = [](TArray<TSharedPtr<FJsonValue>> Items) { return MakeShared<FJsonValueArray>(MoveTemp(Items)); };
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    Block(TEXT("Unexpected model count constraint"), Constraints, TEXT("exact_model_count"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Wrong engagement flag"), Constraints, TEXT("may_enter_engagement_range"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Movement schema in Charge"), Constraints, TEXT("proposal_schema_ref"), Str(TEXT("proposal-payload.schema.json#/$defs/movement")));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), Str(TEXT("movement")));
    Block(TEXT("Stale round"), Proposal, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Other proposal actor"), Proposal, TEXT("actor_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong action"), Proposal, TEXT("movement_phase_action"), Str(TEXT("normal_move")));
    Block(TEXT("Different movement mode"), Context, TEXT("movement_mode"), Str(TEXT("normal")));
    Block(TEXT("Selected charger drift"), Context, TEXT("source_selected_option_id"), Str(TEXT("alpha")));
    Block(TEXT("No committed target"), Selection, TEXT("target_ids"), List({}));
    Block(TEXT("Multiple targets"), Selection, TEXT("target_ids"), List({Str(TEXT("carrier")), Str(TEXT("other"))}));
    Block(TEXT("Wrong target case"), Selection, TEXT("target_ids"), List({Str(TEXT("Carrier"))}));
    Block(TEXT("Wrong commitment unit"), Selection, TEXT("unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Missing selection request"), Selection, TEXT("request_id"), Str(TEXT(" ")));
    Block(TEXT("Missing selection result"), Selection, TEXT("result_id"), Str(TEXT(" ")));
    Block(TEXT("Different reachable target"), Context, TEXT("reachable_target_unit_instance_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Required targets"), Context, TEXT("charge_move_required_target_unit_instance_ids"), List({Str(TEXT("carrier"))}));
    Block(TEXT("Friendly target"), Enemy, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong rolling player"), Request, TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Different source selection"), Request, TEXT("source_decision_result_id"), Str(TEXT("other")));
    Block(TEXT("Stale roll round"), Request, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Flight variant"), Request, TEXT("take_to_the_skies"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Current roll drift"), Dice, TEXT("current_total"), MakeShared<FJsonValueNumber>(8));
    Block(TEXT("Final roll drift"), Roll, TEXT("value"), MakeShared<FJsonValueNumber>(6));
    Block(TEXT("Budget drift"), Context, TEXT("maximum_distance_inches"), MakeShared<FJsonValueNumber>(8));
    const auto Distances = MakeShared<FJsonObject>(*Context->GetObjectField(TEXT("reachable_target_distances_inches")));
    Distances->SetNumberField(TEXT("carrier"), 6.5);
    Block(TEXT("Distance drift"), Context, TEXT("reachable_target_distances_inches"), MakeShared<FJsonValueObject>(Distances));
    const auto Stale = MakeShared<FJsonObject>(*Proposal);
    Stale->SetStringField(TEXT("request_id"), TEXT("old-request"));
    Block(TEXT("Stale pending proposal copy"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Stale));
    Extra->SetObjectField(TEXT("geometry"), Charger->GetObjectField(TEXT("geometry")));
    Models->SetObjectField(TEXT("m2"), Extra);
    TestTrue(TEXT("Additional charger member"), Unsupported());
    Models->RemoveField(TEXT("m2"));
    Block(TEXT("Reused roll identity"), Request, TEXT("request_id"), Str(TEXT("view-request-Targets")));
    const auto Bounds = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("bounds"));
    const auto OriginalMax = Bounds->TryGetField(TEXT("max_x_inches"));
    Bounds->SetNumberField(TEXT("max_x_inches"), Bounds->GetNumberField(TEXT("max_x_inches")) + 1.0);
    TestTrue(TEXT("Bounds drift expires the review with identical proposal and models"), Read() && State.Deployment.IsSet() &&
        State.ProjectionRevision == Offer.Revision && !Offer.Matches(*State.Deployment));
    Bounds->SetField(TEXT("max_x_inches"), OriginalMax);
    TestTrue(TEXT("Original battlefield restores the offer"), Read() && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    const auto EnemyPose = Enemy->GetObjectField(TEXT("pose"));
    EnemyPose->SetNumberField(TEXT("facing_degrees"), 180);
    TestTrue(TEXT("The target pose binds review even at the same revision"), Read() && State.Deployment.IsSet() &&
        !Offer.Matches(*State.Deployment));
    EnemyPose->SetNumberField(TEXT("facing_degrees"), 0);
    Selection->SetStringField(TEXT("result_id"), TEXT("view-result-Replacement"));
    TestTrue(TEXT("Different commitment for the same target expires the draft"), Read() &&
        State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    Selection->SetStringField(TEXT("result_id"), TEXT("view-result-Targets"));
    TestTrue(TEXT("Original offer restored"), Read() && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Refresh clears Charge Move"), !State.Deployment.IsSet() && State.RequestId.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Other;
    TestTrue(TEXT("The other viewer waits"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, Other,
        Error, TEXT("player-b"), TEXT("game-1")) && Other.DecisionPresentation == Presentation::OtherActor &&
        !Other.Deployment.IsSet() && Other.Options.IsEmpty());
    return true;
}

namespace
{
// Synthetic 49.3 Fight movement. B owns the turn, but either player can own the request.
struct FPileInControl
{
    TSharedPtr<FJsonObject> Root, View, Pending, Proposal, Models;
    FLiveCoreState State;
    FString Actor, Unit, Target, Request;

    bool Build(FAutomationTestBase& Test, bool bActorB)
    {
        Actor = bActorB ? TEXT("player-b") : TEXT("player-a");
        Unit = bActorB ? TEXT("carrier") : TEXT("Alpha");
        Target = bActorB ? TEXT("Alpha") : TEXT("carrier");
        Request = bActorB ? TEXT("view-B:Pile.02") : TEXT("view-A:Pile.07");
        FString Decision = TEXT(R"({
            "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"@actor",
            "request_id":"@request","decision_type":"submit_movement_proposal","is_parameterized":true,
            "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
                "payload":{"submission_kind":"parameterized"}}],
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"path_editor",
                "submission_kind":"parameterized","proposal_kind":"pile_in","selected_entity_ids":["@unit"],
                "required_inputs":["model_paths","final_poses"],"display_hints":{"confirm_label":"Submit Paths","decline_label":null},
                "submission_variants":[{"variant_id":"pile_in","interaction_kind":"path_editor","display_label":"Submit Paths",
                    "required_inputs":["model_paths","final_poses"],"proposal_schema_ref":"proposal-payload.schema.json#/$defs/fight_movement"}],
                "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                    "minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                    "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                    "must_preserve_coherency":true,"may_enter_engagement_range":true,
                    "submission_schema_ref":"parameterized-submission.schema.json",
                    "proposal_schema_ref":"proposal-payload.schema.json#/$defs/fight_movement"}},
            "payload":{"proposal_request":{
                "request_id":"@request","decision_type":"submit_movement_proposal","actor_id":"@actor",
                "game_id":"game-1","battle_round":1,"phase":"fight","unit_instance_id":"@unit",
                "proposal_kind":"pile_in","movement_phase_action":"pile_in","placement_kinds":[],
                "source_decision_request_id":"@actor:Step.R","source_decision_result_id":"@actor:Step.S",
                "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                "context":{"active_player_id":"player-b","eligible_unit_ids":["@unit"],"fight_movement_step":"pile_in",
                    "legal_target_unit_instance_ids":["@target"],"maximum_distance_inches":3.0,"movement_mode":"pile_in"}
            }}})");
        Decision.ReplaceInline(TEXT("@actor"), *Actor);
        Decision.ReplaceInline(TEXT("@request"), *Request);
        Decision.ReplaceInline(TEXT("@unit"), *Unit);
        Decision.ReplaceInline(TEXT("@target"), *Target);
        FString RosterText;
        E01::FReadError ParseError;
        TSharedPtr<FJsonObject> Example;
        if (!LoadUnitSelectionControl(Test, Decision, TEXT("fight"), Root, Pending) ||
            !LoadSelected(Test, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), RosterText) ||
            !Test.TestTrue(TEXT("Public roster example"), E01::ParseObject(RosterText, Example, ParseError))) { return false; }
        Root->SetNumberField(TEXT("session_revision"), bActorB ? 72 : 79);
        View = Root->GetObjectField(TEXT("projection"));
        View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        View->SetStringField(TEXT("viewer_player_id"), Actor);
        View->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
        Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
        View->SetObjectField(TEXT("pending_proposal"), Proposal);
        Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
        for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
        const auto A = Models->GetObjectField(TEXT("m1"));
        const auto B = Models->GetObjectField(TEXT("m5"));
        B->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
        for (const auto& Model : {A, B})
        {
            const auto Shape = Model->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
            Shape->SetStringField(TEXT("kind"), TEXT("rectangle"));
            Shape->SetField(TEXT("radius_inches"), MakeShared<FJsonValueNull>());
            Shape->SetNumberField(TEXT("length_inches"), 7.5);
            Shape->SetNumberField(TEXT("width_inches"), 5.0);
            const auto Pose = Model->GetObjectField(TEXT("pose"));
            Pose->SetNumberField(TEXT("facing_degrees"), Model == B ? 180.0 : 0.0);
            const auto Position = Pose->GetObjectField(TEXT("position"));
            Position->SetNumberField(TEXT("x_inches"), Model == B ? 20.25 : 12.25);
            Position->SetNumberField(TEXT("y_inches"), 12.5);
        }
        return true;
    }

    bool Read(const FString& GameId = TEXT("game-1"))
    {
        FString Error;
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Root->GetStringField(TEXT("session_id")),
            State, Error, Actor, GameId, nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493);
    }

    bool Offered()
    {
        return Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
            State.Deployment.IsSet() && State.Deployment->IsPileIn() && State.Deployment->Members.Num() == 1;
    }
};
}

namespace LiveCoreChargeDeclineTest
{
// Use the ordinary two-member fixture with the public cards and B's Charge roll.
bool Build(FAutomationTestBase& Test, FPileInControl& C, const FString& GameId)
{
    if (!C.Build(Test, true)) { return false; }
    auto ForB = [](FString Text)
    {
        Text.ReplaceInline(TEXT("player-a"), TEXT("player-b"));
        Text.ReplaceInline(TEXT("Alpha"), TEXT("@charger"));
        Text.ReplaceInline(TEXT("carrier"), TEXT("Alpha"));
        Text.ReplaceInline(TEXT("@charger"), TEXT("carrier"));
        return Text;
    };
    TSharedPtr<FJsonObject> Targets, Extra;
    E01::FReadError ParseError;
    const FString PublicData = TEXT(R"({
        "unit_display_by_id":{
            "Alpha":{"unit_instance_id":"Alpha","model_instance_ids":["m1"],"owner_player_id":"player-a",
                "visible_status":"visible","redaction":{"hidden":false,"reason":null},"datasheet_id":"000002642"},
            "carrier":{"unit_instance_id":"carrier","model_instance_ids":["m5"],"owner_player_id":"player-b",
                "visible_status":"visible","redaction":{"hidden":false,"reason":null},"datasheet_id":"000002642"}
        },
        "model_display_by_id":{
            "m1":{"unit_instance_id":"Alpha","model_instance_id":"m1","starting_wounds":24,"wounds_remaining":24,
                "visible_status":"visible","redaction":{"hidden":false,"reason":null},"datasheet_id":"000002642"},
            "m5":{"unit_instance_id":"carrier","model_instance_id":"m5","starting_wounds":24,"wounds_remaining":24,
                "visible_status":"visible","redaction":{"hidden":false,"reason":null},"datasheet_id":"000002642"}
        },
        "public_command_point_ledgers":[{"player_id":"player-a","command_points":2,"transactions":[]},
            {"player_id":"player-b","command_points":2,"transactions":[]}],
        "public_victory_point_ledgers":[{"player_id":"player-a","victory_points":0,"transactions":[]},
            {"player_id":"player-b","victory_points":0,"transactions":[]}],
        "nested_interaction_requests":[]
    })");
    if (!Test.TestTrue(TEXT("Synthetic public Charge data"),
        E01::ParseObject(ForB(ChargeMoveDecisionFixture()), C.Pending, ParseError) &&
        E01::ParseObject(ForB(ChargeTargetDecisionFixture()), Targets, ParseError) &&
        E01::ParseObject(PublicData, Extra, ParseError))) { return false; }
    for (const auto& Pair : Extra->Values) { C.View->SetField(Pair.Key, Pair.Value); }
    C.Proposal = C.Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    C.Request = C.Pending->GetStringField(TEXT("request_id"));
    PopulateChargeRoll(C.Proposal, Targets->GetObjectField(TEXT("payload")));
    const auto Charge = C.Proposal->GetObjectField(TEXT("context"))->GetObjectField(TEXT("charge_roll"));
    for (const auto& Part : {C.Root, C.View, C.Proposal, Charge->GetObjectField(TEXT("request"))})
    { Part->SetStringField(TEXT("game_id"), GameId); }
    C.View->SetObjectField(TEXT("pending_decision"), C.Pending);
    C.View->SetObjectField(TEXT("pending_proposal"), C.Proposal);
    C.View->SetStringField(TEXT("current_battle_phase"), TEXT("charge"));
    C.State.bHasSession = true;
    C.State.SessionId = C.Root->GetStringField(TEXT("session_id"));
    return true;
}

FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId)
{
    FPileInControl C;
    if (!Build(Test, C, GameId)) { return {}; }
    C.Root->SetStringField(TEXT("session_id"), SessionId);
    return Serialize(C.Root.ToSharedRef());
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeDecline494Test,
    "Warhammer.LiveCore.Unit.Charge.Decline494", LiveSessionTestFlags)
bool FLiveCoreChargeDecline494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    FPileInControl C;
    if (!LiveCoreChargeDeclineTest::Build(*this, C, TEXT("game-1"))) { return false; }
    FString Error;
    auto Read = [&](ECoreProfile Version)
    {
        return ReadProjection(Serialize(C.Root.ToSharedRef()), C.State.SessionId, C.State, Error, C.Actor,
            TEXT("game-1"), nullptr, nullptr, Version);
    };
    auto Offered = [&]()
    {
        return C.State.Deployment && CanDeclineChargeMove(C.State, *C.State.Deployment);
    };
    const TArray<FDeploymentRow> Rows = {{TEXT("m5"), TEXT("19"), TEXT("12.5"), TEXT("180")}};
    const FString Id = TEXT("charge-decline-494");
    FDeploymentDraft Draft;
    if (!TestTrue(TEXT("49.3 retains just the original path editor"),
        Read(ECoreProfile::Core493) && C.State.Deployment && C.State.Deployment->IsChargeMove() &&
        !Offered() && !Draft.ReviewChargeDecline(C.State, Rows) &&
        MakeChargeMoveDecline(C.State, *C.State.Deployment, Id).IsEmpty() &&
        Draft.Review(*C.State.Deployment, Rows) && !MakeDeploymentCommand(*Draft.Offer, Id, Draft.Poses).IsEmpty()))
    { return false; }
    Draft.Edit();
    if (!TestTrue(TEXT("49.4 retains path review and gives B a distinct no-move review"),
        Read(ECoreProfile::Core494) && Offered() && !C.State.Deployment->AllowsStay() &&
        !Draft.ReviewStay(*C.State.Deployment, Rows) && Draft.Review(*C.State.Deployment, Rows) &&
        !Draft.ReviewChargeDecline(C.State, Rows))) { return false; }
    E01::FCommandEnvelope Command;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("A normal move still carries the committed target and witness"),
        E01::ReadCommandEnvelope(MakeDeploymentCommand(*Draft.Offer, Id, Draft.Poses), Command, ParseError,
            E01::EWireProfile::Contract49))) { return false; }
    const auto Path = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Unchanged target and path"), Path->HasTypedField<EJson::Object>(TEXT("witness")) &&
        Path->GetArrayField(TEXT("charge_target_unit_instance_ids")).Num() == 1 &&
        Path->GetArrayField(TEXT("charge_target_unit_instance_ids"))[0]->AsString().Equals(C.Target, ESearchCase::CaseSensitive));
    Draft.Edit();
    const TArray<FDeploymentRow> Partial = {{TEXT("m5"), TEXT("unfinished"), TEXT(""), TEXT("180")}};
    if (!TestTrue(TEXT("Decline ignores coordinates but preserves unsent path text for Edit"),
        !Draft.ReviewChargeDecline(C.State, {}) && Draft.ReviewChargeDecline(C.State, Partial) &&
        Draft.Stage == FDeploymentDraft::EStage::Review && !Draft.ReviewChargeDecline(C.State, Rows) &&
        Draft.Poses.IsEmpty() && Draft.Offer && Draft.PlacementChoice() == ELiveCorePlacementChoice::DeclineCharge &&
        MakeDeploymentCommand(*Draft.Offer, Id, {}, Draft.PlacementChoice()).IsEmpty())) { return false; }
    const auto First = *Draft.Offer;
    Draft.Edit();
    TestTrue(TEXT("Editing removes confirmation"), !Draft.Offer && Draft.Rows.Num() == 1 &&
        Draft.Rows[0].X == TEXT("unfinished") && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered);
    if (!TestTrue(TEXT("Binding uses Core's exact request and same-viewer revision"),
        E01::ReadCommandEnvelope(MakeChargeMoveDecline(C.State, First, Id), Command, ParseError,
            E01::EWireProfile::Contract49) &&
        Command.SessionId.Equals(C.State.SessionId, ESearchCase::CaseSensitive) &&
        Command.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Command.ExpectedSessionRevision == First.Revision &&
        Command.ResultId && Command.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Command.RequestId && Command.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
        Command.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Submission = Command.Json->GetObjectField(TEXT("submission"));
    const auto Body = Submission->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Exactly six Charge fields, empty targets and no witness"), Submission->Values.Num() == 2 &&
        Body->Values.Num() == 6 && !Body->HasField(TEXT("witness")) &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("charge"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Array>(TEXT("charge_target_unit_instance_ids")) &&
        Body->GetArrayField(TEXT("charge_target_unit_instance_ids")).IsEmpty());
    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto State = C.State;
        Change(State);
        TestTrue(Label, !CanDeclineChargeMove(State, First) && MakeChargeMoveDecline(State, First, Id).IsEmpty());
    };
    Block(TEXT("Session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Block(TEXT("Viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Block(TEXT("Request"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Block(TEXT("Game"), [](auto& S) { S.Deployment->GameId += TEXT("-other"); });
    Block(TEXT("Target"), [](auto& S) { S.Deployment->ChargeTargetId += TEXT("-other"); });
    Block(TEXT("Proposal"), [](auto& S) { S.Deployment->ProposalDigest.Reset(); });
    Block(TEXT("Board"), [](auto& S) { S.Deployment->ChargeBoardDigest.Reset(); });
    Block(TEXT("Session revision"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Projection revision"), [](auto& S) { ++S.ProjectionRevision; });
    Block(TEXT("Delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Unknown"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Reconcile"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Invalidated"), [](auto& S) { LiveCoreProtocol::InvalidateProjectionPresentation(S); });
    TestTrue(TEXT("Refresh invalidates the old control"), Draft.ReviewChargeDecline(C.State, Rows) &&
        Read(ECoreProfile::Core494) && Offered() && C.State.ProjectionRevision == First.Revision &&
        MakeChargeMoveDecline(C.State, First, Id).IsEmpty());
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("No retained confirmation"), !Draft.Offer && Draft.Rows.IsEmpty() &&
        Draft.Stage == FDeploymentDraft::EStage::Editing);
    C.State.ProjectionVersion = First.ChargeDecline->ProjectionVersion - 1;
    TestTrue(TEXT("Returning through a handoff cannot revive a same-number delivery"),
        Read(ECoreProfile::Core494) && Offered() && C.State.ProjectionVersion == First.ChargeDecline->ProjectionVersion &&
        !CanDeclineChargeMove(C.State, First));

    auto Reject = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Read(ECoreProfile::Core494) && !Offered());
        Row->SetField(Key, Original);
    };
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    const auto Wrong = MakeShared<FJsonValueString>(TEXT("different"));
    const auto UI = C.Pending->GetObjectField(TEXT("interaction"));
    Reject(TEXT("Other game"), C.Root, TEXT("game_id"), Wrong);
    Reject(TEXT("Other phase"), C.View, TEXT("current_battle_phase"), Wrong);
    Reject(TEXT("Nested offer"), C.View, TEXT("nested_interaction_requests"), MakeShared<FJsonValueNull>());
    Reject(TEXT("Required target"), Context, TEXT("charge_move_required_target_unit_instance_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueString>(C.Target)}));
    Reject(TEXT("Unknown requirement"), Context, TEXT("charge_move_required_target_unit_instance_ids"), MakeShared<FJsonValueNull>());
    const auto Required = Context->TryGetField(TEXT("charge_move_required_target_unit_instance_ids"));
    Context->RemoveField(TEXT("charge_move_required_target_unit_instance_ids"));
    TestTrue(TEXT("Missing required-target list cannot imply optionality"), Read(ECoreProfile::Core494) && !Offered());
    Context->SetField(TEXT("charge_move_required_target_unit_instance_ids"), Required);
    Reject(TEXT("Reused decision identity"), Context->GetObjectField(TEXT("target_selection")),
        TEXT("result_id"), MakeShared<FJsonValueString>(C.Request));
    Reject(TEXT("Wrong path schema"), UI->GetObjectField(TEXT("constraints")), TEXT("proposal_schema_ref"), Wrong);
    Reject(TEXT("Wrong variant schema"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("proposal_schema_ref"), Wrong);
    Reject(TEXT("Wrong target card"), C.View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(*C.Target),
        TEXT("datasheet_id"), Wrong);
    Reject(TEXT("Wrong mover card"), C.View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m5")),
        TEXT("datasheet_id"), Wrong);
    C.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    C.Actor = TEXT("player-a");
    TestTrue(TEXT("A waits without any editor"), Read(ECoreProfile::Core494) && !C.State.Deployment &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePileInProjectionTest, "Warhammer.LiveCore.Unit.Fight.PileInProjection", LiveSessionTestFlags)
bool FLiveCorePileInProjectionTest::RunTest(const FString& Parameters)
{
    for (const bool bActorB : {true, false})
    {
        FPileInControl C;
        if (!C.Build(*this, bActorB) || !TestTrue(TEXT("Pile In belongs to the decision actor"), C.Offered())) { return false; }
        const auto& Offer = *C.State.Deployment;
        const auto& Member = Offer.Members[0];
        TestTrue(TEXT("Exact actor, request, target and ordinary limit"), Offer.HasPlacementContext() &&
            Offer.IsPathMove() && !Offer.IsChargeMove() && !Offer.SupportsWaypoints() && !Offer.PileInBoardDigest.IsEmpty() &&
            Offer.Revision == (bActorB ? 72 : 79) && Offer.PlayerId.Equals(C.Actor, ESearchCase::CaseSensitive) &&
            Offer.RequestId.Equals(C.Request, ESearchCase::CaseSensitive) && Offer.UnitId.Equals(C.Unit, ESearchCase::CaseSensitive) &&
            Offer.PileInTargetId.Equals(C.Target, ESearchCase::CaseSensitive) && Offer.PileInLimitInches == 3.0);
        TestTrue(TEXT("Only the actor's placed vehicle supplies the start"), Member.Rectangle.IsSet() &&
            Member.Rectangle->LengthInches == 7.5 && Member.Rectangle->WidthInches == 5.0 &&
            Member.ModelId.Equals(bActorB ? TEXT("m5") : TEXT("m1"), ESearchCase::CaseSensitive) &&
            Member.StartInches == FVector2D(bActorB ? 20.25 : 12.25, 12.5) && Member.StartFacingDegrees == (bActorB ? 180.0 : 0.0));
        LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
        TestTrue(TEXT("Refresh discards the Pile In editor"), !C.State.Deployment.IsSet() && C.State.RequestId.IsEmpty());
        C.Actor = bActorB ? TEXT("player-a") : TEXT("player-b");
        C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
        TestTrue(TEXT("Other viewer has no controls"), C.Read() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            !C.State.Deployment.IsSet() && C.State.Options.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePileInScopeTest, "Warhammer.LiveCore.Unit.Fight.PileInScope", LiveSessionTestFlags)
bool FLiveCorePileInScopeTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!C.Build(*this, true) || !TestTrue(TEXT("Valid Pile In before mutations"), C.Offered())) { return false; }
    const auto Original = *C.State.Deployment;
    auto Unsupported = [&]() { return C.State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
        !C.State.Deployment.IsSet() && C.State.Options.IsEmpty(); };
    TestTrue(TEXT("Unbound game"), C.Read(TEXT("")) && Unsupported());
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, C.Read() && Unsupported());
        if (Saved) { Object->SetField(Key, Saved); }
        else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto List = [](TArray<TSharedPtr<FJsonValue>> Items) { return MakeShared<FJsonValueArray>(MoveTemp(Items)); };
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    const auto Enemy = C.Models->GetObjectField(TEXT("m1"));
    const auto Constraints = C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    Block(TEXT("Wrong public schema"), Constraints, TEXT("proposal_schema_ref"), Str(TEXT("proposal-payload.schema.json#/$defs/charge_move")));
    Block(TEXT("Wrong engagement flag"), Constraints, TEXT("may_enter_engagement_range"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Different phase"), C.View, TEXT("current_battle_phase"), Str(TEXT("charge")));
    Block(TEXT("Actor drift"), C.Proposal, TEXT("actor_id"), Str(TEXT("player-a")));
    Block(TEXT("Round drift"), C.Proposal, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Absent source request"), C.Proposal, TEXT("source_decision_request_id"), MakeShared<FJsonValueNull>());
    Block(TEXT("Blank source result"), C.Proposal, TEXT("source_decision_result_id"), Str(TEXT(" ")));
    Block(TEXT("Wrong action"), C.Proposal, TEXT("movement_phase_action"), Str(TEXT("normal_move")));
    Block(TEXT("Placement mixed into path"), C.Proposal, TEXT("placement_kinds"), List({Str(TEXT("deployment"))}));
    Block(TEXT("Turn disagrees with projection"), Context, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Different eligible unit"), Context, TEXT("eligible_unit_ids"), List({Str(TEXT("Carrier"))}));
    Block(TEXT("Wrong step"), Context, TEXT("fight_movement_step"), Str(TEXT("fight")));
    Block(TEXT("Wrong mode"), Context, TEXT("movement_mode"), Str(TEXT("consolidate")));
    Block(TEXT("Additional Overrun Pile In"), Context, TEXT("fight_movement_timing"), Str(TEXT("overrun")));
    Block(TEXT("Modified movement limit"), Context, TEXT("maximum_distance_inches"), MakeShared<FJsonValueNumber>(6.0));
    Block(TEXT("Missing target"), Context, TEXT("legal_target_unit_instance_ids"), List({}));
    Block(TEXT("Multiple targets"), Context, TEXT("legal_target_unit_instance_ids"), List({Str(TEXT("Alpha")), Str(TEXT("Other"))}));
    Block(TEXT("Wrong target case"), Context, TEXT("legal_target_unit_instance_ids"), List({Str(TEXT("alpha"))}));
    Block(TEXT("Friendly target"), Enemy, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Target component alias"), Enemy, TEXT("rules_unit_instance_id"), Str(TEXT("attached")));
    Block(TEXT("Elevated enemy"), Enemy->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position")),
        TEXT("z_inches"), MakeShared<FJsonValueNumber>(1.0));
    const auto Extra = MakeShared<FJsonObject>(*C.Models->GetObjectField(TEXT("m5")));
    Extra->SetStringField(TEXT("model_instance_id"), TEXT("m7"));
    Block(TEXT("Additional moving model"), C.Models, TEXT("m7"), MakeShared<FJsonValueObject>(Extra));
    const auto Stale = MakeShared<FJsonObject>(*C.Proposal);
    Stale->SetStringField(TEXT("source_decision_result_id"), TEXT("previous-result"));
    Block(TEXT("Conflicting proposal copies"), C.View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Stale));
    TestTrue(TEXT("Valid offer restored"), C.Offered() && Original.Matches(*C.State.Deployment));
    const auto Pose = Enemy->GetObjectField(TEXT("pose"));
    Pose->SetNumberField(TEXT("facing_degrees"), 1.0);
    TestTrue(TEXT("Enemy pose expires review at the same revision"), C.Offered() &&
        C.State.ProjectionRevision == Original.Revision && !Original.Matches(*C.State.Deployment));
    Pose->SetNumberField(TEXT("facing_degrees"), 0.0);
    C.Proposal->SetStringField(TEXT("source_decision_result_id"), TEXT("new-result"));
    TestTrue(TEXT("Reissued source expires review"), C.Offered() && !Original.Matches(*C.State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePileInCommandTest, "Warhammer.LiveCore.Unit.Fight.PileInCommand", LiveSessionTestFlags)
bool FLiveCorePileInCommandTest::RunTest(const FString& Parameters)
{
    using Choice = ELiveCorePlacementChoice;
    for (const bool bActorB : {true, false})
    {
        FPileInControl C;
        if (!C.Build(*this, bActorB) || !TestTrue(TEXT("Pile In command control"), C.Offered())) { return false; }
        const auto& Offer = *C.State.Deployment;
        const auto& Member = Offer.Members[0];
        const TArray<FLiveCoreDeploymentPose> End = {{Member.ModelId, FVector2D(bActorB ? 20.0 : 12.5, 12.5), bActorB ? 178.0 : 2.0}};
        for (const bool bStay : {false, true})
        {
            const FString Id = bStay ? TEXT("cmd-stay") : TEXT("cmd-pile");
            const FString Wire = bStay ? LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, {}, Choice::Stay) :
                LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, End);
            E01::FCommandEnvelope Envelope;
            E01::FReadError Error;
            if (!TestTrue(TEXT("Actor-scoped parameterized envelope"),
                E01::ReadCommandEnvelope(Wire, Envelope, Error, E01::EWireProfile::Contract49) &&
                Envelope.SessionId.Equals(C.Root->GetStringField(TEXT("session_id")), ESearchCase::CaseSensitive) &&
                Envelope.ExpectedSessionRevision == (bActorB ? 72 : 79) && Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) &&
                Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
                Envelope.ResultId.IsSet() && Envelope.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
                Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
            const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
            TestTrue(TEXT("Exact five common Fight fields"), Body->Values.Num() == (bStay ? 5 : 7) &&
                Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
                Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
                Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("pile_in"), ESearchCase::CaseSensitive) &&
                Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("pile_in"), ESearchCase::CaseSensitive) &&
                Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("pile_in"), ESearchCase::CaseSensitive));
            if (bStay)
            {
                TestTrue(TEXT("Stay omits target and witness entirely"), !Body->HasField(TEXT("pile_in_target_unit_instance_ids")) &&
                    !Body->HasField(TEXT("witness")));
                continue;
            }
            if (!TestTrue(TEXT("Movement requires both target and witness"),
                Body->HasTypedField<EJson::Array>(TEXT("pile_in_target_unit_instance_ids")) &&
                Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
            const auto& Targets = Body->GetArrayField(TEXT("pile_in_target_unit_instance_ids"));
            const auto Witness = Body->GetObjectField(TEXT("witness"));
            const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
            if (!TestTrue(TEXT("Only the issued enemy and one model path"), Targets.Num() == 1 && Targets[0]->Type == EJson::String &&
                Targets[0]->AsString().Equals(C.Target, ESearchCase::CaseSensitive) && Witness->Values.Num() == 1 &&
                Paths.Num() == 1 && Paths[0]->Type == EJson::Object)) { return false; }
            const auto Path = Paths[0]->AsObject();
            const auto& Poses = Path->GetArrayField(TEXT("poses"));
            if (!TestTrue(TEXT("Exact model with two poses"), Path->Values.Num() == 2 && Poses.Num() == 2 &&
                Path->GetStringField(TEXT("model_id")).Equals(Member.ModelId, ESearchCase::CaseSensitive))) { return false; }
            auto PoseMatches = [&](int32 Index, FVector2D Point, double Facing)
            {
                if (Poses[Index]->Type != EJson::Object) { return false; }
                const auto Pose = Poses[Index]->AsObject();
                if (!Pose->HasTypedField<EJson::Object>(TEXT("position")) || !Pose->HasTypedField<EJson::Object>(TEXT("facing")))
                { return false; }
                const auto Position = Pose->GetObjectField(TEXT("position"));
                const auto Angle = Pose->GetObjectField(TEXT("facing"));
                return Pose->Values.Num() == 2 && Position->Values.Num() == 3 && Angle->Values.Num() == 1 &&
                    Position->HasTypedField<EJson::Number>(TEXT("x")) && Position->HasTypedField<EJson::Number>(TEXT("y")) &&
                    Position->HasTypedField<EJson::Number>(TEXT("z")) && Angle->HasTypedField<EJson::Number>(TEXT("degrees")) &&
                    Position->GetNumberField(TEXT("x")) == Point.X && Position->GetNumberField(TEXT("y")) == Point.Y &&
                    Position->GetNumberField(TEXT("z")) == 0.0 && Angle->GetNumberField(TEXT("degrees")) == Facing;
            };
            TestTrue(TEXT("Projected start then edited destination and facing"), PoseMatches(0, Member.StartInches, Member.StartFacingDegrees) &&
                PoseMatches(1, End[0].PositionInches, End[0].FacingDegrees));
        }
        auto Via = End;
        Via[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(18.0, 12.5), 0.0});
        auto Changed = Offer;
        Changed.PileInTargetId = bActorB ? TEXT("alpha") : TEXT("Carrier");
        TestFalse(TEXT("A change in target case expires review"), Changed.Matches(Offer));
        Changed.PileInTargetId.Reset();
        TestTrue(TEXT("Missing target prevents both answers"),
            LiveCoreProtocol::MakeDeploymentCommand(Changed, TEXT("cmd"), End).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Changed, TEXT("cmd"), {}, Choice::Stay).IsEmpty());
        TestTrue(TEXT("No implicit Stay, mixed Stay, Combat or waypoints"),
            LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), {}).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), End, Choice::Stay).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), End, Choice::Combat).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Via).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePileInDraftTest, "Warhammer.LiveCore.Unit.Fight.PileInDraft", LiveSessionTestFlags)
bool FLiveCorePileInDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FPileInControl C;
    if (!C.Build(*this, false) || !TestTrue(TEXT("A can review Pile In"), C.Offered())) { return false; }
    const auto Offer = *C.State.Deployment;
    const auto& Id = Offer.Members[0].ModelId;
    FDeploymentDraft Draft;
    TestFalse(TEXT("Stay requires this actor's member"), Draft.ReviewStay(Offer, {{TEXT("m5"), {}, {}, {}}}));
    TestFalse(TEXT("An empty path does not choose Stay"), Draft.Review(Offer, {{Id, {}, {}, {}}}));
    TestFalse(TEXT("Only a direct path"), Draft.Review(Offer, {{Id, TEXT("12.5"), TEXT("12.5"), TEXT("0"),
        {{TEXT("12.4"), TEXT("12.5"), TEXT("0")}}}}));
    TestTrue(TEXT("Stay ignores unfinished edits and commits no path"),
        Draft.ReviewStay(Offer, {{Id, TEXT("-"), {}, {}}}) && Draft.Poses.IsEmpty() &&
        Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay && Draft.Offer.IsSet() && Draft.Error.IsEmpty());
    TestFalse(TEXT("A reviewed stay cannot switch silently"), Draft.Review(Offer, {{Id, TEXT("12.5"), TEXT("12.5")}}));
    Draft.Edit();
    TestTrue(TEXT("Edit keeps the text and requires fresh review"), Draft.Rows.Num() == 1 && Draft.Rows[0].X == TEXT("-") &&
        !Draft.Offer.IsSet() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
        !Draft.Review(Offer, Draft.Rows) && Draft.Poses.IsEmpty());
    TestTrue(TEXT("Fresh review restores the move choice"),
        Draft.Review(Offer, {{Id, TEXT("12.5"), TEXT("12.5")}}) && Draft.Poses.Num() == 1 &&
        Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered);
    Draft.Edit();
    TestTrue(TEXT("Stay supersedes a previous path"), Draft.ReviewStay(Offer, Draft.Rows) && Draft.Poses.IsEmpty());
    C.State.bHandoffPending = true;
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Handoff discards the choice and input"), Draft.Rows.IsEmpty() && !Draft.Offer.IsSet() &&
        Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered);
    return true;
}

namespace
{
// Synthetic Fight consolidation. Keep the public Fight movement descriptor
// and use the same two rectangular models as the Pile In projection control.
bool BuildConsolidateControl(FAutomationTestBase& Test, FPileInControl& C, bool bOngoing = false, bool bActorB = true)
{
    if (!C.Build(Test, bActorB)) { return false; }
    C.State.bHasSession = true;
    C.State.SessionId = C.Root->GetStringField(TEXT("session_id"));
    C.Request = bActorB ? TEXT("view-B:Consolidate.01") : TEXT("view-A:Consolidate.02");
    C.Pending->SetStringField(TEXT("request_id"), C.Request);
    C.Proposal->SetStringField(TEXT("request_id"), C.Request);
    const auto Interaction = C.Pending->GetObjectField(TEXT("interaction"));
    Interaction->SetStringField(TEXT("proposal_kind"), TEXT("consolidate"));
    Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject()->SetStringField(TEXT("variant_id"), TEXT("consolidate"));
    C.Proposal->SetStringField(TEXT("proposal_kind"), TEXT("consolidate"));
    C.Proposal->SetStringField(TEXT("movement_phase_action"), TEXT("consolidate"));
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    Context->RemoveField(TEXT("legal_target_unit_instance_ids"));
    Context->SetStringField(TEXT("fight_movement_step"), TEXT("consolidate"));
    Context->SetStringField(TEXT("movement_mode"), TEXT("consolidate"));
    Context->SetArrayField(TEXT("legal_consolidation_modes"),
        {MakeShared<FJsonValueString>(bOngoing ? TEXT("ongoing") : TEXT("objective"))});
    if (!bOngoing)
    {
        const auto Enemy = C.Models->GetObjectField(TEXT("m1"));
        Enemy->SetStringField(TEXT("state"), TEXT("destroyed"));
        Enemy->SetField(TEXT("pose"), MakeShared<FJsonValueNull>());
    }

    const auto Objectives = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Markers;
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const FString Key = FString::Printf(TEXT("marker-%d"), Index);
        const auto Marker = MakeShared<FJsonObject>();
        const auto Position = MakeShared<FJsonObject>();
        const auto Entity = MakeShared<FJsonObject>();
        for (const auto& Point : {Marker, Position})
        {
            Point->SetNumberField(TEXT("x_inches"), 4.0 + Index * 7.0);
            Point->SetNumberField(TEXT("y_inches"), 15.0);
            Point->SetNumberField(TEXT("z_inches"), 0.0);
        }
        for (const auto& Row : {Marker, Entity})
        {
            Row->SetStringField(TEXT("source_id"), TEXT("test-layout"));
            Row->SetStringField(TEXT("measurement_anchor"), TEXT("center"));
        }
        Marker->SetStringField(TEXT("objective_marker_id"), Key);
        Marker->SetStringField(TEXT("name"), Key);
        Marker->SetBoolField(TEXT("is_flat"), true);
        Marker->SetBoolField(TEXT("blocks_movement"), false);
        Marker->SetBoolField(TEXT("blocks_placement"), false);
        Marker->SetNumberField(TEXT("marker_diameter_mm"), 40.0);
        Marker->SetNumberField(TEXT("control_horizontal_inches"), 3.0);
        Marker->SetNumberField(TEXT("control_vertical_inches"), 5.0);
        Markers.Add(MakeShared<FJsonValueObject>(Marker));
        Entity->SetStringField(TEXT("entity_kind"), TEXT("objective"));
        Entity->SetStringField(TEXT("objective_role"), TEXT("central"));
        Entity->SetStringField(TEXT("objective_id"), Key);
        Entity->SetObjectField(TEXT("position"), Position);
        Entity->SetNumberField(TEXT("marker_diameter_inches"), 40.0 / 25.4);
        Objectives->SetObjectField(Key, Entity);
    }
    Context->SetArrayField(TEXT("objective_markers"), MoveTemp(Markers));
    C.View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->SetObjectField(TEXT("objectives_by_id"), Objectives);
    return Test.TestTrue(TEXT("The actor can review the current consolidation"), C.Read() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && C.State.Options.IsEmpty() &&
        C.State.Deployment.IsSet() && C.State.Deployment->IsConsolidate() && C.State.Deployment->Members.Num() == 1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOngoingConsolidateTest,
    "Warhammer.LiveCore.Unit.Fight.OngoingConsolidate", LiveSessionTestFlags)
bool FLiveCoreOngoingConsolidateTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    for (const bool bActorB : {true, false})
    {
        FPileInControl C;
        if (!BuildConsolidateControl(*this, C, true, bActorB)) { return false; }
        const auto Offer = *C.State.Deployment;
        FDeploymentDraft Draft;
        FDeploymentAim Aim;
        if (!TestTrue(TEXT("Only the issued survivor can Stay"), C.State.Models.Num() == 2 &&
            C.State.UnplacedModelCount == 0 && Offer.bOngoingConsolidation && Offer.AllowsStay() &&
            !Offer.IsPathMove() && !Aim.Arm(C.State, 0) && Offer.Revision == C.State.ProjectionRevision &&
            Offer.PlayerId.Equals(C.Actor, ESearchCase::CaseSensitive) && Offer.UnitId.Equals(C.Unit, ESearchCase::CaseSensitive) &&
            Offer.Members[0].ModelId.Equals(bActorB ? TEXT("m5") : TEXT("m1"), ESearchCase::CaseSensitive) &&
            !Draft.Review(Offer, {}) && Draft.ReviewStay(Offer, {}) && Draft.Offer.IsSet() &&
            Draft.PlacementChoice() == ELiveCorePlacementChoice::Stay && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty()))
        { return false; }
        const auto Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, TEXT("stay"), Draft.Poses, Draft.PlacementChoice());
        E01::FCommandEnvelope Envelope;
        E01::FReadError Error;
        if (!TestTrue(TEXT("Viewer-local request and revision"), E01::ReadCommandEnvelope(Wire, Envelope, Error,
            E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == Offer.Revision && Envelope.RequestId.IsSet() &&
            Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive))) { return false; }
        const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        TestTrue(TEXT("Explicit Stay sends only five fields"), Body->Values.Num() == 5 &&
            Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("proposal_kind")) == TEXT("consolidate") &&
            Body->GetStringField(TEXT("movement_phase_action")) == TEXT("consolidate") &&
            Body->GetStringField(TEXT("movement_mode")) == TEXT("consolidate"));
        auto Changed = Offer;
        Changed.bOngoingConsolidation = false;
        TestFalse(TEXT("A review cannot cross consolidation modes"), Offer.Matches(Changed));
        const auto Context = C.Proposal->GetObjectField(TEXT("context"));
        Context->SetArrayField(TEXT("legal_consolidation_modes"), {MakeShared<FJsonValueString>(TEXT("ongoing")),
            MakeShared<FJsonValueString>(TEXT("objective"))});
        TestTrue(TEXT("No automatic choice between modes"), C.Read() && !C.State.Deployment.IsSet());
        Draft.OnSessionChanged(C.State);
        TestFalse(TEXT("No stale Stay"), Draft.Offer.IsSet());
        Context->SetArrayField(TEXT("legal_consolidation_modes"), {MakeShared<FJsonValueString>(TEXT("objective"))});
        TestTrue(TEXT("No objective route with both placed"), C.Read() && !C.State.Deployment.IsSet());
        Context->SetArrayField(TEXT("legal_consolidation_modes"), {MakeShared<FJsonValueString>(TEXT("ongoing"))});
        C.Actor = bActorB ? TEXT("player-a") : TEXT("player-b");
        C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
        TestTrue(TEXT("The other viewer waits"), C.Read() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !C.State.Deployment.IsSet());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreConsolidateScopeTest,
    "Warhammer.LiveCore.Unit.Fight.ConsolidateScope", LiveSessionTestFlags)
bool FLiveCoreConsolidateScopeTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!BuildConsolidateControl(*this, C)) { return false; }
    const auto Original = *C.State.Deployment;
    TestTrue(TEXT("Only B's surviving vehicle, without a path editor"), Original.IsBattleMove() && Original.AllowsStay() &&
        Original.RequiresPlacedStart() && !Original.IsPathMove() && !Original.IsTargetedMove() && !Original.SupportsWaypoints() &&
        !Original.ConsolidateBoardDigest.IsEmpty() && Original.ConsolidateLimitInches == 3.0 &&
        C.State.Models.Num() == 1 && C.State.UnplacedModelCount == 1 && Original.Members[0].Rectangle.IsSet() &&
        Original.Members[0].ModelId.Equals(TEXT("m5"), ESearchCase::CaseSensitive) &&
        Original.Members[0].StartInches == FVector2D(20.25, 12.5) && Original.Members[0].StartFacingDegrees == 180.0 &&
        Original.PlayerId.Equals(C.Actor, ESearchCase::CaseSensitive) && Original.UnitId.Equals(C.Unit, ESearchCase::CaseSensitive));
    Warhammer::LiveCore::FDeploymentAim Aim;
    TestTrue(TEXT("No board coordinate selection"), Warhammer::LiveCore::CanInspect(C.State) && !Aim.Arm(C.State, 0));
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, C.Read() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !C.State.Deployment.IsSet() && C.State.Options.IsEmpty());
        if (Saved) { Object->SetField(Key, Saved); }
        else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Text) { return MakeShared<FJsonValueString>(FString(Text)); };
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    const auto Marker = Context->GetArrayField(TEXT("objective_markers"))[0]->AsObject();
    const auto Enemy = C.Models->GetObjectField(TEXT("m1"));
    Block(TEXT("Wrong actor"), C.Proposal, TEXT("actor_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong active player"), Context, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong movement variant"), C.Pending->GetObjectField(TEXT("interaction"))->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("variant_id"), Str(TEXT("pile_in")));
    Block(TEXT("Missing objective inventory"), Context, TEXT("objective_markers"), MakeShared<FJsonValueNull>());
    Block(TEXT("Marker disagrees with board"), Marker, TEXT("x_inches"), MakeShared<FJsonValueNumber>(5.0));
    Block(TEXT("Duplicate marker"), Marker, TEXT("objective_marker_id"), Str(TEXT("marker-1")));
    Block(TEXT("Ongoing requires both vehicles"), Context, TEXT("legal_consolidation_modes"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("ongoing"))}));
    Block(TEXT("Unsupported distance"), Context, TEXT("maximum_distance_inches"), MakeShared<FJsonValueNumber>(6.0));
    Block(TEXT("Enemy outside destruction route"), Enemy, TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Different rules unit"), Enemy, TEXT("rules_unit_instance_id"), Str(TEXT("attached")));
    Block(TEXT("Attached survivor"), C.Models->GetObjectField(TEXT("m5")), TEXT("rules_unit_instance_id"), Str(TEXT("attached")));
    const auto Stale = MakeShared<FJsonObject>(*C.Proposal);
    Stale->SetStringField(TEXT("source_decision_result_id"), TEXT("previous-result"));
    Block(TEXT("Proposal copies disagree"), C.View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Stale));
    TestTrue(TEXT("Original offer restored"), C.Read() && C.State.Deployment.IsSet() && C.State.Deployment->Matches(Original));
    C.Models->GetObjectField(TEXT("m5"))->GetObjectField(TEXT("pose"))->SetNumberField(TEXT("facing_degrees"), 179.0);
    TestTrue(TEXT("Changed battlefield expires prior review"), C.Read() && C.State.Deployment.IsSet() &&
        C.State.ProjectionRevision == Original.Revision && !C.State.Deployment->Matches(Original));
    C.Actor = TEXT("player-a");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("A gets no Stay control"), C.Read() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !C.State.Deployment.IsSet() && C.State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreConsolidateStayTest,
    "Warhammer.LiveCore.Unit.Fight.ConsolidateStay", LiveSessionTestFlags)
bool FLiveCoreConsolidateStayTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    using Choice = ELiveCorePlacementChoice;
    FPileInControl C;
    if (!BuildConsolidateControl(*this, C)) { return false; }
    const auto Offer = *C.State.Deployment;
    const auto& Id = Offer.Members[0].ModelId;
    FDeploymentDraft Draft;
    TestFalse(TEXT("No ordinary path review"), Draft.Review(Offer, {{Id, TEXT("20"), TEXT("12.5"), TEXT("180")}}));
    TestFalse(TEXT("Stay takes no rows"), Draft.ReviewStay(Offer, {{Id, {}, {}, {}}}));
    TestTrue(TEXT("Stay requires an explicit review"), Draft.ReviewStay(Offer, {}) && Draft.Offer.IsSet() &&
        Draft.Offer->Matches(Offer) && Draft.Stage == FDeploymentDraft::EStage::Review &&
        Draft.PlacementChoice() == Choice::Stay && Draft.Poses.IsEmpty() && Draft.Rows.IsEmpty());
    Draft.Edit();
    TestTrue(TEXT("Edit drops Stay"), Draft.Stage == FDeploymentDraft::EStage::Editing &&
        Draft.PlacementChoice() == Choice::Offered && !Draft.Offer.IsSet() && Draft.ReviewStay(Offer, {}));
    LiveCoreProtocol::InvalidateProjectionPresentation(C.State);
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Refresh clears review and controls"), !C.State.Deployment.IsSet() && !Draft.Offer.IsSet() &&
        Draft.Stage == FDeploymentDraft::EStage::Editing && Draft.PlacementChoice() == Choice::Offered);
    if (!TestTrue(TEXT("Explicit review after refresh"), C.Read() && C.State.Deployment.IsSet() &&
        C.State.Deployment->Matches(Offer) && Draft.ReviewStay(*C.State.Deployment, {}) && Draft.Offer.IsSet())) { return false; }
    const FString CommandId(TEXT("cmd-consolidate"));
    const FString Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, CommandId, Draft.Poses, Draft.PlacementChoice());
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("Current actor's exact command envelope"),
        E01::ReadCommandEnvelope(Wire, Envelope, Error, E01::EWireProfile::Contract49) &&
        Envelope.SessionId.Equals(C.State.SessionId, ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == 72 &&
        Envelope.CommandId.Equals(CommandId, ESearchCase::CaseSensitive) && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) && Envelope.ResultId.IsSet() &&
        Envelope.ResultId->Equals(CommandId + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Stay has only five fields, without objective, targets, mode selection or witness"), Body->Values.Num() == 5 &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("consolidate"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("consolidate"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("consolidate"), ESearchCase::CaseSensitive));
    const TArray<FLiveCoreDeploymentPose> End = {{Id, FVector2D(20.0, 12.5), 180.0}};
    TestTrue(TEXT("No implicit Stay, Combat or path submission"),
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {}).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {}, Choice::Combat).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, End).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, End, Choice::Stay).IsEmpty());
    auto Changed = Offer;
    Changed.ConsolidateBoardDigest.Reset();
    TestTrue(TEXT("Missing board invalidates review and encoding"), !Offer.Matches(Changed) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, {}, Choice::Stay).IsEmpty());
    C.State.bHandoffPending = true;
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Handoff drops Stay"), !Draft.Offer.IsSet() && Draft.PlacementChoice() == Choice::Offered);
    return true;
}

namespace
{
// Synthetic round-two control, reusing the two placed vehicles and public roster.
bool BuildRetreatControl(FAutomationTestBase& Test, FPileInControl& C)
{
    if (!C.Build(Test, false)) { return false; }
    C.State.bHasSession = true;
    C.State.SessionId = C.Root->GetStringField(TEXT("session_id"));
    C.View->SetStringField(TEXT("active_player_id"), C.Actor);
    C.View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    C.View->SetNumberField(TEXT("battle_round"), 2);
    C.Request = TEXT("view-A:Retreat.02");
    C.Pending->SetStringField(TEXT("request_id"), C.Request);
    C.Proposal->SetStringField(TEXT("request_id"), C.Request);
    C.Proposal->SetStringField(TEXT("source_decision_request_id"), TEXT("view-A:Move.01"));
    C.Proposal->SetStringField(TEXT("source_decision_result_id"), TEXT("view-A:Move.Result"));
    C.Proposal->SetNumberField(TEXT("battle_round"), 2);
    C.Proposal->SetStringField(TEXT("phase"), TEXT("movement"));
    C.Proposal->SetStringField(TEXT("movement_phase_action"), TEXT("fall_back"));
    C.Proposal->SetStringField(TEXT("proposal_kind"), TEXT("fall_back"));
    const auto Context = MakeShared<FJsonObject>();
    Context->SetStringField(TEXT("source_selected_option_id"), TEXT("fall_back:ordered_retreat"));
    Context->SetStringField(TEXT("movement_mode"), TEXT("fall_back"));
    Context->SetStringField(TEXT("fall_back_mode"), TEXT("ordered_retreat"));
    C.Proposal->SetObjectField(TEXT("context"), Context);

    const auto Interaction = C.Pending->GetObjectField(TEXT("interaction"));
    const auto Variant = Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const auto Constraints = Interaction->GetObjectField(TEXT("constraints"));
    Interaction->SetStringField(TEXT("proposal_kind"), TEXT("fall_back"));
    Variant->SetStringField(TEXT("variant_id"), TEXT("fall_back"));
    for (const auto& Row : {Variant, Constraints})
    { Row->SetStringField(TEXT("proposal_schema_ref"), TEXT("proposal-payload.schema.json#/$defs/movement")); }
    Constraints->SetBoolField(TEXT("may_enter_engagement_range"), false);
    return Test.TestTrue(TEXT("A can edit the issued Ordered Retreat"), C.Read() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && C.State.Options.IsEmpty() &&
        C.State.Deployment.IsSet() && C.State.Deployment->IsOrderedRetreat() && C.State.Deployment->Members.Num() == 1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRetreatSelectionTest,
    "Warhammer.LiveCore.Unit.Movement.OrderedRetreat.Selection", LiveSessionTestFlags)
bool FLiveCoreRetreatSelectionTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!BuildRetreatControl(*this, C)) { return false; }
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "request_id":"view-A:Move.01","decision_type":"select_movement_action","is_parameterized":false,
        "payload":{"game_id":"game-1","battle_round":2,"phase":"movement","active_player_id":"player-a",
            "unit_instance_id":"Alpha","source_rule_id":"gw-11e-core-rules:movement-phase:move-units-step"},
        "options":[
            {"option_id":"fall_back:desperate_escape","label":"Fall Back - Desperate Escape",
             "payload":{"movement_phase_action":"fall_back","unit_instance_id":"Alpha","movement_mode":"fall_back",
                        "fall_back_mode":"desperate_escape"}},
            {"option_id":"fall_back:ordered_retreat","label":"Fall Back - Ordered Retreat",
             "payload":{"movement_phase_action":"fall_back","unit_instance_id":"Alpha","movement_mode":"fall_back",
                        "fall_back_mode":"ordered_retreat"}},
            {"option_id":"remain_stationary","label":"Remain Stationary",
             "payload":{"movement_phase_action":"remain_stationary","unit_instance_id":"Alpha","movement_inches":0,
                        "witness":null,"model_movements":[]}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"finite_option_list",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":["Alpha"],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Confirm Option","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"finite_option_list",
                "display_label":"Confirm Option","required_inputs":["selected_option"],"proposal_schema_ref":null}],
            "constraints":{"candidate_option_ids":["fall_back:desperate_escape","fall_back:ordered_retreat","remain_stationary"],
                "entity_kinds":[],"minimum_selections":1,"maximum_selections":1,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                "must_preserve_coherency":null,"may_enter_engagement_range":null,
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null}}})");
    E01::FReadError Error;
    if (!TestTrue(TEXT("Read synthetic selection"), E01::ParseObject(Decision, C.Pending, Error))) { return false; }
    C.View->SetObjectField(TEXT("pending_decision"), C.Pending);
    C.View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    auto Offered = [&](bool bOrdered, bool bEscape = true)
    {
        return C.Read() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            !C.State.Deployment.IsSet() && C.State.Options.Num() == 3 &&
            C.State.Options[0].bAvailable == bEscape && C.State.Options[0].OffersDesperateEscape() == bEscape &&
            C.State.Options[1].bAvailable == bOrdered && !C.State.Options[1].OffersDesperateEscape() &&
            C.State.Options[2].bAvailable;
    };
    if (!TestTrue(TEXT("Preserve both offered modes in order and Remain Stationary"), Offered(true) &&
        C.State.Options[0].Id.Equals(TEXT("fall_back:desperate_escape"), ESearchCase::CaseSensitive) &&
        C.State.Options[0].Label.Equals(TEXT("Fall Back - Desperate Escape"), ESearchCase::CaseSensitive) &&
        C.State.Options[1].Id.Equals(TEXT("fall_back:ordered_retreat"), ESearchCase::CaseSensitive))) { return false; }
    const FString Wire = LiveCoreProtocol::MakeFiniteCommand(C.State.SessionId, TEXT("cmd-action"),
        C.State.SessionRevision, C.State.RequestId, C.State.Options[1].Id);
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Current issued finite action"), E01::ReadCommandEnvelope(Wire, Envelope, Error, E01::EWireProfile::Contract49) &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(TEXT("view-A:Move.01"), ESearchCase::CaseSensitive) &&
        Envelope.ExpectedSessionRevision == 79 && Envelope.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive)))
    { return false; }
    const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
    TestTrue(TEXT("Submit the unchanged ID alone"), Submission->Values.Num() == 2 &&
        Submission->GetStringField(TEXT("option_id")).Equals(TEXT("fall_back:ordered_retreat"), ESearchCase::CaseSensitive));
    const FString EscapeWire = LiveCoreProtocol::MakeFiniteCommand(C.State.SessionId, TEXT("cmd-escape"),
        C.State.SessionRevision, C.State.RequestId, C.State.Options[0].Id);
    E01::FCommandEnvelope EscapeEnvelope;
    if (!TestTrue(TEXT("Desperate Escape uses the current request"), E01::ReadCommandEnvelope(
        EscapeWire, EscapeEnvelope, Error, E01::EWireProfile::Contract49) && EscapeEnvelope.RequestId.IsSet() &&
        EscapeEnvelope.RequestId->Equals(C.State.RequestId, ESearchCase::CaseSensitive) &&
        EscapeEnvelope.ExpectedSessionRevision == C.State.SessionRevision &&
        EscapeEnvelope.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive))) { return false; }
    const auto EscapeSubmission = EscapeEnvelope.Json->GetObjectField(TEXT("submission"));
    TestTrue(TEXT("Issue only the selected escape option"), EscapeSubmission->Values.Num() == 2 &&
        EscapeSubmission->GetStringField(TEXT("option_id")).Equals(TEXT("fall_back:desperate_escape"), ESearchCase::CaseSensitive));
    const auto Escape = C.Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    const auto EscapePayload = Escape->GetObjectField(TEXT("payload"));
    Escape->SetStringField(TEXT("label"), TEXT("Fall Back - Ordered Retreat"));
    TestTrue(TEXT("No misleading escape label"), Offered(true, false));
    Escape->SetStringField(TEXT("label"), TEXT("Fall Back - Desperate Escape"));
    EscapePayload->SetStringField(TEXT("fall_back_mode"), TEXT("ordered_retreat"));
    TestTrue(TEXT("No substituted escape mode"), Offered(true, false));
    EscapePayload->SetStringField(TEXT("fall_back_mode"), TEXT("desperate_escape"));
    EscapePayload->SetStringField(TEXT("movement_mode"), TEXT("fly_take_to_skies"));
    TestTrue(TEXT("No escape flight"), Offered(true, false));
    EscapePayload->SetStringField(TEXT("movement_mode"), TEXT("fall_back"));
    EscapePayload->SetStringField(TEXT("unit_instance_id"), TEXT("carrier"));
    TestTrue(TEXT("No other escape unit"), Offered(true, false));
    EscapePayload->SetStringField(TEXT("unit_instance_id"), TEXT("Alpha"));
    EscapePayload->SetField(TEXT("forced_desperate_escape_sources"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("No escape grant"), Offered(true, false));
    EscapePayload->RemoveField(TEXT("forced_desperate_escape_sources"));
    const auto Option = C.Pending->GetArrayField(TEXT("options"))[1]->AsObject();
    const auto Payload = Option->GetObjectField(TEXT("payload"));
    Option->SetStringField(TEXT("label"), TEXT("Fall Back - Desperate Escape"));
    TestTrue(TEXT("No misleading action label"), Offered(false));
    Option->SetStringField(TEXT("label"), TEXT("Fall Back - Ordered Retreat"));
    Payload->RemoveField(TEXT("fall_back_mode"));
    TestTrue(TEXT("Missing finite mode"), Offered(false));
    Payload->SetStringField(TEXT("fall_back_mode"), TEXT("desperate_escape"));
    TestTrue(TEXT("ID disagrees with the selected mode"), Offered(false));
    Payload->SetStringField(TEXT("fall_back_mode"), TEXT("ordered_retreat"));
    Payload->SetStringField(TEXT("movement_mode"), TEXT("fly_take_to_skies"));
    TestTrue(TEXT("No flight selection"), Offered(false));
    Payload->SetStringField(TEXT("movement_mode"), TEXT("fall_back"));
    Payload->SetField(TEXT("move_keyword_choice"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("No extra keyword grant"), Offered(false));
    Payload->RemoveField(TEXT("move_keyword_choice"));
    Payload->SetStringField(TEXT("unit_instance_id"), TEXT("alpha"));
    TestTrue(TEXT("No substituted mover"), Offered(false));
    Payload->SetStringField(TEXT("unit_instance_id"), TEXT("Alpha"));
    Option->SetStringField(TEXT("option_id"), TEXT("fall_back:ordered_retreat:fly_take_to_skies"));
    TestTrue(TEXT("No suffixed option ID"), Offered(false, false));
    Option->SetStringField(TEXT("option_id"), TEXT("fall_back:ordered_retreat"));
    const TArray<TSharedPtr<FJsonValue>> Rosters = C.View->GetArrayField(TEXT("public_army_rosters"));
    if (!TestEqual(TEXT("Two distinct army rows"), Rosters.Num(), 2)) { return false; }
    C.View->RemoveField(TEXT("public_army_rosters"));
    TestTrue(TEXT("Missing disclosure leaves only Remain Stationary"), Offered(false, false));
    C.View->SetArrayField(TEXT("public_army_rosters"), {});
    TestTrue(TEXT("No disclosed army for the editor"), Offered(false, false));
    C.View->SetArrayField(TEXT("public_army_rosters"), Rosters);
    const auto OtherArmy = Rosters[1]->AsObject();
    const FString Owner = OtherArmy->GetStringField(TEXT("player_id"));
    OtherArmy->SetStringField(TEXT("player_id"), TEXT("player-a"));
    TestTrue(TEXT("Ambiguous army leaves only Remain Stationary"), Offered(false, false));
    OtherArmy->SetStringField(TEXT("player_id"), Owner);
    TestTrue(TEXT("Restored offer"), Offered(true));
    C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))
        ->SetArrayField(TEXT("candidate_option_ids"), {});
    TestTrue(TEXT("No conflicting candidate list"), Offered(false, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRetreatProjectionTest,
    "Warhammer.LiveCore.Unit.Movement.OrderedRetreat.Projection", LiveSessionTestFlags)
bool FLiveCoreRetreatProjectionTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!BuildRetreatControl(*this, C)) { return false; }
    const auto Original = *C.State.Deployment;
    TestTrue(TEXT("Only one direct ground path"), Original.IsPathMove() && Original.RequiresSingleMover() &&
        !Original.SupportsWaypoints() && !Original.AllowsStay() && !Original.IsTargetedMove() &&
        Original.Members[0].Rectangle.IsSet() && Original.Members[0].ModelId.Equals(TEXT("m1"), ESearchCase::CaseSensitive) &&
        Original.Members[0].StartInches == FVector2D(12.25, 12.5) && !Original.RetreatBoardDigest.IsEmpty() &&
        Original.FallBackMode.Equals(TEXT("ordered_retreat"), ESearchCase::CaseSensitive));
    auto Withheld = [&]()
    {
        return !C.State.Deployment.IsSet() && C.State.Options.IsEmpty() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Previous = Object->TryGetField(Key);
        if (Value) { Object->SetField(Key, Value); } else { Object->RemoveField(Key); }
        TestTrue(Label, C.Read() && Withheld());
        if (Previous) { Object->SetField(Key, Previous); } else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    const auto Constraints = C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Mover = C.Models->GetObjectField(TEXT("m1"));
    const auto Enemy = C.Models->GetObjectField(TEXT("m5"));
    TestTrue(TEXT("No unauthenticated game"), C.Read(TEXT("")) && Withheld());
    Block(TEXT("Not the active player"), C.View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Phase drift"), C.View, TEXT("current_battle_phase"), Str(TEXT("charge")));
    C.View->SetNumberField(TEXT("battle_round"), 1);
    Block(TEXT("Both copies agree but wrong round"), C.Proposal, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    C.View->SetNumberField(TEXT("battle_round"), 2);
    Block(TEXT("Wrong action"), C.Proposal, TEXT("movement_phase_action"), Str(TEXT("advance")));
    Block(TEXT("Wrong unit"), C.Proposal, TEXT("unit_instance_id"), Str(TEXT("carrier")));
    Block(TEXT("Same source and proposal request"), C.Proposal, TEXT("source_decision_request_id"), Str(*C.Request));
    Block(TEXT("Missing source result"), C.Proposal, TEXT("source_decision_result_id"), nullptr);
    Block(TEXT("Wrong movement schema"), Constraints, TEXT("proposal_schema_ref"), Str(TEXT("proposal-payload.schema.json#/$defs/charge_move")));
    Block(TEXT("No engagement grant"), Constraints, TEXT("may_enter_engagement_range"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("No other source option"), Context, TEXT("source_selected_option_id"), Str(TEXT("fall_back:desperate_escape")));
    Block(TEXT("Movement mode is required"), Context, TEXT("movement_mode"), nullptr);
    Block(TEXT("No flight"), Context, TEXT("movement_mode"), Str(TEXT("fly_take_to_skies")));
    Block(TEXT("Explicit Fall Back mode is required"), Context, TEXT("fall_back_mode"), nullptr);
    Context->SetStringField(TEXT("movement_mode"), TEXT("ordered_retreat"));
    Block(TEXT("The old illustrative single-mode payload cannot authorize a move"), Context, TEXT("fall_back_mode"), nullptr);
    Context->SetStringField(TEXT("movement_mode"), TEXT("fall_back"));
    Block(TEXT("Ordered Retreat ID cannot authorize Desperate Escape"), Context, TEXT("fall_back_mode"), Str(TEXT("desperate_escape")));
    Block(TEXT("Exact case"), Context, TEXT("fall_back_mode"), Str(TEXT("Ordered_Retreat")));
    for (const TCHAR* Extra : {TEXT("forced_desperate_escape_sources"), TEXT("declared_fall_back_mode"),
        TEXT("selected_movement_action_grants"), TEXT("selected_movement_action_grant_hook_ids"),
        TEXT("move_keyword_choice"), TEXT("witness"), TEXT("model_movements")})
    { Block(Extra, Context, Extra, MakeShared<FJsonValueNull>()); }
    Block(TEXT("Extra path on proposal"), C.Proposal, TEXT("witness"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Extra path on pending decision"), C.Pending, TEXT("witness"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Split mover"), Mover, TEXT("split_origin"), MakeShared<FJsonValueNull>());
    Block(TEXT("Attached mover"), Mover, TEXT("rules_unit_instance_id"), Str(TEXT("attached")));
    Block(TEXT("No reserve arrival"), Mover->GetObjectField(TEXT("state_context")), TEXT("reserve_kind"), Str(TEXT("deep_strike")));
    Block(TEXT("Enemy no longer deployed"), Enemy, TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Other vehicle is friendly"), Enemy, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Elevated ground model"), Enemy->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position")),
        TEXT("z_inches"), MakeShared<FJsonValueNumber>(1));
    const auto ExtraModel = MakeShared<FJsonObject>(*Mover);
    ExtraModel->SetStringField(TEXT("model_instance_id"), TEXT("m7"));
    Block(TEXT("Additional model"), C.Models, TEXT("m7"), MakeShared<FJsonValueObject>(ExtraModel));
    const auto Other = MakeShared<FJsonObject>(*C.Proposal);
    Other->SetStringField(TEXT("source_decision_result_id"), TEXT("different"));
    Block(TEXT("Conflicting proposal copies"), C.View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Other));
    TestTrue(TEXT("Same offer restored"), C.Read() && C.State.Deployment.IsSet() && Original.Matches(*C.State.Deployment));
    const auto Pose = Enemy->GetObjectField(TEXT("pose"));
    Pose->SetNumberField(TEXT("facing_degrees"), 179);
    TestTrue(TEXT("Changed opponent at same revision invalidates the review"), C.Read() && C.State.Deployment.IsSet() &&
        !Original.Matches(*C.State.Deployment));
    Pose->SetNumberField(TEXT("facing_degrees"), 180);
    C.Proposal->SetStringField(TEXT("source_decision_result_id"), TEXT("different"));
    TestTrue(TEXT("Source result stays bound"), C.Read() && C.State.Deployment.IsSet() && !Original.Matches(*C.State.Deployment));
    C.Actor = TEXT("player-b");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("No other-viewer controls"), C.Read() && !C.State.Deployment.IsSet() && C.State.Options.IsEmpty() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRetreatCommandTest,
    "Warhammer.LiveCore.Unit.Movement.OrderedRetreat.Command", LiveSessionTestFlags)
bool FLiveCoreRetreatCommandTest::RunTest(const FString& Parameters)
{
    using Choice = ELiveCorePlacementChoice;
    FPileInControl C;
    if (!BuildRetreatControl(*this, C)) { return false; }
    const auto Offer = *C.State.Deployment;
    const TArray<FLiveCoreDeploymentPose> End = {{TEXT("m1"), FVector2D(8.0, 12.5), 2.5}};
    const FString CommandId(TEXT("cmd-retreat"));
    const FString Wire = LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, End);
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("Current player command"), E01::ReadCommandEnvelope(Wire, Envelope, Error, E01::EWireProfile::Contract49) &&
        Envelope.ExpectedSessionRevision == 79 && Envelope.CommandId.Equals(CommandId, ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(C.State.SessionId, ESearchCase::CaseSensitive) && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) && Envelope.ResultId.IsSet() &&
        Envelope.ResultId->Equals(CommandId + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("Only the issued identities, two modes and witness"), Body->Values.Num() == 7 &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("fall_back_mode")).Equals(TEXT("ordered_retreat"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto Witness = Body->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("One model path"), Witness->Values.Num() == 1 && Paths.Num() == 1 && Paths[0]->Type == EJson::Object))
    { return false; }
    const auto Path = Paths[0]->AsObject();
    const auto& Poses = Path->GetArrayField(TEXT("poses"));
    if (!TestTrue(TEXT("Only start and end"), Path->Values.Num() == 2 && Poses.Num() == 2 &&
        Path->GetStringField(TEXT("model_id")).Equals(TEXT("m1"), ESearchCase::CaseSensitive))) { return false; }
    auto At = [&](int32 Index, double X, double Facing)
    {
        if (Poses[Index]->Type != EJson::Object) { return false; }
        const auto Pose = Poses[Index]->AsObject();
        const auto Position = Pose->GetObjectField(TEXT("position"));
        const auto Angle = Pose->GetObjectField(TEXT("facing"));
        return Pose->Values.Num() == 2 && Position->Values.Num() == 3 && Angle->Values.Num() == 1 &&
            Position->GetNumberField(TEXT("x")) == X && Position->GetNumberField(TEXT("y")) == 12.5 &&
            Position->GetNumberField(TEXT("z")) == 0.0 && Angle->GetNumberField(TEXT("degrees")) == Facing;
    };
    TestTrue(TEXT("Exact projected start and edited facing"), At(0, 12.25, 0.0) && At(1, 8.0, 2.5));
    auto Via = End;
    Via[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(10.0, 12.5), 0.0});
    TestTrue(TEXT("No Stay, Combat, missing, substituted, extra or indirect path"),
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {}, Choice::Stay).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, End, Choice::Combat).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {}).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {{TEXT("M1"), FVector2D(8, 12), 0.0}}).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, {End[0], End[0]}).IsEmpty() &&
        LiveCoreProtocol::MakeDeploymentCommand(Offer, CommandId, Via).IsEmpty());
    for (const TCHAR* Mode : {TEXT(""), TEXT("Ordered_Retreat"), TEXT("desperate_escape")})
    {
        auto Changed = Offer;
        Changed.FallBackMode = Mode;
        TestTrue(TEXT("Missing or substituted mode invalidates review and encoding"), !Offer.Matches(Changed) &&
            LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, End).IsEmpty());
    }
    auto Changed = Offer;
    Changed.RetreatBoardDigest.Reset();
    TestTrue(TEXT("Board binding is mandatory"), !Offer.Matches(Changed) &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, End).IsEmpty());
    Changed = Offer;
    Changed.PileInTargetId = TEXT("carrier");
    TestTrue(TEXT("No injected target"), LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, End).IsEmpty());
    Changed = Offer;
    Changed.Action = ELiveCoreGroundAction::NormalMove;
    Changed.Members[0].Rectangle.Reset();
    Changed.Members[0].RadiusInches = 1.0;
    Changed.RetreatBoardDigest.Reset();
    TestTrue(TEXT("Fall Back mode cannot leak into Normal Move"),
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, End).IsEmpty());
    Changed.FallBackMode.Reset();
    TestFalse(TEXT("Normal Move still works without retreat fields"),
        LiveCoreProtocol::MakeDeploymentCommand(Changed, CommandId, End).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRetreatDraftTest,
    "Warhammer.LiveCore.Unit.Movement.OrderedRetreat.Draft", LiveSessionTestFlags)
bool FLiveCoreRetreatDraftTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FPileInControl C;
    if (!BuildRetreatControl(*this, C)) { return false; }
    const auto Offer = *C.State.Deployment;
    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    TArray<FDeploymentRow> Rows = {{TEXT("m1"), {}, {}, TEXT("3.5")}};
    TestFalse(TEXT("No waypoint pick"), Aim.Arm(C.State, 0, 0));
    TestFalse(TEXT("No Stay"), Draft.ReviewStay(Offer, Rows));
    TestFalse(TEXT("No unstated endpoint"), Draft.Review(Offer, Rows));
    TestFalse(TEXT("No injected draft waypoint"), Draft.Review(Offer, {{TEXT("m1"), TEXT("8"), TEXT("12.5"), TEXT("0"),
        {{TEXT("10"), TEXT("12.5"), TEXT("0")}}}}));
    if (!TestTrue(TEXT("One destination pick preserves facing"), Aim.Arm(C.State, 0) &&
        Aim.Apply(C.State, FVector2D(8.0, 12.5), Rows) && Aim.ActiveRow(C.State) == INDEX_NONE &&
        Draft.Review(Offer, Rows) && Draft.Poses.Num() == 1 && Draft.Poses[0].PositionInches == FVector2D(8.0, 12.5) &&
        Draft.Poses[0].FacingDegrees == 3.5 && Draft.Offer.IsSet() && Draft.Offer->Matches(Offer))) { return false; }
    Draft.Edit();
    auto Changed = Offer;
    Changed.FallBackMode.Reset();
    TestTrue(TEXT("Edit requires a fresh, complete review"), Draft.Poses.IsEmpty() && !Draft.Offer.IsSet() &&
        !Draft.Review(Changed, Rows) && Draft.Review(Offer, Rows));
    TestTrue(TEXT("Refresh disarms a fresh board pick"), Aim.Arm(C.State, 0) && C.Read() && Aim.ActiveRow(C.State) == INDEX_NONE);
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Even an identical refresh clears the local review"), !Draft.Offer.IsSet() && Draft.Rows.IsEmpty() &&
        Draft.Poses.IsEmpty() && Draft.Stage == FDeploymentDraft::EStage::Editing);
    Rows[0].X = TEXT("12.25");
    Rows[0].Y = TEXT("12.5");
    Rows[0].Facing = TEXT("0");
    TestTrue(TEXT("Only Core adjudicates an unchanged endpoint"), Draft.Review(Offer, Rows) &&
        !LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd-unchanged"), Draft.Poses).IsEmpty());
    C.State.bHandoffPending = true;
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("No review crosses a handoff"), Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEscapePathTest,
    "Warhammer.LiveCore.Unit.Movement.DesperateEscape.Path", LiveSessionTestFlags)
bool FLiveCoreEscapePathTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FPileInControl C;
    if (!BuildRetreatControl(*this, C)) { return false; }
    const auto Ordered = *C.State.Deployment;
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    Context->SetStringField(TEXT("source_selected_option_id"), TEXT("fall_back:desperate_escape"));
    Context->SetStringField(TEXT("fall_back_mode"), TEXT("desperate_escape"));
    if (!TestTrue(TEXT("Mode switches invalidate the same-revision offer"), C.Read() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment &&
        C.State.Deployment.IsSet() && !Ordered.Matches(*C.State.Deployment))) { return false; }
    const auto Offer = *C.State.Deployment;
    if (!TestTrue(TEXT("Only a single direct ground path"), Offer.IsDesperateEscape() && !Offer.IsOrderedRetreat() &&
        Offer.IsFallBack() && Offer.IsPathMove() && Offer.RequiresSingleMover() && Offer.HasPlacementContext() &&
        !Offer.AllowsStay() && !Offer.SupportsWaypoints() && !Offer.RetreatBoardDigest.IsEmpty() &&
        FCString::Strcmp(Offer.FallBackLabel(), TEXT("Fall Back - Desperate Escape")) == 0)) { return false; }
    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    TArray<FDeploymentRow> Rows = {{TEXT("m1"), TEXT("11.25"), TEXT("12.5"), TEXT("0")}};
    TestFalse(TEXT("No escape waypoint"), Aim.Arm(C.State, 0, 0));
    TestFalse(TEXT("No escape Stay"), Draft.ReviewStay(Offer, Rows));
    if (!TestTrue(TEXT("First review is local"), Draft.Review(Offer, Rows) && Draft.Offer.IsSet() &&
        Draft.Offer->Matches(Offer) && Draft.Poses.Num() == 1 && Draft.Poses[0].PositionInches.X == 11.25))
    { return false; }
    Draft.Edit();
    Rows[0].X = TEXT("10.25");
    if (!TestTrue(TEXT("Edit, then review the actual destination"), Draft.Poses.IsEmpty() && !Draft.Offer.IsSet() &&
        Draft.Review(Offer, Rows) && Draft.Offer.IsSet() && Draft.Poses.Num() == 1)) { return false; }

    const FString Wire = LiveCoreProtocol::MakeDeploymentCommand(*Draft.Offer, TEXT("cmd-path"), Draft.Poses);
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("Current player and request"), E01::ReadCommandEnvelope(Wire, Envelope, Error,
        E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == 79 && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("Two separate modes, no client dice or outcome"), Body->Values.Num() == 7 &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(C.Request, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("fall_back"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("fall_back_mode")).Equals(TEXT("desperate_escape"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto& Paths = Body->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("Single escape path"), Paths.Num() == 1 && Paths[0]->Type == EJson::Object)) { return false; }
    const auto Path = Paths[0]->AsObject();
    const auto& Poses = Path->GetArrayField(TEXT("poses"));
    TestTrue(TEXT("Only the projected start and last reviewed endpoint"), Poses.Num() == 2 &&
        Path->GetStringField(TEXT("model_id")).Equals(TEXT("m1"), ESearchCase::CaseSensitive) &&
        Poses[0]->AsObject()->GetObjectField(TEXT("position"))->GetNumberField(TEXT("x")) == 12.25 &&
        Poses[1]->AsObject()->GetObjectField(TEXT("position"))->GetNumberField(TEXT("x")) == 10.25);
    auto Changed = Offer;
    Changed.FallBackMode = TEXT("ordered_retreat");
    TestTrue(TEXT("Mode substitution blocks submission"), !Offer.Matches(Changed) && !Changed.HasPlacementContext() &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, TEXT("cmd-path"), Draft.Poses).IsEmpty());
    TestTrue(TEXT("Eligible for a destination only"), Aim.Arm(C.State, 0));
    if (!TestTrue(TEXT("Refresh the proposal"), C.Read() && C.State.Deployment.IsSet())) { return false; }
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Refresh clears the review and any pending pick"), !Draft.Offer.IsSet() &&
        Draft.Poses.IsEmpty() && Aim.ActiveRow(C.State) == INDEX_NONE);
    TestTrue(TEXT("Fresh review"), Draft.Review(*C.State.Deployment, Rows));
    C.State.bHandoffPending = true;
    Draft.OnSessionChanged(C.State);
    TestTrue(TEXT("Handoff clears the escape draft"), Draft.Rows.IsEmpty() && !Draft.Offer.IsSet() && Draft.Poses.IsEmpty());

    C.State.bHandoffPending = false;
    for (const TCHAR* Extra : {TEXT("declared_fall_back_mode"), TEXT("forced_desperate_escape_sources"),
        TEXT("selected_movement_action_grants"), TEXT("move_keyword_choice")})
    {
        Context->SetField(Extra, MakeShared<FJsonValueNull>());
        TestTrue(Extra, C.Read() && !C.State.Deployment.IsSet() &&
            C.State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Context->RemoveField(Extra);
    }
    Context->SetStringField(TEXT("fall_back_mode"), TEXT("Desperate_Escape"));
    TestTrue(TEXT("Exact escape mode"), C.Read() && !C.State.Deployment.IsSet());
    Context->SetStringField(TEXT("fall_back_mode"), TEXT("desperate_escape"));
    Context->SetStringField(TEXT("source_selected_option_id"), TEXT("fall_back:desperate_escape:fly_take_to_skies"));
    TestTrue(TEXT("Reject an escape with a different option ID"), C.Read() && !C.State.Deployment.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightStratagemTest, "Warhammer.LiveCore.Unit.Fight.StratagemOffer", LiveSessionTestFlags)
bool FLiveCoreFightStratagemTest::RunTest(const FString& Parameters)
{
    // Synthetic 49.3 pair with an opaque use ID. The timing context is shared below.
    FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Fight-Window",
        "actor_id":"player-b","decision_type":"use_stratagem","is_parameterized":false,
        "payload":{"finite":true,"stratagem_context":{"game_id":"game-1","battle_round":1,"phase":"fight",
            "active_player_id":"player-b","player_id":"player-b","trigger_kind":"during_phase","timing_window_id":"window-B",
            "trigger_payload":{"next_player_id":"player-b","ordering_band":"fights_first","eligible_unit_instance_ids":["carrier"],
                "selected_to_fight_unit_instance_ids":[]}}},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
            "constraints":{"candidate_option_ids":["decline_stratagem_window","Offer-B"],"entity_kinds":[],"placement_kinds":[],
                "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json",
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                "must_preserve_coherency":null,"may_enter_engagement_range":null,"proposal_schema_ref":null}},
        "options":[
            {"option_id":"decline_stratagem_window","label":"Decline Stratagem Window","payload":{"submission_kind":"decline_stratagem_window"}},
            {"option_id":"Offer-B","label":"Hack and Slash","payload":{"submission_kind":"use_stratagem","effect_selection":null,
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-b","target_unit_instance_id":"carrier"},
    )")
    TEXT(R"("catalog_record":{"record_id":"view-record-B","availability_kind":"detachment","detachment_id":"berzerker-warband",
                "disabled":false,"definition":{"stratagem_id":"000008431003","name":"Hack and Slash","source_id":"@source",
                    "handler_id":"generic:rule-ir","category":"battle_tactic","command_point_cost":1,"eligible_roll_types":[],
                    "when_descriptor":"Fight phase.","restrictions_descriptor":"Berzerker Warband Stratagem.",
                    "target_descriptor":"One friendly World Eaters unit that made a Charge move this turn and has not been selected to fight this phase.",
                    "effect_descriptor":"Improve the unit's melee AP by 1 for this phase.",
                    "timing":{"phase":"fight","trigger_kind":"during_phase","timing_window_id":null},
                    "target_spec":{"target_kind":"friendly_unit","target_policy_id":"canonical_friendly_rules_unit","enumerable":true,
                        "required_faction_keywords":["WORLD EATERS"],"required_keywords":[],"required_keywords_any":[],
                        "excluded_keywords":[],"excluded_faction_keywords":[]},
                    "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                        "allow_battle_shocked_targets":false,"once_per_battle":false,"once_per_turn":false,"once_per_target_per_phase":false},
                    "effect_payload":{"target_requires_charge_move_this_turn":true,"target_forbidden_if_selected_to_fight":true,
                        "rule_ir":{"schema_version":"phase17c-rule-ir-v1","parser_version":"reviewed-berzerker-warband-v995",
                            "source_id":"@source","rule_id":"@source:rule","normalized_text":"@text","diagnostics":[],
                            "ir_hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    )")
    TEXT(R"("clauses":[{"clause_id":"melee-armor-penetration","template_id":"phase17c:characteristic-modifier",
                "conditions":[],"unsupported_reason":null,"diagnostics":[],"source_span":@span,
                "trigger":{"kind":"timing_window","parameters":[],"source_span":@span},
                "target":{"kind":"this_unit","parameters":[],"source_span":@span},
                "duration":{"kind":"until_timing_endpoint","source_span":@span,"parameters":[
                    {"key":"boundary","value":"end"},{"key":"endpoint","value":"phase"}]},
                "effects":[{"kind":"modify_characteristic","source_span":@span,"parameters":[
                    {"key":"characteristic","value":"armor_penetration"},{"key":"delta","value":-1},
                    {"key":"weapon_scope","value":"melee"}]}]}]}}}}}}]})");
    Decision.ReplaceInline(TEXT("@source"), TEXT("40k.app:world-eaters:berzerker-warband:hack-and-slash"));
    Decision.ReplaceInline(TEXT("@span"), TEXT(R"({"start":0,"end":171,"text":"@text"})"));
    Decision.ReplaceInline(TEXT("@text"), TEXT("In the Fight phase, choose a friendly World Eaters unit that completed a Charge move ")
        TEXT("this turn and has not been selected to fight. Improve its melee AP by 1 for the phase."));

    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("fight"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Own = Models->GetObjectField(TEXT("m5"));
    Own->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Own->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);

    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const auto Context = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    Use->SetObjectField(TEXT("context"), Context);
    const auto Binding = Use->GetObjectField(TEXT("target_binding"));
    const auto Catalog = Use->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const auto EffectPayload = Definition->GetObjectField(TEXT("effect_payload"));
    const auto Rule = EffectPayload->GetObjectField(TEXT("rule_ir"));
    const auto Clause = Rule->GetArrayField(TEXT("clauses"))[0]->AsObject();
    const auto Duration = Clause->GetObjectField(TEXT("duration"))->GetArrayField(TEXT("parameters"));
    const auto Effect = Clause->GetArrayField(TEXT("effects"))[0]->AsObject();
    const auto Changes = Effect->GetArrayField(TEXT("parameters"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    using Presentation = ELiveCoreDecisionPresentation;
    FLiveCoreState State;
    FString Error;
    auto Read = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-b"), TEXT("game-1"));
    };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.RequestId.Equals(TEXT("Fight-Window"), ESearchCase::CaseSensitive) &&
            State.Options[0].bAvailable && State.Options[0].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
            State.Options[1].bAvailable && State.Options[1].Id.Equals(TEXT("Offer-B"), ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("B receives both finite choices"), Finite() && State.FightStratagem.IsSet() &&
        !State.Impact.IsSet() && !State.AttackCount.IsSet() && !State.FightStart.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Friendly unit"), State.FightStratagem->UnitId, FString(TEXT("carrier")));
    TestEqual(TEXT("Base CP cost"), State.FightStratagem->Cost, 1);
    TestEqualSensitive(TEXT("Issued use label"), State.Options[1].Label, FString(TEXT("Hack and Slash")));
    TestEqualSensitive(TEXT("Issued decline label"), State.Options[0].Label, FString(TEXT("Decline Stratagem Window")));

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Parent->TryGetField(Key);
        Parent->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.FightStratagem.IsSet());
        if (Saved) { Parent->SetField(Key, Saved); } else { Parent->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto Selected = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("carrier"))});
    Block(TEXT("Outside Fight"), View, TEXT("current_battle_phase"), Str(TEXT("charge")));
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong game"), Context, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Wrong actor"), Context, TEXT("player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other trigger"), Context, TEXT("trigger_kind"), Str(TEXT("after_dice_roll")));
    Block(TEXT("Other ordering band"), Trigger, TEXT("ordering_band"), Str(TEXT("remaining")));
    Block(TEXT("Other next actor"), Trigger, TEXT("next_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Already selected"), Trigger, TEXT("selected_to_fight_unit_instance_ids"), Selected);
    Block(TEXT("Other eligible units"), Trigger, TEXT("eligible_unit_instance_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("carrier")), Str(TEXT("other"))}));
    const auto Stale = MakeShared<FJsonObject>(*Context);
    Stale->SetStringField(TEXT("timing_window_id"), TEXT("window-A"));
    Block(TEXT("Stale context copy"), Use, TEXT("context"), MakeShared<FJsonValueObject>(Stale));
    Block(TEXT("Other binding"), Binding, TEXT("target_unit_instance_id"), Str(TEXT("Carrier")));
    Block(TEXT("Enemy binding"), Binding, TEXT("target_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Extra selection"), Use, TEXT("effect_selection"), Selected);
    Block(TEXT("Decline claims use"), Options[0]->AsObject()->GetObjectField(TEXT("payload")), TEXT("submission_kind"), Str(TEXT("use_stratagem")));
    Block(TEXT("Wrong candidate order"), Constraints, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Ids[1], Ids[0]}));
    Block(TEXT("Disabled"), Catalog, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Other detachment"), Catalog, TEXT("detachment_id"), Str(TEXT("other")));
    Block(TEXT("Other handler"), Definition, TEXT("handler_id"), Str(TEXT("other")));
    Block(TEXT("Other cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Decimal cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumberString>(TEXT("1.0")));
    Block(TEXT("Boolean cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Conflicting description"), Definition, TEXT("effect_descriptor"), Str(TEXT("Other")));
    Block(TEXT("Missing charge requirement"), EffectPayload, TEXT("target_requires_charge_move_this_turn"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Other source"), Rule, TEXT("source_id"), Str(TEXT("other")));
    Block(TEXT("Conditional clause"), Clause, TEXT("conditions"), Selected);
    Block(TEXT("Unsupported clause"), Clause, TEXT("unsupported_reason"), Str(TEXT("other")));
    Block(TEXT("Other target"), Clause->GetObjectField(TEXT("target")), TEXT("kind"), Str(TEXT("enemy_unit")));
    Block(TEXT("Other timing"), Clause->GetObjectField(TEXT("trigger")), TEXT("kind"), Str(TEXT("after_attack")));
    Block(TEXT("Other duration"), Duration[1]->AsObject(), TEXT("value"), Str(TEXT("turn")));
    Block(TEXT("Other boundary"), Duration[0]->AsObject(), TEXT("value"), Str(TEXT("start")));
    Block(TEXT("Conditional effect"), Effect, TEXT("conditions"), Selected);
    Block(TEXT("Other characteristic"), Changes[0]->AsObject(), TEXT("value"), Str(TEXT("damage")));
    Block(TEXT("Wrong sign"), Changes[1]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Decimal modifier"), Changes[1]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumberString>(TEXT("-1.0")));
    Block(TEXT("Exponent modifier"), Changes[1]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumberString>(TEXT("-1e0")));
    Block(TEXT("String modifier"), Changes[1]->AsObject(), TEXT("value"), Str(TEXT("-1")));
    Block(TEXT("Duplicate parameter"), Changes[2]->AsObject(), TEXT("key"), Str(TEXT("delta")));
    Block(TEXT("Ranged AP"), Changes[2]->AsObject(), TEXT("value"), Str(TEXT("ranged")));
    Block(TEXT("Unplaced source"), Own, TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Wrong rules unit"), Own, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Friendly opponent"), Models->GetObjectField(TEXT("m1")), TEXT("owner_player_id"), Str(TEXT("player-b")));

    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Use first preserves both issued IDs"), Read() && State.FightStratagem.IsSet() && State.Options.Num() == 2 &&
        State.Options[0].Id.Equals(TEXT("Offer-B"), ESearchCase::CaseSensitive) &&
        State.Options[1].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation drops the summary and buttons"), !State.FightStratagem.IsSet() && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A gets no private controls"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session,
        State, Error, TEXT("player-a"), TEXT("game-1")) && State.DecisionPresentation == Presentation::OtherActor &&
        !State.FightStratagem.IsSet() && State.Options.IsEmpty());
    return true;
}

namespace
{
FString FightActivationDecision(bool bReturn)
{
    FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"@actor","request_id":"Activation-R",
        "decision_type":"select_fight_activation","is_parameterized":false,
        "payload":{@turn,"eligible_pass_available":false,"eligible_contexts":[@context],
            "step_states":[{"step":"start","status":"complete"},{"step":"pile_in","status":"complete"},
                {"step":"fight","status":"active"},{"step":"consolidate","status":"pending"},{"step":"end","status":"pending"}]},
        "options":[{"option_id":"Pick-X","label":"Activate","payload":{@turn,"submission_kind":"select_fight_activation",
            "fight_type":"normal","unit_instance_id":"@unit","eligibility_context":@context}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_entities"],
            "display_hints":{"confirm_label":"Confirm Selection","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"entity_selection",
                "required_inputs":["selected_entities"],"display_label":"Confirm Selection","proposal_schema_ref":null}],
            "constraints":{"candidate_option_ids":["Pick-X"],"entity_kinds":["unit"],"placement_kinds":[],
                "minimum_selections":1,"maximum_selections":1,"exact_model_count":null,"maximum_distance_in":null,
                "minimum_enemy_distance_in":null,"must_preserve_coherency":null,"may_enter_engagement_range":null,
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null}}
    })");
    Decision.ReplaceInline(TEXT("@turn"), TEXT(R"("game_id":"game-1","phase":"fight","active_player_id":"player-b",
        "battle_round":1,"player_id":"@actor","ordering_band":"@band")"));
    Decision.ReplaceInline(TEXT("@context"), TEXT(R"({"unit_instance_id":"@unit","player_id":"@actor",
        "battle_round":1,"ordering_band":"@band","closest_enemy_distance_inches":0.25,
        "more_than_pass_distance_from_all_enemies":false,
        "eligibility_reasons":[@charged"engaged_at_fight_step_start","currently_engaged"]})"));
    Decision.ReplaceInline(TEXT("@actor"), bReturn ? TEXT("player-a") : TEXT("player-b"));
    Decision.ReplaceInline(TEXT("@unit"), bReturn ? TEXT("Alpha") : TEXT("carrier"));
    Decision.ReplaceInline(TEXT("@band"), bReturn ? TEXT("remaining_combats") : TEXT("fights_first"));
    Decision.ReplaceInline(TEXT("@charged"), bReturn ? TEXT("") : TEXT(R"("charged_this_turn",)"));
    return Decision;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnActivationTest,
    "Warhammer.LiveCore.Unit.Fight.ReturnActivation", LiveSessionTestFlags)
bool FLiveCoreReturnActivationTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    FPileInControl C;
    E01::FReadError Error;
    if (!C.Build(*this, false) || !TestTrue(TEXT("Synthetic return decision"),
        E01::ParseObject(FightActivationDecision(true), C.Pending, Error))) { return false; }
    C.View->SetObjectField(TEXT("pending_decision"), C.Pending);
    C.View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    C.State.bHasSession = true;
    C.State.SessionId = C.Root->GetStringField(TEXT("session_id"));
    auto Finite = [&]()
    {
        return C.Read() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            C.State.Options.Num() == 1 && C.State.Options[0].bAvailable &&
            C.State.Options[0].Id.Equals(TEXT("Pick-X"), ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("B remains active while A selects the remaining combat"), Finite() &&
        C.State.Models.Num() == 2 && C.State.Options[0].OfferedUnit.IsSet() &&
        C.State.Options[0].OfferedUnit->bRemainingCombat &&
        C.State.Options[0].OfferedUnit->ModelIds == TArray<FString>{TEXT("m1")})) { return false; }
    const auto Members = FocusMembers(C.State, 0);
    TestTrue(TEXT("Only A's vehicle focuses the issued choice"), Members.Num() == 1 &&
        C.State.Models.IsValidIndex(Members[0]) && C.State.Models[Members[0]].Id == TEXT("m1") &&
        FocusForModel(C.State, Members[0]) == 0 && FocusForModel(C.State, 1 - Members[0]) == INDEX_NONE);
    const auto Request = C.Pending->GetObjectField(TEXT("payload"));
    const auto Option = C.Pending->GetArrayField(TEXT("options"))[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Context = Request->GetArrayField(TEXT("eligible_contexts"))[0]->AsObject();
    const auto Copy = Option->GetObjectField(TEXT("eligibility_context"));
    auto NoFocus = [&]() { return Finite() && !C.State.Options[0].OfferedUnit && FocusMembers(C.State, 0).IsEmpty(); };
    C.View->SetStringField(TEXT("active_player_id"), C.Actor);
    TestTrue(TEXT("A cannot be active"), NoFocus());
    C.View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    Request->SetBoolField(TEXT("eligible_pass_available"), true);
    TestTrue(TEXT("Pass is outside this band"), NoFocus());
    Request->SetBoolField(TEXT("eligible_pass_available"), false);
    const auto Reasons = Context->GetArrayField(TEXT("eligibility_reasons"));
    auto Charged = Reasons;
    Charged.Insert(MakeShared<FJsonValueString>(TEXT("charged_this_turn")), 0);
    for (const auto& Row : {Context, Copy}) { Row->SetArrayField(TEXT("eligibility_reasons"), Charged); }
    TestTrue(TEXT("Both copies agree on an unsupported charge"), NoFocus());
    for (const auto& Row : {Context, Copy}) { Row->SetArrayField(TEXT("eligibility_reasons"), Reasons); }
    for (const auto& Row : {Request, Option, Context, Copy}) { Row->SetStringField(TEXT("ordering_band"), TEXT("fights_first")); }
    TestTrue(TEXT("Consistent but wrong band"), NoFocus());
    for (const auto& Row : {Request, Option, Context, Copy}) { Row->SetStringField(TEXT("ordering_band"), TEXT("remaining_combats")); }
    TestTrue(TEXT("Original focus returns"), Finite() && C.State.Options[0].OfferedUnit.IsSet());
    C.Actor = TEXT("player-b");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("B waits for A"), C.Read() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        C.State.Options.IsEmpty() && FocusMembers(C.State, 0).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightActivationTest, "Warhammer.LiveCore.Unit.Fight.Activation", LiveSessionTestFlags)
bool FLiveCoreFightActivationTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FString Decision = FightActivationDecision(false);
    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("fight"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Member = Models->GetObjectField(TEXT("m5"));
    Member->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Member->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);

    FString Error;
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    auto Read = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error, TEXT("player-b"), TEXT("game-1"));
    };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.RequestId.Equals(TEXT("Activation-R"), ESearchCase::CaseSensitive) && State.Options.Num() == 1 &&
            State.Options[0].Id.Equals(TEXT("Pick-X"), ESearchCase::CaseSensitive) && State.Options[0].bAvailable &&
            State.Options[0].Label == TEXT("Activate");
    };
    if (!TestTrue(TEXT("Only the payload identifies the acting model"), Finite() && State.Models.Num() == 2 &&
        State.Options[0].OfferedUnit && State.Options[0].OfferedUnit->ModelIds == TArray<FString>{TEXT("m5")})) { return false; }
    const auto Members = FocusMembers(State, 0);
    if (!TestTrue(TEXT("Bidirectional focus excludes the opponent"), Members.Num() == 1 && State.Models[Members[0]].Id == TEXT("m5") &&
        FocusForModel(State, Members[0]) == 0 && FocusForModel(State, 1 - Members[0]) == INDEX_NONE)) { return false; }
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    TestTrue(TEXT("The finite answer keeps the exact issued option and request"), E01::ReadCommandEnvelope(
        LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("pick"), State.SessionRevision, State.RequestId, State.Options[0].Id),
        Envelope, ParseError, E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == State.SessionRevision &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(TEXT("Activation-R"), ESearchCase::CaseSensitive) &&
        Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(TEXT("Pick-X"), ESearchCase::CaseSensitive));
    ++State.SessionRevision;
    TestTrue(TEXT("Stale snapshot cannot restore focus"), !Read() && FocusMembers(State, 0).IsEmpty() && FocusForModel(State, Members[0]) == INDEX_NONE);
    --State.SessionRevision;
    State.bHandoffPending = true;
    TestTrue(TEXT("Handoff blocks both directions"), FocusMembers(State, 0).IsEmpty() && FocusForModel(State, Members[0]) == INDEX_NONE);
    State.bHandoffPending = false;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh clears the request and annotation"), State.RequestId.IsEmpty() && State.Options.IsEmpty());

    const auto Request = Pending->GetObjectField(TEXT("payload"));
    const auto Choice = Pending->GetArrayField(TEXT("options"))[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.Options[0].OfferedUnit && FocusMembers(State, 0).IsEmpty());
        if (Saved) { Source->SetField(Key, Saved); } else { Source->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Different active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Different phase"), View, TEXT("current_battle_phase"), Str(TEXT("charge")));
    Block(TEXT("Wrong request game"), Request, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Request grants pass"), Request, TEXT("eligible_pass_available"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Interrupt"), Request, TEXT("interrupt_id"), Str(TEXT("interrupt")));
    Block(TEXT("Wrong Fight step"), Request->GetArrayField(TEXT("step_states"))[2]->AsObject(), TEXT("status"), Str(TEXT("pending")));
    Block(TEXT("Different choice round"), Choice, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Different choice actor"), Choice, TEXT("player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong band"), Choice, TEXT("ordering_band"), Str(TEXT("remaining_combats")));
    Block(TEXT("Overrun"), Choice, TEXT("fight_type"), Str(TEXT("overrun")));
    Block(TEXT("Unit case differs"), Choice, TEXT("unit_instance_id"), Str(TEXT("Carrier")));
    Block(TEXT("Eligibility copy differs"), Choice->GetObjectField(TEXT("eligibility_context")),
        TEXT("closest_enemy_distance_inches"), MakeShared<FJsonValueNumber>(0.5));
    Block(TEXT("Candidate is a unit ID"), UI->GetObjectField(TEXT("constraints")), TEXT("candidate_option_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("carrier"))}));
    Block(TEXT("Wrong variant"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(), TEXT("variant_id"), Str(TEXT("other")));
    Block(TEXT("Split model"), Member, TEXT("split_origin"), Str(TEXT("split")));
    Block(TEXT("Attached model"), Member, TEXT("rules_unit_instance_id"), Str(TEXT("formation")));
    Block(TEXT("Wrong model owner"), Member, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Missing opponent"), Models->GetObjectField(TEXT("m1")), TEXT("state"), Str(TEXT("destroyed")));
    const auto Extra = MakeShared<FJsonObject>(*Member);
    Extra->SetStringField(TEXT("model_instance_id"), TEXT("extra"));
    Block(TEXT("Second member"), Models, TEXT("extra"), MakeShared<FJsonValueObject>(Extra));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Other = MakeShared<FJsonObject>(*Options[0]->AsObject());
    Other->SetStringField(TEXT("option_id"), TEXT("Pick-Y"));
    Pending->SetArrayField(TEXT("options"), {Options[0], MakeShared<FJsonValueObject>(Other)});
    UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("Pick-X")), Str(TEXT("Pick-Y"))});
    TestTrue(TEXT("Multiple choices remain in issued order without ambiguous focus"), Read() && State.Options.Num() == 2 &&
        State.Options[0].Id == TEXT("Pick-X") && State.Options[1].Id == TEXT("Pick-Y") &&
        !State.Options[0].OfferedUnit && !State.Options[1].OfferedUnit);
    Pending->SetArrayField(TEXT("options"), Options);
    UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("Pick-X"))});
    TestTrue(TEXT("Fresh activation recovers focus"), Finite() && FocusMembers(State, 0).Num() == 1);
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Another actor has no local controls"), Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        State.Options.IsEmpty() && FocusForModel(State, Members[0]) == INDEX_NONE);
    TestEqual(TEXT("Preview submits nothing"), State.AcceptedActionCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreResilienceOfferTest, "Warhammer.LiveCore.Unit.Fight.ResilienceOffer", LiveSessionTestFlags)
bool FLiveCoreResilienceOfferTest::RunTest(const FString& Parameters)
{
    // Synthetic target window following an enemy melee declaration. The timing context is shared below.
    FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Defense-A",
        "actor_id":"player-a","decision_type":"use_stratagem","is_parameterized":false,
        "payload":{"finite":true,"stratagem_context":{"game_id":"game-1","battle_round":1,"phase":"fight",
            "active_player_id":"player-b","player_id":"player-a","trigger_kind":"after_unit_selected_as_target","timing_window_id":"window-A",
            "trigger_payload":{"attack_sequence_id":"sequence-B","attacking_player_id":"player-b",
                "attacking_unit_instance_id":"carrier","selected_target_unit_instance_ids":["Alpha"]}}},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
            "constraints":{"candidate_option_ids":["decline_stratagem_window","use-stratagem:000008431004:target:Alpha"],"entity_kinds":[],"placement_kinds":[],
                "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json",
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                "must_preserve_coherency":null,"may_enter_engagement_range":null,"proposal_schema_ref":null}},
        "options":[
            {"option_id":"decline_stratagem_window","label":"Decline Stratagem Window","payload":{"submission_kind":"decline_stratagem_window"}},
            {"option_id":"use-stratagem:000008431004:target:Alpha","label":"Frenzied Resilience","payload":{"submission_kind":"use_stratagem","effect_selection":null,
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"Alpha"},
    )")
    TEXT(R"("catalog_record":{"record_id":"view-record-A","availability_kind":"detachment","detachment_id":"berzerker-warband",
                "disabled":false,"definition":{"stratagem_id":"000008431004","name":"Frenzied Resilience","source_id":"@source",
                    "handler_id":"generic:rule-ir","category":"battle_tactic","command_point_cost":2,"eligible_roll_types":[],
                    "when_descriptor":"Fight phase, after an enemy unit selects its targets.","restrictions_descriptor":"Berzerker Warband Stratagem.",
                    "target_descriptor":"One selected friendly World Eaters target unit.",
                    "effect_descriptor":"Attacks allocated to a model in that unit lose 1 Damage for this phase.",
                    "timing":{"phase":"fight","trigger_kind":"after_unit_selected_as_target","timing_window_id":null},
                    "target_spec":{"target_kind":"friendly_unit","target_policy_id":"canonical_friendly_rules_unit","enumerable":true,
                        "required_faction_keywords":["WORLD EATERS"],"required_keywords":[],"required_keywords_any":[],
                        "excluded_keywords":[],"excluded_faction_keywords":[]},
                    "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                        "allow_battle_shocked_targets":false,"once_per_battle":false,"once_per_turn":false,"once_per_target_per_phase":false},
                    "effect_payload":{"required_trigger_context_keys":["selected_target_unit_instance_ids"],
                        "target_required_trigger_context_list_key":"selected_target_unit_instance_ids",
                        "rule_ir":{"schema_version":"phase17c-rule-ir-v1","parser_version":"reviewed-berzerker-warband",
                            "source_id":"@source","rule_id":"@source:rule","normalized_text":"@text","diagnostics":[],
                            "ir_hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    )")
    TEXT(R"("clauses":[{"clause_id":"incoming-attack-damage","template_id":"phase17c:characteristic-modifier",
                "conditions":[],"unsupported_reason":null,"diagnostics":[],"source_span":@span,
                "trigger":{"kind":"unit_selected","parameters":[],"source_span":@span},
                "target":{"kind":"this_unit","parameters":[],"source_span":@span},
                "duration":{"kind":"until_timing_endpoint","source_span":@span,"parameters":[
                    {"key":"boundary","value":"end"},{"key":"endpoint","value":"phase"}]},
                "effects":[{"kind":"modify_characteristic","source_span":@span,"parameters":[
                    {"key":"apply_on_attack_allocation","value":true},{"key":"attack_role","value":"target"},
                    {"key":"characteristic","value":"damage"},{"key":"delta","value":-1}]}]}]}}}}}}]})");
    Decision.ReplaceInline(TEXT("@source"), TEXT("40k.app:world-eaters:berzerker-warband:frenzied-resilience"));
    Decision.ReplaceInline(TEXT("@span"), TEXT(R"({"start":0,"end":175,"text":"@text"})"));
    Decision.ReplaceInline(TEXT("@text"), TEXT("In the Fight phase after enemy targets are selected, the chosen defending ")
        TEXT("World Eaters unit reduces Damage by 1 for attacks allocated to its models until the end of the phase."));

    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("fight"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Attacker = Models->GetObjectField(TEXT("m5"));
    Attacker->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Attacker->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);

    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const auto Context = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    Use->SetObjectField(TEXT("context"), Context);
    const auto Binding = Use->GetObjectField(TEXT("target_binding"));
    const auto Catalog = Use->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const auto EffectPayload = Definition->GetObjectField(TEXT("effect_payload"));
    const auto Rule = EffectPayload->GetObjectField(TEXT("rule_ir"));
    const auto Clause = Rule->GetArrayField(TEXT("clauses"))[0]->AsObject();
    const auto Duration = Clause->GetObjectField(TEXT("duration"))->GetArrayField(TEXT("parameters"));
    const auto Effect = Clause->GetArrayField(TEXT("effects"))[0]->AsObject();
    const auto Changes = Effect->GetArrayField(TEXT("parameters"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    using Presentation = ELiveCoreDecisionPresentation;
    FLiveCoreState State;
    FString Error;
    auto Read = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-a"), TEXT("game-1"));
    };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.RequestId.Equals(TEXT("Defense-A"), ESearchCase::CaseSensitive) &&
            State.Options[0].bAvailable && State.Options[0].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
            State.Options[1].bAvailable && State.Options[1].Id.Equals(TEXT("use-stratagem:000008431004:target:Alpha"), ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("A receives the defensive offer"), Finite() && State.FightStratagem.IsSet() &&
        State.FightStratagem->bResilience && !State.FightStratagem->bClarity && !State.HitRoll.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Friendly target"), State.FightStratagem->UnitId, FString(TEXT("Alpha")));
    TestEqualSensitive(TEXT("Enemy attacker"), State.FightStratagem->AttackerUnitId, FString(TEXT("carrier")));
    TestEqual(TEXT("Defensive base cost"), State.FightStratagem->Cost, 2);

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Parent->TryGetField(Key);
        Parent->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.FightStratagem.IsSet());
        if (Saved) { Parent->SetField(Key, Saved); } else { Parent->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto Other = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("other"))});
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other round"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Other game"), Context, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Wrong actor"), Context, TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other timing"), Context, TEXT("trigger_kind"), Str(TEXT("during_phase")));
    Block(TEXT("Missing attack"), Trigger, TEXT("attack_sequence_id"), MakeShared<FJsonValueNull>());
    Block(TEXT("Wrong attacker"), Trigger, TEXT("attacking_unit_instance_id"), Str(TEXT("Carrier")));
    Block(TEXT("Friendly attacker"), Trigger, TEXT("attacking_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other selected unit"), Trigger, TEXT("selected_target_unit_instance_ids"), Other);
    const auto Stale = MakeShared<FJsonObject>(*Context);
    Stale->SetStringField(TEXT("timing_window_id"), TEXT("earlier"));
    Block(TEXT("Stale offer"), Use, TEXT("context"), MakeShared<FJsonValueObject>(Stale));
    Block(TEXT("Wrong target"), Binding, TEXT("target_unit_instance_id"), Str(TEXT("alpha")));
    Block(TEXT("Other player"), Binding, TEXT("target_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Additional selection"), Use, TEXT("effect_selection"), Other);
    Block(TEXT("Unknown use"), Options[1]->AsObject(), TEXT("label"), Str(TEXT("Other")));
    Block(TEXT("Wrong decline"), Options[0]->AsObject()->GetObjectField(TEXT("payload")), TEXT("submission_kind"), Str(TEXT("other")));
    Block(TEXT("Reordered candidates"), Constraints, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Ids[1], Ids[0]}));
    Block(TEXT("Disabled"), Catalog, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Other detachment"), Catalog, TEXT("detachment_id"), Str(TEXT("other")));
    Block(TEXT("Incorrect cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Decimal cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumberString>(TEXT("2.0")));
    Block(TEXT("Shooting version"), Definition->GetObjectField(TEXT("timing")), TEXT("phase"), Str(TEXT("shooting")));
    Block(TEXT("Other target policy"), Definition->GetObjectField(TEXT("target_spec")), TEXT("target_policy_id"), Str(TEXT("other")));
    Block(TEXT("Different selection"), EffectPayload, TEXT("required_trigger_context_keys"), Other);
    Block(TEXT("Other source"), Rule, TEXT("source_id"), Str(TEXT("other")));
    Block(TEXT("Other rule"), Clause, TEXT("clause_id"), Str(TEXT("other")));
    Block(TEXT("Wrong duration"), Duration[1]->AsObject(), TEXT("value"), Str(TEXT("turn")));
    Block(TEXT("Wrong allocation"), Changes[0]->AsObject(), TEXT("value"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Wrong attack role"), Changes[1]->AsObject(), TEXT("value"), Str(TEXT("attacker")));
    Block(TEXT("Other characteristic"), Changes[2]->AsObject(), TEXT("value"), Str(TEXT("armor_penetration")));
    Block(TEXT("Wrong modifier"), Changes[3]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Other attacker owner"), Attacker, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong rules unit"), Models->GetObjectField(TEXT("m1")), TEXT("rules_unit_instance_id"), Str(TEXT("other")));

    const auto Id = Str(TEXT("use-stratagem:000008431004:target:alpha"));
    Options[1]->AsObject()->SetField(TEXT("option_id"), Id);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Id});
    TestTrue(TEXT("Different binding in issued ID keeps generic controls"), Read() && !State.FightStratagem.IsSet() &&
        State.Options.Num() == 2 && State.Options[1].Id.Equals(Id->AsString(), ESearchCase::CaseSensitive));
    Options[1]->AsObject()->SetField(TEXT("option_id"), Ids[1]);
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Use first preserves both IDs"), Read() && State.FightStratagem.IsSet() && State.FightStratagem->bResilience &&
        State.Options.Num() == 2 && State.Options[0].Id.Equals(Ids[1]->AsString(), ESearchCase::CaseSensitive) &&
        State.Options[1].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears both choices and the summary"), State.Options.IsEmpty() && !State.FightStratagem.IsSet());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Attacker has no defensive choices"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session,
        State, Error, TEXT("player-b"), TEXT("game-1")) && State.DecisionPresentation == Presentation::OtherActor &&
        State.Options.IsEmpty() && !State.FightStratagem.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreClarityOfferTest, "Warhammer.LiveCore.Unit.Fight.ClarityOffer", LiveSessionTestFlags)
bool FLiveCoreClarityOfferTest::RunTest(const FString& Parameters)
{
    // Synthetic selected fighter and catalog. The use option shares the same context below.
    FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Clarity-Window",
        "actor_id":"player-b","decision_type":"use_stratagem","is_parameterized":false,
        "payload":{"finite":true,"stratagem_context":{"game_id":"game-1","battle_round":1,"phase":"fight",
            "active_player_id":"player-b","player_id":"player-b","trigger_kind":"@trigger","timing_window_id":"selected-B",
            "trigger_payload":{"selected_to_fight_unit_instance_id":"carrier","selected_unit_instance_id":"carrier",
                "activation_selection":{"battle_round":1,"player_id":"player-b","unit_instance_id":"carrier",
                    "ordering_band":"fights_first","fight_type":"normal","interrupt_id":null,
                    "request_id":"activation-B","result_id":"choice-B",
                    "eligibility_reasons":["charged_this_turn","engaged_at_fight_step_start","currently_engaged"]}}}},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
            "constraints":{"candidate_option_ids":["decline_stratagem_window","Clarity-B"],"entity_kinds":[],"placement_kinds":[],
                "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json",
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                "must_preserve_coherency":null,"may_enter_engagement_range":null,"proposal_schema_ref":null}},
    )")
    TEXT(R"("options":[
        {"option_id":"decline_stratagem_window","label":"Decline Stratagem Window","payload":{"submission_kind":"decline_stratagem_window"}},
        {"option_id":"Clarity-B","label":"Apoplectic Clarity","payload":{"submission_kind":"use_stratagem","effect_selection":null,
            "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-b","target_unit_instance_id":"carrier"},
            "catalog_record":{"record_id":"record-B","availability_kind":"detachment","detachment_id":"brazen-engines",
                "disabled":false,"definition":{"stratagem_id":"apoplectic-clarity","name":"Apoplectic Clarity","source_id":"@source",
                    "handler_id":"generic:rule-ir","category":"battle_tactic","command_point_cost":1,"eligible_roll_types":[],
                    "when_descriptor":"Your Shooting phase or either Fight phase, when selected to attack.",
                    "restrictions_descriptor":"Brazen Engines Stratagem.","target_descriptor":"The selected friendly Daemon Vehicle.",
                    "effect_descriptor":"@text","timing":{"phase":"fight","trigger_kind":"@trigger","timing_window_id":null},
                    "target_spec":{"target_kind":"friendly_unit","target_policy_id":"selected_to_fight_unit","enumerable":true,
                        "required_faction_keywords":[],"required_keywords":["DAEMON","VEHICLE"],"required_keywords_any":[],
                        "excluded_keywords":[],"excluded_faction_keywords":[]},
                    "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                        "allow_battle_shocked_targets":false,"once_per_battle":false,"once_per_turn":false,"once_per_target_per_phase":false},
    )")
    TEXT(R"("effect_payload":{"rule_ir":{"schema_version":"phase17c-rule-ir-v1","parser_version":"reviewed-september-2026-world-eaters-v1.3",
            "source_id":"@source","rule_id":"@source:rule","normalized_text":"@text","diagnostics":[],
            "ir_hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
            "clauses":[{"clause_id":"apoplectic-clarity","template_id":"phase17c:grant-ability","trigger":null,
                "conditions":[],"unsupported_reason":null,"diagnostics":[],"source_span":@span,
                "target":{"kind":"friendly_unit","parameters":[],"source_span":@span},
                "duration":{"kind":"until_timing_endpoint","source_span":@span,"parameters":[{"key":"endpoint","value":"phase"}]},
                "effects":[{"kind":"grant_ability","source_span":@span,"parameters":[
                    {"key":"ability","value":"modifier_ignore_permission"},{"key":"attack_role","value":"attacker"},
                    {"key":"modifier_kinds","value":["ballistic_skill_characteristic","weapon_skill_characteristic","hit_roll","wound_roll"]},
                    {"key":"selection","value":"any_or_all"}]}]}]}}}}}}]})");
    Decision.ReplaceInline(TEXT("@source"), TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:apoplectic-clarity"));
    Decision.ReplaceInline(TEXT("@trigger"), TEXT("just_after_friendly_unit_selected_to_fight"));
    Decision.ReplaceInline(TEXT("@span"), TEXT(R"({"start":0,"end":71,"text":"@text"})"));
    Decision.ReplaceInline(TEXT("@text"), TEXT("The selected Daemon Vehicle may ignore BS, WS, Hit and Wound modifiers."));

    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("fight"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Own = Models->GetObjectField(TEXT("m5"));
    Own->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Own->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const auto Context = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Activation = Trigger->GetObjectField(TEXT("activation_selection"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    Use->SetObjectField(TEXT("context"), Context);
    const auto Binding = Use->GetObjectField(TEXT("target_binding"));
    const auto Catalog = Use->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const auto Rule = Definition->GetObjectField(TEXT("effect_payload"))->GetObjectField(TEXT("rule_ir"));
    const auto Clause = Rule->GetArrayField(TEXT("clauses"))[0]->AsObject();
    const auto Effect = Clause->GetArrayField(TEXT("effects"))[0]->AsObject();
    const auto Grant = Effect->GetArrayField(TEXT("parameters"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    FString Error;
    auto Read = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-b"), TEXT("game-1"));
    };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2 &&
            State.RequestId.Equals(TEXT("Clarity-Window"), ESearchCase::CaseSensitive) &&
            State.Options[0].bAvailable && State.Options[0].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
            State.Options[1].bAvailable && State.Options[1].Id.Equals(TEXT("Clarity-B"), ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("B receives the selected fighter offer"), Finite() && State.FightStratagem.IsSet() &&
        State.FightStratagem->bClarity && !State.FightStart.IsSet() && !State.Impact.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Selected friendly unit"), State.FightStratagem->UnitId, FString(TEXT("carrier")));
    TestEqual(TEXT("Base CP cost"), State.FightStratagem->Cost, 1);
    TestEqualSensitive(TEXT("Use label"), State.Options[1].Label, FString(TEXT("Apoplectic Clarity")));
    TestEqualSensitive(TEXT("Decline label"), State.Options[0].Label, FString(TEXT("Decline Stratagem Window")));

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Parent->TryGetField(Key);
        Parent->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.FightStratagem.IsSet());
        if (Saved) { Parent->SetField(Key, Saved); } else { Parent->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto Other = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("other"))});
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other round"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Other game"), Context, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Earlier Fight window"), Context, TEXT("trigger_kind"), Str(TEXT("during_phase")));
    Block(TEXT("Mismatched fighter"), Trigger, TEXT("selected_to_fight_unit_instance_id"), Str(TEXT("Carrier")));
    Block(TEXT("Mismatched selection"), Trigger, TEXT("selected_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Other activation unit"), Activation, TEXT("unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Other activation owner"), Activation, TEXT("player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other activation round"), Activation, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Incorrect activation request"), Activation, TEXT("request_id"), Str(TEXT("Clarity-Window")));
    Block(TEXT("Missing activation result"), Activation, TEXT("result_id"), MakeShared<FJsonValueNull>());
    Block(TEXT("Other fight type"), Activation, TEXT("fight_type"), Str(TEXT("overrun")));
    Block(TEXT("Interrupted"), Activation, TEXT("interrupt_id"), Str(TEXT("interrupt")));
    Block(TEXT("Other band"), Activation, TEXT("ordering_band"), Str(TEXT("remaining")));
    Block(TEXT("Different activation reasons"), Activation, TEXT("eligibility_reasons"), Other);
    const auto Stale = MakeShared<FJsonObject>(*Context);
    Stale->SetStringField(TEXT("timing_window_id"), TEXT("older-window"));
    Block(TEXT("Stale context"), Use, TEXT("context"), MakeShared<FJsonValueObject>(Stale));
    Block(TEXT("Another binding"), Binding, TEXT("target_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Enemy binding"), Binding, TEXT("target_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Additional choice"), Use, TEXT("effect_selection"), Other);
    Block(TEXT("Unknown use"), Options[1]->AsObject(), TEXT("label"), Str(TEXT("Other")));
    Block(TEXT("Wrong decline"), Options[0]->AsObject()->GetObjectField(TEXT("payload")), TEXT("submission_kind"), Str(TEXT("other")));
    Block(TEXT("Reordered candidates"), Constraints, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Ids[1], Ids[0]}));
    Block(TEXT("Disabled"), Catalog, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Other detachment"), Catalog, TEXT("detachment_id"), Str(TEXT("other")));
    Block(TEXT("Other cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Decimal cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumberString>(TEXT("1.0")));
    Block(TEXT("Shooting version"), Definition->GetObjectField(TEXT("timing")), TEXT("phase"), Str(TEXT("shooting")));
    Block(TEXT("Other target policy"), Definition->GetObjectField(TEXT("target_spec")), TEXT("target_policy_id"), Str(TEXT("other")));
    Block(TEXT("Other effect"), Definition, TEXT("effect_descriptor"), Str(TEXT("other")));
    Block(TEXT("Other source"), Rule, TEXT("source_id"), Str(TEXT("other")));
    Block(TEXT("Other normalized text"), Rule, TEXT("normalized_text"), Str(TEXT("other")));
    Block(TEXT("Conditional clause"), Clause, TEXT("conditions"), Other);
    Block(TEXT("Unsupported clause"), Clause, TEXT("unsupported_reason"), Str(TEXT("other")));
    Block(TEXT("Different target"), Clause->GetObjectField(TEXT("target")), TEXT("kind"), Str(TEXT("enemy_unit")));
    Block(TEXT("Other duration"), Clause->GetObjectField(TEXT("duration"))->GetArrayField(TEXT("parameters"))[0]->AsObject(), TEXT("value"), Str(TEXT("turn")));
    Block(TEXT("Other effect kind"), Effect, TEXT("kind"), Str(TEXT("modify_characteristic")));
    Block(TEXT("Conditional effect"), Effect, TEXT("conditions"), Other);
    Block(TEXT("Different permission"), Grant[0]->AsObject(), TEXT("value"), Str(TEXT("other")));
    Block(TEXT("Defender"), Grant[1]->AsObject(), TEXT("value"), Str(TEXT("target")));
    Block(TEXT("Other modifiers"), Grant[2]->AsObject(), TEXT("value"), Other);
    Block(TEXT("Repeated key"), Grant[3]->AsObject(), TEXT("key"), Str(TEXT("ability")));
    Block(TEXT("Mandatory permission"), Grant[3]->AsObject(), TEXT("value"), Str(TEXT("all")));
    Block(TEXT("Unplaced fighter"), Own, TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Other rules unit"), Own, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Friendly opponent"), Models->GetObjectField(TEXT("m1")), TEXT("owner_player_id"), Str(TEXT("player-b")));

    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Use first keeps both IDs"), Read() && State.FightStratagem.IsSet() && State.FightStratagem->bClarity &&
        State.Options.Num() == 2 && State.Options[0].Id.Equals(TEXT("Clarity-B"), ESearchCase::CaseSensitive) &&
        State.Options[1].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears the summary and options"), !State.FightStratagem.IsSet() && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A gets no private choices"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session,
        State, Error, TEXT("player-a"), TEXT("game-1")) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !State.FightStratagem.IsSet() && State.Options.IsEmpty());
    return true;
}

static FString ImpactDecisionFixture()
{
    // Synthetic finite offer. The option ID is deliberately opaque to the client.
    return TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"view-request-Impact",
        "actor_id":"player-a","decision_type":"use_stratagem","is_parameterized":false,
        "payload":{"finite":true,"timing_participant_id":"participant-A","stratagem_context":{
            "game_id":"game-1","battle_round":1,"phase":"charge","player_id":"player-a","active_player_id":"player-a",
            "timing_window_id":"window-A","trigger_kind":"after_unit_ends_charge_move",
            "trigger_payload":{"trigger_event_id":"event-A","triggering_unit_instance_id":"Alpha"}}},
        )")
        TEXT(R"("interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
            "constraints":{"candidate_option_ids":["view-option-A","decline_stratagem_window"],"entity_kinds":[],
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                "must_preserve_coherency":null,"may_enter_engagement_range":null,"placement_kinds":[],"proposal_schema_ref":null,
                "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json"}},
        )")
        TEXT(R"("options":[
            {"option_id":"view-option-A","label":"Crushing Impact","payload":{"submission_kind":"use_stratagem",
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"Alpha"},
                "effect_selection":{"model_instance_id":"m1","enemy_target_unit_instance_id":"carrier"},
                "catalog_record":{"record_id":"record-A","availability_kind":"core","disabled":false,"detachment_id":null,
                    "definition":{"stratagem_id":"crushing-impact","handler_id":"core:crushing-impact","name":"Crushing Impact",
                        "source_id":"gw-11e-core-stratagems:core:crushing-impact","effect_payload":null,"command_point_cost":1,
                        "timing":{"trigger_kind":"after_unit_ends_charge_move","phase":"charge","timing_window_id":null},
                        "target_spec":{"target_kind":"friendly_unit","target_policy_id":"crushing_impact_unit","enumerable":true}}}}},
            {"option_id":"decline_stratagem_window","label":"Decline Stratagem Window",
                "payload":{"submission_kind":"decline_stratagem_window"}}]})");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreImpactOfferTest, "Warhammer.LiveCore.Unit.Charge.ImpactOffer", LiveSessionTestFlags)
bool FLiveCoreImpactOfferTest::RunTest(const FString& Parameters)
{
    const FString Decision = ImpactDecisionFixture();
    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("charge"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"));
    const auto Models = Board->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Source = Models->GetObjectField(TEXT("m1"));
    const auto Enemy = Models->GetObjectField(TEXT("m5"));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Enemy->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);

    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Use = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Decline = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    // Keep both context copies equal across mutations unless testing a stale option.
    Use->SetObjectField(TEXT("context"), Context);
    const auto Binding = Use->GetObjectField(TEXT("target_binding"));
    const auto Selection = Use->GetObjectField(TEXT("effect_selection"));
    const auto Catalog = Use->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    using Presentation = ELiveCoreDecisionPresentation;
    FLiveCoreState State;
    FString Error;
    auto Read = [&]()
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error, TEXT("player-a"), TEXT("game-1"));
    };
    auto Finite = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.RequestId.Equals(TEXT("view-request-Impact"), ESearchCase::CaseSensitive) &&
            State.Options[0].Id.Equals(TEXT("view-option-A"), ESearchCase::CaseSensitive) && State.Options[0].bAvailable &&
            State.Options[1].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) && State.Options[1].bAvailable;
    };
    if (!TestTrue(TEXT("One current impact offer with both choices"), Finite() && State.Impact.IsSet() &&
        !State.ChargeRoll.IsSet() && !State.ChargeTarget.IsSet() && !State.AttackCount.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Charging unit"), State.Impact->UnitId, FString(TEXT("Alpha")));
    TestEqualSensitive(TEXT("Selected source model"), State.Impact->ModelId, FString(TEXT("m1")));
    TestEqualSensitive(TEXT("Selected enemy"), State.Impact->TargetId, FString(TEXT("carrier")));
    TestEqual(TEXT("Catalog CP cost"), State.Impact->Cost, 1);
    TestEqualSensitive(TEXT("Issued use label"), State.Options[0].Label, FString(TEXT("Crushing Impact")));
    TestEqualSensitive(TEXT("Issued decline label"), State.Options[1].Label, FString(TEXT("Decline Stratagem Window")));

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.Impact.IsSet());
        Object->SetField(Key, Saved);
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Outside Charge"), View, TEXT("current_battle_phase"), Str(TEXT("fight")));
    Block(TEXT("Stale round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Other game"), Context, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Other participant"), Context, TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other turn"), Context, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Missing participant"), Payload, TEXT("timing_participant_id"), Str(TEXT(" ")));
    Block(TEXT("Wrong trigger"), Context, TEXT("trigger_kind"), Str(TEXT("after_dice_roll")));
    Block(TEXT("Blank event"), Trigger, TEXT("trigger_event_id"), Str(TEXT(" ")));
    Block(TEXT("Mismatched charger"), Trigger, TEXT("triggering_unit_instance_id"), Str(TEXT("alpha")));
    const auto Stale = MakeShared<FJsonObject>(*Context);
    Stale->SetStringField(TEXT("timing_window_id"), TEXT("window-B"));
    Block(TEXT("Use option from another window"), Use, TEXT("context"), MakeShared<FJsonValueObject>(Stale));
    Block(TEXT("Mismatched candidate order"), Constraints, TEXT("candidate_option_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Ids[1], Ids[0]}));
    Block(TEXT("Different decline"), Decline, TEXT("submission_kind"), Str(TEXT("pass")));
    Block(TEXT("Disabled record"), Catalog, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Other handler"), Definition, TEXT("handler_id"), Str(TEXT("core:command-reroll")));
    Block(TEXT("Wrong source"), Definition, TEXT("source_id"), Str(TEXT("other")));
    Block(TEXT("Other timing"), Definition->GetObjectField(TEXT("timing")), TEXT("phase"), Str(TEXT("fight")));
    Block(TEXT("Other target policy"), Definition->GetObjectField(TEXT("target_spec")), TEXT("target_policy_id"), Str(TEXT("other")));
    Block(TEXT("Negative cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(-1));
    Block(TEXT("Boolean cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Other bound unit"), Binding, TEXT("target_unit_instance_id"), Str(TEXT("carrier")));
    Block(TEXT("Other bound player"), Binding, TEXT("target_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong model case"), Selection, TEXT("model_instance_id"), Str(TEXT("M1")));
    Block(TEXT("Unbound enemy"), Selection, TEXT("enemy_target_unit_instance_id"), Str(TEXT("Carrier")));
    Block(TEXT("Self target"), Selection, TEXT("enemy_target_unit_instance_id"), Str(TEXT("Alpha")));
    const auto Expanded = MakeShared<FJsonObject>(*Selection);
    Expanded->SetStringField(TEXT("extra"), TEXT("unsupported"));
    Block(TEXT("Unknown effect field"), Use, TEXT("effect_selection"), MakeShared<FJsonValueObject>(Expanded));
    Block(TEXT("Source no longer placed"), Source, TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Enemy no longer placed"), Enemy, TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Source rules unit changed"), Source, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Friendly enemy"), Enemy, TEXT("owner_player_id"), Str(TEXT("player-a")));

    Trigger->SetArrayField(TEXT("engaged_enemy_unit_instance_ids"), {Str(TEXT("other"))});
    TestTrue(TEXT("Different engaged enemy keeps generic choices"), Finite() && !State.Impact.IsSet());
    Trigger->SetArrayField(TEXT("engaged_enemy_unit_instance_ids"), {Str(TEXT("carrier"))});
    Definition->SetNumberField(TEXT("command_point_cost"), 0);
    TestTrue(TEXT("Fresh projection uses the offered cost"), Finite() && State.Impact.IsSet() && State.Impact->Cost == 0);
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Decline first preserves the issued order"), Read() && State.Impact.IsSet() && State.Options.Num() == 2 &&
        State.Options[0].Id.Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive) &&
        State.Options[1].Id.Equals(TEXT("view-option-A"), ESearchCase::CaseSensitive));
    View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("New projection drops the offer"), Read() && State.DecisionPresentation == Presentation::NoPending &&
        !State.Impact.IsSet() && State.Options.IsEmpty());
    View->SetObjectField(TEXT("pending_decision"), Pending);
    if (!TestTrue(TEXT("Fresh offer restores the summary"), Read() && State.Impact.IsSet())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears details and controls"), !State.Impact.IsSet() && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::Unavailable);
    FLiveCoreState Other;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Other viewer has no impact summary or controls"), LiveCoreProtocol::ReadProjection(
        Serialize(Root.ToSharedRef()), Session, Other, Error, TEXT("player-b"), TEXT("game-1")) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.Impact.IsSet() && Other.Options.IsEmpty());
    return true;
}

namespace
{
// Synthetic 49.3 control. Both ability owners can receive a choice during B's turn.
struct FFightStartControl
{
    TSharedPtr<FJsonObject> Root, View, Pending, Models;
    FLiveCoreState State;
    FString Actor;

    bool Build(FAutomationTestBase& Test, bool bActorB = true)
    {
        Actor = bActorB ? TEXT("player-b") : TEXT("player-a");
        const TCHAR* Common = TEXT(R"(@turn,@identity,@hook,"source_rule_id":"@rule","rule_ir_hash":"@hash",
            "optional":true,"effect_clause_ids":["terror-02-battle-shock"],
            "selection_clause":{"clause_id":"terror-01-target","target":{"kind":"enemy_unit",
                "parameters":[{"key":"allegiance","value":"enemy"}]},
                "trigger":{"kind":"timing_window","parameters":[{"key":"edge","value":"start"},
                    {"key":"owner","value":null},{"key":"optional","value":true},{"key":"phase","value":"fight"}]}})");
        FString Decision = TEXT(R"({
            "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Fight-R",
            "actor_id":"@actor","decision_type":"select_faction_rule_fight_phase_start_option","is_parameterized":false,
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
                "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
                "display_hints":{},"submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                    "required_inputs":["selected_option"],"proposal_schema_ref":null,"display_label":"Resolve Opportunity"}],
                "constraints":{"candidate_option_ids":["Offer-P","Offer-T"],"entity_kinds":[],"placement_kinds":[],
                    "minimum_selections":1,"maximum_selections":1,"submission_schema_ref":"finite-submission.schema.json",
                    "maximum_distance_in":null,"minimum_enemy_distance_in":null,"exact_model_count":null,
                    "must_preserve_coherency":null,"may_enter_engagement_range":null,"proposal_schema_ref":null}},
            "payload":{@common,"available_target_unit_instance_ids":["@target"],
                "available_catalog_selected_target_options":[{"option_id":"Offer-T","target_unit_instance_id":"@target"}]},
            "options":[
                {"option_id":"Offer-P","label":"Do not use this ability","payload":{@common,"use_ability":false,
                    "selected_catalog_target_effect":null,"generic_rule_effect_records":[]}},
                {"option_id":"Offer-T","label":"Select @target","payload":{@common,"use_ability":true,
                    "selected_catalog_target_effect":{"option_id":"Offer-T","target_unit_instance_id":"@target"},
                    "generic_rule_effect_records":[{
        )")
        TEXT(R"(@identity,"source_rule_id":"@rule","owner_player_id":"@actor","started_battle_round":1,"started_phase":"fight",
            "expiration":{"battle_round":1,"expiration_kind":"end_phase","phase":"fight","player_id":"player-b"},
            "selected_target_unit_instance_id":"@target","target_unit_instance_ids":["@target"],
            "effect_clause_id":"terror-02-battle-shock","effect_index":0,"immediate_effect_kind":"force_battle_shock_test",
            "effect_payload":{"effect_kind":"generic_rule_execution","rule_id":"@rule:rule","source_id":"@rule",
                "rule_ir_hash":"@hash","clause_id":"terror-02-battle-shock","effect_index":0,"duration":null,"conditions":[],
                "target":{"kind":"selected_target","parameters":[]},"target_unit_instance_ids":["@target"],
                "catalog_selected_target":{@identity,@hook,"selected_target_unit_instance_id":"@target","attack_sequence_id":null},
                "context":{@turn,"source_unit_instance_id":"@source","source_model_instance_id":null,
                    "timing_window_id":"view-window-@hash","target_player_id":null,"record_persisting_effects":false,"target_unit_instance_ids":["@target"],
                    "trigger_payload":{"selected_target_unit_instance_id":"@target","selected_target_unit_instance_ids":["@target"],
                        "catalog_record_id":"@rule:rule","selection_clause_id":"terror-01-target","target_unit_statuses":[],
                        "submission_kind":"catalog_selected_target_fight_start_effect"}},
                "effect":{"kind":"set_contextual_status","parameters":[
                    {"key":"reason","value":"forced_by_ability"},{"key":"required","value":true},
                    {"key":"roll_modifier","value":-1},{"key":"rules_context","value":"battle_shock"},
                    {"key":"selected_target_unit_instance_id","value":"@target"},
                    {"key":"status","value":"force_battle_shock_test"},{"key":"target_scope","value":"selected_unit"}]}}
            }]}}]})");
        // Expand each shared field before parsing so copies can drift independently in negative controls.
        Decision.ReplaceInline(TEXT("@common"), Common);
        Decision.ReplaceInline(TEXT("@turn"), TEXT(R"("game_id":"game-1","battle_round":1,"phase":"fight","active_player_id":"player-b","player_id":"@actor")"));
        Decision.ReplaceInline(TEXT("@identity"), TEXT(R"("catalog_record_id":"@rule:rule","ability_id":"@rule:terror-of-khorne",
            "ability_name":"Terror of Khorne","source_unit_instance_id":"@source","source_model_instance_id":null,
            "selection_clause_id":"terror-01-target")"));
        Decision.ReplaceInline(TEXT("@hook"), TEXT(R"("hook_id":"catalog-ir:selected-target-effect","submission_kind":"catalog_selected_target_fight_start_effect")"));
        Decision.ReplaceInline(TEXT("@rule"), TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors"));
        Decision.ReplaceInline(TEXT("@hash"), TEXT("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
        Decision.ReplaceInline(TEXT("@actor"), *Actor);
        Decision.ReplaceInline(TEXT("@source"), bActorB ? TEXT("carrier") : TEXT("Alpha"));
        Decision.ReplaceInline(TEXT("@target"), bActorB ? TEXT("Alpha") : TEXT("carrier"));
        if (!LoadUnitSelectionControl(Test, Decision, TEXT("fight"), Root, Pending)) { return false; }
        View = Root->GetObjectField(TEXT("projection"));
        View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        View->SetStringField(TEXT("viewer_player_id"), Actor);
        Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
        for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
        const auto B = Models->GetObjectField(TEXT("m5"));
        B->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
        B->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4.25);
        return true;
    }

    bool Read(LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        FString Error;
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Root->GetStringField(TEXT("session_id")),
            State, Error, Actor, TEXT("game-1"), nullptr, nullptr, Profile);
    }

    bool Finite(LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.RequestId.Equals(TEXT("Fight-R"), ESearchCase::CaseSensitive) && State.Options.Num() == 2 &&
            State.Options[0].bAvailable && State.Options[0].Id.Equals(TEXT("Offer-P"), ESearchCase::CaseSensitive) &&
            State.Options[1].bAvailable && State.Options[1].Id.Equals(TEXT("Offer-T"), ESearchCase::CaseSensitive);
    }
};
}

namespace
{
// Synthetic 49.3 player-b interval. Reuse the issued Fight controls on both sides
// of the command and project A's next offer through B's authenticated view.
struct FFightShockTrace
{
    FLiveCoreState State;
    LiveCoreAttackOutcome::FRead History;
    FString Projection, Delta;

    bool Load(FAutomationTestBase& Test, bool bPass = true)
    {
        FFightStartControl B, A;
        if (!B.Build(Test, true) || !A.Build(Test, false)) { return false; }
        B.Root->SetNumberField(TEXT("session_revision"), 70);
        B.Root->SetStringField(TEXT("event_cursor"), FString::ChrN(64, TEXT('F')));
        if (!B.Finite() || !B.State.FightStart.IsSet()) { return false; }
        const auto& Offer = B.State.FightStart.GetValue();
        if (Offer.RequestDigest.IsEmpty() || !Offer.RequestDigest.Equals(
            LiveCoreAttackOutcome::DecisionDigest(B.Pending), ESearchCase::CaseSensitive) ||
            !Offer.SelectId.Equals(TEXT("Offer-T"), ESearchCase::CaseSensitive)) { return false; }
        History.Choice = {Offer.RequestDigest, Offer.SelectId, INDEX_NONE, false, true};
        History.Range = {B.Root->GetStringField(TEXT("session_id")), TEXT("game-1"), B.Actor,
            B.Root->GetStringField(TEXT("event_cursor")), FString::ChrN(64, TEXT('T')), FString::ChrN(64, TEXT('a')),
            B.State.SessionRevision, 79};
        const auto& Range = History.Range;
        A.Pending->SetStringField(TEXT("request_id"), TEXT("Fight-Next"));
        B.View->SetObjectField(TEXT("pending_decision"), A.Pending);
        B.View->SetStringField(TEXT("projection_state_hash"), Range.ProjectionHash);
        B.Root->SetStringField(TEXT("projection_state_hash"), Range.ProjectionHash);
        B.Root->SetStringField(TEXT("event_cursor"), Range.ToCursor);
        B.Root->SetNumberField(TEXT("session_revision"), 79);
        Projection = Serialize(B.Root.ToSharedRef());
        FString Error;
        State = MoveTemp(B.State);
        if (!LiveCoreProtocol::ReadProjection(Projection, Range.Session, State, Error, Range.Viewer, Range.Game, &History,
            nullptr, LiveCoreProtocol::ECoreProfile::Core493) ||
            History.NextDigest.IsEmpty()) { return false; }

        // Event requests contain five fields. The view-only interaction and schema stay in the projection.
        const auto Request = [](const TSharedPtr<FJsonObject>& Pending)
        {
            const auto Wire = MakeShared<FJsonObject>();
            for (const TCHAR* Key : {TEXT("actor_id"), TEXT("decision_type"), TEXT("request_id"), TEXT("options"), TEXT("payload")})
            { Wire->SetField(Key, Pending->TryGetField(Key)); }
            return Serialize(Wire);
        };
        const auto Use = B.Pending->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
        const auto Record = Use->GetArrayField(TEXT("generic_rule_effect_records"))[0]->AsObject();
        Delta = TEXT(R"({"schema_version":"event-delta-v6-viewer-identities","visibility_role":"player",
            "session_id":"$session","game_id":"game-1","from_revision":70,"to_revision":79,
            "supplied_cursor":"$from","next_cursor":"$end","projection_state_hash":"$hash",
            "has_more":false,"resync_required":false,"resync_reason":null,"command_id":null,
            "retention_limit":500,"revision_retention_limit":500,"events":[
            {"sequence_number":71,"event_id":"E1","event_type":"decision_recorded",
                "payload":{"record_id":"Record-B","request":$request,"result":$decision}},
            {"sequence_number":72,"event_id":"E2","event_type":"battle_shock_test_requested","payload":{$asked}},
            {"sequence_number":73,"event_id":"E3","event_type":"dice_rolled","payload":$dice},
            {"sequence_number":74,"event_id":"E4","event_type":"battle_shock_modifier_applications_recorded",
                "payload":{$asked,"phase_start_battle_shocked_unit_ids":[],"battle_shock_modifier_applications":[{
                    "hook_id":"catalog-ir:selected-target-battle-shock-roll","source_id":"$rule","modifiers":[$modifier]}]}},
            {"sequence_number":75,"event_id":"E5","event_type":"battle_shock_test_resolved","payload":$resolved},
            {"sequence_number":76,"event_id":"E6","event_type":"catalog_selected_target_battle_shock_resolved","payload":$resolved},
            {"sequence_number":77,"event_id":"E7","event_type":"catalog_selected_target_effect_selected",
                "payload":{$common,"player_id":"player-b","source_model_instance_id":null,"attack_sequence_id":null,
                    "request_id":"Fight-R","result_id":"Choice-B","selected_option_id":"Offer-T","use_ability":true,
                    "target_unit_instance_id":"Alpha","persisting_effects":[$resolved]}},
        )")
        TEXT(R"({"sequence_number":78,"event_id":"E8","event_type":"decision_requested","payload":$next},
            {"sequence_number":79,"event_id":"E9","event_type":"fight_phase_start_faction_rule_requested",
                "payload":{$turn,"decision_type":"$kind","request_id":"Fight-Next","actor_id":"player-a"}}
        ]})");
        Delta.ReplaceInline(TEXT("$asked"), TEXT(R"($base,"battle_shock_test_request":$test)"));
        Delta.ReplaceInline(TEXT("$resolved"), TEXT(R"({$base,"auto_passed":false,"cleared_battle_shocked_unit_ids":[],
            "state_update":"$update","battle_shock_result":{"result_id":"Shock-Result","request":$test,
                "roll_state":{"original_result":$dice,"current_values":$faces,"current_total":$raw,"rerolls":[],"result_override":null},
                "modified_roll":{"unmodified":{"roll_id":"Shock-Roll","roll_type":"battle_shock_roll","value":$raw,
                    "component_values":$faces,"result_override":null},"intrinsic_offset":0,"modifiers":[$modifier],
                    "applied_modifier_ids":["Mod-1"],"unbounded_value":$total,"modified_value":$total,"final_value":$total},
                "total":$total,"leadership_target":6,"passed":$passed}})"));
        Delta.ReplaceInline(TEXT("$base"), TEXT(R"($common,"source_kind":"catalog_selected_target_effect",
            "effect_clause_id":"terror-02-battle-shock","effect_index":0,"effect_payload":$effect,
            "selected_target_unit_instance_id":"Alpha","target_unit_instance_id":"Alpha",
            "target_identity_resolution":"unchanged","target_player_id":"player-a",
            "selected_target_decision_request":$request,"selected_target_decision_result":$decision,
            "selected_target_payload":$use,"selected_target_final_event_type":"catalog_selected_target_effect_selected",
            "selected_target_recorded_effects_before_battle_shock":[],"selected_target_remaining_effect_records_after_battle_shock":[],
            "selected_target_remaining_effect_start_index":1)"));
        Delta.ReplaceInline(TEXT("$common"), TEXT(R"($turn,"hook_id":"catalog-ir:selected-target-effect",
            "catalog_record_id":"$rule:rule","source_rule_id":"$rule","source_unit_instance_id":"carrier",
            "selection_clause_id":"terror-01-target")"));
        Delta.ReplaceInline(TEXT("$turn"), TEXT(R"("game_id":"game-1","battle_round":1,"active_player_id":"player-b","phase":"fight")"));
        Delta.ReplaceInline(TEXT("$decision"), TEXT(R"({"actor_id":"player-b","decision_type":"$kind","request_id":"Fight-R",
            "result_id":"Choice-B","selected_option_id":"Offer-T","payload":$use})"));
        Delta.ReplaceInline(TEXT("$test"), TEXT(R"({"request_id":"Shock-Request","game_id":"game-1","battle_round":1,
            "player_id":"player-a","unit_instance_id":"Alpha","reason":"forced_by_army_rule","leadership_target":6,
            "below_half_strength_context":{"player_id":"player-a","unit_instance_id":"Alpha","starting_model_count":1,
                "current_model_count":1,"single_model_starting_wounds":24,"single_model_wounds_remaining":24,
                "is_below_starting_strength":false,"is_at_half_strength":false,"is_below_half_strength":false},"spec":$spec})"));
        Delta.ReplaceInline(TEXT("$dice"), TEXT(R"({"roll_id":"Shock-Roll","spec":$spec,"values":$faces,"total":$raw,"source":"rng"})"));
        Delta.ReplaceInline(TEXT("$spec"), TEXT(R"({"actor_id":"Alpha","roll_type":"battle_shock_roll",
            "reason":"Battle-shock test for Alpha","expression":{"quantity":2,"sides":6,"modifier":0},"reroll_forbidden_rule_ids":[]})"));
        Delta.ReplaceInline(TEXT("$modifier"), TEXT(R"({"modifier_id":"Mod-1","source_id":"$rule","operation":"add","operand":-1,"priority":0})"));
        Delta.ReplaceInline(TEXT("$faces"), bPass ? TEXT("[2,5]") : TEXT("[2,4]"));
        Delta.ReplaceInline(TEXT("$raw"), bPass ? TEXT("7") : TEXT("6"));
        Delta.ReplaceInline(TEXT("$total"), bPass ? TEXT("6") : TEXT("5"));
        Delta.ReplaceInline(TEXT("$passed"), bPass ? TEXT("true") : TEXT("false"));
        Delta.ReplaceInline(TEXT("$update"), bPass ? TEXT("not_required") : TEXT("recorded_battle_shocked"));
        Delta.ReplaceInline(TEXT("$session"), *Range.Session);
        Delta.ReplaceInline(TEXT("$from"), *Range.FromCursor);
        Delta.ReplaceInline(TEXT("$end"), *Range.ToCursor);
        Delta.ReplaceInline(TEXT("$hash"), *Range.ProjectionHash);
        Delta.ReplaceInline(TEXT("$kind"), *B.Pending->GetStringField(TEXT("decision_type")));
        Delta.ReplaceInline(TEXT("$rule"), *Use->GetStringField(TEXT("source_rule_id")));
        Delta.ReplaceInline(TEXT("$request"), *Request(B.Pending));
        Delta.ReplaceInline(TEXT("$next"), *Request(A.Pending));
        Delta.ReplaceInline(TEXT("$effect"), *Serialize(Record->GetObjectField(TEXT("effect_payload")).ToSharedRef()));
        Delta.ReplaceInline(TEXT("$use"), *Serialize(Use.ToSharedRef()));
        return true;
    }

    TOptional<LiveCoreAttackOutcome::FShockResult> Read(const FString& Text) const
    {
        return LiveCoreAttackOutcome::ReadShock(Text, History.Range, History.Choice, History.NextDigest);
    }
};
}

namespace LiveCoreChargePairTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root);
}

namespace LiveCoreTerrorPairTest
{
// Synthetic 49.4 decisions. Core sorts the issued decline before the target IDs.
static bool Decision(FAutomationTestBase& Test, bool bActorB, TSharedPtr<FJsonObject>& Pending)
{
    FFightStartControl Single;
    if (!Single.Build(Test, bActorB)) { return false; }
    FString Text = Serialize(Single.Pending.ToSharedRef());
    Text.ReplaceInline(TEXT("Fight-R"), *(TEXT("view-request-") + FString::ChrN(64, bActorB ? TEXT('b') : TEXT('c'))));
    Text.ReplaceInline(TEXT("Offer-P"),
        TEXT("catalog-ir:selected-target-effect:gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule:decline"));
    Text.ReplaceInline(TEXT("Offer-T"), bActorB
        ? TEXT("catalog-ir:selected-target:gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule:carrier:model:unit:terror-01-target:target:Alpha")
        : TEXT("catalog-ir:selected-target:gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors:rule:Alpha:model:unit:terror-01-target:target:carrier"));
    E01::FReadError Error;
    if (!Test.TestTrue(TEXT("Structured Fight option IDs"), E01::ParseObject(Text, Pending, Error))) { return false; }
    if (!bActorB) { return true; }

    // Independent copies let the request mapping, option and effect disagree in negative controls.
    TSharedPtr<FJsonObject> Second;
    Text.ReplaceInline(TEXT("Alpha"), TEXT("sentinel"), ESearchCase::CaseSensitive);
    if (!Test.TestTrue(TEXT("Second issued selection"), E01::ParseObject(Text, Second, Error))) { return false; }
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    for (const TCHAR* Key : {TEXT("available_target_unit_instance_ids"), TEXT("available_catalog_selected_target_options")})
    {
        Payload->SetArrayField(Key, {Payload->GetArrayField(Key)[0], Second->GetObjectField(TEXT("payload"))->GetArrayField(Key)[0]});
    }
    auto Options = Pending->GetArrayField(TEXT("options"));
    Options.Add(Second->GetArrayField(TEXT("options"))[1]);
    Pending->SetArrayField(TEXT("options"), Options);
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Row : Options) { Ids.Add(Row->AsObject()->TryGetField(TEXT("option_id"))); }
    Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), Ids);
    return true;
}

bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    TSharedPtr<FJsonObject> Pending;
    if (!LiveCoreChargePairTest::Build(Test, Root) || !Decision(Test, true, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    for (const auto& Row : {Root, View}) { Row->SetStringField(TEXT("game_id"), TEXT("game-1")); }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("fight"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetArrayField(TEXT("nested_interaction_requests"), {});
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto UI = Board->GetObjectField(TEXT("interaction"));
    UI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    UI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    Models->GetObjectField(TEXT("m2"))->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    Units->GetObjectField(TEXT("sentinel"))->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    for (const TCHAR* Id : {TEXT("m1"), TEXT("m2"), TEXT("m5")})
    {
        const auto Card = Cards->GetObjectField(Id);
        Card->SetNumberField(TEXT("starting_wounds"), 24);
        Card->SetNumberField(TEXT("wounds_remaining"), 24);
        Card->SetStringField(TEXT("datasheet_id"), TEXT("000002642"));
        Units->GetObjectField(Card->GetStringField(TEXT("unit_instance_id")))->SetStringField(TEXT("datasheet_id"), TEXT("000002642"));
    }
    const auto Position = [&](const TCHAR* Id)
    { return Models->GetObjectField(Id)->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position")); };
    Position(TEXT("m5"))->SetNumberField(TEXT("x_inches"), 4.25);
    Position(TEXT("m2"))->SetNumberField(TEXT("x_inches"), 4.25);
    Position(TEXT("m2"))->SetNumberField(TEXT("y_inches"), 6.25);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTerrorPair494Test,
    "Warhammer.LiveCore.Unit.Fight.TerrorPair494", LiveSessionTestFlags)
bool FLiveCoreTerrorPair494Test::RunTest(const FString& Parameters)
{
    using Presentation = ELiveCoreDecisionPresentation;
    using Profile = LiveCoreProtocol::ECoreProfile;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreTerrorPairTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const auto Targets = Payload->GetArrayField(TEXT("available_target_unit_instance_ids"));
    const auto Mappings = Payload->GetArrayField(TEXT("available_catalog_selected_target_options"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Request = Pending->GetStringField(TEXT("request_id"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Session;
    FString Error;
    const auto Read = [&](Profile Version = Profile::Core494)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, Version);
    };
    const auto Matches = [&]()
    {
        if (!Read() || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3 ||
            !State.FightStart) { return false; }
        const auto& Offer = *State.FightStart;
        return Offer.Ability.Equals(TEXT("Terror of Khorne"), ESearchCase::CaseSensitive) && Offer.Modifier == -1 &&
            Offer.UnitId.Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
            Offer.TargetId.Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
            Offer.SecondTargetId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
            Offer.DeclineId.Equals(Ids[0]->AsString(), ESearchCase::CaseSensitive) &&
            Offer.SelectId.Equals(Ids[1]->AsString(), ESearchCase::CaseSensitive) &&
            Offer.SecondSelectId.Equals(Ids[2]->AsString(), ESearchCase::CaseSensitive) &&
            Offer.Viewer.Equals(TEXT("player-b"), ESearchCase::CaseSensitive) && Offer.Revision == State.ProjectionRevision &&
            Offer.GameId.Equals(TEXT("game-1"), ESearchCase::CaseSensitive) && Offer.RequestId.Equals(Request, ESearchCase::CaseSensitive) &&
            !Offer.RequestDigest.IsEmpty() && Offer.RequestDigest.Equals(
                LiveCoreAttackOutcome::DecisionDigest(Pending), ESearchCase::CaseSensitive);
    };
    const auto Button = [&](int32 Row, int32 Issued, bool bPair = true)
    {
        const auto& Item = State.Options[Row];
        const FString Label = Options[Issued]->AsObject()->GetStringField(TEXT("label"));
        return Item.bAvailable && Item.bRequiresFightPair == bPair && Item.Id.Equals(Ids[Issued]->AsString(), ESearchCase::CaseSensitive) &&
            Item.Label.Equals(Label, ESearchCase::CaseSensitive) && State.FiniteOptionLabel(Row).Equals(Label, ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("B can decline or select either issued enemy"), Matches() && Button(0, 0) && Button(1, 1) && Button(2, 2)))
    { return false; }
    Pending->SetArrayField(TEXT("options"), {Options[2], Options[0], Options[1]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[2], Ids[0], Ids[1]});
    Payload->SetArrayField(TEXT("available_target_unit_instance_ids"), {Targets[1], Targets[0]});
    Payload->SetArrayField(TEXT("available_catalog_selected_target_options"), {Mappings[1], Mappings[0]});
    TestTrue(TEXT("Reordered rows retain labels and lexical target bindings"), Matches() && Button(0, 2) && Button(1, 0) && Button(2, 1));
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Payload->SetArrayField(TEXT("available_target_unit_instance_ids"), Targets);
    Payload->SetArrayField(TEXT("available_catalog_selected_target_options"), Mappings);
    TestTrue(TEXT("49.3 keeps its ordinary finite choices"), Read(Profile::Core493) && !State.FightStart &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 3 &&
        Button(0, 0, false) && Button(1, 1, false) && Button(2, 2, false));

    const auto Blocked = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::UnsupportedFightTargets &&
            !State.FightStart && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Blocked());
        Row->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Rows) { return MakeShared<FJsonValueArray>(MoveTemp(Rows)); };
    E01::FReadError Failure;
    TSharedPtr<FJsonObject> Copy;
    if (!E01::ParseObject(Serialize(Pending.ToSharedRef()), Copy, Failure)) { return false; }
    Copy->SetObjectField(TEXT("payload"), MakeShared<FJsonObject>());
    const auto Bare = Copy->GetArrayField(TEXT("options"));
    for (const auto& Row : Bare) { Row->AsObject()->SetObjectField(TEXT("payload"), MakeShared<FJsonObject>()); }
    Bare[1]->AsObject()->SetStringField(TEXT("label"), TEXT("Select sentinel"));
    Bare[2]->AsObject()->SetStringField(TEXT("label"), TEXT("Select Alpha"));
    Block(TEXT("Issued IDs guard missing payloads and swapped labels"), View,
        TEXT("pending_decision"), MakeShared<FJsonValueObject>(Copy));
    for (int32 Index = 0; Index < Bare.Num(); ++Index)
    { Bare[Index]->AsObject()->SetStringField(TEXT("option_id"), FString::FromInt(Index)); }
    Block(TEXT("Descriptor IDs alone identify a damaged pair"), View,
        TEXT("pending_decision"), MakeShared<FJsonValueObject>(Copy));

    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    const auto Squad = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("sentinel"));
    const auto OriginalMembers = Squad->GetArrayField(TEXT("model_instance_ids"));
    TSharedPtr<FJsonObject> Member, Card;
    if (!E01::ParseObject(Serialize(Models->GetObjectField(TEXT("m2")).ToSharedRef()), Member, Failure) ||
        !E01::ParseObject(Serialize(Cards->GetObjectField(TEXT("m2")).ToSharedRef()), Card, Failure)) { return false; }
    Member->SetStringField(TEXT("model_instance_id"), TEXT("m-squad"));
    Member->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 8.0);
    Card->SetStringField(TEXT("model_instance_id"), TEXT("m-squad"));
    Models->SetObjectField(TEXT("m-squad"), Member);
    Cards->SetObjectField(TEXT("m-squad"), Card);
    Squad->SetArrayField(TEXT("model_instance_ids"), {Str(TEXT("m2")), Str(TEXT("m-squad"))});
    TestTrue(TEXT("A squad is one enemy with its original button"), Matches() && Button(2, 2));
    Block(TEXT("Another owner's squad member"), Member, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Member->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("A surviving squad member keeps the offer"), Matches());
    Models->RemoveField(TEXT("m-squad"));
    Cards->RemoveField(TEXT("m-squad"));
    Squad->SetArrayField(TEXT("model_instance_ids"), OriginalMembers);

    TSharedPtr<FJsonObject> Attached;
    const FString Joined = Serialize(Pending.ToSharedRef()).Replace(TEXT("sentinel"), TEXT("attached-unit:sentinel"), ESearchCase::CaseSensitive);
    if (!E01::ParseObject(Joined, Attached, Failure)) { return false; }
    View->SetObjectField(TEXT("pending_decision"), Attached);
    const auto Component = Models->GetObjectField(TEXT("m2"));
    Component->SetStringField(TEXT("rules_unit_instance_id"), TEXT("attached-unit:sentinel"));
    TestTrue(TEXT("An attached target uses the rules ID and physical card"), Read() && State.FightStart &&
        State.Options.Num() == 3 && State.FiniteOptionLabel(2).Equals(TEXT("Select attached-unit:sentinel"), ESearchCase::CaseSensitive));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    TestTrue(TEXT("A physical component cannot stand in for its attached unit"), Blocked());
    Component->SetStringField(TEXT("rules_unit_instance_id"), TEXT("sentinel"));
    Block(TEXT("Stale game"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Stale battlefield request"), Board->GetObjectField(TEXT("interaction")), TEXT("request_id"),
        MakeShared<FJsonValueString>(TEXT("view-request-") + FString::ChrN(64, TEXT('e'))));
    Block(TEXT("Different candidate order"), Constraints, TEXT("candidate_option_ids"), List({Ids[0], Ids[2], Ids[1]}));
    Block(TEXT("Duplicate enemy"), Payload, TEXT("available_target_unit_instance_ids"), List({Targets[0], Targets[0]}));
    Block(TEXT("Only one binding"), Payload, TEXT("available_catalog_selected_target_options"), List({Mappings[0]}));
    for (const int32 Index : {0, 2})
    {
        const FString Id = Ids[Index]->AsString();
        const FString Changed = Serialize(Pending.ToSharedRef()).Replace(*Id, *(Id + TEXT(":stale")), ESearchCase::CaseSensitive);
        TSharedPtr<FJsonObject> Altered;
        E01::FReadError ParseError;
        if (!TestTrue(TEXT("Corrupt every copy of one issued ID"), E01::ParseObject(Changed, Altered, ParseError))) { return false; }
        Block(TEXT("Matching copies cannot authorize an unrelated decline or target ID"), View, TEXT("pending_decision"),
            MakeShared<FJsonValueObject>(Altered));
    }
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[2]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[2]});
    TestTrue(TEXT("Two selections without decline remain unavailable"), Blocked());
    Pending->SetArrayField(TEXT("options"), {Options[0], Options[1]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[1]});
    TestTrue(TEXT("Truncated pair cannot fall back to a single selection"), Blocked());
    Payload->SetArrayField(TEXT("available_target_unit_instance_ids"), {Targets[0]});
    Payload->SetArrayField(TEXT("available_catalog_selected_target_options"), {Mappings[0]});
    TestTrue(TEXT("Consistent single selection preserves the earlier control"), Read() && State.FightStart &&
        State.FightStart->SecondTargetId.IsEmpty() && State.Options.Num() == 2 && Button(0, 0, false) && Button(1, 1, false));
    Payload->SetArrayField(TEXT("available_target_unit_instance_ids"), Targets);
    Payload->SetArrayField(TEXT("available_catalog_selected_target_options"), Mappings);
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    const auto Pass = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Use = Options[2]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Effect = Use->GetArrayField(TEXT("generic_rule_effect_records"))[0]->AsObject()->GetObjectField(TEXT("effect_payload"));
    Block(TEXT("Decline claims use"), Pass, TEXT("use_ability"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("First selection mislabeled"), Options[1]->AsObject(), TEXT("label"), Str(TEXT("Select sentinel")));
    Block(TEXT("Second selection copied from first"), Use, TEXT("selected_catalog_target_effect"), Mappings[0]);
    Block(TEXT("Different window in the second effect"), Effect->GetObjectField(TEXT("context")), TEXT("timing_window_id"),
        MakeShared<FJsonValueString>(TEXT("view-window-") + FString::ChrN(64, TEXT('d'))));
    Block(TEXT("Second effect names first enemy"), Effect->GetObjectField(TEXT("catalog_selected_target")),
        TEXT("selected_target_unit_instance_id"), Targets[0]);
    Block(TEXT("Decimal modifier in second effect"), Effect->GetObjectField(TEXT("effect"))->GetArrayField(TEXT("parameters"))[2]->AsObject(),
        TEXT("value"), MakeShared<FJsonValueNumberString>(TEXT("-1.0")));
    Block(TEXT("Source no longer placed"), Models->GetObjectField(TEXT("m5")), TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Second target friendly"), Models->GetObjectField(TEXT("m2")), TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Stale first unit display"), View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("Alpha")),
        TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("No remaining wounds"), View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m2")),
        TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(0));
    if (!TestTrue(TEXT("Restoring the copies restores the ability"), Matches())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears the entire pair"), !State.FightStart && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::Unavailable);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    FLiveCoreState Other;
    TestTrue(TEXT("A waits without B's choices"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session,
        Other, Error, TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile::Core494) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.FightStart && Other.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTerrorPairShock494Test,
    "Warhammer.LiveCore.Unit.Fight.TerrorPairShock494", LiveSessionTestFlags)
bool FLiveCoreTerrorPairShock494Test::RunTest(const FString& Parameters)
{
    using Profile = LiveCoreProtocol::ECoreProfile;
    const auto Wire = [](const TSharedPtr<FJsonObject>& Decision)
    {
        const auto Request = MakeShared<FJsonObject>();
        for (const TCHAR* Key : {TEXT("actor_id"), TEXT("decision_type"), TEXT("request_id"), TEXT("options"), TEXT("payload")})
        { Request->SetField(Key, Decision->TryGetField(Key)); }
        return Request;
    };
    for (bool bSecond : {false, true})
    {
        FFightShockTrace Trace;
        TSharedPtr<FJsonObject> Root, Next;
        if (!TestTrue(TEXT("Synthetic round-one interval"), Trace.Load(*this, !bSecond) &&
            LiveCoreTerrorPairTest::Build(*this, Root) && LiveCoreTerrorPairTest::Decision(*this, false, Next))) { return false; }
        auto& History = Trace.History;
        const auto& Range = History.Range;
        const auto View = Root->GetObjectField(TEXT("projection"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        Root->SetField(TEXT("session_revision"), MakeShared<FJsonValueNumberString>(LexToString(Range.FromRevision)));
        Root->SetStringField(TEXT("event_cursor"), Range.FromCursor);
        FLiveCoreState State;
        FString Error;
        if (bSecond)
        {
            // Use the reverse mapping order. The matching
            // wire request must still retain the same timing window.
            const auto PairPayload = Pending->GetObjectField(TEXT("payload"));
            for (const TCHAR* Key : {TEXT("available_target_unit_instance_ids"), TEXT("available_catalog_selected_target_options")})
            {
                const auto OriginalRows = PairPayload->GetArrayField(Key);
                PairPayload->SetArrayField(Key, {OriginalRows[1], OriginalRows[0]});
            }
        }
        if (!TestTrue(TEXT("Bind the retained selection to the full pair"), LiveCoreProtocol::ReadProjection(
            Serialize(Root.ToSharedRef()), Range.Session, State, Error, Range.Viewer, Range.Game, nullptr, nullptr, Profile::Core494) &&
            State.FightStart && !State.FightStart->SecondSelectId.IsEmpty())) { return false; }
        const auto& Offer = *State.FightStart;
        History.Choice = {Offer.RequestDigest, bSecond ? Offer.SecondSelectId : Offer.SelectId, INDEX_NONE, false, true};
        const FString OtherId = bSecond ? Offer.SelectId : Offer.SecondSelectId;
        const FString Decline = Offer.DeclineId;
        History.NextDigest.Reset();
        View->SetObjectField(TEXT("pending_decision"), Next);
        View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))
            ->SetField(TEXT("request_id"), Next->TryGetField(TEXT("request_id")));
        View->SetStringField(TEXT("projection_state_hash"), Range.ProjectionHash);
        Root->SetStringField(TEXT("projection_state_hash"), Range.ProjectionHash);
        Root->SetStringField(TEXT("event_cursor"), Range.ToCursor);
        Root->SetField(TEXT("session_revision"), MakeShared<FJsonValueNumberString>(LexToString(Range.ToRevision)));
        Root->SetStringField(TEXT("game_id"), TEXT("stale"));
        TestTrue(TEXT("Mismatched envelope cannot authorize a history read"),
            !LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Range.Session, State, Error,
                Range.Viewer, Range.Game, &History, nullptr, Profile::Core494) || History.NextDigest.IsEmpty());
        Root->SetStringField(TEXT("game_id"), Range.Game);
        if (!TestTrue(TEXT("B waits for A's own single choice"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()),
            Range.Session, State, Error, Range.Viewer, Range.Game, &History, nullptr, Profile::Core494) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty() && !State.FightStart &&
            !History.NextDigest.IsEmpty())) { return false; }

        // Retarget the recorded dice, result and repeated effect payloads together. Replace the
        // wire requests separately so A always acts with Alpha, even when sentinel was tested.
        if (bSecond) { Trace.Delta.ReplaceInline(TEXT("Alpha"), TEXT("sentinel"), ESearchCase::CaseSensitive); }
        Trace.Delta.ReplaceInline(TEXT("Offer-T"), *History.Choice.OptionId, ESearchCase::CaseSensitive);
        Trace.Delta.ReplaceInline(TEXT("Fight-R"), *Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive);
        Trace.Delta.ReplaceInline(TEXT("Fight-Next"), *Next->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive);
        TSharedPtr<FJsonObject> Delta;
        E01::FReadError ParseError;
        if (!TestTrue(TEXT("Preserve the integer tokens in the interval"), E01::ParseObject(Trace.Delta, Delta, ParseError) &&
            Delta->GetArrayField(TEXT("events")).Num() == 9)) { return false; }
        const auto Events = Delta->GetArrayField(TEXT("events"));
        const auto Row = [&](int32 Index) { return Events[Index]->AsObject()->GetObjectField(TEXT("payload")); };
        const auto Original = Wire(Pending);
        Row(0)->SetObjectField(TEXT("request"), Original);
        const auto Selected = Row(6);
        const auto Persisted = Selected->GetArrayField(TEXT("persisting_effects"))[0]->AsObject();
        for (const auto& Context : {Row(1), Row(3), Row(4), Row(5), Persisted})
        { Context->SetObjectField(TEXT("selected_target_decision_request"), Original); }
        Events[7]->AsObject()->SetObjectField(TEXT("payload"), Wire(Next));
        Trace.Delta = Serialize(Delta.ToSharedRef());
        const auto Result = Trace.Read(Trace.Delta);
        if (!TestTrue(TEXT("The test follows B's selected enemy while A's next source stays Alpha"), Result.IsSet() &&
            Result->UnitId.Equals(bSecond ? TEXT("sentinel") : TEXT("Alpha"), ESearchCase::CaseSensitive) &&
            Result->Values[0] == 2 && Result->Values[1] == (bSecond ? 4 : 5) && Result->Modifier == -1 &&
            Result->Total == (bSecond ? 5 : 6) && Result->Leadership == 6 && Result->bPassed == !bSecond)) { return false; }
        auto Wrong = History.Choice;
        for (const auto& Id : {OtherId, Decline})
        {
            Wrong.OptionId = Id;
            TestFalse(TEXT("Another selection or a decline cannot claim this result"), LiveCoreAttackOutcome::ReadShock(
                Trace.Delta, Range, Wrong, History.NextDigest).IsSet());
        }
        Selected->SetStringField(TEXT("target_unit_instance_id"), bSecond ? TEXT("Alpha") : TEXT("sentinel"));
        TestFalse(TEXT("Conflicting final target suppresses the result"), Trace.Read(Serialize(Delta.ToSharedRef())).IsSet());
        if (bSecond)
        {
            Selected->SetStringField(TEXT("target_unit_instance_id"), TEXT("sentinel"));
            const FString Changed = Serialize(Next.ToSharedRef()).Replace(TEXT("Alpha"), TEXT("unrelated"), ESearchCase::CaseSensitive);
            TSharedPtr<FJsonObject> Alternate;
            if (!TestTrue(TEXT("Consistent alternate source"), E01::ParseObject(Changed, Alternate, ParseError))) { return false; }
            Events[7]->AsObject()->SetObjectField(TEXT("payload"), Wire(Alternate));
            TestFalse(TEXT("An unrelated unit cannot supply the reciprocal offer"), LiveCoreAttackOutcome::ReadShock(
                Serialize(Delta.ToSharedRef()), Range, History.Choice, LiveCoreAttackOutcome::DecisionDigest(Alternate)).IsSet());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightShockResultTest, "Warhammer.LiveCore.Unit.Fight.ShockResult", LiveSessionTestFlags)
bool FLiveCoreFightShockResultTest::RunTest(const FString& Parameters)
{
    for (bool bPass : {true, false})
    {
        FFightShockTrace Trace;
        if (!TestTrue(TEXT("Synthetic ability use through A's pending choice"), Trace.Load(*this, bPass))) { return false; }
        auto& State = Trace.State;
        State.ShockOutcome = Trace.Read(Trace.Delta);
        if (!TestTrue(TEXT("B sees the recorded test while waiting"), State.ShockOutcome.IsSet() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.FightStart.IsSet() &&
            State.Options.IsEmpty())) { return false; }
        const auto& Result = State.ShockOutcome.GetValue();
        TestEqualSensitive(TEXT("Enemy tested"), Result.UnitId, FString(TEXT("Alpha")));
        TestTrue(TEXT("Ordered dice and applied modifier"), Result.Values[0] == 2 && Result.Values[1] == (bPass ? 5 : 4) &&
            Result.Modifier == -1);
        TestTrue(TEXT("At Leadership or one below"), Result.Leadership == 6 && Result.Total == (bPass ? 6 : 5) &&
            Result.bPassed == bPass);
        const auto& Range = Trace.History.Range;
        FString Error;
        TestTrue(TEXT("A fresh delivery at the same revision drops the result"), LiveCoreProtocol::ReadProjection(
            Trace.Projection, Range.Session, State, Error, Range.Viewer, Range.Game,
            nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493) && !State.ShockOutcome.IsSet());
        State.ShockOutcome = Trace.Read(Trace.Delta);
        LiveCoreProtocol::InvalidateProjectionPresentation(State);
        TestFalse(TEXT("Refresh hides the outcome immediately"), State.ShockOutcome.IsSet());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightShockScopeTest, "Warhammer.LiveCore.Unit.Fight.ShockScope", LiveSessionTestFlags)
bool FLiveCoreFightShockScopeTest::RunTest(const FString& Parameters)
{
    FFightShockTrace Trace;
    if (!TestTrue(TEXT("Matching B history"), Trace.Load(*this) && Trace.Read(Trace.Delta).IsSet())) { return false; }
    auto& History = Trace.History;
    auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const int32 At = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        TestFalse(Label, Trace.Read(Trace.Delta.Left(At) + To + Trace.Delta.Mid(At + FCString::Strlen(From))).IsSet());
    };
    Reject(TEXT("Stale cursor"), *History.Range.FromCursor, *History.Range.ToCursor);
    Reject(TEXT("Partial history"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    Reject(TEXT("Duplicate event"), TEXT(R"("E6")"), TEXT(R"("E5")"));
    Reject(TEXT("Wrong roll event"), TEXT("dice_rolled"), TEXT("dice_reroll_resolved"));
    Reject(TEXT("Changed original request"), TEXT("Select Alpha"), TEXT("Select Bravo"));
    Reject(TEXT("Recorded decline"), TEXT(R"("selected_option_id":"Offer-T")"), TEXT(R"("selected_option_id":"Offer-P")"));
    Reject(TEXT("Test request mismatch"), TEXT("Shock-Request"), TEXT("Shock-Old"));
    Reject(TEXT("Modifier identity mismatch"), TEXT("Mod-1"), TEXT("Mod-2"));
    Reject(TEXT("Conflicting resolution copies"), TEXT("Shock-Result"), TEXT("Shock-Other"));
    Reject(TEXT("Stale next decision"), TEXT("Fight-Next"), TEXT("Fight-Old"));
    Reject(TEXT("Missing reciprocal window"), TEXT("fight_phase_start_faction_rule_requested"), TEXT("decision_requested"));
    Reject(TEXT("Window actor mismatch"), TEXT(R"("request_id":"Fight-Next","actor_id":"player-a")"),
        TEXT(R"("request_id":"Fight-Next","actor_id":"player-b")"));
    auto Wrong = History.Choice;
    Wrong.OptionId = TEXT("offer-T");
    TestFalse(TEXT("Retained option case matters"), LiveCoreAttackOutcome::ReadShock(
        Trace.Delta, History.Range, Wrong, History.NextDigest).IsSet());
    Wrong = History.Choice;
    Wrong.bFightUse = false;
    TestFalse(TEXT("Unrelated command"), LiveCoreAttackOutcome::ReadShock(
        Trace.Delta, History.Range, Wrong, History.NextDigest).IsSet());
    TestFalse(TEXT("Stale next projection"), LiveCoreAttackOutcome::ReadShock(
        Trace.Delta, History.Range, History.Choice, History.Choice.RequestDigest).IsSet());
    auto Other = History.Range;
    Other.Viewer = TEXT("player-a");
    TestFalse(TEXT("A may not reuse B's interval"), LiveCoreAttackOutcome::ReadShock(
        Trace.Delta, Other, History.Choice, History.NextDigest).IsSet());

    TSharedPtr<FJsonObject> Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Synthetic next projection"), E01::ParseObject(Trace.Projection, Envelope, ParseError))) { return false; }
    Envelope->GetObjectField(TEXT("projection"))->SetStringField(TEXT("current_battle_phase"), TEXT("charge"));
    FString Error;
    const auto& Range = History.Range;
    TestTrue(TEXT("Other phase loads without a Fight history lookup"), LiveCoreProtocol::ReadProjection(
        Serialize(Envelope.ToSharedRef()), Range.Session, Trace.State, Error, Range.Viewer, Range.Game, &History,
            nullptr, LiveCoreProtocol::ECoreProfile::Core493) &&
        History.NextDigest.IsEmpty() && Trace.State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightShockInvalidTest, "Warhammer.LiveCore.Unit.Fight.ShockInvalid", LiveSessionTestFlags)
bool FLiveCoreFightShockInvalidTest::RunTest(const FString& Parameters)
{
    FFightShockTrace Trace;
    if (!TestTrue(TEXT("Complete synthetic pass"), Trace.Load(*this) && Trace.Read(Trace.Delta).IsSet())) { return false; }
    // Alter every echo together. Comparing the three resolution copies alone cannot detect these contradictions.
    auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        FString Changed = Trace.Delta;
        if (!TestTrue(Label, Changed.ReplaceInline(From, To, ESearchCase::CaseSensitive) >= 3)) { return; }
        TestFalse(Label, Trace.Read(Changed).IsSet());
    };
    Reject(TEXT("Wrong test owner"), TEXT(R"("target_player_id":"player-a")"), TEXT(R"("target_player_id":"player-b")"));
    Reject(TEXT("Dice attributed to source"), TEXT(R"("actor_id":"Alpha")"), TEXT(R"("actor_id":"carrier")"));
    Reject(TEXT("Invalid die with same sum"), TEXT("[2,5]"), TEXT("[0,7]"));
    Reject(TEXT("Fractional face syntax"), TEXT("[2,5]"), TEXT("[2.0,5]"));
    Reject(TEXT("Reordered components"), TEXT(R"("component_values":[2,5])"), TEXT(R"("component_values":[5,2])"));
    Reject(TEXT("Re-roll present"), TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Reject(TEXT("Changed modifier"), TEXT(R"("operand":-1)"), TEXT(R"("operand":1)"));
    Reject(TEXT("Different modifier applied"), TEXT(R"("applied_modifier_ids":["Mod-1"])"), TEXT(R"("applied_modifier_ids":["Mod-2"])"));
    Reject(TEXT("Inconsistent final value"), TEXT(R"("final_value":6)"), TEXT(R"("final_value":7)"));
    Reject(TEXT("Raw total reported as adjusted"), TEXT(R"("total":6)"), TEXT(R"("total":7)"));
    Reject(TEXT("Missing Leadership"), TEXT(R"("leadership_target":6)"), TEXT(R"("other":6)"));
    Reject(TEXT("Unrecorded pass"), TEXT(R"("passed":true)"), TEXT(R"("passed":null)"));
    Reject(TEXT("Automatic pass"), TEXT(R"("auto_passed":false)"), TEXT(R"("auto_passed":true)"));
    Reject(TEXT("Status contradicts pass"), TEXT("not_required"), TEXT("recorded_battle_shocked"));
    FString Failed = Trace.Delta.Replace(TEXT(R"("passed":true)"), TEXT(R"("passed":false)"), ESearchCase::CaseSensitive);
    Failed.ReplaceInline(TEXT("not_required"), TEXT("recorded_battle_shocked"), ESearchCase::CaseSensitive);
    TestFalse(TEXT("Consistent failed status contradicts the recorded total at Leadership"), Trace.Read(Failed).IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightStartOfferTest, "Warhammer.LiveCore.Unit.Fight.StartOffer", LiveSessionTestFlags)
bool FLiveCoreFightStartOfferTest::RunTest(const FString& Parameters)
{
    for (bool bActorB : {true, false})
    {
        FFightStartControl C;
        if (!C.Build(*this, bActorB) || !TestTrue(TEXT("Both options for the current actor"), C.Finite() && C.State.FightStart.IsSet()))
        { return false; }
        const auto& Offer = C.State.FightStart.GetValue();
        TestEqualSensitive(TEXT("Ability"), Offer.Ability, FString(TEXT("Terror of Khorne")));
        TestEqualSensitive(TEXT("Actor's source"), Offer.UnitId, FString(bActorB ? TEXT("carrier") : TEXT("Alpha")));
        TestEqualSensitive(TEXT("Enemy"), Offer.TargetId, FString(bActorB ? TEXT("Alpha") : TEXT("carrier")));
        TestEqual(TEXT("Issued Battle-shock modifier"), Offer.Modifier, -1);
        TestEqualSensitive(TEXT("Issued decline"), C.State.Options[0].Label, FString(TEXT("Do not use this ability")));
        TestEqualSensitive(TEXT("Issued target"), C.State.Options[1].Label, FString(TEXT("Select ")) + Offer.TargetId);
        const auto Options = C.Pending->GetArrayField(TEXT("options"));
        const auto Constraints = C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
        C.Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
        Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
        TestTrue(TEXT("Target first preserves issued order"), C.Read() && C.State.FightStart.IsSet() && C.State.Options.Num() == 2 &&
            C.State.Options[0].Id.Equals(TEXT("Offer-T"), ESearchCase::CaseSensitive) &&
            C.State.Options[1].Id.Equals(TEXT("Offer-P"), ESearchCase::CaseSensitive));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightStartFallbackTest, "Warhammer.LiveCore.Unit.Fight.StartFallback", LiveSessionTestFlags)
bool FLiveCoreFightStartFallbackTest::RunTest(const FString& Parameters)
{
    FFightStartControl C;
    if (!C.Build(*this) || !TestTrue(TEXT("Recognized before mutations"), C.Finite() && C.State.FightStart.IsSet())) { return false; }
    const auto Payload = C.Pending->GetObjectField(TEXT("payload"));
    const auto Options = C.Pending->GetArrayField(TEXT("options"));
    const auto Pass = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Binding = Use->GetObjectField(TEXT("selected_catalog_target_effect"));
    const auto Record = Use->GetArrayField(TEXT("generic_rule_effect_records"))[0]->AsObject();
    const auto EffectPayload = Record->GetObjectField(TEXT("effect_payload"));
    const auto Effect = EffectPayload->GetObjectField(TEXT("effect"));
    const auto Params = Effect->GetArrayField(TEXT("parameters"));
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, C.Finite() && !C.State.FightStart.IsSet());
        if (Saved) { Object->SetField(Key, Saved); }
        else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Outside Fight"), C.View, TEXT("current_battle_phase"), Str(TEXT("charge")));
    Block(TEXT("Different active player"), C.View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Different game"), Payload, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Other actor"), Payload, TEXT("player_id"), Str(TEXT("player-a")));
    Block(TEXT("Stale round"), Payload, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Different hook"), Payload, TEXT("hook_id"), Str(TEXT("other")));
    Block(TEXT("Different submission"), Payload, TEXT("submission_kind"), Str(TEXT("other")));
    Block(TEXT("Unknown catalog"), Payload, TEXT("catalog_record_id"), Str(TEXT("other")));
    Block(TEXT("Other ability"), Use, TEXT("ability_id"), Str(TEXT("other")));
    Block(TEXT("Stale decline"), Pass, TEXT("rule_ir_hash"), Str(TEXT("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb")));
    Block(TEXT("Model-specific ability"), Payload, TEXT("source_model_instance_id"), Str(TEXT("m5")));
    Block(TEXT("Not optional"), Payload, TEXT("optional"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Decline claims use"), Pass, TEXT("use_ability"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Binding ID case"), Binding, TEXT("option_id"), Str(TEXT("offer-T")));
    Block(TEXT("Binding target case"), Binding, TEXT("target_unit_instance_id"), Str(TEXT("alpha")));
    const auto SavedTargets = Payload->TryGetField(TEXT("available_target_unit_instance_ids"));
    Payload->SetArrayField(TEXT("available_target_unit_instance_ids"), {Str(TEXT("Alpha")), Str(TEXT("Bravo"))});
    TestTrue(TEXT("Historical 49.3 targets stay generic"), C.Finite(LiveCoreProtocol::ECoreProfile::Core493) && !C.State.FightStart.IsSet());
    TestTrue(TEXT("Default blocks an incomplete Fight pair"), C.Read() && C.State.Options.IsEmpty() &&
        !C.State.FightStart.IsSet() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedFightTargets);
    Payload->SetField(TEXT("available_target_unit_instance_ids"), SavedTargets);
    Block(TEXT("Wrong selection clause"), Record, TEXT("selection_clause_id"), Str(TEXT("other")));
    Block(TEXT("Wrong effect clause"), Record, TEXT("effect_clause_id"), Str(TEXT("other")));
    Block(TEXT("Wrong effect owner"), Record, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Other immediate effect"), Record, TEXT("immediate_effect_kind"), Str(TEXT("other")));
    Block(TEXT("Wrong effect kind"), Effect, TEXT("kind"), Str(TEXT("other")));
    const auto Metadata = EffectPayload->GetObjectField(TEXT("catalog_selected_target"));
    const auto Context = EffectPayload->GetObjectField(TEXT("context"));
    Block(TEXT("Conditional on prior damage"), Record, TEXT("immediate_effect_condition"), Str(TEXT("prior_effect_inflicted_mortal_wounds")));
    Block(TEXT("Effect with a duration"), EffectPayload, TEXT("duration"), Str(TEXT("next_phase")));
    Block(TEXT("Conditional status"), EffectPayload, TEXT("conditions"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("conditional"))}));
    Block(TEXT("Wrong effect trigger"), Metadata, TEXT("hook_id"), Str(TEXT("other")));
    Block(TEXT("Attack-dependent choice"), Metadata, TEXT("attack_sequence_completed_event_id"), Str(TEXT("event-X")));
    Block(TEXT("Missing window identity"), Context, TEXT("timing_window_id"), Str(TEXT("")));
    Block(TEXT("Wrong effect turn"), Context, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Decimal token"), Params[2]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumberString>(TEXT("-1.0")));
    Block(TEXT("Exponent token"), Params[2]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumberString>(TEXT("-1e0")));
    Block(TEXT("Optional test"), Params[1]->AsObject(), TEXT("value"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Fractional modifier"), Params[2]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumber>(-1.25));
    Block(TEXT("Other modifier"), Params[2]->AsObject(), TEXT("value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Other selected target"), Params[4]->AsObject(), TEXT("value"), Str(TEXT("carrier")));
    Block(TEXT("Other status"), Params[5]->AsObject(), TEXT("value"), Str(TEXT("other")));
    Block(TEXT("Source removed"), C.Models->GetObjectField(TEXT("m5")), TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Friendly target"), C.Models->GetObjectField(TEXT("m1")), TEXT("owner_player_id"), Str(TEXT("player-b")));
    TestTrue(TEXT("Unchanged offer restores details"), C.Finite() && C.State.FightStart.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightStartScopeTest, "Warhammer.LiveCore.Unit.Fight.StartScope", LiveSessionTestFlags)
bool FLiveCoreFightStartScopeTest::RunTest(const FString& Parameters)
{
    FFightStartControl C;
    if (!C.Build(*this) || !TestTrue(TEXT("Actor sees the offer"), C.Finite() && C.State.FightStart.IsSet())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
    TestTrue(TEXT("Dispatch clears details and controls"), !C.State.FightStart.IsSet() && C.State.Options.IsEmpty() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
    TestTrue(TEXT("Fresh actor projection restores offer"), C.Finite() && C.State.FightStart.IsSet());
    C.View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Fresh projection without an offer drops details"), C.Read() && !C.State.FightStart.IsSet() &&
        C.State.Options.IsEmpty() && C.State.DecisionPresentation == ELiveCoreDecisionPresentation::NoPending);
    C.View->SetObjectField(TEXT("pending_decision"), C.Pending);
    C.View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    FLiveCoreState Other;
    FString Error;
    TestTrue(TEXT("A waits without B's offer or controls"), LiveCoreProtocol::ReadProjection(Serialize(C.Root.ToSharedRef()),
        C.Root->GetStringField(TEXT("session_id")), Other, Error, TEXT("player-a"), TEXT("game-1")) &&
        Other.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !Other.FightStart.IsSet() && Other.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeTargetProjectionTest, "Warhammer.LiveCore.Unit.Charge.TargetProjection", LiveSessionTestFlags)
bool FLiveCoreChargeTargetProjectionTest::RunTest(const FString& Parameters)
{
    // Core projects the nested request ID separately from the action ID.
    const FString Decision = ChargeTargetDecisionFixture();
    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("charge"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m2"), TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Enemy = Models->GetObjectField(TEXT("m5"));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Enemy->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 10.25);

    // Share the repeated fields until serialization so mutations affect every copy unless explicitly replaced.
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Roll = Payload->GetObjectField(TEXT("charge_roll"));
    const auto Request = Roll->GetObjectField(TEXT("request"));
    const auto Budget = Payload->GetObjectField(TEXT("movement_budget"));
    const auto Distances = Payload->GetObjectField(TEXT("reachable_target_distances_inches"));
    const auto Original = Roll->GetObjectField(TEXT("roll_state"))->GetObjectField(TEXT("original_result"));
    Original->SetObjectField(TEXT("spec"), Request->GetObjectField(TEXT("spec")));
    Budget->SetObjectField(TEXT("modified_roll"), Roll->GetObjectField(TEXT("modified_roll")));
    Roll->SetObjectField(TEXT("movement_budget"), Budget);
    Roll->SetObjectField(TEXT("reachable_target_distances_inches"), Distances);
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Target = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Decline = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    Target->SetObjectField(TEXT("context"), Payload);
    Decline->SetObjectField(TEXT("context"), Payload);
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    using Presentation = ELiveCoreDecisionPresentation;
    FLiveCoreState State;
    FString Error;
    auto Read = [&](LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    auto Finite = [&](LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        return Read(Profile) && State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.Options[0].Id.Equals(TEXT("charge-targets:0000"), ESearchCase::CaseSensitive) && State.Options[0].bAvailable &&
            State.Options[1].Id.Equals(TEXT("decline_charge_targets"), ESearchCase::CaseSensitive) && State.Options[1].bAvailable;
    };
    if (!TestTrue(TEXT("Only the current target choice has a summary"), Finite() && State.ChargeTarget.IsSet() &&
        !State.ChargeRoll.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Charging unit"), State.ChargeTarget->UnitId, FString(TEXT("Alpha")));
    TestEqualSensitive(TEXT("Reachable enemy"), State.ChargeTarget->TargetId, FString(TEXT("carrier")));
    TestEqualSensitive(TEXT("Issued target option"), State.ChargeTarget->OptionId, State.Options[0].Id);
    TestTrue(TEXT("Core roll, movement limit and target distance"), State.ChargeTarget->Roll == 7 &&
        State.ChargeTarget->Limit == 7.0 && State.ChargeTarget->Distance == 6.25);

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.ChargeTarget.IsSet());
        Source->SetField(Key, Saved);
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other phase"), View, TEXT("current_battle_phase"), Str(TEXT("shooting")));
    Block(TEXT("Wrong request phase"), Payload, TEXT("phase"), Str(TEXT("shooting")));
    Block(TEXT("Stale round"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Other game"), Payload, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Other rule"), Payload, TEXT("source_rule_id"), Str(TEXT("other")));
    Block(TEXT("Missing action identity"), Payload, TEXT("action_id"), Str(TEXT(" ")));
    Block(TEXT("Missing roll request identity"), Request, TEXT("request_id"), Str(TEXT(" ")));
    Block(TEXT("Wrong rolling player"), Request, TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong charging unit case"), Request, TEXT("unit_instance_id"), Str(TEXT("alpha")));
    const auto Dice = Roll->GetObjectField(TEXT("roll_state"));
    const auto Raw = Roll->GetObjectField(TEXT("modified_roll"))->GetObjectField(TEXT("unmodified"));
    const auto WrongSpec = MakeShared<FJsonObject>(*Original->GetObjectField(TEXT("spec")));
    WrongSpec->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    Block(TEXT("Original dice belong to someone else"), Original, TEXT("spec"), MakeShared<FJsonValueObject>(WrongSpec));
    Block(TEXT("Different original roll"), Original, TEXT("roll_id"), Str(TEXT("view-roll-Other")));
    Block(TEXT("Blank original roll"), Original, TEXT("roll_id"), Str(TEXT(" ")));
    Block(TEXT("Unrelated settled roll"), Raw, TEXT("roll_type"), Str(TEXT("advance_roll")));
    Block(TEXT("Current dice total drift"), Dice, TEXT("current_total"), MakeShared<FJsonValueNumber>(8));
    const auto Modifier = MakeShared<FJsonObject>();
    Modifier->SetStringField(TEXT("modifier_id"), TEXT("other-modifier"));
    const auto OtherModifiers = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Modifier)});
    Block(TEXT("Request modifier absent from settled roll"), Request, TEXT("roll_modifiers"), OtherModifiers);
    Block(TEXT("Settled modifier absent from request"), Roll->GetObjectField(TEXT("modified_roll")), TEXT("modifiers"), OtherModifiers);
    Block(TEXT("Unknown modifier list"), Request, TEXT("roll_modifiers"), MakeShared<FJsonValueNull>());
    const auto DifferentModifier = MakeShared<FJsonObject>();
    DifferentModifier->SetStringField(TEXT("modifier_id"), TEXT("stale-modifier"));
    const auto SavedModifiers = Request->TryGetField(TEXT("roll_modifiers"));
    Request->SetField(TEXT("roll_modifiers"), OtherModifiers);
    Block(TEXT("Different modifier at the same index"), Roll->GetObjectField(TEXT("modified_roll")), TEXT("modifiers"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(DifferentModifier)}));
    Request->SetField(TEXT("roll_modifiers"), SavedModifiers);
    Block(TEXT("Missing roll state"), Roll, TEXT("roll_state"), MakeShared<FJsonValueNull>());
    const auto Swapped = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
        MakeShared<FJsonValueNumber>(4), MakeShared<FJsonValueNumber>(3)});
    Block(TEXT("Wrong settled faces"), Raw, TEXT("component_values"), Swapped);
    Block(TEXT("Unexpected face change"), Dice, TEXT("current_values"), Swapped);
    // A whole-roll replacement changes the faces while retaining the first roll ID.
    const auto Replacement = MakeShared<FJsonObject>(*Original);
    const auto NewSpec = MakeShared<FJsonObject>(*Original->GetObjectField(TEXT("spec")));
    NewSpec->SetStringField(TEXT("roll_type"), TEXT("charge_roll.reroll"));
    Replacement->SetObjectField(TEXT("spec"), NewSpec);
    Replacement->SetField(TEXT("values"), Swapped);
    Replacement->SetStringField(TEXT("roll_id"), TEXT("view-roll-B"));
    const auto Entry = MakeShared<FJsonObject>();
    Entry->SetObjectField(TEXT("replacement_result"), Replacement);
    Entry->SetArrayField(TEXT("selected_indices"), {MakeShared<FJsonValueNumber>(0), MakeShared<FJsonValueNumber>(1)});
    Dice->SetArrayField(TEXT("rerolls"), {MakeShared<FJsonValueObject>(Entry)});
    Dice->SetField(TEXT("current_values"), Swapped);
    Raw->SetField(TEXT("component_values"), Swapped);
    TestTrue(TEXT("Full re-roll keeps the summary"), Finite() && State.ChargeTarget.IsSet());
    Block(TEXT("Wrong replacement actor"), NewSpec, TEXT("actor_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong replacement identity"), Replacement, TEXT("roll_id"), Str(TEXT("view-roll-A")));
    Block(TEXT("Partial replacement"), Entry, TEXT("selected_indices"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueNumber>(1)}));
    Dice->SetArrayField(TEXT("rerolls"), TArray<TSharedPtr<FJsonValue>>{});
    Dice->SetField(TEXT("current_values"), Original->TryGetField(TEXT("values")));
    Raw->SetField(TEXT("component_values"), Original->TryGetField(TEXT("values")));
    TestTrue(TEXT("Original faces restored"), Finite() && State.ChargeTarget.IsSet());
    Block(TEXT("Friendly target"), Enemy, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("No pending move"), Roll, TEXT("status"), Str(TEXT("no_move_possible")));
    Block(TEXT("Move unavailable"), Roll, TEXT("move_available"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Roll total mismatch"), Roll, TEXT("value"), MakeShared<FJsonValueNumber>(8));
    const auto OtherBudget = MakeShared<FJsonObject>(*Budget);
    OtherBudget->SetNumberField(TEXT("maximum_distance_inches"), 8);
    Block(TEXT("Budget changed since roll"), Payload, TEXT("movement_budget"), MakeShared<FJsonValueObject>(OtherBudget));
    const auto OtherDistances = MakeShared<FJsonObject>(*Distances);
    OtherDistances->SetNumberField(TEXT("carrier"), 6.5);
    Block(TEXT("Distance changed since roll"), Payload, TEXT("reachable_target_distances_inches"), MakeShared<FJsonValueObject>(OtherDistances));
    Distances->SetNumberField(TEXT("Second"), 5);
    TestTrue(TEXT("Historical 49.3 multiple reachable enemies stay generic"),
        Finite(LiveCoreProtocol::ECoreProfile::Core493) && !State.ChargeTarget.IsSet());
    TestTrue(TEXT("Default blocks an incomplete charge pair"), Read() && State.Options.IsEmpty() &&
        !State.ChargeTarget.IsSet() && State.DecisionPresentation == Presentation::UnsupportedChargeTargets);
    Distances->RemoveField(TEXT("Second"));
    TSharedPtr<FJsonObject> Stale;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Copy the option context"), E01::ParseObject(Serialize(Payload.ToSharedRef()), Stale, ParseError))) { return false; }
    Stale->GetObjectField(TEXT("charge_roll"))->GetObjectField(TEXT("request"))->SetStringField(TEXT("request_id"), TEXT("view-request-Other"));
    Block(TEXT("Target copy references another roll"), Target, TEXT("context"), MakeShared<FJsonValueObject>(Stale));
    const auto StaleAction = MakeShared<FJsonObject>(*Payload);
    StaleAction->SetStringField(TEXT("action_id"), TEXT("charge-roll:Result-B"));
    Block(TEXT("Decline copy references another action"), Decline, TEXT("context"), MakeShared<FJsonValueObject>(StaleAction));
    Block(TEXT("Wrong target case"), Target, TEXT("target_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("Carrier"))}));
    Block(TEXT("Decline requires explicit null"), Decline, TEXT("target_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Pending->SetArrayField(TEXT("options"), {Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0]});
    TestTrue(TEXT("A mandatory target keeps its only issued choice"), Read() && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 1 && State.Options[0].Id.Equals(TEXT("charge-targets:0000"), ESearchCase::CaseSensitive) &&
        State.Options[0].bAvailable && !State.ChargeTarget.IsSet());
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!TestTrue(TEXT("Fresh offer restores the summary"), Finite() && State.ChargeTarget.IsSet())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears details and controls"), !State.ChargeTarget.IsSet() && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::Unavailable);
    FLiveCoreState Other;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("The other viewer has no summary or controls"), LiveCoreProtocol::ReadProjection(
        Serialize(Root.ToSharedRef()), Session, Other, Error, TEXT("player-b"), TEXT("game-1")) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.ChargeTarget.IsSet() && Other.Options.IsEmpty());
    return true;
}

namespace LiveCoreChargePairTest
{
// Synthetic player projection shared with the finite receipt controls. Match
// the game in LoadActivePlayerMetadata and the two-target sets issued by
// Core 49.4 charge_target_continuation. Distances come from the decision.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    TSharedPtr<FJsonObject> Pending;
    if (!LoadUnitSelectionControl(Test, ChargeTargetDecisionFixture(), TEXT("charge"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    BoardUI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    BoardUI->SetField(TEXT("selected_or_acting_entity_ids"), UI->TryGetField(TEXT("selected_entity_ids")));
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m3"), TEXT("m4"), TEXT("m6")}) { Models->RemoveField(Id); }
    const auto Units = MakeShared<FJsonObject>();
    const auto Cards = MakeShared<FJsonObject>();
    View->SetObjectField(TEXT("unit_display_by_id"), Units);
    View->SetObjectField(TEXT("model_display_by_id"), Cards);
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto Place = [&](const TCHAR* Id, const TCHAR* Unit, const TCHAR* Owner, double X, double Y)
    {
        const auto Row = Models->GetObjectField(Id);
        Row->SetStringField(TEXT("owner_player_id"), Owner);
        Row->SetStringField(TEXT("unit_instance_id"), Unit);
        Row->SetStringField(TEXT("rules_unit_instance_id"), Unit);
        const auto Position = Row->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        Position->SetNumberField(TEXT("x_inches"), X);
        Position->SetNumberField(TEXT("y_inches"), Y);
        const auto Group = MakeShared<FJsonObject>();
        const auto Member = MakeShared<FJsonObject>();
        for (const auto& Card : {Group, Member})
        {
            Card->SetStringField(TEXT("unit_instance_id"), Unit);
            Card->SetStringField(TEXT("datasheet_id"), TEXT("core-deep-strike-unit"));
            Card->SetStringField(TEXT("visible_status"), TEXT("visible"));
            const auto Redaction = MakeShared<FJsonObject>();
            Redaction->SetBoolField(TEXT("hidden"), false);
            Redaction->SetField(TEXT("reason"), MakeShared<FJsonValueNull>());
            Card->SetObjectField(TEXT("redaction"), Redaction);
        }
        Group->SetStringField(TEXT("owner_player_id"), Owner);
        Group->SetArrayField(TEXT("model_instance_ids"), {Str(Id)});
        Member->SetStringField(TEXT("model_instance_id"), Id);
        Member->SetNumberField(TEXT("starting_wounds"), 2);
        Member->SetNumberField(TEXT("wounds_remaining"), 2);
        Units->SetObjectField(Unit, Group);
        Cards->SetObjectField(Id, Member);
    };
    Place(TEXT("m1"), TEXT("Alpha"), TEXT("player-a"), 2, 4);
    Place(TEXT("m2"), TEXT("sentinel"), TEXT("player-b"), 2, 10.75);
    Place(TEXT("m5"), TEXT("carrier"), TEXT("player-b"), 10.25, 4);

    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto Roll = Context->GetObjectField(TEXT("charge_roll"));
    const auto Request = Roll->GetObjectField(TEXT("request"));
    for (const auto& Part : {Root, View, Context, Request})
    { Part->SetStringField(TEXT("game_id"), TEXT("phase18e-contract-session")); }
    const auto Original = Roll->GetObjectField(TEXT("roll_state"))->GetObjectField(TEXT("original_result"));
    Original->SetObjectField(TEXT("spec"), Request->GetObjectField(TEXT("spec")));
    const auto Budget = Context->GetObjectField(TEXT("movement_budget"));
    Budget->SetObjectField(TEXT("modified_roll"), Roll->GetObjectField(TEXT("modified_roll")));
    Roll->SetObjectField(TEXT("movement_budget"), Budget);
    const auto Distances = Context->GetObjectField(TEXT("reachable_target_distances_inches"));
    Distances->SetNumberField(TEXT("sentinel"), 4.75);
    Roll->SetObjectField(TEXT("reachable_target_distances_inches"), Distances);

    auto Options = Pending->GetArrayField(TEXT("options"));
    auto AddTarget = [&](int32 Index, const TCHAR* Id, const TCHAR* Label, TArray<TSharedPtr<FJsonValue>> Targets)
    {
        const auto Option = MakeShared<FJsonObject>();
        Option->SetStringField(TEXT("option_id"), Id);
        Option->SetStringField(TEXT("label"), Label);
        const auto Payload = MakeShared<FJsonObject>();
        Payload->SetArrayField(TEXT("target_ids"), MoveTemp(Targets));
        Option->SetObjectField(TEXT("payload"), Payload);
        Options.Insert(MakeShared<FJsonValueObject>(Option), Index);
    };
    AddTarget(1, TEXT("charge-targets:0001"), TEXT("sentinel"), {Str(TEXT("sentinel"))});
    AddTarget(2, TEXT("charge-targets:0002"), TEXT("carrier, sentinel"), {Str(TEXT("carrier")), Str(TEXT("sentinel"))});
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Value : Options)
    {
        Value->AsObject()->GetObjectField(TEXT("payload"))->SetObjectField(TEXT("context"), Context);
        Ids.Add(Value->AsObject()->TryGetField(TEXT("option_id")));
    }
    Pending->SetArrayField(TEXT("options"), Options);
    UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), Ids);
    // Detach every repeated object so a mutation can corrupt one copy alone.
    TSharedPtr<FJsonObject> Detached;
    E01::FReadError Error;
    if (!Test.TestTrue(TEXT("Independent Charge contexts"), E01::ParseObject(Serialize(Pending.ToSharedRef()), Detached, Error)))
    { return false; }
    View->SetObjectField(TEXT("pending_decision"), Detached);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePair494Test,
    "Warhammer.LiveCore.Unit.Charge.TargetPair494", LiveSessionTestFlags)
bool FLiveCoreChargePair494Test::RunTest(const FString& Parameters)
{
    using Presentation = ELiveCoreDecisionPresentation;
    using Profile = LiveCoreProtocol::ECoreProfile;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreChargePairTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = UI->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Session;
    FString Error;
    auto Read = [&](Profile Version = Profile::Core494)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), Game, nullptr, nullptr, Version);
    };
    auto Matches = [&]()
    {
        if (!Read() || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 4 ||
            !State.ChargeTarget || State.ChargeRoll || State.Deployment) { return false; }
        const auto& Offer = *State.ChargeTarget;
        return Offer.UnitId.Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
            Offer.TargetId.Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
            Offer.SecondTargetId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
            Offer.OptionId.Equals(TEXT("charge-targets:0000"), ESearchCase::CaseSensitive) &&
            Offer.SecondOptionId.Equals(TEXT("charge-targets:0001"), ESearchCase::CaseSensitive) &&
            Offer.BothOptionId.Equals(TEXT("charge-targets:0002"), ESearchCase::CaseSensitive) &&
            Offer.GameId.Equals(Game, ESearchCase::CaseSensitive) &&
            Offer.RequestId.Equals(TEXT("view-request-Targets"), ESearchCase::CaseSensitive) &&
            Offer.Viewer.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) && Offer.Revision == State.ProjectionRevision &&
            Offer.Roll == 7 && Offer.Limit == 7.0 && Offer.Distance == 6.25 && Offer.SecondDistance == 4.75;
    };
    auto Button = [&](int32 Row, int32 Issued, const TCHAR* Label)
    {
        return State.Options[Row].bAvailable && State.Options[Row].Id.Equals(Ids[Issued]->AsString(), ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(Row).Equals(Label, ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("Each offered set stays bound to its current target identities and distances"), Matches() &&
        Button(0, 0, TEXT("Target 1 only")) && Button(1, 1, TEXT("Target 2 only")) &&
        Button(2, 2, TEXT("Both targets")) && Button(3, 3, TEXT("Decline Charge Move")))) { return false; }
    Pending->SetArrayField(TEXT("options"), {Options[3], Options[2], Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[3], Ids[2], Ids[1], Ids[0]});
    TestTrue(TEXT("Pair order controls the numbering even when buttons are reversed"), Matches() &&
        Button(0, 3, TEXT("Decline Charge Move")) && Button(1, 2, TEXT("Both targets")) &&
        Button(2, 1, TEXT("Target 2 only")) && Button(3, 0, TEXT("Target 1 only")));
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!TestTrue(TEXT("49.3 keeps the four generic finite options"), Read(Profile::Core493) &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 4 && !State.ChargeTarget))
    { return false; }
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        TestTrue(TEXT("Generic button retains its issued ID and label"),
            Button(Index, Index, *Options[Index]->AsObject()->GetStringField(TEXT("label"))));
    }

    auto Blocked = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::UnsupportedChargeTargets &&
            State.Options.IsEmpty() && !State.ChargeTarget && State.FiniteOptionLabel(0).IsEmpty();
    };
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Blocked());
        Source->SetField(Key, Saved);
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto List = [](TArray<TSharedPtr<FJsonValue>> Items) { return MakeShared<FJsonValueArray>(MoveTemp(Items)); };
    if (!TestTrue(TEXT("Current pair restored before checking stale input"), Matches())) { return false; }
    Block(TEXT("Stale outer game"), Root, TEXT("game_id"), Str(TEXT("other-game")));
    Block(TEXT("Wrong decision type"), Pending, TEXT("decision_type"), Str(TEXT("use_stratagem")));
    const auto BoardUI = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Block(TEXT("Board still names the last request"), BoardUI, TEXT("request_id"), Str(TEXT("view-request-Previous")));
    Block(TEXT("Board highlights the wrong charger"), BoardUI, TEXT("selected_or_acting_entity_ids"), List({Str(TEXT("sentinel"))}));
    Block(TEXT("Missing decline"), Pending, TEXT("options"), List({Options[0], Options[1], Options[2]}));
    Block(TEXT("Descriptor still lists four choices after truncation to both singletons"), Pending, TEXT("options"),
        List({Options[0], Options[1]}));
    Block(TEXT("Descriptor still lists four choices after truncation to just the pair"), Pending, TEXT("options"),
        List({Options[2]}));
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[1]});
    Block(TEXT("Two singletons cannot be a mandatory pair"), Pending, TEXT("options"), List({Options[0], Options[1]}));
    const auto Both = Options[2]->AsObject();
    Both->SetField(TEXT("option_id"), Ids[1]);
    Pending->SetArrayField(TEXT("options"), {Options[0], Options[2]});
    TestTrue(TEXT("Required first target permits the first target and the pair without a decline"), Read() &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.ChargeTarget && State.Options.Num() == 2 &&
        State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.FiniteOptionLabel(1).Equals(TEXT("carrier, sentinel"), ESearchCase::CaseSensitive));
    Both->SetField(TEXT("option_id"), Ids[0]);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0]});
    Pending->SetArrayField(TEXT("options"), {Options[2]});
    TestTrue(TEXT("Requiring both targets preserves the only issued choice"), Read() &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.ChargeTarget && State.Options.Num() == 1 &&
        State.Options[0].bAvailable && State.FiniteOptionLabel(0).Equals(TEXT("carrier, sentinel"), ESearchCase::CaseSensitive));
    Both->SetField(TEXT("option_id"), Ids[2]);
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!TestTrue(TEXT("Repairing both public copies restores all four choices"), Matches())) { return false; }

    // Three reachable enemies with one required also produce four choices.
    // They have no decline and must stay on the original finite list.
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Distances = Payload->GetObjectField(TEXT("reachable_target_distances_inches"));
    const auto Rolled = Payload->GetObjectField(TEXT("charge_roll"))->GetObjectField(TEXT("reachable_target_distances_inches"));
    for (const auto& Map : {Distances, Rolled}) { Map->SetNumberField(TEXT("third"), 5.5); }
    TArray<TSharedPtr<FJsonValue>> Larger, LargerIds;
    auto AddSet = [&](const TCHAR* Id, const TCHAR* Name, TArray<TSharedPtr<FJsonValue>> Members)
    {
        auto Body = MakeShared<FJsonObject>();
        Body->SetObjectField(TEXT("context"), Payload);
        Body->SetArrayField(TEXT("target_ids"), MoveTemp(Members));
        auto Option = MakeShared<FJsonObject>();
        Option->SetObjectField(TEXT("payload"), Body);
        Option->SetStringField(TEXT("label"), Name);
        Option->SetStringField(TEXT("option_id"), Id);
        Larger.Add(MakeShared<FJsonValueObject>(Option));
        LargerIds.Add(Str(Id));
    };
    AddSet(TEXT("charge-targets:0000"), TEXT("carrier"), {Str(TEXT("carrier"))});
    AddSet(TEXT("charge-targets:0001"), TEXT("carrier, sentinel"), {Str(TEXT("carrier")), Str(TEXT("sentinel"))});
    AddSet(TEXT("charge-targets:0002"), TEXT("carrier, third"), {Str(TEXT("carrier")), Str(TEXT("third"))});
    AddSet(TEXT("charge-targets:0003"), TEXT("carrier, sentinel, third"), {Str(TEXT("carrier")), Str(TEXT("sentinel")), Str(TEXT("third"))});
    Pending->SetArrayField(TEXT("options"), Larger);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), LargerIds);
    TestTrue(TEXT("Three reachable enemies with one required keep generic choices"), Read() &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 4 && !State.ChargeTarget &&
        State.Options[3].bAvailable && State.FiniteOptionLabel(3).Equals(TEXT("carrier, sentinel, third"), ESearchCase::CaseSensitive));
    Rolled->RemoveField(TEXT("third"));
    TestTrue(TEXT("A previous pair cannot hide a larger current list"), Read() &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 4 && !State.ChargeTarget);
    Distances->RemoveField(TEXT("third"));
    Distances->RemoveField(TEXT("sentinel"));
    for (const int32 Index : {0, 3})
    { Options[Index]->AsObject()->GetObjectField(TEXT("payload"))->SetObjectField(TEXT("context"), Payload); }
    Pending->SetArrayField(TEXT("options"), {Options[0], Options[3]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[3]});
    TestTrue(TEXT("Earlier two-target roll keeps generic singleton and decline on reissue"), Read() &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.ChargeTarget && State.Options.Num() == 2 &&
        State.Options[0].bAvailable && State.Options[1].bAvailable);
    Distances->SetNumberField(TEXT("sentinel"), 4.75);
    for (const int32 Index : {0, 3})
    {
        TSharedPtr<FJsonObject> Detached;
        E01::FReadError Failure;
        if (!E01::ParseObject(Serialize(Payload.ToSharedRef()), Detached, Failure)) { return false; }
        Options[Index]->AsObject()->GetObjectField(TEXT("payload"))->SetObjectField(TEXT("context"), Detached);
    }
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!TestTrue(TEXT("Ordinary pair restored"), Matches())) { return false; }
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), Str(TEXT("fight")));
    Block(TEXT("Another charger selected"), UI, TEXT("selected_entity_ids"), List({Str(TEXT("alpha"))}));
    Block(TEXT("Multiple choices forbidden"), Constraints, TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Candidate order changed"), Constraints, TEXT("candidate_option_ids"), List({Ids[1], Ids[0], Ids[2], Ids[3]}));
    for (const auto& Value : Options)
    {
        const auto Option = Value->AsObject();
        const auto Context = Option->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("context"));
        Block(*FString::Printf(TEXT("Stale roll copy in %s"), *Option->GetStringField(TEXT("option_id"))),
            Context->GetObjectField(TEXT("charge_roll"))->GetObjectField(TEXT("request")),
            TEXT("request_id"), Str(TEXT("view-request-Stale")));
        Block(TEXT("Misleading option label"), Option, TEXT("label"), Str(TEXT("other")));
    }
    const auto Pair = Options[2]->AsObject()->GetObjectField(TEXT("payload"));
    Block(TEXT("Duplicate pair member"), Pair, TEXT("target_ids"), List({Str(TEXT("carrier")), Str(TEXT("carrier"))}));
    Block(TEXT("Wrong target case"), Pair, TEXT("target_ids"), List({Str(TEXT("carrier")), Str(TEXT("Sentinel"))}));
    Block(TEXT("Pair may not stand for a singleton"), Pair, TEXT("target_ids"), List({Str(TEXT("carrier"))}));
    Options[1]->AsObject()->SetStringField(TEXT("label"), TEXT("carrier"));
    Block(TEXT("Repeated singleton with a matching label"), Options[1]->AsObject()->GetObjectField(TEXT("payload")),
        TEXT("target_ids"), List({Str(TEXT("carrier"))}));
    Options[1]->AsObject()->SetStringField(TEXT("label"), TEXT("sentinel"));
    Block(TEXT("Decline requires explicit null"), Options[3]->AsObject()->GetObjectField(TEXT("payload")),
        TEXT("target_ids"), List({}));
    const auto WrongId = Str(TEXT("charge-targets:0003"));
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[1], WrongId, Ids[3]});
    Block(TEXT("Unknown pair ID even with matching constraints"), Options[2]->AsObject(), TEXT("option_id"), WrongId);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);

    // Keep all option copies coherent to isolate contradictions inside the decision itself.
    TArray<TSharedPtr<FJsonObject>> Contexts{Pending->GetObjectField(TEXT("payload"))};
    for (const auto& Value : Options)
    { Contexts.Add(Value->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("context"))); }
    for (const auto& Context : Contexts) { Context->SetStringField(TEXT("game_id"), TEXT("different-game")); }
    TestTrue(TEXT("All copies bind the wrong game"), Blocked());
    for (const auto& Context : Contexts) { Context->SetStringField(TEXT("game_id"), Game); }
    auto SetDistance = [&](double Distance, bool bRoll)
    {
        for (const auto& Context : Contexts)
        {
            const auto Source = bRoll ? Context->GetObjectField(TEXT("charge_roll")) : Context;
            Source->GetObjectField(TEXT("reachable_target_distances_inches"))->SetNumberField(TEXT("sentinel"), Distance);
        }
    };
    const auto SetRoll = [&](int32 Reported)
    {
        for (const auto& Context : Contexts)
        {
            const auto Original = Context->GetObjectField(TEXT("charge_roll"));
            Original->SetNumberField(TEXT("value"), Reported);
            for (const auto& Part : {Original, Original->GetObjectField(TEXT("movement_budget")),
                Context->GetObjectField(TEXT("movement_budget"))})
            { Part->GetObjectField(TEXT("modified_roll"))->SetNumberField(TEXT("final_value"), Reported); }
        }
    };
    SetRoll(99);
    TestTrue(TEXT("An impossible Charge roll is blocked even when all copies agree"), Blocked());
    SetRoll(8);
    TestTrue(TEXT("An unmodified 7 cannot become 8"), Blocked());
    SetRoll(7);
    using FRows = TArray<TSharedPtr<FJsonValue>>;
    const auto SetModifiers = [&](const FRows& Rows, const FRows& Applied, const FRows& Adjustments, double Limit)
    {
        for (const auto& Context : Contexts)
        {
            const auto Original = Context->GetObjectField(TEXT("charge_roll"));
            Original->GetObjectField(TEXT("request"))->SetArrayField(TEXT("roll_modifiers"), Rows);
            for (const auto& Part : {Original, Original->GetObjectField(TEXT("movement_budget")),
                Context->GetObjectField(TEXT("movement_budget"))})
            {
                const auto Modified = Part->GetObjectField(TEXT("modified_roll"));
                Modified->SetArrayField(TEXT("modifiers"), Rows);
                Modified->SetArrayField(TEXT("applied_modifier_ids"), Applied);
                if (Part != Original)
                {
                    Part->SetArrayField(TEXT("distance_modifiers"), Adjustments);
                    Part->SetNumberField(TEXT("maximum_distance_inches"), Limit);
                }
            }
        }
    };
    SetModifiers({}, {}, {MakeShared<FJsonValueNull>()}, 99);
    TestTrue(TEXT("A null adjustment cannot justify a 99-inch limit"), Blocked());
    const auto Delta = MakeShared<FJsonObject>();
    Delta->SetStringField(TEXT("modifier_id"), TEXT("step"));
    Delta->SetStringField(TEXT("source_id"), TEXT("ability"));
    Delta->SetNumberField(TEXT("delta_inches"), 0.5);
    const auto Adjustment = MakeShared<FJsonValueObject>(Delta);
    SetModifiers({}, {}, {Adjustment}, 7.5);
    TestTrue(TEXT("Core may publish a fractional distance adjustment"), Read() && State.ChargeTarget &&
        State.ChargeTarget->Limit == 7.5 && State.ChargeTarget->Roll == 7);
    Block(TEXT("Distance adjustment requires a source"), Delta, TEXT("source_id"), Str(TEXT(" ")));
    Block(TEXT("Distance delta must be numeric"), Delta, TEXT("delta_inches"), Str(TEXT("0.5")));
    SetModifiers({}, {}, {Adjustment, Adjustment}, 8);
    TestTrue(TEXT("Distance modifier IDs must be unique"), Blocked());
    auto MakeRollModifier = [](const TCHAR* Id, const TCHAR* Operation)
    {
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("modifier_id"), Id);
        Row->SetField(TEXT("source_id"), MakeShared<FJsonValueNull>());
        Row->SetStringField(TEXT("operation"), Operation);
        Row->SetNumberField(TEXT("operand"), 1);
        Row->SetNumberField(TEXT("priority"), -1);
        return MakeShared<FJsonValueObject>(Row);
    };
    const auto Minus = MakeRollModifier(TEXT("A"), TEXT("subtract"));
    const auto Plus = MakeRollModifier(TEXT("B"), TEXT("add"));
    SetModifiers({Minus, Plus}, {Str(TEXT("B")), Str(TEXT("A"))}, {}, 7);
    TestTrue(TEXT("Core can apply modifiers in operation order"), Matches());
    Block(TEXT("Unknown operation"), Minus->AsObject(), TEXT("operation"), Str(TEXT("unknown")));
    Block(TEXT("Fractional priority"), Plus->AsObject(), TEXT("priority"), MakeShared<FJsonValueNumber>(0.5));
    SetModifiers({Minus, Plus}, {Str(TEXT("B")), Str(TEXT("a"))}, {}, 7);
    TestTrue(TEXT("Equal count cannot mask a different applied ID"), Blocked());
    SetModifiers({Minus, Minus}, {Str(TEXT("A")), Str(TEXT("B"))}, {}, 7);
    TestTrue(TEXT("An issued ID cannot be applied twice"), Blocked());
    SetModifiers({}, {}, {}, 7);
    if (!TestTrue(TEXT("Unmodified pair restored"), Matches())) { return false; }
    SetDistance(5.0, true);
    TestTrue(TEXT("Second distance differs from roll"), Blocked());
    SetDistance(-1, true);
    SetDistance(-1, false);
    TestTrue(TEXT("Negative distance in every copy"), Blocked());
    SetDistance(4.75, true);
    SetDistance(4.75, false);
    if (!TestTrue(TEXT("Matching distances restore controls"), Matches())) { return false; }
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Second = Models->GetObjectField(TEXT("m2"));
    const auto Display = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    for (const TCHAR* Unit : {TEXT("Alpha"), TEXT("carrier"), TEXT("sentinel")})
    {
        const auto Card = Display->GetObjectField(Unit);
        const auto Members = Card->GetArrayField(TEXT("model_instance_ids"));
        const auto OriginalMember = Members[0]->AsString();
        TSharedPtr<FJsonObject> Casualty, Detail;
        E01::FReadError Failure;
        if (!E01::ParseObject(Serialize(Models->GetObjectField(OriginalMember).ToSharedRef()), Casualty, Failure) ||
            !E01::ParseObject(Serialize(Cards->GetObjectField(OriginalMember).ToSharedRef()), Detail, Failure)) { return false; }
        Casualty->SetStringField(TEXT("model_instance_id"), TEXT("lost"));
        Casualty->SetStringField(TEXT("state"), TEXT("destroyed"));
        Detail->SetStringField(TEXT("model_instance_id"), TEXT("lost"));
        Detail->SetNumberField(TEXT("wounds_remaining"), 0);
        Card->SetArrayField(TEXT("model_instance_ids"), {Members[0], Str(TEXT("lost"))});
        Models->SetObjectField(TEXT("lost"), Casualty);
        Cards->SetObjectField(TEXT("lost"), Detail);
        TestTrue(TEXT("A visible casualty does not hide a surviving squad"), Matches());
        Block(TEXT("Casualty cannot change unit"), Casualty, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
        Block(TEXT("Destroyed unit without a survivor"), Models->GetObjectField(OriginalMember),
            TEXT("state"), Str(TEXT("destroyed")));
        Card->SetArrayField(TEXT("model_instance_ids"), Members);
        Models->RemoveField(TEXT("lost"));
        Cards->RemoveField(TEXT("lost"));
    }
    Block(TEXT("Friendly second target"), Second, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Conflicting rules unit"), Second, TEXT("rules_unit_instance_id"), Str(TEXT("carrier")));
    Block(TEXT("Unplaced second target"), Second, TEXT("state"), Str(TEXT("removed")));
    Block(TEXT("Ambiguous public membership"), View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("carrier")),
        TEXT("model_instance_ids"), List({Str(TEXT("m5")), Str(TEXT("m2"))}));
    Block(TEXT("Hidden charger"), View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m1")),
        TEXT("visible_status"), Str(TEXT("hidden")));

    if (!TestTrue(TEXT("Fresh current pair"), Matches())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation retires pair and all labels"), !State.ChargeTarget && State.Options.IsEmpty() &&
        State.FiniteOptionLabel(0).IsEmpty() && State.DecisionPresentation == Presentation::Unavailable);
    if (!TestTrue(TEXT("Fresh projection restores pair"), Matches())) { return false; }
    View->SetField(TEXT("pending_decision"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A new view cannot retain stale targets"), Read() && State.DecisionPresentation == Presentation::NoPending &&
        State.Options.IsEmpty() && !State.ChargeTarget);
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Other;
    TestTrue(TEXT("B has no Charge summary or buttons"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()),
        Session, Other, Error, TEXT("player-b"), Game, nullptr, nullptr, Profile::Core494) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.ChargeTarget && Other.Options.IsEmpty());
    return true;
}

namespace LiveCoreChargePairTest
{
bool BuildMove(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    using FIds = TArray<TSharedPtr<FJsonValue>>;
    TSharedPtr<FJsonObject> Pending, Roster;
    FString Text;
    E01::FReadError ParseError;
    if (!LiveCoreChargePairTest::Build(Test, Root) ||
        !LoadSelected(Test, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text) ||
        !Test.TestTrue(TEXT("Synthetic path request and public roster"), E01::ParseObject(Text, Roster, ParseError) &&
            E01::ParseObject(ChargeMoveDecisionFixture(), Pending, ParseError))) { return false; }

    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Targets = View->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Selection = Context->GetObjectField(TEXT("target_selection"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const TCHAR* Reachable = TEXT("reachable_target_unit_instance_ids");
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto First = Str(TEXT("carrier")), Second = Str(TEXT("sentinel"));
    const FIds Pair{First, Second};
    PopulateChargeRoll(Proposal, Targets->GetObjectField(TEXT("payload")));
    Proposal->SetStringField(TEXT("game_id"), Game);
    Context->SetArrayField(Reachable, Pair);
    Selection->SetField(TEXT("request_id"), Targets->TryGetField(TEXT("request_id")));
    View->SetField(TEXT("public_army_rosters"), Roster->TryGetField(TEXT("public_army_rosters")));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    BoardUI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Selection->SetArrayField(TEXT("target_ids"), Pair);
    View->SetArrayField(TEXT("nested_interaction_requests"), {});
    auto Charger = Models->GetObjectField(TEXT("m1"));
    const auto Shape = Charger->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    Shape->SetStringField(TEXT("kind"), TEXT("rectangle"));
    Shape->SetField(TEXT("radius_inches"), MakeShared<FJsonValueNull>());
    Shape->SetNumberField(TEXT("length_inches"), 2);
    Shape->SetNumberField(TEXT("width_inches"), 2);
    Charger->GetObjectField(TEXT("pose"))->SetNumberField(TEXT("facing_degrees"), 0);
    // The distances are the values Core issued. No client path solver is involved.
    const auto Place = [&](const TCHAR* Id, double X, double Y)
    {
        const auto Point = Models->GetObjectField(Id)->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        Point->SetNumberField(TEXT("x_inches"), X);
        Point->SetNumberField(TEXT("y_inches"), Y);
    };
    Place(TEXT("m1"), 2, 3);
    Place(TEXT("m5"), 10.25, 3);
    Place(TEXT("m2"), 8.52, 5.61);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePairDecline494Test,
    "Warhammer.LiveCore.Unit.Charge.PairDecline494", LiveSessionTestFlags)
bool FLiveCoreChargePairDecline494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    using FIds = TArray<TSharedPtr<FJsonValue>>;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreChargePairTest::BuildMove(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Selection = Context->GetObjectField(TEXT("target_selection"));
    const auto Pair = Context->GetArrayField(TEXT("reachable_target_unit_instance_ids"));
    if (!TestEqual(TEXT("Two reachable enemies"), Pair.Num(), 2)) { return false; }
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const FString Request = Pending->GetStringField(TEXT("request_id"));
    const FString Id = TEXT("pair-decline-494");
    const TArray<FDeploymentRow> Partial = {{TEXT("m1"), TEXT("unfinished"), TEXT(""), TEXT("0")}};
    const TArray<FDeploymentRow> Path = {{TEXT("m1"), TEXT("8.25"), TEXT("5"), TEXT("0")}};
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Session;
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), Game, nullptr, nullptr, Profile);
    };
    FDeploymentDraft Draft;
    const auto Check = [&](const FIds& Selected)
    {
        Selection->SetArrayField(TEXT("target_ids"), Selected);
        Draft = FDeploymentDraft();
        if (!Read(ECoreProfile::Core493) || State.Deployment || Draft.ReviewChargeDecline(State, Partial) ||
            !Read() || State.DecisionPresentation != Presentation::Deployment || !State.Deployment ||
            !State.Options.IsEmpty() || State.ChargeTarget || State.ChargeRoll) { return false; }
        const auto& Offer = *State.Deployment;
        const FString Second = Selected.Num() == 2 ? Selected[1]->AsString() : FString();
        if (!Offer.IsChargeMove() || !Offer.bTwoReachable || !Offer.HasPlacementContext() ||
            !Offer.ChargeDelivery || Offer.ChargeDelivery->ProjectionVersion != State.ProjectionVersion ||
            !Offer.ChargeDecline || Offer.ChargeDecline->ProjectionVersion != State.ProjectionVersion ||
            !Offer.ChargeTargetId.Equals(Selected[0]->AsString(), ESearchCase::CaseSensitive) ||
            !Offer.SecondChargeTargetId.Equals(Second, ESearchCase::CaseSensitive) ||
            !CanDeclineChargeMove(State, Offer) || Draft.ReviewStay(Offer, Partial) ||
            Draft.ReviewChargeDecline(State, {}) ||
            Draft.ReviewChargeDecline(State, {{TEXT("m2"), TEXT(""), TEXT(""), TEXT("0")}}) ||
            !Draft.ReviewChargeDecline(State, Partial) || Draft.Stage != FDeploymentDraft::EStage::Review ||
            Draft.PlacementChoice() != ELiveCorePlacementChoice::DeclineCharge || !Draft.Poses.IsEmpty() ||
            !Draft.Offer || !Draft.Offer->Matches(Offer) || Draft.ReviewChargeDecline(State, Path)) { return false; }

        E01::FCommandEnvelope Command;
        E01::FReadError ParseError;
        if (!E01::ReadCommandEnvelope(MakeChargeMoveDecline(State, *Draft.Offer, Id), Command, ParseError,
            E01::EWireProfile::Contract49) || !Command.SessionId.Equals(Session, ESearchCase::CaseSensitive) ||
            !Command.CommandId.Equals(Id, ESearchCase::CaseSensitive) || !Command.ResultId ||
            !Command.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) ||
            !Command.RequestId || !Command.RequestId->Equals(Request, ESearchCase::CaseSensitive) ||
            Command.ExpectedSessionRevision != State.ProjectionRevision ||
            !Command.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive)) { return false; }
        const auto Submission = Command.Json->GetObjectField(TEXT("submission"));
        const auto Body = Submission->GetObjectField(TEXT("payload"));
        return Submission->Values.Num() == 2 && Body->Values.Num() == 6 && !Body->HasField(TEXT("witness")) &&
            Body->GetStringField(TEXT("proposal_request_id")).Equals(Request, ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("charge_move"), ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("movement_mode")).Equals(TEXT("charge"), ESearchCase::CaseSensitive) &&
            Body->HasTypedField<EJson::Array>(TEXT("charge_target_unit_instance_ids")) &&
            Body->GetArrayField(TEXT("charge_target_unit_instance_ids")).IsEmpty();
    };
    TestTrue(TEXT("First enemy committed, decline sends no targets or path"), Check({Pair[0]}));
    TestTrue(TEXT("Second enemy committed, decline sends no targets or path"), Check({Pair[1]}));
    if (!TestTrue(TEXT("Both enemies committed, decline sends no targets or path"), Check(Pair))) { return false; }

    Draft = FDeploymentDraft(); // Cancel in the panel.
    if (!TestTrue(TEXT("Cancel restores path review without accepting a decline"),
        !Draft.Offer && Draft.Rows.IsEmpty() && State.AcceptedActionCount == 0 &&
        Draft.Review(*State.Deployment, Path) && Draft.Offer && Draft.Poses.Num() == 1 &&
        Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered && !Draft.ReviewChargeDecline(State, Partial) &&
        !MakeDeploymentCommand(*Draft.Offer, Id, Draft.Poses).IsEmpty() &&
        MakeDeploymentCommand(*Draft.Offer, Id, Draft.Poses, ELiveCorePlacementChoice::DeclineCharge).IsEmpty()))
    { return false; }
    Draft.Edit();
    if (!TestTrue(TEXT("Editing permits a separate decline without carrying over the path"),
        Draft.ReviewChargeDecline(State, Partial) && Draft.Offer && Draft.Poses.IsEmpty())) { return false; }
    const auto Reviewed = *Draft.Offer;
    const auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, !CanDeclineChargeMove(Changed, Reviewed) &&
            MakeChargeMoveDecline(Changed, Reviewed, Id).IsEmpty());
    };
    Block(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Wrong game"), [](auto& S) { S.Deployment->GameId += TEXT("-other"); });
    Block(TEXT("Wrong session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Block(TEXT("Wrong request"), [](auto& S) { S.RequestId = TEXT("view-request-Targets"); });
    Block(TEXT("Wrong phase"), [](auto& S) { S.Phase = TEXT("battle / fight"); });
    Block(TEXT("Wrong revision"), [](auto& S) { ++S.ProjectionRevision; });
    Block(TEXT("Changed second commitment"), [](auto& S) { S.Deployment->SecondChargeTargetId.Reset(); });
    Block(TEXT("Changed board"), [](auto& S) { S.Deployment->ChargeBoardDigest.Reset(); });
    Block(TEXT("Changed proposal"), [](auto& S) { S.Deployment->ProposalDigest.Reset(); });
    Block(TEXT("Missing decline authority"), [](auto& S) { S.Deployment->ChargeDecline.Reset(); });
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Uncertain command"), [](auto& S) { S.bCanReconcile = true; });

    if (!TestTrue(TEXT("An unchanged refresh invalidates the reviewed decline"),
        Read() && State.Deployment && State.Deployment->Matches(Reviewed) &&
        State.ProjectionVersion > Reviewed.ChargeDelivery->ProjectionVersion &&
        CanDeclineChargeMove(State, *State.Deployment) && !CanDeclineChargeMove(State, Reviewed) &&
        MakeChargeMoveDecline(State, Reviewed, Id).IsEmpty())) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Refresh clears the draft and requires a fresh review"),
        Draft.Stage == FDeploymentDraft::EStage::Editing && !Draft.Offer && Draft.Poses.IsEmpty() &&
        Draft.Rows.IsEmpty() && Draft.PlacementChoice() == ELiveCorePlacementChoice::Offered &&
        Draft.ReviewChargeDecline(State, Partial));
    State.ProjectionVersion = Reviewed.ChargeDelivery->ProjectionVersion - 1;
    if (!TestTrue(TEXT("Reopening at the same delivery number cannot revive an old decline"),
        Read() && State.Deployment && State.ProjectionVersion == Reviewed.ChargeDelivery->ProjectionVersion &&
        CanDeclineChargeMove(State, *State.Deployment) && !CanDeclineChargeMove(State, Reviewed))) { return false; }
    auto Mixed = *State.Deployment;
    Mixed.ChargeDelivery = Reviewed.ChargeDelivery;
    TestTrue(TEXT("Old path authority with a current decline is unusable"),
        !CanDeclineChargeMove(State, Mixed) && MakeChargeMoveDecline(State, Mixed, Id).IsEmpty());
    Mixed = *State.Deployment;
    Mixed.ChargeDecline = Reviewed.ChargeDecline;
    TestTrue(TEXT("Old decline authority with a current path is unusable"),
        !CanDeclineChargeMove(State, Mixed) && MakeChargeMoveDecline(State, Mixed, Id).IsEmpty());

    const auto Reject = [&](const TCHAR* Label)
    {
        FDeploymentDraft Fresh;
        TestTrue(Label, Read() && State.DecisionPresentation == Presentation::ParameterizedUnsupported &&
            !State.Deployment && !Fresh.ReviewChargeDecline(State, Partial) &&
            MakeChargeMoveDecline(State, Reviewed, Id).IsEmpty());
    };
    const TCHAR* Required = TEXT("charge_move_required_target_unit_instance_ids");
    Context->SetArrayField(Required, {Pair[1]});
    Reject(TEXT("A required target forbids declining"));
    Context->SetField(Required, MakeShared<FJsonValueNull>());
    Reject(TEXT("Null requirements cannot imply optionality"));
    Context->RemoveField(Required);
    Reject(TEXT("Missing requirements cannot imply optionality"));
    Context->SetArrayField(Required, {});
    Selection->SetArrayField(TEXT("target_ids"), {Pair[0], Pair[0]});
    Reject(TEXT("Duplicate commitments cannot be declined"));
    Selection->SetArrayField(TEXT("target_ids"), {Pair[1]});
    TSharedPtr<FJsonObject> Other;
    E01::FReadError ParseError;
    if (!E01::ParseObject(Serialize(Proposal.ToSharedRef()), Other, ParseError)) { return false; }
    Other->GetObjectField(TEXT("context"))->GetObjectField(TEXT("target_selection"))->
        SetArrayField(TEXT("target_ids"), {Pair[0]});
    View->SetObjectField(TEXT("pending_proposal"), Other);
    Reject(TEXT("Two valid but conflicting commitments cannot be declined"));
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Waiting;
    Waiting.bHasSession = true;
    Waiting.SessionId = Session;
    FDeploymentDraft Observer;
    TestTrue(TEXT("The waiting player has no decline or path editor"),
        ReadProjection(Serialize(Root.ToSharedRef()), Session, Waiting, Error, TEXT("player-b"), Game,
            nullptr, nullptr, ECoreProfile::Core494) && Waiting.DecisionPresentation == Presentation::OtherActor &&
        !Waiting.Deployment && !Observer.ReviewChargeDecline(Waiting, Partial) &&
        MakeChargeMoveDecline(Waiting, Reviewed, Id).IsEmpty());

    // A's ordinary one-enemy editor does not qualify for the separate two-Lord decline.
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Selection->SetArrayField(TEXT("target_ids"), {Pair[0]});
    Context->SetArrayField(TEXT("reachable_target_unit_instance_ids"), {Pair[0]});
    Context->GetObjectField(TEXT("reachable_target_distances_inches"))->RemoveField(TEXT("sentinel"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Point = Models->GetObjectField(TEXT("m2"))->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
    Point->SetNumberField(TEXT("x_inches"), 2);
    Point->SetNumberField(TEXT("y_inches"), 20);
    TestTrue(TEXT("One reachable enemy preserves A's path editor alone"),
        Read() && State.Deployment && State.Deployment->IsChargeMove() && !State.Deployment->bTwoReachable &&
        !State.Deployment->ChargeDecline && !CanDeclineChargeMove(State, *State.Deployment) &&
        MakeChargeMoveDecline(State, *State.Deployment, Id).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargePairMove494Test,
    "Warhammer.LiveCore.Unit.Charge.PairMove494", LiveSessionTestFlags)
bool FLiveCoreChargePairMove494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    using Presentation = ELiveCoreDecisionPresentation;
    using FIds = TArray<TSharedPtr<FJsonValue>>;
    TSharedPtr<FJsonObject> Root;
    FString Error;
    E01::FReadError ParseError;
    if (!LiveCoreChargePairTest::BuildMove(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Selection = Context->GetObjectField(TEXT("target_selection"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const TCHAR* Reachable = TEXT("reachable_target_unit_instance_ids");
    const TCHAR* Selected = TEXT("target_ids");
    const TCHAR* Gaps = TEXT("reachable_target_distances_inches");
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto List = [](FIds Ids) { return MakeShared<FJsonValueArray>(MoveTemp(Ids)); };
    const auto First = Str(TEXT("carrier")), Second = Str(TEXT("sentinel"));
    const FIds Pair{First, Second};
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Session;
    const auto Read = [&]() { return ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
        TEXT("player-a"), Game, nullptr, nullptr, ECoreProfile::Core494); };
    const auto Historical = [&]() { return ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
        TEXT("player-a"), Game, nullptr, nullptr, ECoreProfile::Core493); };
    const auto Unsupported = [&]() { return State.DecisionPresentation == Presentation::ParameterizedUnsupported &&
        !State.Deployment && State.Options.IsEmpty() && !State.ChargeTarget; };
    FDeploymentDraft Draft;
    const auto Check = [&](const FIds& Ids, const TCHAR* X, const TCHAR* Y)
    {
        Selection->SetArrayField(Selected, Ids);
        if (!Historical() || !Unsupported() || !Read() || State.DecisionPresentation != Presentation::Deployment ||
            !State.Deployment || !State.Options.IsEmpty() || State.ChargeTarget || State.ChargeRoll) { return false; }
        const auto& Offer = *State.Deployment;
        Draft.Edit();
        const FString Other = Ids.Num() == 2 ? Ids[1]->AsString() : FString();
        if (!Offer.IsChargeMove() || !Offer.bTwoReachable || Offer.ChargeLimitInches != 7.0 ||
            !Offer.ChargeTargetId.Equals(Ids[0]->AsString(), ESearchCase::CaseSensitive) ||
            !Offer.SecondChargeTargetId.Equals(Other, ESearchCase::CaseSensitive) || !Offer.ChargeDecline ||
            !Draft.Review(Offer, {{TEXT("m1"), X, Y, TEXT("0")}}) || !Draft.Offer || !Draft.Offer->Matches(Offer))
        { return false; }
        E01::FCommandEnvelope Command;
        if (!E01::ReadCommandEnvelope(MakeDeploymentCommand(*Draft.Offer, TEXT("pair-move"), Draft.Poses),
            Command, ParseError, E01::EWireProfile::Contract49) || !Command.RequestId ||
            !Command.RequestId->Equals(TEXT("view-request-Move"), ESearchCase::CaseSensitive) ||
            Command.ExpectedSessionRevision != State.ProjectionRevision) { return false; }
        const auto Body = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Sent = Body->GetArrayField(TEXT("charge_target_unit_instance_ids"));
        if (Body->Values.Num() != 7 || Sent.Num() != Ids.Num() ||
            !Body->HasTypedField<EJson::Object>(TEXT("witness"))) { return false; }
        for (int32 Index = 0; Index < Sent.Num(); ++Index)
        {
            if (Sent[Index]->Type != EJson::String ||
                !Sent[Index]->AsString().Equals(Ids[Index]->AsString(), ESearchCase::CaseSensitive)) { return false; }
        }
        const auto& Paths = Body->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths"));
        return Paths.Num() == 1 && Paths[0]->Type == EJson::Object &&
            Paths[0]->AsObject()->GetStringField(TEXT("model_id")).Equals(TEXT("m1"), ESearchCase::CaseSensitive) &&
            Paths[0]->AsObject()->GetArrayField(TEXT("poses")).Num() == 2;
    };
    TestTrue(TEXT("49.4 sends only the first enemy"), Check({First}, TEXT("8.25"), TEXT("3")));
    TestTrue(TEXT("49.4 sends only the second enemy"), Check({Second}, TEXT("5.8"), TEXT("5.85")));
    if (!TestTrue(TEXT("49.4 sends both selected enemies in order"), Check(Pair, TEXT("8.25"), TEXT("5"))))
    { return false; }
    const auto Reviewed = *Draft.Offer;
    auto Changed = Reviewed;
    Changed.SecondChargeTargetId = TEXT("Sentinel");
    TestFalse(TEXT("Second target case binds review"), Reviewed.Matches(Changed));
    Changed.SecondChargeTargetId = Changed.ChargeTargetId;
    TestTrue(TEXT("No duplicate target command"), MakeDeploymentCommand(Changed, TEXT("duplicate"), Draft.Poses).IsEmpty());
    Changed = Reviewed;
    Changed.bTwoReachable = false;
    TestFalse(TEXT("Reachability binds review"), Reviewed.Matches(Changed));
    TestTrue(TEXT("Unchanged authority matches after refresh"), Read() && State.Deployment && Reviewed.Matches(*State.Deployment));
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Refresh drops confirmation"), !Draft.Offer && Draft.Poses.IsEmpty() &&
        Draft.Stage == FDeploymentDraft::EStage::Editing);
    Selection->SetArrayField(Selected, {First});
    TestTrue(TEXT("A different commitment expires review at the same revision"), Read() && State.Deployment &&
        State.ProjectionRevision == Reviewed.Revision && !Reviewed.Matches(*State.Deployment));
    Selection->SetArrayField(Selected, Pair);
    const auto EnemyPose = Models->GetObjectField(TEXT("m2"))->GetObjectField(TEXT("pose"));
    EnemyPose->SetNumberField(TEXT("facing_degrees"), 90);
    TestTrue(TEXT("A changed second enemy expires review"), Read() && State.Deployment && !Reviewed.Matches(*State.Deployment));
    EnemyPose->SetNumberField(TEXT("facing_degrees"), 0);
    if (!TestTrue(TEXT("Original pair restored"), Read() && State.Deployment && Reviewed.Matches(*State.Deployment)))
    { return false; }

    // Both proposal copies change together except for the explicit stale-copy check.
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Read() && Unsupported());
        Row->SetField(Key, Saved);
    };
    Block(TEXT("Empty selection"), Selection, Selected, List({}));
    Block(TEXT("Duplicate selection"), Selection, Selected, List({First, First}));
    Block(TEXT("Reversed commitment"), Selection, Selected, List({Second, First}));
    Block(TEXT("Wrong target case"), Selection, Selected, List({First, Str(TEXT("Sentinel"))}));
    Block(TEXT("Unreachable singleton"), Selection, Selected, List({Str(TEXT("other"))}));
    Block(TEXT("Wrong charger"), Selection, TEXT("unit_instance_id"), Str(TEXT("alpha")));
    Block(TEXT("Reused selection result"), Selection, TEXT("result_id"), Str(TEXT("view-request-Targets")));
    Block(TEXT("Wrong path variant"), Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("display_hints")),
        TEXT("confirm_label"), Str(TEXT("Submit Placement")));
    Block(TEXT("Reused move request"), Selection, TEXT("request_id"), Str(TEXT("view-request-Move")));
    Block(TEXT("Duplicate reachability"), Context, Reachable, List({First, First}));
    Block(TEXT("Reversed reachability"), Context, Reachable, List({Second, First}));
    Block(TEXT("Mandatory target"), Context, TEXT("charge_move_required_target_unit_instance_ids"), List({Second}));
    Block(TEXT("Wrong budget"), Context, TEXT("maximum_distance_inches"), MakeShared<FJsonValueNumber>(8));
    Block(TEXT("Wrong rolling player"), Context->GetObjectField(TEXT("charge_roll"))->GetObjectField(TEXT("request")),
        TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Stale board request"), BoardUI, TEXT("request_id"), Str(TEXT("view-request-Targets")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), Str(TEXT("fight")));
    const auto Distances = Context->GetObjectField(Gaps);
    const auto Old = MakeShared<FJsonObject>(*Distances);
    Old->SetNumberField(TEXT("sentinel"), 5.0);
    Block(TEXT("Stale roll distance"), Context->GetObjectField(TEXT("charge_roll")), Gaps, MakeShared<FJsonValueObject>(Old));
    Block(TEXT("Negative distance in every copy"), Distances, TEXT("sentinel"), MakeShared<FJsonValueNumber>(-1));
    Block(TEXT("Second enemy outside the issued limit"), Distances, TEXT("sentinel"), MakeShared<FJsonValueNumber>(7.5));
    TSharedPtr<FJsonObject> Stale;
    if (!E01::ParseObject(Serialize(Proposal.ToSharedRef()), Stale, ParseError)) { return false; }
    Stale->GetObjectField(TEXT("context"))->GetObjectField(TEXT("target_selection"))->SetArrayField(Selected, {Second});
    Block(TEXT("Two individually valid proposals disagree"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Stale));
    Selection->SetArrayField(Selected, {First});
    const auto Enemy = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("sentinel"));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    Block(TEXT("Unselected enemy must still be hostile"), Models->GetObjectField(TEXT("m2")),
        TEXT("owner_player_id"), Str(TEXT("player-a")));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Context->SetArrayField(Reachable, {First});
    Distances->RemoveField(TEXT("sentinel"));
    const auto Place = [&](const TCHAR* Id, double X, double Y)
    {
        const auto Point = Models->GetObjectField(Id)->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        Point->SetNumberField(TEXT("x_inches"), X);
        Point->SetNumberField(TEXT("y_inches"), Y);
    };
    Place(TEXT("m2"), 2, 20);
    TestTrue(TEXT("The original one-enemy editor remains on both profiles"), Historical() && State.Deployment &&
        !State.Deployment->bTwoReachable && State.Deployment->SecondChargeTargetId.IsEmpty() && Read() &&
        State.Deployment && !State.Deployment->bTwoReachable && State.Deployment->SecondChargeTargetId.IsEmpty());

    // Give the third reachable unit its own model and public cards.
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    TSharedPtr<FJsonObject> Third;
    if (!E01::ParseObject(Serialize(Models->GetObjectField(TEXT("m2")).ToSharedRef()), Third, ParseError)) { return false; }
    const TSharedPtr<FJsonObject> Group = MakeShared<FJsonObject>(*Units->GetObjectField(TEXT("sentinel")));
    const TSharedPtr<FJsonObject> Card = MakeShared<FJsonObject>(*Cards->GetObjectField(TEXT("m2")));
    for (const auto& Row : {Third, Group, Card})
    { Row->SetStringField(TEXT("unit_instance_id"), TEXT("third")); }
    Third->SetStringField(TEXT("rules_unit_instance_id"), TEXT("third"));
    Third->SetStringField(TEXT("model_instance_id"), TEXT("m3"));
    Card->SetStringField(TEXT("model_instance_id"), TEXT("m3"));
    Group->SetArrayField(TEXT("model_instance_ids"), {Str(TEXT("m3"))});
    Cards->SetObjectField(TEXT("m3"), Card);
    Units->SetObjectField(TEXT("third"), Group);
    Models->SetObjectField(TEXT("m3"), Third);
    Place(TEXT("m2"), 8.52, 5.61);
    Place(TEXT("m3"), 2, 10.75);
    Distances->SetNumberField(TEXT("sentinel"), 4.75);
    Distances->SetNumberField(TEXT("third"), 5.75);
    Context->SetArrayField(Reachable, {First, Second, Str(TEXT("third"))});
    TestTrue(TEXT("Three reachable enemies stay unsupported even with one selected"), Read() && Unsupported());
    return true;
}

namespace LiveCoreImpactPairTest
{
// Synthetic 49.4 player view for the parser and finite receipt tests.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    TSharedPtr<FJsonObject> Pending;
    E01::FReadError Error;
    if (!LiveCoreChargePairTest::Build(Test, Root) ||
        !Test.TestTrue(TEXT("Synthetic Crushing Impact request"), E01::ParseObject(ImpactDecisionFixture(), Pending, Error)))
    { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    Models->GetObjectField(TEXT("m5"))->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))
        ->SetNumberField(TEXT("x_inches"), 4.25);
    Models->GetObjectField(TEXT("m2"))->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))
        ->SetNumberField(TEXT("y_inches"), 6.25);
    Pending->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('a')));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    Context->SetField(TEXT("game_id"), Root->TryGetField(TEXT("game_id")));
    Trigger->SetStringField(TEXT("trigger_event_id"), TEXT("view-event-") + FString::ChrN(64, TEXT('b')));
    Context->SetStringField(TEXT("timing_window_id"), TEXT("view-window-") + FString::ChrN(64, TEXT('c')));
    Payload->SetStringField(TEXT("timing_participant_id"), TEXT("view-derived-") + FString::ChrN(64, TEXT('d')));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    BoardUI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    BoardUI->SetField(TEXT("selected_or_acting_entity_ids"), UI->TryGetField(TEXT("selected_entity_ids")));
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});
    View->SetArrayField(TEXT("nested_interaction_requests"), {});

    auto Options = Pending->GetArrayField(TEXT("options"));
    if (!Test.TestEqual(TEXT("One original use and decline"), Options.Num(), 2)) { return false; }
    const auto First = Options[0]->AsObject();
    First->SetStringField(TEXT("option_id"), TEXT("use-stratagem:crushing-impact:target:Alpha:effect:enemy:carrier:model:m1"));
    const auto Use = First->GetObjectField(TEXT("payload"));
    Use->SetObjectField(TEXT("context"), Context);
    Use->GetObjectField(TEXT("catalog_record"))->SetStringField(TEXT("record_id"),
        TEXT("view-record-") + FString::ChrN(64, TEXT('e')));
    // Detach the context, catalog and selection in each option before mutating any one copy.
    TSharedPtr<FJsonObject> Carrier, Sentinel;
    const FString Choice = Serialize(First.ToSharedRef());
    if (!Test.TestTrue(TEXT("Independent use options"),
        E01::ParseObject(Choice, Carrier, Error) && E01::ParseObject(Choice, Sentinel, Error))) { return false; }
    Sentinel->SetStringField(TEXT("option_id"), TEXT("use-stratagem:crushing-impact:target:Alpha:effect:enemy:sentinel:model:m1"));
    Sentinel->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("effect_selection"))
        ->SetStringField(TEXT("enemy_target_unit_instance_id"), TEXT("sentinel"));
    Options[0] = MakeShared<FJsonValueObject>(Carrier);
    Options.Insert(MakeShared<FJsonValueObject>(Sentinel), 1);
    TArray<TSharedPtr<FJsonValue>> Ids;
    for (const auto& Option : Options) { Ids.Add(Option->AsObject()->TryGetField(TEXT("option_id"))); }
    Pending->SetArrayField(TEXT("options"), Options);
    UI->GetObjectField(TEXT("constraints"))->SetArrayField(TEXT("candidate_option_ids"), Ids);
    View->SetObjectField(TEXT("pending_decision"), Pending);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreImpactPair494Test,
    "Warhammer.LiveCore.Unit.Charge.ImpactPair494", LiveSessionTestFlags)
bool FLiveCoreImpactPair494Test::RunTest(const FString& Parameters)
{
    using Presentation = ELiveCoreDecisionPresentation;
    using Profile = LiveCoreProtocol::ECoreProfile;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreImpactPairTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const FString Game = Root->GetStringField(TEXT("game_id"));
    const FString Request = Pending->GetStringField(TEXT("request_id"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Session;
    FString Error;
    const auto Read = [&](Profile Version = Profile::Core494)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), Game, nullptr, nullptr, Version);
    };
    const auto Matches = [&]()
    {
        if (!Read() || State.DecisionPresentation != Presentation::FiniteOptions || State.Options.Num() != 3 ||
            !State.Impact || State.ChargeTarget || State.ChargeRoll || State.Deployment) { return false; }
        const auto& Offer = *State.Impact;
        return Offer.UnitId.Equals(TEXT("Alpha"), ESearchCase::CaseSensitive) &&
            Offer.ModelId.Equals(TEXT("m1"), ESearchCase::CaseSensitive) &&
            Offer.TargetId.Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
            Offer.SecondTargetId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
            Offer.OptionId.Equals(Ids[0]->AsString(), ESearchCase::CaseSensitive) &&
            Offer.SecondOptionId.Equals(Ids[1]->AsString(), ESearchCase::CaseSensitive) && Offer.Cost == 1 &&
            Offer.GameId.Equals(Game, ESearchCase::CaseSensitive) &&
            Offer.Viewer.Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Offer.RequestId.Equals(Request, ESearchCase::CaseSensitive) && Offer.Revision == State.ProjectionRevision;
    };
    const auto Button = [&](int32 Row, int32 Issued, const TCHAR* Label)
    {
        const auto& Item = State.Options[Row];
        return Item.bAvailable && Item.Id.Equals(Ids[Issued]->AsString(), ESearchCase::CaseSensitive) &&
            Item.Label.Equals(Options[Issued]->AsObject()->GetStringField(TEXT("label")), ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(Row).Equals(Label, ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("One charging model can choose either enemy or decline for free"), Matches() &&
        Button(0, 0, TEXT("Enemy 1 (1 CP)")) && Button(1, 1, TEXT("Enemy 2 (1 CP)")) &&
        Button(2, 2, TEXT("Decline (free)")))) { return false; }
    Pending->SetArrayField(TEXT("options"), {Options[2], Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[2], Ids[1], Ids[0]});
    TestTrue(TEXT("Enemy numbers follow target identities when Core reorders the buttons"), Matches() &&
        Button(0, 2, TEXT("Decline (free)")) && Button(1, 1, TEXT("Enemy 2 (1 CP)")) && Button(2, 0, TEXT("Enemy 1 (1 CP)")));
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    TestTrue(TEXT("49.3 preserves the three original finite choices"), Read(Profile::Core493) &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.Impact && State.Options.Num() == 3 &&
        Button(0, 0, TEXT("Crushing Impact")) && Button(1, 1, TEXT("Crushing Impact")) &&
        Button(2, 2, TEXT("Decline Stratagem Window")));

    const auto Blocked = [&]()
    {
        return Read() && State.DecisionPresentation == Presentation::UnsupportedImpactTargets &&
            !State.Impact && State.Options.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty();
    };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Blocked());
        Row->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Items) { return MakeShared<FJsonValueArray>(MoveTemp(Items)); };
    Pending->SetArrayField(TEXT("options"), {Options[0], Options[2]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[2]});
    TestTrue(TEXT("A matching single-target offer keeps its existing control"), Read() &&
        State.Impact && State.Impact->SecondTargetId.IsEmpty() && State.Options.Num() == 2 &&
        Button(0, 0, TEXT("Crushing Impact")) && Button(1, 2, TEXT("Decline Stratagem Window")));
    Pending->SetArrayField(TEXT("options"), Options);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!TestTrue(TEXT("Current pair restored before stale projection checks"), Matches())) { return false; }
    Block(TEXT("Other game"), Root, TEXT("game_id"), Str(TEXT("other-game")));
    Block(TEXT("Other active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Stale board request"), Board->GetObjectField(TEXT("interaction")), TEXT("request_id"),
        MakeShared<FJsonValueString>(TEXT("view-request-") + FString::ChrN(64, TEXT('f'))));
    Block(TEXT("Nested request"), View, TEXT("nested_interaction_requests"), List({MakeShared<FJsonValueObject>(Pending)}));
    Block(TEXT("Unbound participant"), Payload, TEXT("timing_participant_id"), Str(TEXT(" ")));
    Block(TEXT("Stale round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Missing decline"), Pending, TEXT("options"), List({Options[0], Options[1]}));
    Pending->SetArrayField(TEXT("options"), {Options[0], Options[1]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Ids[1]});
    TestTrue(TEXT("Losing the decline in both copies cannot expose two generic paid buttons"), Blocked());
    Constraints->RemoveField(TEXT("candidate_option_ids"));
    TestTrue(TEXT("Two paid options without a candidate list must also stay unavailable"), Blocked());
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Pending->SetArrayField(TEXT("options"), Options);
    Block(TEXT("Stale three-choice descriptor cannot expose a singleton"), Pending, TEXT("options"), List({Options[0], Options[2]}));
    Block(TEXT("Truncated candidate list"), Constraints, TEXT("candidate_option_ids"), List({Ids[0], Ids[2]}));
    Block(TEXT("Candidate order differs"), Constraints, TEXT("candidate_option_ids"), List({Ids[1], Ids[0], Ids[2]}));
    const auto First = Options[0]->AsObject();
    const auto Second = Options[1]->AsObject();
    First->SetField(TEXT("option_id"), Ids[1]);
    Second->SetField(TEXT("option_id"), Ids[0]);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0], Ids[2]});
    TestTrue(TEXT("Swapping both candidate and option IDs cannot transfer payment to the other enemy"), Blocked());
    First->SetField(TEXT("option_id"), Ids[0]);
    Second->SetField(TEXT("option_id"), Ids[1]);
    Constraints->SetArrayField(TEXT("candidate_option_ids"), Ids);

    const auto Use = Second->GetObjectField(TEXT("payload"));
    const auto Selection = Use->GetObjectField(TEXT("effect_selection"));
    const auto Catalog = Use->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    Block(TEXT("Stale window in one use"), Use->GetObjectField(TEXT("context")), TEXT("timing_window_id"),
        MakeShared<FJsonValueString>(TEXT("view-window-") + FString::ChrN(64, TEXT('f'))));
    Block(TEXT("Wrong charger"), Use->GetObjectField(TEXT("target_binding")), TEXT("target_unit_instance_id"), Str(TEXT("alpha")));
    Block(TEXT("Different source model"), Selection, TEXT("model_instance_id"), Str(TEXT("m2")));
    Block(TEXT("Duplicate enemy"), Selection, TEXT("enemy_target_unit_instance_id"), Str(TEXT("carrier")));
    Block(TEXT("Changed target case"), Selection, TEXT("enemy_target_unit_instance_id"), Str(TEXT("Sentinel")));
    Block(TEXT("Changed record"), Catalog, TEXT("record_id"),
        MakeShared<FJsonValueString>(TEXT("view-record-") + FString::ChrN(64, TEXT('f'))));
    Block(TEXT("Conflicting cost"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(0));
    const auto FirstCatalog = First->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("catalog_record"));
    const auto FirstDefinition = FirstCatalog->GetObjectField(TEXT("definition"));
    const auto Record = Catalog->TryGetField(TEXT("record_id"));
    const auto Source = Definition->TryGetField(TEXT("source_id"));
    FirstDefinition->SetField(TEXT("source_id"), Record);
    Block(TEXT("Record aliases cannot stand for the rule in both copies"), Definition, TEXT("source_id"), Record);
    FirstDefinition->SetField(TEXT("source_id"), Source);
    FirstCatalog->SetField(TEXT("record_id"), Source);
    Block(TEXT("Rule sources cannot stand for the record in both copies"), Catalog, TEXT("record_id"), Source);
    FirstCatalog->SetField(TEXT("record_id"), Record);
    Block(TEXT("Mislabeled use"), First, TEXT("label"), Str(TEXT("Decline Stratagem Window")));
    Block(TEXT("Decline cannot represent a paid use"), Options[2]->AsObject()->GetObjectField(TEXT("payload")),
        TEXT("submission_kind"), Str(TEXT("use_stratagem")));
    Block(TEXT("Source no longer placed"), Models->GetObjectField(TEXT("m1")), TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Second enemy is friendly"), Models->GetObjectField(TEXT("m2")), TEXT("owner_player_id"), Str(TEXT("player-a")));
    const auto Display = View->GetObjectField(TEXT("model_display_by_id"));
    for (const TCHAR* Id : {TEXT("m1"), TEXT("m2"), TEXT("m5")})
    {
        const auto Card = Display->GetObjectField(Id);
        Block(TEXT("Zero visible wounds contradict a living source or enemy"), Card,
            TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(0));
        Block(TEXT("Unknown health cannot bind the last model of a target or the source"), Card,
            TEXT("wounds_remaining"), MakeShared<FJsonValueNull>());
        Card->SetNumberField(TEXT("wounds_remaining"), 1);
        TestTrue(TEXT("A living wounded model remains available"), Matches());
        Card->SetNumberField(TEXT("wounds_remaining"), 2);
    }
    if (!TestTrue(TEXT("Restoring the original copies restores the pair"), Matches())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation drops both paid choices and decline"), !State.Impact && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::Unavailable);
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Only the acting player can see the choices"), Read() &&
        State.DecisionPresentation == Presentation::OtherActor && !State.Impact && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeUnitProjectionTest, "Warhammer.LiveCore.Unit.Charge.UnitProjection", LiveSessionTestFlags)
bool FLiveCoreChargeUnitProjectionTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    const FString Decision = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a","request_id":"request-C",
        "decision_type":"select_charging_unit","is_parameterized":false,
        "payload":{"game_id":"game-1","battle_round":1,"phase":"charge","active_player_id":"player-a"},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"entity_selection",
            "submission_kind":"finite","proposal_kind":null,
            "constraints":{"entity_kinds":["unit"],"candidate_option_ids":["Alpha","complete_charge_phase"]}},
        "options":[
            {"option_id":"Alpha","label":"Charging unit","payload":{"submission_kind":"select_charging_unit",
                "game_id":"game-1","battle_round":1,"phase":"charge","active_player_id":"player-a",
                "unit_instance_id":"Alpha","take_to_the_skies":false,"flying_model_instance_ids":[],"flight_penalty_inches":0,
                "eligibility_context":{"player_id":"player-a","battle_round":1,"unit_instance_id":"Alpha",
                    "ineligible_reason":null,"target_candidates":[{"target_unit_instance_id":"carrier",
                        "closest_distance_inches":6,"is_legal":true,"violation_code":null}]}}},
            {"option_id":"complete_charge_phase","label":"Complete Charge Phase","payload":{"submission_kind":"complete_charge_phase",
                "game_id":"game-1","battle_round":1,"phase":"charge","active_player_id":"player-a",
                "phase_body_status":"charge_phase_complete","skipped_unit_ids":["Alpha"]}}
        ]})");
    TSharedPtr<FJsonObject> Root, Pending;
    if (!LoadUnitSelectionControl(*this, Decision, TEXT("charge"), Root, Pending)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    Models->RemoveField(TEXT("m4"));
    Models->GetObjectField(TEXT("m2"))->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 4);
    const auto Other = Models->GetObjectField(TEXT("m5"));
    Other->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Other->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 12);
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Payload = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Eligibility = Payload->GetObjectField(TEXT("eligibility_context"));
    const auto Constraints = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Constraints->GetArrayField(TEXT("candidate_option_ids"));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    State.SessionId = Session;
    State.bHasSession = true;
    FString Error;
    auto Read = [&](LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
            TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    auto Finite = [&](LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::DefaultCoreProfile)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2 &&
            State.Options[0].Id == TEXT("Alpha") && State.Options[0].Label == TEXT("Charging unit") && State.Options[0].bAvailable &&
            State.Options[1].Id == TEXT("complete_charge_phase") && State.Options[1].bAvailable && !State.Options[1].OfferedUnit;
    };
    if (!TestTrue(TEXT("Only live members of the charging unit bind"), Finite() && State.Options[0].OfferedUnit &&
        State.Options[0].OfferedUnit->ModelIds == TArray<FString>{TEXT("m1"), TEXT("m2")})) { return false; }
    const auto Members = FocusMembers(State, 0);
    if (!TestTrue(TEXT("Focus works both ways and completion has no focus"), Members.Num() == 2 &&
        FocusForModel(State, Members[0]) == 0 && FocusForModel(State, Members[1]) == 0 && FocusMembers(State, 1).IsEmpty())) { return false; }
    ++State.SessionRevision;
    TestTrue(TEXT("Stale focus is blocked"), FocusMembers(State, 0).IsEmpty() && FocusForModel(State, Members[0]) == INDEX_NONE);
    --State.SessionRevision;
    State.bHandoffPending = true;
    TestTrue(TEXT("Focus stays private across handoff"), FocusMembers(State, 0).IsEmpty() && FocusForModel(State, Members[0]) == INDEX_NONE);
    State.bHandoffPending = false;

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Source->TryGetField(Key);
        Source->SetField(Key, Value);
        TestTrue(Label, Finite() && !State.Options[0].OfferedUnit);
        Source->SetField(Key, Saved);
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Different turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Different phase"), View, TEXT("current_battle_phase"), Str(TEXT("shooting")));
    Block(TEXT("Different game"), Payload, TEXT("game_id"), Str(TEXT("game-2")));
    Block(TEXT("Wrong option identity"), Payload, TEXT("unit_instance_id"), Str(TEXT("alpha")));
    const auto WrongPhase = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto OriginalStatus = WrongPhase->TryGetField(TEXT("phase_body_status"));
    WrongPhase->SetStringField(TEXT("phase_body_status"), TEXT("shooting_phase_complete"));
    TestTrue(TEXT("Historical 49.3 wrong completion has no focus"),
        Finite(LiveCoreProtocol::ECoreProfile::Core493) && !State.Options[0].OfferedUnit);
    TestTrue(TEXT("Default blocks misplaced Shooting completion"), Read() && State.Options.IsEmpty() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
    WrongPhase->SetField(TEXT("phase_body_status"), OriginalStatus);
    Block(TEXT("Wrong eligible unit"), Eligibility, TEXT("unit_instance_id"), Str(TEXT("Bravo")));
    Block(TEXT("Completion ids require exact case"), Options[1]->AsObject()->GetObjectField(TEXT("payload")), TEXT("skipped_unit_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("alpha"))}));
    Payload->SetArrayField(TEXT("roll_modifiers"), {});
    TestTrue(TEXT("A modifier variant does not acquire focus"), Finite() && !State.Options[0].OfferedUnit);
    Payload->RemoveField(TEXT("roll_modifiers"));
    Block(TEXT("Different eligible player"), Eligibility, TEXT("player_id"), Str(TEXT("player-b")));
    Block(TEXT("Stale eligibility"), Eligibility, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Partial ownership"), Models->GetObjectField(TEXT("m2")), TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Candidate order mismatch"), Constraints, TEXT("candidate_option_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Ids[1], Ids[0]}));
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Completion first preserves Core order and focus index"), Read() && State.Options.Num() == 2 &&
        State.Options[0].Id == TEXT("complete_charge_phase") && !State.Options[0].OfferedUnit &&
        State.Options[1].Id == TEXT("Alpha") && FocusMembers(State, 1).Num() == 2);
    Pending->SetArrayField(TEXT("options"), {Options[0]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0]});
    TestTrue(TEXT("Interrupted Charge stays finite without unit focus"), Read() && State.Options.Num() == 1 &&
        State.Options[0].Id == TEXT("Alpha") && State.Options[0].bAvailable && !State.Options[0].OfferedUnit);
    TSharedPtr<FJsonObject> Flight;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Synthetic flight variant"), E01::ParseObject(Serialize(Options[0]->AsObject().ToSharedRef()), Flight, ParseError))) { return false; }
    const FString Variant = TEXT("Alpha:take_to_the_skies");
    Flight->SetStringField(TEXT("option_id"), Variant);
    Flight->SetStringField(TEXT("label"), TEXT("Charging unit - Take to the Skies"));
    Flight->GetObjectField(TEXT("payload"))->SetBoolField(TEXT("take_to_the_skies"), true);
    Flight->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("flying_model_instance_ids"), {Str(TEXT("m1")), Str(TEXT("m2"))});
    Payload->SetArrayField(TEXT("flying_model_instance_ids"), {Str(TEXT("m1")), Str(TEXT("m2"))});
    Pending->SetArrayField(TEXT("options"), {Options[0], MakeShared<FJsonValueObject>(Flight), Options[1]});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Ids[0], Str(*Variant), Ids[1]});
    TestTrue(TEXT("Distinct flight choices retain both commands and never share focus"), Read() && State.Options.Num() == 3 &&
        State.Options[0].Id == TEXT("Alpha") && State.Options[0].bAvailable && !State.Options[0].OfferedUnit &&
        State.Options[1].Id == Variant && State.Options[1].bAvailable && !State.Options[1].OfferedUnit &&
        State.Options[2].Id == TEXT("complete_charge_phase") && State.Options[2].bAvailable);
    // A second, ordinary ground offer must still bind beside both flight rows.
    TSharedPtr<FJsonObject> Ground;
    if (!TestTrue(TEXT("Mixed ground choice"), E01::ParseObject(Serialize(Options[0]->AsObject().ToSharedRef()), Ground, ParseError))) { return false; }
    Ground->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("flying_model_instance_ids"), {});
    for (auto Flying : {Options[0]->AsObject(), Flight})
    {
        auto FlyingPayload = Flying->GetObjectField(TEXT("payload"));
        FlyingPayload->SetStringField(TEXT("unit_instance_id"), TEXT("Bravo"));
        FlyingPayload->GetObjectField(TEXT("eligibility_context"))->SetStringField(TEXT("unit_instance_id"), TEXT("Bravo"));
        FlyingPayload->SetArrayField(TEXT("flying_model_instance_ids"), {Str(TEXT("m6"))});
    }
    Options[0]->AsObject()->SetStringField(TEXT("option_id"), TEXT("Bravo"));
    Flight->SetStringField(TEXT("option_id"), TEXT("Bravo:take_to_the_skies"));
    Options[1]->AsObject()->GetObjectField(TEXT("payload"))->SetArrayField(TEXT("skipped_unit_ids"), {Ids[0], Str(TEXT("Bravo"))});
    Pending->SetArrayField(TEXT("options"), {Options[0], MakeShared<FJsonValueObject>(Ground), Options[1], MakeShared<FJsonValueObject>(Flight)});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("Bravo")), Ids[0], Ids[1], Str(TEXT("Bravo:take_to_the_skies"))});
    TestTrue(TEXT("Mixed flight choices preserve both directions of ground focus and all options"), Read() && State.Options.Num() == 4 &&
        !State.Options[0].OfferedUnit && FocusMembers(State, 1).Num() == 2 && !State.Options[2].OfferedUnit &&
        !State.Options[3].OfferedUnit && FocusForModel(State, Members[0]) == 1 && FocusForModel(State, Members[1]) == 1);
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("Another actor exposes no local choices"), Read() && State.Options.IsEmpty());
    TestEqual(TEXT("Board focus submits nothing"), State.AcceptedActionCount, 0);
    return true;
}

namespace
{
// The two synthetic vehicles use the Pile In board. Only the option and
// interaction descriptor are shared with the other target-binding control.
bool BuildCounterControl(FAutomationTestBase& Test, FPileInControl& C)
{
    TSharedPtr<FJsonObject> Overwatch, Data;
    E01::FReadError Error;
    if (!C.Build(Test, false) || !LoadOverwatchControl(Test, Overwatch)) { return false; }
    const FString Fixture = TEXT(R"({
        "payload":{
            "declinable":true,"handler_payload":{"declinable":true},"interrupts_parent":true,
            "parent":{"phase":"fight","step":"fight"},
            "reaction_window":{"eligible_player_ids":["player-a"],"blocks_parent":true,"timing_window":{
                "window_id":"Window","game_id":"game-1","battle_round":1,"phase":"fight","active_player_id":"player-b",
                "trigger_event_id":"Fought","descriptor":{"descriptor_id":"core-counteroffensive-after-enemy-fought",
                    "source_rule_id":"core:counteroffensive","source_step":"fight","phase":"fight",
                    "trigger_kind":"just_after_enemy_unit_has_fought"}}},
            "proposal_request":{
                "request_id":"view-A:Counter.1","decision_type":"submit_stratagem_target_proposal","actor_id":"player-a",
                "proposal_kind":"stratagem_target_binding","target_binding":null,"effect_selection":null,
                "catalog_record":{"record_id":"Record","availability_kind":"core","disabled":false,"detachment_id":null,
                    "definition":{"stratagem_id":"counteroffensive","name":"Counteroffensive","handler_id":"core:counteroffensive",
                        "category":"strategic_ploy","source_id":"gw-11e-core-stratagems:core:counteroffensive","command_point_cost":2,
                        "timing":{"trigger_kind":"just_after_enemy_unit_has_fought","phase":"fight","timing_window_id":null},
                        "target_spec":{"target_kind":"friendly_unit","enumerable":false,"target_policy_id":"counteroffensive_unit",
                            "required_keywords":[],"required_keywords_any":[],"required_faction_keywords":[],
                            "excluded_keywords":[],"excluded_faction_keywords":[]},
                        "effect_payload":{"requires_opponent_turn":true},"eligible_roll_types":[],
                        "restriction_policy":{"same_stratagem_per_phase":true}}},
                "context":{"game_id":"game-1","battle_round":1,"phase":"fight","active_player_id":"player-b",
                    "player_id":"player-a","trigger_kind":"just_after_enemy_unit_has_fought","timing_window_id":"Window",
                    "trigger_payload":{"trigger_event_id":"Fought","eligible_unit_instance_ids":["Alpha"],
                        "fought_unit_instance_id":"carrier","fought_selection":{"request_id":"Activation","result_id":"Result",
                            "unit_instance_id":"carrier","player_id":"player-b","battle_round":1,"fight_type":"normal",
                            "ordering_band":"fights_first","interrupt_id":null,
                            "eligibility_reasons":["charged_this_turn","engaged_at_fight_step_start","currently_engaged"]}}}
            }
        },
        "unit_display_by_id":{
            "Alpha":{"unit_instance_id":"Alpha","model_instance_ids":["m1"],"owner_player_id":"player-a",
                "visible_status":"visible","redaction":{"hidden":false,"reason":null}},
            "carrier":{"unit_instance_id":"carrier","model_instance_ids":["m5"],"owner_player_id":"player-b",
                "visible_status":"visible","redaction":{"hidden":false,"reason":null}}
        },
        "model_display_by_id":{
            "m1":{"unit_instance_id":"Alpha","model_instance_id":"m1","starting_wounds":24,"wounds_remaining":8,
                "visible_status":"visible","redaction":{"hidden":false,"reason":null}},
            "m5":{"unit_instance_id":"carrier","model_instance_id":"m5","starting_wounds":24,"wounds_remaining":24,
                "visible_status":"visible","redaction":{"hidden":false,"reason":null}}
        }
    })");
    if (!Test.TestTrue(TEXT("Synthetic Counteroffensive fixture"), E01::ParseObject(Fixture, Data, Error))) { return false; }
    C.Pending = Overwatch->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Data->GetObjectField(TEXT("payload"));
    C.Proposal = Payload->GetObjectField(TEXT("proposal_request"));
    C.Request = C.Proposal->GetStringField(TEXT("request_id"));
    C.Pending->SetStringField(TEXT("request_id"), C.Request);
    C.Pending->SetStringField(TEXT("actor_id"), C.Actor);
    C.Pending->SetObjectField(TEXT("payload"), Payload);
    C.View->SetObjectField(TEXT("pending_decision"), C.Pending);
    C.View->SetObjectField(TEXT("pending_proposal"), C.Proposal);
    Payload->GetObjectField(TEXT("handler_payload"))->SetObjectField(TEXT("proposal_request"), C.Proposal);
    const auto Trigger = C.Proposal->GetObjectField(TEXT("context"))->GetObjectField(TEXT("trigger_payload"));
    Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"))
        ->GetObjectField(TEXT("descriptor"))->SetObjectField(TEXT("metadata"), Trigger);
    for (const TCHAR* Key : {TEXT("unit_display_by_id"), TEXT("model_display_by_id")})
    { C.View->SetObjectField(Key, Data->GetObjectField(Key)); }
    C.State.bHasSession = true;
    C.State.SessionId = C.Root->GetStringField(TEXT("session_id"));
    return Test.TestTrue(TEXT("A has one optional reaction on B's turn"), C.Read() &&
        C.State.DecisionPresentation == ELiveCoreDecisionPresentation::Counteroffensive && C.State.Counteroffensive &&
        C.State.Counteroffensive->EligibleUnitId.Equals(C.Unit, ESearchCase::CaseSensitive) &&
        C.State.Counteroffensive->Cost == 2 && !C.State.Overwatch && C.State.Options.IsEmpty());
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterOfferTest, "Warhammer.LiveCore.Unit.Fight.CounterOffer", LiveSessionTestFlags)
bool FLiveCoreCounterOfferTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!BuildCounterControl(*this, C)) { return false; }
    using Presentation = ELiveCoreDecisionPresentation;
    const auto Payload = C.Pending->GetObjectField(TEXT("payload"));
    const auto Handler = Payload->GetObjectField(TEXT("handler_payload"));
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Definition = C.Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Context = C.Proposal->GetObjectField(TEXT("context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Fought = Trigger->GetObjectField(TEXT("fought_selection"));
    auto Unsupported = [&]()
    {
        return !C.State.CurrentDecline() && !C.State.Counteroffensive && !C.State.Overwatch && C.State.Options.IsEmpty() &&
            C.State.DecisionPresentation == Presentation::ParameterizedUnsupported;
    };
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Wrong)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Wrong);
        TestTrue(Label, C.Read() && Unsupported());
        Row->SetField(Key, Original);
    };
    TestTrue(TEXT("Unverified game"), C.Read(FString()) && Unsupported());
    Block(TEXT("Wrong turn"), C.View, TEXT("active_player_id"), MakeShared<FJsonValueString>(C.Actor));
    Block(TEXT("Required reaction"), Payload, TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Conflicting handler"), Handler, TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Handler->SetBoolField(TEXT("additional_selection"), true);
    TestTrue(TEXT("Unrecognized handler input"), C.Read() && Unsupported());
    Handler->RemoveField(TEXT("additional_selection"));
    Block(TEXT("Missing handler copy"), Handler, TEXT("proposal_request"), MakeShared<FJsonValueNull>());
    Block(TEXT("Missing projection copy"), C.View, TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    Block(TEXT("Already targeted"), C.Proposal, TEXT("target_binding"), MakeShared<FJsonValueString>(C.Unit));
    Block(TEXT("Drifted price"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Wrong rule"), Definition, TEXT("handler_id"), MakeShared<FJsonValueString>(TEXT("core:fire-overwatch")));
    Block(TEXT("Different window"), Timing, TEXT("window_id"), MakeShared<FJsonValueString>(TEXT("Other")));
    Block(TEXT("Different event"), Timing, TEXT("trigger_event_id"), MakeShared<FJsonValueString>(TEXT("fought")));
    Block(TEXT("Missing trigger copy"), Descriptor, TEXT("metadata"), MakeShared<FJsonValueNull>());
    Block(TEXT("Wrong completed fighter"), Fought, TEXT("unit_instance_id"), MakeShared<FJsonValueString>(C.Unit));
    Block(TEXT("Stale activation"), Fought, TEXT("request_id"), MakeShared<FJsonValueString>(C.Request));
    Block(TEXT("Interrupted"), Fought, TEXT("interrupt_id"), MakeShared<FJsonValueString>(TEXT("other")));
    const auto Single = Trigger->GetArrayField(TEXT("eligible_unit_instance_ids"));
    auto Extra = Single;
    Extra.Add(MakeShared<FJsonValueString>(C.Target));
    Block(TEXT("Multiple units"), Trigger, TEXT("eligible_unit_instance_ids"), MakeShared<FJsonValueArray>(Extra));
    Extra.RemoveAt(0);
    Block(TEXT("Enemy unit"), Trigger, TEXT("eligible_unit_instance_ids"), MakeShared<FJsonValueArray>(Extra));
    Block(TEXT("Lost vehicle"), C.Models->GetObjectField(TEXT("m1")), TEXT("state"), MakeShared<FJsonValueString>(TEXT("destroyed")));
    Block(TEXT("Unconfirmed survivor"), C.View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m1")),
        TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(0));
    Block(TEXT("Different option"), C.Pending->GetArrayField(TEXT("options"))[0]->AsObject(),
        TEXT("option_id"), MakeShared<FJsonValueString>(TEXT("decline_stratagem_window")));
    Block(TEXT("Wrong cardinality"), C.Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")),
        TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    TestTrue(TEXT("The intact offer returns"), C.Read() && C.State.Counteroffensive.IsValid());
    C.Actor = TEXT("player-b");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("B has no response control"), C.Read() && C.State.DecisionPresentation == Presentation::OtherActor &&
        !C.State.Counteroffensive && !C.State.CurrentDecline() && C.State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterDeclineTest, "Warhammer.LiveCore.Unit.Fight.CounterDecline", LiveSessionTestFlags)
bool FLiveCoreCounterDeclineTest::RunTest(const FString& Parameters)
{
    FPileInControl C;
    if (!BuildCounterControl(*this, C)) { return false; }
    const auto Previous = C.State.Counteroffensive;
    if (!TestTrue(TEXT("Refresh at same revision"), C.Read() && C.State.Counteroffensive &&
        C.State.ProjectionRevision == Previous->Revision)) { return false; }
    const auto Current = C.State.Counteroffensive;
    auto Encode = [&](const FLiveCoreDeclineOffer& Offer)
    { return LiveCoreProtocol::MakeStratagemDecline(C.State, Offer, TEXT("counter-1")); };
    TestTrue(TEXT("Refreshed controls are distinct"), Encode(*Previous).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("Preserve the issued identity and A's visible revision"), E01::ReadCommandEnvelope(
        Encode(*Current), Envelope, Error, E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == 79 &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Decline only, with no target, use or CP choice"), Payload->Values.Num() == 1 &&
        Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    C.State.DecisionPresentation = ELiveCoreDecisionPresentation::Overwatch;
    TestTrue(TEXT("Different presentation"), Encode(*Current).IsEmpty());
    C.State.DecisionPresentation = ELiveCoreDecisionPresentation::Counteroffensive;
    C.State.bHandoffPending = true;
    TestTrue(TEXT("Behind privacy curtain"), Encode(*Current).IsEmpty());
    C.State.bHandoffPending = false;
    LiveCoreProtocol::InvalidateDecisionPresentation(C.State);
    TestTrue(TEXT("Invalidated"), !C.State.Counteroffensive && Encode(*Current).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchOfferTest, "Warhammer.LiveCore.Unit.Overwatch.Offer", LiveSessionTestFlags)
bool FLiveCoreOverwatchOfferTest::RunTest(const FString& Parameters)
{
    TSharedPtr<FJsonObject> Root;
    if (!LoadOverwatchControl(*this, Root)) { return false; }
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Handler = Payload->GetObjectField(TEXT("handler_payload"));
    const auto Proposal = Payload->GetObjectField(TEXT("proposal_request"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Catalog = Proposal->GetObjectField(TEXT("catalog_record"));
    const auto Reaction = Payload->GetObjectField(TEXT("reaction_window"));
    const auto Timing = Reaction->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = Interaction->GetObjectField(TEXT("constraints"));
    const auto Variant = Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const auto Option = Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    FLiveCoreState State;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
        TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493); };
    using Presentation = ELiveCoreDecisionPresentation;
    if (!TestTrue(TEXT("Only B can answer A's end-of-Movement reaction"), Read() &&
        State.DecisionPresentation == Presentation::Overwatch && State.Overwatch.IsValid() &&
        State.Options.IsEmpty() && !State.Deployment.IsSet())) { return false; }
    const auto Original = State.Overwatch;
    TestFalse(TEXT("A cannot read B's offer"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error,
        TEXT("player-a"), FString(), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493));
    const FString OtherGame = Serialize(Root.ToSharedRef()).Replace(TEXT("game-1"), TEXT("game-2"));
    TestFalse(TEXT("Internally consistent different game cannot replace verified board"),
        LiveCoreProtocol::ReadProjection(OtherGame, Session, State, Error, TEXT("player-b"), TEXT("game-1"),
            nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493));
    FLiveCoreState Unverified;
    TestTrue(TEXT("An unbound snapshot cannot authorize a decline"),
        LiveCoreProtocol::ReadProjection(OtherGame, Session, Unverified, Error,
            TEXT("player-b"), FString(), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493) && !Unverified.Overwatch);
    Root->SetNumberField(TEXT("session_revision"), 82);
    TestFalse(TEXT("Reject older viewer revision"), Read());
    TestTrue(TEXT("Rejected reads are atomic"), State.Overwatch == Original && State.SessionRevision == 83);
    Root->SetNumberField(TEXT("session_revision"), 83);

    // Change one field per control. Unsupported requests must still parse as a safe board.
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Source, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value, Presentation Expected = Presentation::ParameterizedUnsupported)
    {
        const auto Saved = Source->TryGetField(Key);
        if (Value.IsValid()) { Source->SetField(Key, Value); } else { Source->RemoveField(Key); }
        TestTrue(Label, Read() && State.DecisionPresentation == Expected && !State.Overwatch.IsValid() &&
            State.Options.IsEmpty() && !State.Deployment.IsSet());
        if (Saved.IsValid()) { Source->SetField(Key, Saved); } else { Source->RemoveField(Key); }
    };
    auto StringValue = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto FalseValue = MakeShared<FJsonValueBoolean>(false);
    Block(TEXT("Missing decline flag"), Payload, TEXT("declinable"), nullptr);
    Block(TEXT("Explicitly mandatory"), Payload, TEXT("declinable"), FalseValue);
    Block(TEXT("Missing handler flag"), Handler, TEXT("declinable"), nullptr);
    Block(TEXT("Handler forbids decline"), Handler, TEXT("declinable"), FalseValue);
    Block(TEXT("No parent interruption"), Payload, TEXT("interrupts_parent"), FalseValue);
    Block(TEXT("Nonblocking reaction"), Reaction, TEXT("blocks_parent"), FalseValue);
    Block(TEXT("Wrong responder"), Pending, TEXT("actor_id"), StringValue(TEXT("player-a")), Presentation::OtherActor);
    Block(TEXT("Hidden decision"), Pending, TEXT("decision_type"), StringValue(TEXT("hidden_decision")), Presentation::Hidden);
    TestTrue(TEXT("Hidden reaction clears request identity"), State.RequestId.IsEmpty());
    Block(TEXT("Wrong proposal actor"), Proposal, TEXT("actor_id"), StringValue(TEXT("player-a")));
    Block(TEXT("Case-sensitive request alias"), Proposal, TEXT("request_id"), StringValue(TEXT("viewer-b:Rx.41")));
    const auto Conflict = MakeShared<FJsonObject>(*Proposal);
    Conflict->SetStringField(TEXT("request_id"), TEXT("another-request"));
    Block(TEXT("Conflicting projected proposal"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Conflict));
    Block(TEXT("Conflicting handler proposal"), Handler, TEXT("proposal_request"), MakeShared<FJsonValueObject>(Conflict));
    Block(TEXT("Missing catalog status"), Catalog, TEXT("disabled"), nullptr);
    Block(TEXT("Disabled catalog record"), Catalog, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const auto CatalogTiming = Definition->GetObjectField(TEXT("timing"));
    const auto TargetSpec = Definition->GetObjectField(TEXT("target_spec"));
    Block(TEXT("Missing target spec"), Definition, TEXT("target_spec"), nullptr);
    Block(TEXT("Missing target flag"), TargetSpec, TEXT("enumerable"), nullptr);
    Block(TEXT("Malformed target flag"), TargetSpec, TEXT("enumerable"), StringValue(TEXT("false")));
    Block(TEXT("Enumerable targets"), TargetSpec, TEXT("enumerable"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Wrong target policy"), TargetSpec, TEXT("target_policy_id"), StringValue(TEXT("other")));
    Block(TEXT("Wrong option label"), Option, TEXT("label"), StringValue(TEXT("Submit parameterized payload")));
    Block(TEXT("Missing catalog timing"), Definition, TEXT("timing"), nullptr);
    Block(TEXT("Wrong catalog phase"), CatalogTiming, TEXT("phase"), StringValue(TEXT("charge")));
    Block(TEXT("Wrong catalog trigger"), CatalogTiming, TEXT("trigger_kind"), StringValue(TEXT("start_phase")));
    Block(TEXT("Wrong catalog window"), CatalogTiming, TEXT("timing_window_id"), StringValue(TEXT("another-window")));
    const auto Metadata = Descriptor->GetObjectField(TEXT("metadata"));
    Metadata->SetStringField(TEXT("moved_unit_instance_id"), TEXT("unit-1"));
    Block(TEXT("Mirrored extra trigger field"), Context->GetObjectField(TEXT("trigger_payload")),
        TEXT("moved_unit_instance_id"), StringValue(TEXT("unit-1")));
    Metadata->RemoveField(TEXT("moved_unit_instance_id"));
    Block(TEXT("Other stratagem"), Definition, TEXT("stratagem_id"), StringValue(TEXT("rapid-ingress")));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), StringValue(TEXT("charge")));
    Block(TEXT("Own movement phase"), View, TEXT("active_player_id"), StringValue(TEXT("player-b")));
    Block(TEXT("Wrong context player"), Context, TEXT("player_id"), StringValue(TEXT("player-a")));
    Block(TEXT("Wrong active player"), Context, TEXT("active_player_id"), StringValue(TEXT("player-b")));
    Block(TEXT("Wrong game"), Context, TEXT("game_id"), StringValue(TEXT("other-game")));
    Block(TEXT("Stale round"), Timing, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Missing timing"), Reaction, TEXT("timing_window"), nullptr);
    Block(TEXT("Wrong timing window"), Timing, TEXT("window_id"), StringValue(TEXT("another-window")));
    Block(TEXT("Wrong timing descriptor"), Descriptor, TEXT("descriptor_id"), StringValue(TEXT("other")));
    Block(TEXT("Conflicting trigger"), Descriptor->GetObjectField(TEXT("metadata")), TEXT("trigger_window"), StringValue(TEXT("other")));
    Block(TEXT("Missing option"), Pending, TEXT("options"), nullptr);
    Block(TEXT("Wrong option ID"), Option, TEXT("option_id"), StringValue(TEXT("decline_stratagem_window")));
    Block(TEXT("Wrong candidate option"), Constraints, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{StringValue(TEXT("other"))}));
    Block(TEXT("Other variant"), Variant, TEXT("variant_id"), StringValue(TEXT("other")));
    Block(TEXT("Missing variant inputs"), Variant, TEXT("required_inputs"), nullptr);
    Block(TEXT("Missing interaction inputs"), Interaction, TEXT("required_inputs"), nullptr);
    Block(TEXT("Unknown entity kinds"), Constraints, TEXT("entity_kinds"), nullptr);
    Block(TEXT("Extra option field"), Option, TEXT("available"), MakeShared<FJsonValueBoolean>(true));
    auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Duplicate = Options[0];
    Options.Add(Duplicate);
    Block(TEXT("Ambiguous options"), Pending, TEXT("options"), MakeShared<FJsonValueArray>(Options));
    Option->SetStringField(TEXT("option_id"), TEXT("decline_stratagem_window"));
    Block(TEXT("Injected finite decline cannot surface a button"), Pending, TEXT("is_parameterized"), FalseValue);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatch494Test,
    "Warhammer.LiveCore.Unit.Overwatch.Core494", LiveSessionTestFlags)
bool FLiveCoreOverwatch494Test::RunTest(const FString& Parameters)
{
    using Profile = LiveCoreProtocol::ECoreProfile;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!LoadOverwatchControl(*this, Root)) { return false; }
    Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    const auto Pending = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = Interaction->GetObjectField(TEXT("constraints"));
    const auto Variant = Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const TCHAR* Field = TEXT("proposal_schema_ref");
    const TCHAR* Binding = TEXT("proposal-payload.schema.json#/$defs/stratagem_target_binding");
    const TCHAR* Submission = TEXT("proposal-payload.schema.json#/$defs/stratagem_target_submission");
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    auto Read = [&](Profile Version)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State,
            Error, TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, Version);
    };
    auto Unsupported = [&](Profile Version)
    {
        return Read(Version) && State.DecisionPresentation == Presentation::ParameterizedUnsupported &&
            !State.CurrentDecline() && State.Options.IsEmpty();
    };
    if (!TestTrue(TEXT("49.3 remains diagnostic"), Read(Profile::Core493) && State.Overwatch &&
        State.Overwatch->bDiagnostic)) { return false; }
    const auto Old = State.Overwatch;
    for (const auto& Part : {Variant, Constraints})
    {
        Part->SetStringField(Field, Submission);
        TestTrue(TEXT("Mixed descriptors fail closed on both versions"),
            Unsupported(Profile::Core493) && Unsupported(Profile::Core494));
        Part->SetStringField(Field, Binding);
    }
    Variant->SetStringField(Field, Submission);
    Constraints->SetStringField(Field, Submission);
    TestTrue(TEXT("49.3 rejects the new descriptor"), Unsupported(Profile::Core493));
    TestTrue(TEXT("An unknown profile rejects the projection without an Overwatch control"),
        !Read(Profile::Invalid) && Error == TEXT("Unsupported Core profile.") && !State.Overwatch &&
        !State.CurrentDecline() && State.Options.IsEmpty());
    Variant->SetStringField(TEXT("variant_id"), TEXT("stratagem_target_submission"));
    TestTrue(TEXT("The variant ID is unchanged"), Unsupported(Profile::Core494));
    Variant->SetStringField(TEXT("variant_id"), TEXT("stratagem_target_binding"));
    Constraints->SetNumberField(TEXT("maximum_selections"), 2);
    TestTrue(TEXT("Unexpected target count"), Unsupported(Profile::Core494));
    Constraints->SetNumberField(TEXT("maximum_selections"), 1);
    Payload->SetBoolField(TEXT("declinable"), false);
    TestTrue(TEXT("Mandatory target"), Unsupported(Profile::Core494));
    Payload->SetBoolField(TEXT("declinable"), true);
    Root->SetStringField(TEXT("game_id"), TEXT("other"));
    TestTrue(TEXT("Outer game mismatch"), Unsupported(Profile::Core494));
    Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Only the actor can answer"), Read(Profile::Core494) && !State.CurrentDecline() &&
        State.Options.IsEmpty() && State.DecisionPresentation == Presentation::OtherActor);
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    auto Offered = [&]()
    {
        return Read(Profile::Core494) && State.DecisionPresentation == Presentation::Overwatch &&
            State.Overwatch && !State.Overwatch->bDiagnostic && !State.Counteroffensive && State.Options.IsEmpty();
    };
    if (!TestTrue(TEXT("Only the corrected, unbound offer allows a decline"), Offered())) { return false; }
    const auto First = State.Overwatch;
    if (!TestTrue(TEXT("Same-revision refresh"), Offered() && State.Overwatch->Revision == First->Revision))
    { return false; }
    auto Encode = [&](const FLiveCoreDeclineOffer& Offer)
    { return LiveCoreProtocol::MakeStratagemDecline(State, Offer, TEXT("decline-494")); };
    TestTrue(TEXT("Neither prior control can act"), Encode(*Old).IsEmpty() && Encode(*First).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Use the current request and B's revision"),
        E01::ReadCommandEnvelope(Encode(*State.Overwatch), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.ExpectedSessionRevision == 83 && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(TEXT("viewer-B:Rx.41"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Only one decline key, without a target, proposal or cost"), Body->Values.Num() == 1 &&
        Body->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));

    return true;
}

namespace
{
// Synthetic 49.4 catalog and public balances for the same two vehicles as the decline test.
bool BuildCounterUseControl(FAutomationTestBase& Test, FPileInControl& C)
{
    if (!BuildCounterControl(Test, C)) { return false; }
    C.Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    C.View->SetArrayField(TEXT("nested_interaction_requests"), {});
    const auto Units = C.View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Models = C.View->GetObjectField(TEXT("model_display_by_id"));
    for (const auto& Card : {Units->GetObjectField(*C.Unit), Units->GetObjectField(*C.Target),
        Models->GetObjectField(TEXT("m1")), Models->GetObjectField(TEXT("m5"))})
    { Card->SetStringField(TEXT("datasheet_id"), TEXT("000002642")); }

    const auto UI = C.Pending->GetObjectField(TEXT("interaction"));
    for (const auto& Part : {UI->GetObjectField(TEXT("constraints")), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject()})
    {
        Part->SetStringField(TEXT("proposal_schema_ref"), TEXT("proposal-payload.schema.json#/$defs/stratagem_target_submission"));
    }
    const auto Catalog = C.Proposal->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    Catalog->SetStringField(TEXT("record_id"), TEXT("view-record-") + FString::ChrN(64, TEXT('e')));
    Definition->SetStringField(TEXT("when_descriptor"),
        TEXT("Fight step of your opponent's Fight phase, just after an enemy unit has resolved its attacks."));
    Definition->SetStringField(TEXT("target_descriptor"), TEXT("one eligible unit from the player's army that can fight"));
    Definition->SetStringField(TEXT("effect_descriptor"), TEXT("the target unit fights next"));
    Definition->SetStringField(TEXT("restrictions_descriptor"), TEXT("matched play same stratagem per phase"));
    const auto Policy = Definition->GetObjectField(TEXT("restriction_policy"));
    Policy->SetBoolField(TEXT("same_unit_target_per_phase"), true);
    for (const TCHAR* Flag : {TEXT("once_per_turn"), TEXT("once_per_battle"), TEXT("once_per_target_per_phase"),
        TEXT("allow_battle_shocked_targets")})
    { Policy->SetBoolField(Flag, false); }
    for (bool bCommand : {true, false})
    {
        TArray<TSharedPtr<FJsonValue>> Rows;
        for (const TCHAR* Player : {TEXT("player-a"), TEXT("player-b")})
        {
            auto Row = MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("player_id"), Player);
            Row->SetNumberField(bCommand ? TEXT("command_points") : TEXT("victory_points"), bCommand ? 2 : 0);
            Row->SetArrayField(TEXT("transactions"), {});
            Rows.Add(MakeShared<FJsonValueObject>(Row));
        }
        C.View->SetArrayField(bCommand ? TEXT("public_command_point_ledgers") : TEXT("public_victory_point_ledgers"), MoveTemp(Rows));
    }
    return true;
}
}

// Reuse the actual parser in the blocked-transport session tests.
namespace LiveCoreCounterTest
{
FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId)
{
    FPileInControl C;
    if (!BuildCounterUseControl(Test, C)) { return {}; }
    C.Root->SetStringField(TEXT("session_id"), SessionId);
    const auto Timing = C.Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("reaction_window"))
        ->GetObjectField(TEXT("timing_window"));
    for (const auto& Row : {C.Root, C.View, C.Proposal->GetObjectField(TEXT("context")), Timing})
    { Row->SetStringField(TEXT("game_id"), GameId); }
    return Serialize(C.Root.ToSharedRef());
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounterBinding494Test,
    "Warhammer.LiveCore.Unit.Fight.CounterBinding494", LiveSessionTestFlags)
bool FLiveCoreCounterBinding494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    FPileInControl C;
    if (!BuildCounterUseControl(*this, C)) { return false; }
    FLiveCoreStratagemReview Review;
    TestFalse(TEXT("49.3 cannot review a target"), Review.Begin(C.State));
    FString Error;
    auto Read = [&]()
    {
        return ReadProjection(Serialize(C.Root.ToSharedRef()), C.State.SessionId, C.State, Error, C.Actor,
            TEXT("game-1"), nullptr, nullptr, ECoreProfile::Core494);
    };
    if (!TestTrue(TEXT("Only the current eligible Lord can be reviewed"), Read() && C.State.Counteroffensive &&
        C.State.Counteroffensive->Binding && C.State.Counteroffensive->EligibleUnitId == C.Unit &&
        C.State.Counteroffensive->Cost == 2 && C.State.PublicPoints && C.State.PublicPoints->CommandA == 2 &&
        C.State.CurrentDecline() && Review.Begin(C.State) && Review.Matches(C.State) && !Review.Begin(C.State)))
    { return false; }
    const auto First = C.State.Counteroffensive;
    const FString Id = TEXT("use-counter-494");
    Review.Cancel();
    TestTrue(TEXT("Cancel restores the two choices without a mutation"), !Review.Matches(C.State) &&
        C.State.AcceptedActionCount == 0 && !MakeStratagemDecline(C.State, *First, Id).IsEmpty() && Review.Begin(C.State));
    if (!TestTrue(TEXT("Same revision refresh invalidates review and command"), Read() && C.State.Counteroffensive &&
        C.State.ProjectionRevision == First->Revision && !Review.Matches(C.State) &&
        MakeStratagemUse(C.State, *First, Id).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Current = C.State.Counteroffensive;
    const auto Copy = *Current;
    TestTrue(TEXT("No copied offer or malformed command ID"), MakeStratagemUse(C.State, Copy, Id).IsEmpty() &&
        MakeStratagemUse(C.State, *Current, TEXT("bad id")).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Current session, request, command and exact player revision"),
        E01::ReadCommandEnvelope(MakeStratagemUse(C.State, *Current, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.ExpectedSessionRevision == 79 && Envelope.SessionId.Equals(C.State.SessionId, ESearchCase::CaseSensitive) &&
        Envelope.RequestId && Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
        Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Envelope.ResultId &&
        Envelope.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Proposal = Payload->GetObjectField(TEXT("proposal"));
    const auto Target = Proposal->GetObjectField(TEXT("target_binding"));
    TestTrue(TEXT("One nested five-field proposal with explicit null effect and one friendly binding"),
        Payload->Values.Num() == 1 && Proposal->Values.Num() == 5 && Target->Values.Num() == 3 &&
        Proposal->GetStringField(TEXT("proposal_kind")).Equals(TEXT("stratagem_target_binding"), ESearchCase::CaseSensitive) &&
        Proposal->HasTypedField<EJson::Null>(TEXT("effect_selection")) &&
        Target->GetStringField(TEXT("target_kind")).Equals(TEXT("friendly_unit"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_player_id")).Equals(C.Actor, ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_unit_instance_id")).Equals(C.Unit, ESearchCase::CaseSensitive));
    for (const TCHAR* Key : {TEXT("context"), TEXT("catalog_record")})
    {
        const auto Issued = C.Proposal->TryGetField(Key);
        const auto Sent = Proposal->TryGetField(Key);
        TestTrue(TEXT("Preserve each complete issued object"), Issued && Sent && FJsonValue::CompareEqual(*Issued, *Sent));
    }
    auto Block = [&](const TCHAR* Label, auto Mutate)
    {
        auto Changed = C.State;
        Mutate(Changed);
        TestTrue(Label, !Review.Begin(Changed) && MakeStratagemUse(Changed, *Current, Id).IsEmpty());
    };
    Block(TEXT("Session mismatch"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Block(TEXT("Viewer mismatch"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Request mismatch"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Block(TEXT("Session revision drift"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Projection drift"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Stale points"), [](auto& S) { ++S.PublicPoints->ProjectionVersion; });
    Block(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Unknown"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Reconcile"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Privacy screen"), [](auto& S) { S.bHandoffPending = true; });

    const auto Balance = C.View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject();
    Balance->SetNumberField(TEXT("command_points"), 1);
    TestTrue(TEXT("Unreviewed balance keeps only decline"), Read() && C.State.CurrentDecline() && !Review.Begin(C.State));
    Balance->SetNumberField(TEXT("command_points"), 3);
    TestTrue(TEXT("Only the exact 2 CP case can be reviewed"), Read() && C.State.CurrentDecline() && !Review.Begin(C.State));
    Balance->SetNumberField(TEXT("command_points"), 2);
    const auto Catalog = C.Proposal->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    const auto Policy = Definition->GetObjectField(TEXT("restriction_policy"));
    Policy->SetBoolField(TEXT("once_per_target_per_phase"), true);
    TestTrue(TEXT("An unexpected restriction blocks payment"), Read() && C.State.CurrentDecline() && !Review.Begin(C.State));
    Policy->SetBoolField(TEXT("once_per_target_per_phase"), false);
    const FString TriggerText = Definition->GetStringField(TEXT("when_descriptor"));
    Definition->SetStringField(TEXT("when_descriptor"), TEXT("Different timing"));
    TestTrue(TEXT("Changed timing text blocks payment"), Read() && C.State.CurrentDecline() && !Review.Begin(C.State));
    Definition->SetStringField(TEXT("when_descriptor"), TriggerText);
    TestTrue(TEXT("The original offer still binds"), Read() && ReviewableStratagem(C.State));
    const FString IssuedRecord = Catalog->GetStringField(TEXT("record_id"));
    const FString SourceId = Definition->GetStringField(TEXT("source_id"));
    for (const FString& Invalid : {SourceId, TEXT("view-record-") + FString::ChrN(63, TEXT('e')),
        TEXT("view-request-") + FString::ChrN(64, TEXT('e')), TEXT("view-record-") + FString::ChrN(64, TEXT('G'))})
    {
        Catalog->SetStringField(TEXT("record_id"), Invalid);
        TestTrue(TEXT("A source ID or malformed record cannot be sent"), Read() &&
            C.State.CurrentDecline() && !Review.Begin(C.State));
    }
    Catalog->SetStringField(TEXT("record_id"), IssuedRecord);
    Definition->SetStringField(TEXT("source_id"), IssuedRecord);
    TestTrue(TEXT("The catalog alias cannot replace the rule source"), Read() && !Review.Begin(C.State));
    Definition->SetStringField(TEXT("source_id"), SourceId);
    TestTrue(TEXT("The two issued identities restore review"), Read() && ReviewableStratagem(C.State));
    const auto Trigger = C.Proposal->GetObjectField(TEXT("context"))->GetObjectField(TEXT("trigger_payload"));
    Trigger->SetArrayField(TEXT("eligible_unit_instance_ids"),
        {MakeShared<FJsonValueString>(C.Unit), MakeShared<FJsonValueString>(C.Target)});
    TestTrue(TEXT("Multiple eligible IDs cannot arm a preselected target"), Read() && !Review.Begin(C.State));
    Trigger->SetArrayField(TEXT("eligible_unit_instance_ids"), {MakeShared<FJsonValueString>(C.Target)});
    TestTrue(TEXT("An enemy ID cannot be bound"), Read() && !Review.Begin(C.State));
    Trigger->SetArrayField(TEXT("eligible_unit_instance_ids"), {MakeShared<FJsonValueString>(C.Unit)});
    C.Actor = TEXT("player-b");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("B cannot review A's offer"), Read() && !C.State.Counteroffensive && !Review.Begin(C.State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCounter494Test,
    "Warhammer.LiveCore.Unit.Fight.CounterOffer494", LiveSessionTestFlags)
bool FLiveCoreCounter494Test::RunTest(const FString& Parameters)
{
    using Profile = LiveCoreProtocol::ECoreProfile;
    using Presentation = ELiveCoreDecisionPresentation;
    FPileInControl C;
    if (!BuildCounterControl(*this, C)) { return false; }
    const auto Legacy = C.State.Counteroffensive;
    TestTrue(TEXT("The default remains a diagnostic"), Legacy->bDiagnostic);
    C.Root->SetStringField(TEXT("game_id"), TEXT("game-1"));
    C.View->SetArrayField(TEXT("nested_interaction_requests"), TArray<TSharedPtr<FJsonValue>>{});
    const auto Units = C.View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Details = C.View->GetObjectField(TEXT("model_display_by_id"));
    for (const auto& Row : {Units->GetObjectField(*C.Unit), Units->GetObjectField(*C.Target),
        Details->GetObjectField(TEXT("m1")), Details->GetObjectField(TEXT("m5"))})
    { Row->SetStringField(TEXT("datasheet_id"), TEXT("000002642")); }
    const auto UI = C.Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = UI->GetObjectField(TEXT("constraints"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const TCHAR* Field = TEXT("proposal_schema_ref");
    const TCHAR* Submission = TEXT("proposal-payload.schema.json#/$defs/stratagem_target_submission");
    FString Error;
    auto Read = [&](Profile Version)
    {
        return LiveCoreProtocol::ReadProjection(Serialize(C.Root.ToSharedRef()), C.State.SessionId, C.State,
            Error, C.Actor, TEXT("game-1"), nullptr, nullptr, Version);
    };
    auto Unsupported = [&](Profile Version)
    {
        return Read(Version) && C.State.DecisionPresentation == Presentation::ParameterizedUnsupported &&
            !C.State.Counteroffensive && !C.State.Overwatch && !C.State.CurrentDecline() && C.State.Options.IsEmpty();
    };
    TestTrue(TEXT("Old schema cannot arm a normal decline"), Unsupported(Profile::Core494));
    for (const auto& Part : {Constraints, Variant})
    {
        const auto Original = Part->TryGetField(Field);
        Part->SetStringField(Field, Submission);
        TestTrue(TEXT("Mixed schema references cannot arm either profile"),
            Unsupported(Profile::Core493) && Unsupported(Profile::Core494));
        Part->SetField(Field, Original);
    }
    Constraints->SetStringField(Field, Submission);
    Variant->SetStringField(Field, Submission);
    TestTrue(TEXT("An unknown profile rejects the projection without a Counter-offensive control"),
        !Read(Profile::Invalid) && Error == TEXT("Unsupported Core profile.") && !C.State.Counteroffensive &&
        !C.State.Overwatch && !C.State.CurrentDecline() && C.State.Options.IsEmpty());
    TestTrue(TEXT("Corrected schema needs exact 49.4"), Unsupported(Profile::Core493));
    auto Offered = [&]()
    {
        return Read(Profile::Core494) && C.State.DecisionPresentation == Presentation::Counteroffensive &&
            C.State.Counteroffensive && !C.State.Counteroffensive->bDiagnostic && !C.State.Overwatch &&
            C.State.Counteroffensive->EligibleUnitId.Equals(C.Unit, ESearchCase::CaseSensitive) &&
            C.State.Counteroffensive->Cost == 2 && C.State.Options.IsEmpty();
    };
    if (!TestTrue(TEXT("A's single 2 CP offer"), Offered())) { return false; }
    const auto First = C.State.Counteroffensive;
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Wrong)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Wrong);
        TestTrue(Label, Unsupported(Profile::Core494));
        Row->SetField(Key, Original);
    };
    const auto Payload = C.Pending->GetObjectField(TEXT("payload"));
    const auto Catalog = C.Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Trigger = C.Proposal->GetObjectField(TEXT("context"))->GetObjectField(TEXT("trigger_payload"));
    const auto Wrong = MakeShared<FJsonValueString>(TEXT("other"));
    Block(TEXT("Outer game"), C.Root, TEXT("game_id"), Wrong);
    Block(TEXT("Turn"), C.View, TEXT("active_player_id"), MakeShared<FJsonValueString>(C.Actor));
    Block(TEXT("Nested interaction"), C.View, TEXT("nested_interaction_requests"), MakeShared<FJsonValueNull>());
    Block(TEXT("Variant identity"), Variant, TEXT("variant_id"), MakeShared<FJsonValueString>(TEXT("stratagem_target_submission")));
    Block(TEXT("Proposal identity"), C.Proposal, TEXT("proposal_kind"), Wrong);
    Block(TEXT("Unexpected binding"), C.Proposal, TEXT("target_binding"), Wrong);
    Block(TEXT("Different request"), C.Proposal, TEXT("request_id"), Wrong);
    Block(TEXT("Mandatory reaction"), Payload, TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Missing handler consent"), Payload->GetObjectField(TEXT("handler_payload")),
        TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Changed window"), Trigger, TEXT("trigger_event_id"), Wrong);
    Block(TEXT("Unknown eligible unit"), Trigger, TEXT("eligible_unit_instance_ids"), MakeShared<FJsonValueNull>());
    Block(TEXT("Different CP cost"), Catalog, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Different unit"), Units->GetObjectField(*C.Unit), TEXT("datasheet_id"), Wrong);
    Block(TEXT("Different model"), Details->GetObjectField(TEXT("m1")), TEXT("datasheet_id"), Wrong);
    Block(TEXT("Wrong rules unit"), C.Models->GetObjectField(TEXT("m1")), TEXT("rules_unit_instance_id"), Wrong);
    Block(TEXT("Contradictory constraint"), Constraints, TEXT("exact_model_count"), MakeShared<FJsonValueNumber>(2));
    if (!TestTrue(TEXT("Fresh control after same-revision refresh"), Offered() &&
        C.State.ProjectionRevision == First->Revision)) { return false; }
    const auto Current = C.State.Counteroffensive;
    auto Encode = [&](const FLiveCoreDeclineOffer& Offer)
    { return LiveCoreProtocol::MakeStratagemDecline(C.State, Offer, TEXT("counter-494")); };
    TestTrue(TEXT("Stale controls cannot act"), Encode(*Legacy).IsEmpty() && Encode(*First).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Only A's current request and revision"), E01::ReadCommandEnvelope(Encode(*Current),
        Envelope, ParseError, E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == 79 &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(C.Request, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("One decline key without cost or target"), Body->Values.Num() == 1 &&
        Body->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    C.Actor = TEXT("player-b");
    C.View->SetStringField(TEXT("viewer_player_id"), C.Actor);
    TestTrue(TEXT("B waits without A's controls"), Read(Profile::Core494) &&
        C.State.DecisionPresentation == Presentation::OtherActor && !C.State.CurrentDecline() &&
        !C.State.Counteroffensive && C.State.Options.IsEmpty() && Encode(*Current).IsEmpty());
    return true;
}

namespace LiveCoreOverwatchTest
{
const FString Shooter = TEXT("army-beta:scout-redeploy-unit");

static bool BuildFromFixtures(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId)
{
    FString Board;
    TSharedPtr<FJsonObject> Example, Catalog;
    E01::FReadError Error;
    const FString Source = TEXT(R"({
        "record_id":"view-record-eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee","availability_kind":"core",
        "disabled":false,"detachment_id":null,
        "definition":{
            "stratagem_id":"fire-overwatch","name":"Fire Overwatch","handler_id":"core:fire-overwatch",
            "source_id":"gw-11e-core-stratagems:core:fire-overwatch","command_point_cost":1,"category":"strategic_ploy",
            "when_descriptor":"End of your opponent\u2019s Movement phase.",
            "target_descriptor":"One friendly unengaged unit (excluding TITANIC units).",
            "effect_descriptor":"Your unit shoots using Snap Shooting (15.09).",
            "restrictions_descriptor":"matched play same stratagem per phase",
            "target_spec":{"enumerable":false,"target_kind":"friendly_unit","target_policy_id":"out_of_phase_shooting_unit",
                "required_keywords":[],"required_keywords_any":[],"required_faction_keywords":[],
                "excluded_keywords":[],"excluded_faction_keywords":[]},
            "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                "once_per_turn":false,"once_per_battle":false,"once_per_target_per_phase":false,
                "allow_battle_shocked_targets":false},
            "timing":{"trigger_kind":"end_phase","phase":"movement","timing_window_id":null},
            "effect_payload":null,"eligible_roll_types":[]
        }
    })");
    if (!LoadOverwatchControl(Test, Root) || !Load(Test, TEXT("wire/movement_before/playerA.json"), Board) ||
        !Test.TestTrue(TEXT("Synthetic movement board and Fire Overwatch catalog"),
            E01::ParseObject(Board, Example, Error) && E01::ParseObject(Source, Catalog, Error))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Movement = Example->GetObjectField(TEXT("projection"));
    for (const TCHAR* Field : {TEXT("battlefield_view"), TEXT("unit_display_by_id"), TEXT("model_display_by_id")})
    { View->SetObjectField(Field, Movement->GetObjectField(Field)); }
    View->SetArrayField(TEXT("nested_interaction_requests"), {});
    for (const auto& Row : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Row->AsObject()->SetNumberField(TEXT("command_points"), 1); }
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    Payload->GetObjectField(TEXT("parent"))->RemoveField(TEXT("resume_token"));
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    Timing->SetField(TEXT("trigger_event_id"), MakeShared<FJsonValueNull>());
    const auto Issued = Payload->GetObjectField(TEXT("proposal_request"));
    Issued->SetObjectField(TEXT("catalog_record"), Catalog);
    for (const auto& Row : {Root, View, Timing, Issued->GetObjectField(TEXT("context"))})
    { Row->SetStringField(TEXT("game_id"), GameId); }
    for (const auto& Part : {Interaction->GetObjectField(TEXT("constraints")),
        Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject()})
    { Part->SetStringField(TEXT("proposal_schema_ref"), TEXT("proposal-payload.schema.json#/$defs/stratagem_target_submission")); }
    return true;
}

// A return volley can request hundreds of controls within one test. Load
// and strictly validate both historical projections once, then give each
// caller independent mutable data. Never cache the result of a client read.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId)
{
    if (!IsInGameThread()) { return BuildFromFixtures(Test, Root, GameId); }
    static FString FixtureTest;
    static TSharedPtr<const FJsonObject> Fixture;
    if (!Fixture || FixtureTest != Test.GetTestName())
    {
        TSharedPtr<FJsonObject> Fresh;
        if (!BuildFromFixtures(Test, Fresh, GameId)) { return false; }
        Fixture = Fresh;
        FixtureTest = Test.GetTestName();
    }

    Root = LiveCoreTestJson::CopyObject(Fixture);
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Payload = View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("payload"));
    const auto Issued = Payload->GetObjectField(TEXT("proposal_request"));
    // The synthetic builder links these three fields before serialization.
    // Mutating a proposal must change them together, only in this copy.
    View->SetObjectField(TEXT("pending_proposal"), Issued);
    Payload->GetObjectField(TEXT("handler_payload"))->SetObjectField(TEXT("proposal_request"), Issued);
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    for (const auto& Row : {Root, View, Timing, Issued->GetObjectField(TEXT("context"))})
    { Row->SetStringField(TEXT("game_id"), GameId); }
    return true;
}

FString Projection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId)
{
    TSharedPtr<FJsonObject> Root;
    if (!Build(Test, Root, GameId)) { return {}; }
    Root->SetStringField(TEXT("session_id"), SessionId);
    return Serialize(Root.ToSharedRef());
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchBinding494Test,
    "Warhammer.LiveCore.Unit.Overwatch.Binding494", LiveSessionTestFlags)
bool FLiveCoreOverwatchBinding494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    using LiveCoreOverwatchTest::Shooter;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreOverwatchTest::Build(*this, Root, TEXT("game-1"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    {
        TSharedPtr<FJsonObject> Expected, Second;
        if (!LiveCoreOverwatchTest::BuildFromFixtures(*this, Expected, TEXT("game-2")) ||
            !LiveCoreOverwatchTest::Build(*this, Second, TEXT("game-2"))) { return false; }
        TestTrue(TEXT("Copied control matches a fresh build including all nulls and game identities"),
            Serialize(Second.ToSharedRef()).Equals(Serialize(Expected.ToSharedRef()), ESearchCase::CaseSensitive));
        const auto OtherView = Second->GetObjectField(TEXT("projection"));
        const auto OtherPayload = OtherView->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("payload"));
        const auto OtherIssued = OtherPayload->GetObjectField(TEXT("proposal_request"));
        TestTrue(TEXT("Only the current control shares its proposal"),
            OtherIssued != Issued && OtherIssued == OtherView->GetObjectField(TEXT("pending_proposal")) &&
            OtherIssued == OtherPayload->GetObjectField(TEXT("handler_payload"))->GetObjectField(TEXT("proposal_request")));
        OtherIssued->GetObjectField(TEXT("context"))->SetStringField(TEXT("game_id"), TEXT("mutated"));
        OtherView->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject()->SetNumberField(TEXT("command_points"), 99);
        if (!LiveCoreOverwatchTest::BuildFromFixtures(*this, Expected, TEXT("game-1")) ||
            !LiveCoreOverwatchTest::Build(*this, Second, TEXT("game-1"))) { return false; }
        const FString Original = Serialize(Expected.ToSharedRef());
        TestTrue(TEXT("Changing nested arrays and objects cannot change another control or its template"),
            Serialize(Root.ToSharedRef()).Equals(Original, ESearchCase::CaseSensitive) &&
            Serialize(Second.ToSharedRef()).Equals(Original, ESearchCase::CaseSensitive));
    }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    FLiveCoreStratagemReview Review;
    const FString Id = TEXT("use-overwatch-494");
    if (!TestTrue(TEXT("A single proposed shooter and the one CP price"), Read() && State.Overwatch &&
        !State.Counteroffensive && State.Options.IsEmpty() && State.PublicPoints && State.PublicPoints->CommandB == 1 &&
        ReviewableStratagem(State) && ReviewableStratagem(State)->UnitId.Equals(Shooter, ESearchCase::CaseSensitive) &&
        ReviewableStratagem(State)->Cost == 1 && Review.Begin(State) && Review.Matches(State) && !Review.Begin(State)))
    { return false; }
    const auto Old = State.Overwatch;
    Review.Cancel();
    TestTrue(TEXT("Cancel keeps both choices"), !Review.Matches(State) && !MakeStratagemDecline(State, *Old, Id).IsEmpty() &&
        Review.Begin(State) && State.AcceptedActionCount == 0);
    if (!TestTrue(TEXT("Same-revision refresh retires the reviewed offer"), Read() && State.Overwatch &&
        State.SessionRevision == Old->Revision && !Review.Matches(State) && MakeStratagemUse(State, *Old, Id).IsEmpty()))
    { return false; }
    Review.Cancel();
    const auto Current = State.Overwatch;
    const auto Copy = *Current;
    TestTrue(TEXT("Copied offer or unsafe command ID cannot act"), MakeStratagemUse(State, Copy, Id).IsEmpty() &&
        MakeStratagemUse(State, *Current, TEXT("bad id")).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Only B's exact revision and issued request in the command envelope"),
        E01::ReadCommandEnvelope(MakeStratagemUse(State, *Current, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == 83 &&
        Envelope.RequestId && Envelope.RequestId->Equals(TEXT("viewer-B:Rx.41"), ESearchCase::CaseSensitive) &&
        Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Envelope.ResultId &&
        Envelope.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Sent = Body->GetObjectField(TEXT("proposal"));
    const auto Target = Sent->GetObjectField(TEXT("target_binding"));
    TestTrue(TEXT("One friendly unit, no enemy, model ID or extra selection"),
        Body->Values.Num() == 1 && Sent->Values.Num() == 5 && Target->Values.Num() == 3 &&
        Sent->GetStringField(TEXT("proposal_kind")).Equals(TEXT("stratagem_target_binding"), ESearchCase::CaseSensitive) &&
        Sent->HasTypedField<EJson::Null>(TEXT("effect_selection")) &&
        Target->GetStringField(TEXT("target_kind")).Equals(TEXT("friendly_unit"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_player_id")).Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_unit_instance_id")).Equals(Shooter, ESearchCase::CaseSensitive));
    for (const TCHAR* Field : {TEXT("context"), TEXT("catalog_record")})
    {
        const auto Before = Issued->TryGetField(Field);
        const auto After = Sent->TryGetField(Field);
        TestTrue(TEXT("Forward the entire issued object"), Before && After && FJsonValue::CompareEqual(*Before, *After));
    }
    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Begin(Changed) && MakeStratagemUse(Changed, *Current, Id).IsEmpty());
    };
    Block(TEXT("Request"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Block(TEXT("Viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Block(TEXT("Session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Block(TEXT("Phase"), [](auto& S) { S.Phase = TEXT("battle / shooting"); });
    Block(TEXT("Revision"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Old balance"), [](auto& S) { ++S.PublicPoints->ProjectionVersion; });
    Block(TEXT("Wrong balance"), [](auto& S) { S.PublicPoints->CommandB = 0; });
    Block(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Unknown command"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Missing board"), [](auto& S) { S.Models.Reset(); });
    Block(TEXT("Second friendly unit"), [](auto& S)
    {
        for (auto& Model : S.Models)
        {
            if (Model.OwnerPlayerId == TEXT("player-b")) { Model.PlacedUnitId = TEXT("another-unit"); break; }
        }
    });

    auto OnlyDecline = [&]()
    {
        return Read() && State.Overwatch && !Review.Begin(State) && MakeStratagemUse(State, *State.Overwatch, Id).IsEmpty() &&
            !MakeStratagemDecline(State, *State.Overwatch, Id).IsEmpty();
    };
    const auto Catalog = Issued->GetObjectField(TEXT("catalog_record"));
    const auto Definition = Catalog->GetObjectField(TEXT("definition"));
    Definition->SetNumberField(TEXT("command_point_cost"), 2);
    TestTrue(TEXT("Different cost"), OnlyDecline());
    Definition->SetNumberField(TEXT("command_point_cost"), 1);
    const FString OriginalRecord = Catalog->GetStringField(TEXT("record_id"));
    Catalog->SetStringField(TEXT("record_id"), TEXT("other"));
    TestTrue(TEXT("Different catalog record"), OnlyDecline());
    Catalog->SetStringField(TEXT("record_id"), Definition->GetStringField(TEXT("source_id")));
    TestTrue(TEXT("The public source ID cannot replace the viewer record"), OnlyDecline());
    Catalog->SetStringField(TEXT("record_id"), OriginalRecord);
    const auto Context = Issued->GetObjectField(TEXT("context"));
    Context->SetArrayField(TEXT("eligible_unit_instance_ids"), {MakeShared<FJsonValueString>(Shooter)});
    TestTrue(TEXT("Unexpected context is never forwarded"), OnlyDecline());
    Context->RemoveField(TEXT("eligible_unit_instance_ids"));
    const auto Rows = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
        GetObjectField(TEXT("models_by_id"));
    const auto Own = Rows->GetObjectField(Shooter + TEXT(":core-intercessor-like:001"));
    Own->SetField(TEXT("rules_unit_instance_id"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("No physical ID fallback"), OnlyDecline());
    Own->SetStringField(TEXT("rules_unit_instance_id"), TEXT("army-alpha:scout-redeploy-unit"));
    TestTrue(TEXT("Mixed ownership"), OnlyDecline());
    Own->SetStringField(TEXT("rules_unit_instance_id"), Shooter);
    const auto Unit = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Shooter);
    Unit->SetStringField(TEXT("visible_status"), TEXT("hidden"));
    TestTrue(TEXT("Hidden card"), OnlyDecline());
    Unit->SetStringField(TEXT("visible_status"), TEXT("visible"));
    TestTrue(TEXT("Restored authoritative unit"), Read() && ReviewableStratagem(State));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("Wrong player"), Read() && !State.CurrentDecline() && !Review.Begin(State));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    for (const auto& Part : {UI->GetObjectField(TEXT("constraints")), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject()})
    { Part->SetStringField(TEXT("proposal_schema_ref"), TEXT("proposal-payload.schema.json#/$defs/stratagem_target_binding")); }
    TestTrue(TEXT("49.3 remains diagnostic even with the same catalog and board"),
        Read(ECoreProfile::Core493) && State.Overwatch && State.Overwatch->bDiagnostic && !State.Overwatch->Binding &&
        !Review.Begin(State) && MakeStratagemUse(State, *State.Overwatch, Id).IsEmpty());
    return true;
}

namespace LiveCoreHeroicTest
{
// Reuse the synthetic reaction envelope only. No target binding or movement is needed to decline.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    if (!LiveCoreOverwatchTest::Build(Test, Root, TEXT("game-1"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Parent = Payload->GetObjectField(TEXT("parent"));
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Rule = Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    const FString Window = TEXT("view-window-") + FString::ChrN(64, TEXT('b'));
    Pending->SetStringField(TEXT("request_id"), Request);
    Proposal->SetStringField(TEXT("request_id"), Request);
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Board->SetStringField(TEXT("request_id"), Request);
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    const auto Ref = MakeShared<FJsonObject>();
    Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
    Ref->SetStringField(TEXT("reference_id"), TEXT("submit_parameterized_payload"));
    Board->SetArrayField(TEXT("legal_candidate_refs"), {MakeShared<FJsonValueObject>(Ref)});
    View->SetStringField(TEXT("current_battle_phase"), TEXT("charge"));
    for (const auto& Part : {Parent, Timing, Descriptor, Context, Rule->GetObjectField(TEXT("timing"))})
    { Part->SetStringField(TEXT("phase"), TEXT("charge")); }
    Parent->SetStringField(TEXT("step"), TEXT("charge_phase_end_reactions"));
    Timing->SetStringField(TEXT("window_id"), Window);
    Descriptor->SetStringField(TEXT("descriptor_id"), TEXT("core-heroic-intervention-end-opponent-charge"));
    Descriptor->SetStringField(TEXT("source_rule_id"), TEXT("core:heroic-intervention"));
    Descriptor->SetStringField(TEXT("source_step"), TEXT("charge_phase_end_reactions"));
    Descriptor->SetObjectField(TEXT("metadata"), Trigger);
    Context->SetStringField(TEXT("timing_window_id"), Window);
    Trigger->SetStringField(TEXT("trigger_window"), TEXT("end_opponent_charge_phase"));
    Trigger->SetStringField(TEXT("timing_window_id"), Window);
    Trigger->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    Trigger->SetStringField(TEXT("reacting_player_id"), TEXT("player-b"));
    Rule->SetStringField(TEXT("stratagem_id"), TEXT("heroic-intervention"));
    Rule->SetStringField(TEXT("name"), TEXT("Heroic Intervention"));
    Rule->SetStringField(TEXT("handler_id"), TEXT("core:heroic-intervention"));
    Rule->SetStringField(TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:heroic-intervention"));
    Rule->SetStringField(TEXT("when_descriptor"), TEXT("end of the opponent charge phase"));
    Rule->SetStringField(TEXT("target_descriptor"), TEXT("one friendly unengaged unit within 12 inches of enemy units; ")
        TEXT("vehicles must be character or walker units"));
    Rule->SetStringField(TEXT("effect_descriptor"), TEXT("resolve a charge using Leap to Defend or the +1CP Into the Fray mode"));
    Rule->GetObjectField(TEXT("target_spec"))->SetStringField(TEXT("target_policy_id"), TEXT("heroic_intervention_unit"));
    TSharedPtr<FJsonObject> Effects;
    E01::FReadError Error;
    if (!Test.TestTrue(TEXT("Synthetic Heroic modes"), E01::ParseObject(TEXT(R"({"modes":[
        {"mode":"leap_to_defend","additional_command_point_cost":0},
        {"mode":"into_the_fray","additional_command_point_cost":1}]})"), Effects, Error))) { return false; }
    Rule->SetObjectField(TEXT("effect_payload"), Effects);
    return true;
}
}

namespace LiveCoreHeroicTest
{
// Combine two synthetic controls. Deliberately unrelated unit and model IDs
// prevent fixture names, the first friendly model or the Lord from choosing the target.
bool BuildPaid(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    TSharedPtr<FJsonObject> Pair;
    if (!Build(Test, Root) || !LiveCoreChargePairTest::Build(Test, Pair)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Window = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("reaction_window"));
    const auto Timing = Window->GetObjectField(TEXT("timing_window"));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Issued->GetObjectField(TEXT("context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    Issued->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    Context->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Window->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-a"))});
    Trigger->SetStringField(TEXT("reacting_player_id"), TEXT("player-a"));
    for (const auto& Row : {View, Timing, Context, Trigger})
    { Row->SetStringField(TEXT("active_player_id"), TEXT("player-b")); }
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Ledger->AsObject()->SetNumberField(TEXT("command_points"), 2); }

    for (const TCHAR* Key : {TEXT("battlefield_view"), TEXT("unit_display_by_id"), TEXT("model_display_by_id")})
    { View->SetObjectField(Key, Pair->GetObjectField(TEXT("projection"))->GetObjectField(Key)); }
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    BoardUI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    BoardUI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    auto Ref = MakeShared<FJsonObject>();
    Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
    Ref->SetStringField(TEXT("reference_id"), TEXT("submit_parameterized_payload"));
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {MakeShared<FJsonValueObject>(Ref)});
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    for (const TCHAR* Id : {TEXT("m1"), TEXT("m2"), TEXT("m5")})
    {
        const auto Model = Models->GetObjectField(Id);
        const auto Unit = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Model->GetStringField(TEXT("unit_instance_id")));
        const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Id);
        const bool bHero = FString(Id) == TEXT("m2");
        if (bHero)
        {
            Model->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
            Unit->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
        }
        for (const auto& Row : {Unit, Card})
        { Row->SetStringField(TEXT("datasheet_id"), bHero ? TEXT("000002622") : TEXT("000002642")); }
        Card->SetNumberField(TEXT("starting_wounds"), bHero ? 5 : 24);
        Card->SetNumberField(TEXT("wounds_remaining"), bHero ? 5 : 24);
    }
    return true;
}

FString PaidProjection(FAutomationTestBase& Test, const FString& SessionId, const FString& GameId)
{
    TSharedPtr<FJsonObject> Root;
    if (!BuildPaid(Test, Root)) { return {}; }
    Root->SetStringField(TEXT("session_id"), SessionId);
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Payload = View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("payload"));
    const auto Timing = Payload->GetObjectField(TEXT("reaction_window"))->GetObjectField(TEXT("timing_window"));
    const auto Context = View->GetObjectField(TEXT("pending_proposal"))->GetObjectField(TEXT("context"));
    for (const auto& Row : {Root, View, Timing, Context})
    { Row->SetStringField(TEXT("game_id"), GameId); }
    return Serialize(Root.ToSharedRef());
}
}

namespace LiveCoreHeroicTest
{
// Synthetic next delivery based on the previous three-card reaction. Unit and
// model identifiers are intentionally unrelated and both Lords share a sheet.
bool Single(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    if (!BuildPaid(Test, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const auto Ref = Board->GetArrayField(TEXT("legal_candidate_refs"))[0]->AsObject();
    auto Str = [](const TCHAR* Id) { return MakeShared<FJsonValueString>(FString(Id)); };
    View->SetArrayField(TEXT("player_ids"), {Str(TEXT("player-a")), Str(TEXT("player-b"))});
    for (const auto& Row : {Root, View}) { Row->SetStringField(TEXT("projection_state_hash"), FString::ChrN(64, TEXT('c'))); }
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    Pending->SetStringField(TEXT("decision_type"), TEXT("select_charging_unit"));
    Pending->SetBoolField(TEXT("is_parameterized"), false);
    for (const auto& Row : {Pending, Board}) { Row->SetStringField(TEXT("request_id"), TEXT("choose")); }
    Ref->SetStringField(TEXT("reference_id"), TEXT("sentinel"));
    UI->SetStringField(TEXT("submission_kind"), TEXT("finite"));
    UI->SetField(TEXT("proposal_kind"), MakeShared<FJsonValueNull>());
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("sentinel"))});
    Limits->SetArrayField(TEXT("entity_kinds"), {Str(TEXT("unit"))});
    Limits->SetStringField(TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json"));
    Variant->SetStringField(TEXT("variant_id"), TEXT("finite_option"));
    for (const auto& Row : {Limits, Variant}) { Row->SetField(TEXT("proposal_schema_ref"), MakeShared<FJsonValueNull>()); }
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Data;
    if (!Test.TestTrue(TEXT("Synthetic Charge and debit"), E01::ParseObject(TEXT(R"({
        "scope":{"active_player_id":"player-a","phase":"charge","battle_round":1,"game_id":"game-1"},
        "option":{"option_id":"sentinel","label":"Offered hero","payload":{
            "submission_kind":"select_charging_unit","unit_instance_id":"sentinel","take_to_the_skies":false,
            "flight_penalty_inches":0,"flying_model_instance_ids":[],"active_player_id":"player-a",
            "phase":"charge","game_id":"game-1","battle_round":1,"eligibility_context":{
                "player_id":"player-a","unit_instance_id":"sentinel","battle_round":1,"ineligible_reason":null,
                "target_candidates":[{"target_unit_instance_id":"carrier","is_legal":true,
                    "closest_distance_inches":3.96,"violation_code":null}]}}},
        "use":{"handler_id":"core:heroic-intervention","source_id":"gw-11e-core-stratagems:core:heroic-intervention",
            "stratagem_id":"heroic-intervention","selected_option_id":"submit_parameterized_payload",
            "phase":"charge","battle_round":1,"player_id":"player-a","active_player_id":"player-b",
            "request_id":"previous","result_id":"paid","command_point_cost":2,"effects_resolved":true,
            "command_point_modifier_ids":[],"command_point_modifier_source_ids":[],"unresolved_reason":null,
            "use_id":"use","command_point_transaction_id":"tx","effect_selection":{"mode":"into_the_fray"},
            "targeted_unit_instance_ids":["sentinel"],"affected_unit_instance_ids":["sentinel"],
            "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"sentinel"}},
        "tx":{"transaction_id":"tx","source_kind":"stratagem_spend","source_id":"use","amount":-2,
            "battle_round":1,"player_id":"player-a","cap_exempt":false}
    })"), Data, Error))) { return false; }
    Pending->SetObjectField(TEXT("payload"), Data->GetObjectField(TEXT("scope")));
    Pending->SetArrayField(TEXT("options"), {Data->TryGetField(TEXT("option"))});
    View->SetArrayField(TEXT("public_stratagem_use_records"), {Data->TryGetField(TEXT("use"))});
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        if (Ledger->AsObject()->GetStringField(TEXT("player_id")) != TEXT("player-a")) { continue; }
        Ledger->AsObject()->SetNumberField(TEXT("command_points"), 0);
        Ledger->AsObject()->SetArrayField(TEXT("transactions"), {Data->TryGetField(TEXT("tx"))});
    }
    return true;
}

bool ReadSingle(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State, const FString& Viewer = TEXT("player-a"),
    LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494)
{
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    return LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State,
        Error, Viewer, TEXT("game-1"), nullptr, nullptr, Profile);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingleFocusTest,
    "Warhammer.LiveCore.Unit.Charge.HeroicSingleFocus494", LiveSessionTestFlags)
bool FLiveCoreHeroicSingleFocusTest::RunTest(const FString&)
{
    using namespace LiveCoreHeroicTest;
    using namespace Warhammer::LiveCore;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!Single(*this, Root) || !TestTrue(TEXT("Only the issued hero with no completion"),
        ReadSingle(Root, State) && State.CurrentHeroicCharge() && State.Options.Num() == 1 &&
        State.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN B   /   ACT A") &&
        State.HasAvailableOption(TEXT("sentinel")) && !State.HasAvailableOption(TEXT("complete_charge_phase")) &&
        State.FiniteOptionLabel(0) == TEXT("Offered hero") && State.HeroicCharge->TargetId == TEXT("carrier"))) { return false; }
    const auto Members = FocusMembers(State, 0);
    if (!TestTrue(TEXT("Exactly one model for the hero"), Members.Num() == 1 &&
        State.Models[Members[0]].Id == TEXT("m2"))) { return false; }
    for (int32 I = 0; I < State.Models.Num(); ++I)
    {
        TestEqual(TEXT("Neither Lord focuses the issued option"), FocusForModel(State, I), I == Members[0] ? 0 : INDEX_NONE);
    }
    auto Stale = [&](const TCHAR* Label, auto Edit)
    {
        auto Copy = State;
        Edit(Copy);
        TestTrue(Label, !Copy.CurrentHeroicCharge() && !Copy.HasAvailableOption(TEXT("sentinel")) &&
            Copy.FiniteOptionLabel(0).IsEmpty() && FocusMembers(Copy, 0).IsEmpty());
    };
    Stale(TEXT("New delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Stale(TEXT("New revision"), [](auto& S) { ++S.SessionRevision; });
    Stale(TEXT("Same ID in another session"), [](auto& S) { S.SessionId += TEXT("x"); });
    Stale(TEXT("Viewer switch"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Stale(TEXT("Request case"), [](auto& S) { S.RequestId = TEXT("CHOOSE"); });
    Stale(TEXT("Option case"), [](auto& S) { S.Options[0].Id = TEXT("Sentinel"); });
    Stale(TEXT("Lost binding"), [](auto& S) { S.HeroicCharge.Reset(); });
    Stale(TEXT("Own Lord substituted"), [](auto& S) { S.Options[0].OfferedUnit->ModelIds[0] = TEXT("m1"); });
    Stale(TEXT("Model identity changed"), [&](auto& S) { S.Models[Members[0]].Id = TEXT("m3"); });
    Stale(TEXT("Stale payment"), [](auto& S) { S.PublicPoints->CommandA = 2; });
    Stale(TEXT("Uncertain outcome"), [](auto& S) { S.bUnknown = true; });
    Stale(TEXT("Pending handoff"), [](auto& S) { S.bHandoffPending = true; });
    const auto Held = State.HeroicCharge;
    State.HeroicChargeRoll.Emplace();
    TestTrue(TEXT("Same revision delivered afresh invalidates the previous offer and result"),
        ReadSingle(Root, State) && State.CurrentHeroicCharge() && State.HeroicCharge != Held && !State.HeroicChargeRoll);
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Presentation reset"), !State.HeroicCharge && !State.HeroicChargeRoll && State.Options.IsEmpty());
    Root->GetObjectField(TEXT("projection"))->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits on B's own turn"), ReadSingle(Root, State, TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.HeroicCharge &&
        State.PlayerHeader() == TEXT("PLAYER B   /   R1   /   TURN B   /   ACT A") &&
        !State.HeroicChargeRoll && State.Options.IsEmpty() && FocusMembers(State, 0).IsEmpty());
    Root->GetObjectField(TEXT("projection"))->SetArrayField(TEXT("public_stratagem_use_records"), {});
    TestTrue(TEXT("No separate active-player scope without payment"), ReadSingle(Root, State, TEXT("player-b")) &&
        State.PlayerHeader() == TEXT("PLAYER B") && !State.BattleTurn && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingleAuthorityTest,
    "Warhammer.LiveCore.Unit.Charge.HeroicSingleAuthority494", LiveSessionTestFlags)
bool FLiveCoreHeroicSingleAuthorityTest::RunTest(const FString&)
{
    using namespace LiveCoreHeroicTest;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!Single(*this, Root) || !ReadSingle(Root, State) || !State.CurrentHeroicCharge()) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Data = Pending->GetArrayField(TEXT("options"))[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Use = View->GetArrayField(TEXT("public_stratagem_use_records"))[0]->AsObject();
    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, ReadSingle(Root, State) && !State.HeroicCharge && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedHeroicCharge);
        Row->SetField(Key, Original);
    };
    auto Str = [](const TCHAR* Id) { return MakeShared<FJsonValueString>(FString(Id)); };
    Block(TEXT("Turn and actor swapped"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Conflicting outer phase"), View, TEXT("current_battle_phase"), Str(TEXT("fight")));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TestTrue(TEXT("A paid unit cannot become an ordinary choice for B"),
        ReadSingle(Root, State, TEXT("player-b")) && State.Options.IsEmpty() && !State.HeroicCharge &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedHeroicCharge);
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Block(TEXT("Wrong choice family"), Pending, TEXT("decision_type"), Str(TEXT("select_movement_unit")));
    Block(TEXT("Wrong local scope"), Pending->GetObjectField(TEXT("payload")), TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong acting unit"), Data, TEXT("unit_instance_id"), Str(TEXT("Alpha")));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Hero = Models->TryGetField(TEXT("m2"));
    Models->RemoveField(TEXT("m2"));
    TestTrue(TEXT("Missing model cannot bypass the payment and board check"),
        !ReadSingle(Root, State) || (State.Options.IsEmpty() && !State.HeroicCharge));
    Models->SetField(TEXT("m2"), Hero);
    Block(TEXT("Wrong target"), Data->GetObjectField(TEXT("eligibility_context"))->GetArrayField(TEXT("target_candidates"))[0]->AsObject(),
        TEXT("target_unit_instance_id"), Str(TEXT("Alpha")));
    Block(TEXT("Missing confirmation"), UI, TEXT("submission_variants"), MakeShared<FJsonValueNull>());
    Block(TEXT("Wrong board ref"), View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))
        ->GetArrayField(TEXT("legal_candidate_refs"))[0]->AsObject(), TEXT("reference_id"), Str(TEXT("m2")));
    Block(TEXT("Stale round"), Data, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Flight"), Data, TEXT("take_to_the_skies"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Unrelated spend"), Use, TEXT("command_point_transaction_id"), Str(TEXT("different")));
    Block(TEXT("Wrong cost"), Use, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Wrong handler"), Use, TEXT("handler_id"), Str(TEXT("core:fire-overwatch")));
    Block(TEXT("Other mode"), Use->GetObjectField(TEXT("effect_selection")), TEXT("mode"), Str(TEXT("leap_to_defend")));
    Block(TEXT("Friendly Lord"), Use->GetObjectField(TEXT("target_binding")), TEXT("target_unit_instance_id"), Str(TEXT("Alpha")));
    Block(TEXT("Wrong card"), View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m2")),
        TEXT("datasheet_id"), Str(TEXT("000002642")));
    Block(TEXT("No spend"), View, TEXT("public_stratagem_use_records"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    TestTrue(TEXT("The unchanged profile keeps the ordinary finite route"),
        ReadSingle(Root, State, TEXT("player-a"), LiveCoreProtocol::ECoreProfile::Core493) && !State.HeroicCharge &&
        !State.BattleTurn && State.Options.Num() == 1 && !State.Options[0].OfferedUnit && State.Options[0].bAvailable);
    auto Ordinary = [&](const TCHAR* Label)
    {
        TestTrue(Label, ReadSingle(Root, State) && !State.HeroicCharge &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 1 && !State.Options[0].bRequiresHeroicCharge &&
            State.HasAvailableOption(TEXT("sentinel")) && State.FiniteOptionLabel(0) == TEXT("Offered hero"));
    };
    auto SetSpend = [&](const TCHAR* Mode, int32 Cost)
    {
        Use->GetObjectField(TEXT("effect_selection"))->SetStringField(TEXT("mode"), Mode);
        Use->SetNumberField(TEXT("command_point_cost"), Cost);
        for (const auto& Row : View->GetArrayField(TEXT("public_command_point_ledgers")))
        {
            const auto Ledger = Row->AsObject();
            if (Ledger->GetStringField(TEXT("player_id")) != TEXT("player-a")) { continue; }
            Ledger->SetNumberField(TEXT("command_points"), 2 - Cost);
            Ledger->GetArrayField(TEXT("transactions"))[0]->AsObject()->SetNumberField(TEXT("amount"), -Cost);
        }
    };
    SetSpend(TEXT("leap_to_defend"), 1);
    Ordinary(TEXT("A separate Leap to Defend stays selectable"));
    SetSpend(TEXT("into_the_fray"), 2);
    auto SetSheet = [&](const TCHAR* Sheet, int32 Wounds)
    {
        const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m2"));
        Card->SetNumberField(TEXT("starting_wounds"), Wounds);
        Card->SetNumberField(TEXT("wounds_remaining"), Wounds);
        Card->SetStringField(TEXT("datasheet_id"), Sheet);
        View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("sentinel"))->SetStringField(TEXT("datasheet_id"), Sheet);
    };
    SetSheet(TEXT("000002642"), 24);
    Ordinary(TEXT("A different issued unit keeps its original choice"));
    const auto Ground = Pending->GetArrayField(TEXT("options"))[0];
    const auto Flight = MakeShared<FJsonObject>();
    const auto FlightData = MakeShared<FJsonObject>();
    const TCHAR* FlightId = TEXT("sentinel:take_to_the_skies");
    const auto Constraints = UI->GetObjectField(TEXT("constraints"));
    Data->SetArrayField(TEXT("flying_model_instance_ids"), {Str(TEXT("m2"))});
    FlightData->Values = Data->Values;
    FlightData->SetBoolField(TEXT("take_to_the_skies"), true);
    FlightData->SetNumberField(TEXT("flight_penalty_inches"), 2);
    Flight->SetStringField(TEXT("option_id"), FlightId);
    Flight->SetStringField(TEXT("label"), TEXT("Take to the Skies"));
    Flight->SetObjectField(TEXT("payload"), FlightData);
    Pending->SetArrayField(TEXT("options"), {Ground, MakeShared<FJsonValueObject>(Flight)});
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("sentinel")), Str(FlightId)});
    TestTrue(TEXT("A matching ground and flight pair retains both finite choices"),
        ReadSingle(Root, State) && !State.HeroicCharge && State.Options.Num() == 2 &&
        State.HasAvailableOption(TEXT("sentinel")) && State.HasAvailableOption(FlightId));
    Block(TEXT("Flight pair with different model lists"), FlightData, TEXT("flying_model_instance_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("m3"))}));
    Constraints->SetArrayField(TEXT("candidate_option_ids"), {Str(TEXT("sentinel"))});
    Pending->SetArrayField(TEXT("options"), {Ground});
    Data->SetArrayField(TEXT("flying_model_instance_ids"), {});
    SetSheet(TEXT("000002622"), 5);
    const auto Earlier = MakeShared<FJsonObject>();
    Earlier->SetStringField(TEXT("use_id"), TEXT("earlier"));
    Earlier->SetStringField(TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:fire-overwatch"));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Earlier), MakeShared<FJsonValueObject>(Use)});
    Ordinary(TEXT("A different stratagem history preserves the ordinary route"));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Use)});
    TestTrue(TEXT("The original scope still binds"), ReadSingle(Root, State) && State.CurrentHeroicCharge());
    for (const auto& Row : {View, Pending->GetObjectField(TEXT("payload")), Data, Data->GetObjectField(TEXT("eligibility_context"))})
    { Row->SetNumberField(TEXT("battle_round"), 2); }
    View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    Ordinary(TEXT("A Movement interruption is independent of earlier Charge uses"));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("charge"));
    Use->SetNumberField(TEXT("battle_round"), 2);
    Ordinary(TEXT("A later interruption keeps its original choice"));
    return true;
}

namespace LiveCoreHeroicTest
{
bool CheckRoll(FAutomationTestBase& Test, bool bTarget)
{
    using namespace LiveCoreAttackOutcome;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!Single(Test, Root) || !ReadSingle(Root, State) || !State.CurrentHeroicCharge()) { return false; }
    const auto Request = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    for (const TCHAR* Key : {TEXT("interaction"), TEXT("schema_version"), TEXT("is_parameterized")}) { Request->RemoveField(Key); }
    const auto Data = Request->GetArrayField(TEXT("options"))[0]->AsObject()->GetObjectField(TEXT("payload"));
    FChoice Choice;
    Choice.RequestDigest = State.HeroicCharge->RequestDigest;
    Choice.OptionId = State.HeroicCharge->UnitId;
    Choice.HeroicTargetId = State.HeroicCharge->TargetId;
    FRange Range{State.SessionId, TEXT("game-1"), TEXT("player-a"), TEXT("from"), TEXT("to"), TEXT("hash"), 20, 0};
    E01::FReadError Error;
    TSharedPtr<FJsonObject> Batch;
    // Change the input faces, raw total and Core-issued capped value separately.
    FString Wire = TEXT(R"({
        "result":{"actor_id":"player-a","request_id":"choose","result_id":"chosen",
            "decision_type":"select_charging_unit","selected_option_id":"sentinel"},
        "selected":{"active_player_id":"player-a","game_id":"game-1","battle_round":1,"phase":"charge",
            "source_decision_request_id":"choose","source_decision_result_id":"chosen","unit_instance_id":"sentinel"},
        "spec":{"actor_id":"player-a","roll_type":"charge_roll","expression":{"quantity":2,"sides":6,"modifier":0}},
        "source":{"request_id":"distance","player_id":"player-a","unit_instance_id":"sentinel","game_id":"game-1",
            "battle_round":1,"source_decision_request_id":"choose","source_decision_result_id":"chosen",
            "take_to_the_skies":false,"roll_modifiers":[]},
        "original":{"roll_id":"die","source":"rng","values":[@faces],"total":@sum},
        "dice":{"current_values":[@faces],"current_total":@sum,"rerolls":[],"result_override":null},
        "modified":{"unmodified":{"roll_type":"charge_roll","roll_id":"die","component_values":[@faces],
            "result_override":null,"value":@sum},"intrinsic_offset":0,"modifiers":[],"applied_modifier_ids":[],
            "unbounded_value":@sum,"modified_value":@sum,"final_value":@sum},
        "budget":{"roll_limit":{"source_id":"gw-11e-core-stratagems:core:heroic-intervention","maximum":6},
            "maximum_distance_inches":@value,"distance_modifiers":[]},
        "roll":{"status":"@status","move_available":@move,"value":@value,"reachable_target_distances_inches":{@enemy}},
        "resolution":{"phase_body_status":"@status","charge_move_available":@move,"maximum_distance_inches":@value,
            "charge_roll_modifiers":[],"phase":"charge","unit_instance_id":"sentinel",
            "reachable_target_unit_instance_ids":[@ids],"reachable_target_distances_inches":{@enemy}},
        "reaction":{"parent_phase":"charge","parent_step":"charge_phase_end_reactions"},
        "phase":{"active_player_id":"player-a","battle_round":1,"selected_unit_ids":["sentinel"]},
        "charge":{"unit_instance_id":"sentinel","phase":"charge","game_id":"game-1","battle_round":1,
            "reachable_target_distances_inches":{@enemy}},
        "blessings":{"phase":"command","game_id":"game-1","battle_round":2},
        "completed":{"game_id":"game-1","battle_round":1,"active_player_id":"player-b",
            "phase":"charge","phase_body_status":"charge_phase_complete"},
        "notice":{"game_id":"game-1","actor_id":"player-a","request_id":"next","battle_round":2,
            "decision_type":"select_faction_rule_battle_round_option"},
        "delta":{"schema_version":"event-delta-v6-viewer-identities","visibility_role":"player","game_id":"game-1",
            "supplied_cursor":"from","next_cursor":"to","from_revision":20,"projection_state_hash":"hash","has_more":false,
            "resync_required":false,"resync_reason":null,"command_id":null}
    })");
    Wire.ReplaceInline(TEXT("@faces"), bTarget ? TEXT("5,4") : TEXT("1,2"));
    Wire.ReplaceInline(TEXT("@sum"), bTarget ? TEXT("9") : TEXT("3"));
    Wire.ReplaceInline(TEXT("@value"), bTarget ? TEXT("6") : TEXT("3"));
    Wire.ReplaceInline(TEXT("@move"), bTarget ? TEXT("true") : TEXT("false"));
    Wire.ReplaceInline(TEXT("@status"), bTarget ? TEXT("move_pending") : TEXT("no_move_possible"));
    Wire.ReplaceInline(TEXT("@ids"), bTarget ? TEXT(R"("carrier")") : TEXT(""));
    Wire.ReplaceInline(TEXT("@enemy"), bTarget ? TEXT(R"("carrier":3.96)") : TEXT(""));
    if (!Test.TestTrue(TEXT("Synthetic Charge trace"), E01::ParseObject(Wire, Batch, Error))) { return false; }
    auto Get = [&](const TCHAR* Key) { return Batch->GetObjectField(Key); };
    const auto Record = MakeShared<FJsonObject>();
    Record->SetObjectField(TEXT("request"), Request);
    Record->SetObjectField(TEXT("result"), Get(TEXT("result")));
    Get(TEXT("result"))->SetObjectField(TEXT("payload"), Data);
    const auto Reaction = Get(TEXT("reaction"));
    Reaction->SetObjectField(TEXT("decision_record"), Record);
    const auto Roll = Get(TEXT("roll"));
    const auto Source = Get(TEXT("source"));
    const auto Original = Get(TEXT("original"));
    const auto Dice = Get(TEXT("dice"));
    for (const auto& Part : {Source, Original}) { Part->SetObjectField(TEXT("spec"), Get(TEXT("spec"))); }
    Dice->SetObjectField(TEXT("original_result"), Original);
    Roll->SetObjectField(TEXT("request"), Source);
    Roll->SetObjectField(TEXT("roll_state"), Dice);
    const auto Start = MakeShared<FJsonObject>();
    Start->SetObjectField(TEXT("charge_roll_request"), Source);
    Start->SetObjectField(TEXT("charge_roll_state"), Dice);
    const auto Budget = Get(TEXT("budget"));
    for (const auto& Part : {Budget, Roll}) { Part->SetObjectField(TEXT("modified_roll"), Get(TEXT("modified"))); }
    Roll->SetObjectField(TEXT("movement_budget"), Budget);
    const auto Resolution = Get(TEXT("resolution"));
    Resolution->SetObjectField(TEXT("roll_result"), Roll);
    const auto Next = MakeShared<FJsonObject>();
    Next->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    Next->SetStringField(TEXT("request_id"), TEXT("next"));
    Next->SetStringField(TEXT("decision_type"), bTarget ? TEXT("select_charge_targets") : TEXT("select_faction_rule_battle_round_option"));
    Next->SetArrayField(TEXT("options"), {MakeShared<FJsonValueString>(TEXT("pending"))});
    Next->SetObjectField(TEXT("payload"), Get(bTarget ? TEXT("charge") : TEXT("blessings")));
    TArray<TSharedPtr<FJsonValue>> Events;
    auto Add = [&](const TCHAR* Kind, const TSharedPtr<FJsonObject>& Payload)
    {
        auto Event = MakeShared<FJsonObject>();
        Event->SetStringField(TEXT("event_id"), FString::Printf(TEXT("E%d"), Events.Num()));
        Event->SetNumberField(TEXT("sequence_number"), 21 + Events.Num());
        Event->SetStringField(TEXT("event_type"), Kind);
        Event->SetObjectField(TEXT("payload"), Payload);
        Events.Add(MakeShared<FJsonValueObject>(Event));
    };
    Add(TEXT("decision_recorded"), Record);
    Add(TEXT("charging_unit_selected"), Get(TEXT("selected")));
    Add(TEXT("dice_rolled"), Original);
    Add(TEXT("charge_roll_started"), Start);
    Add(TEXT("charge_roll_resolved"), Resolution);
    if (bTarget)
    {
        Get(TEXT("charge"))->SetObjectField(TEXT("charge_roll"), Roll);
        Get(TEXT("charge"))->SetObjectField(TEXT("movement_budget"), Budget);
        Reaction->SetStringField(TEXT("next_request_id"), TEXT("next"));
        Add(TEXT("charge_move_required"), Resolution);
        Add(TEXT("decision_requested"), Next);
        Add(TEXT("reaction_window_continued"), Reaction);
    }
    else
    {
        auto End = MakeShared<FJsonObject>();
        auto Parent = MakeShared<FJsonObject>();
        const auto Limit = Budget->GetObjectField(TEXT("roll_limit"));
        Parent->SetField(TEXT("source_id"), Limit->TryGetField(TEXT("source_id")));
        Parent->SetStringField(TEXT("unit_instance_id"), TEXT("sentinel"));
        Parent->SetObjectField(TEXT("roll_limit"), Limit);
        End->SetObjectField(TEXT("source"), Parent);
        End->SetObjectField(TEXT("resolved_charge_phase"), Get(TEXT("phase")));
        auto Distance = MakeShared<FJsonObject>();
        Distance->SetObjectField(TEXT("roll_result"), Roll);
        Get(TEXT("phase"))->SetArrayField(TEXT("distance_states"), {MakeShared<FJsonValueObject>(Distance)});
        Add(TEXT("charge_no_move_possible"), Resolution);
        Add(TEXT("reaction_window_resolved"), Reaction);
        Add(TEXT("reaction_parent_resumed"), Reaction);
        Add(TEXT("interrupted_charge_completed"), End);
        Add(TEXT("charge_phase_completed"), Get(TEXT("completed")));
        Add(TEXT("battle_phase_completed"), MakeShared<FJsonObject>());
        Add(TEXT("decision_requested"), Next);
        Add(TEXT("battle_round_start_faction_rule_requested"), Get(TEXT("notice")));
    }
    Range.ToRevision = 20 + Events.Num();
    const auto Delta = Get(TEXT("delta"));
    Delta->SetStringField(TEXT("session_id"), State.SessionId);
    Delta->SetArrayField(TEXT("events"), Events);
    Delta->SetNumberField(TEXT("to_revision"), Range.ToRevision);
    const auto Digest = DecisionDigest(Next);
    auto Read = [&]() { return ReadHeroicCharge(Serialize(Delta.ToSharedRef()), Range, Choice, Digest, bTarget); };
    const auto Out = Read();
    Test.TestTrue(TEXT("Only the freshly resolved roll and its issued value"), Out && Out->UnitId == TEXT("sentinel") &&
        Out->First == (bTarget ? 5 : 1) && Out->Second == (bTarget ? 4 : 2) && Out->Value == (bTarget ? 6 : 3) &&
        Out->bMoveAvailable == bTarget);
    Range.Viewer = TEXT("player-b");
    Test.TestFalse(TEXT("No history across handoff"), Read().IsSet());
    Range.Viewer = TEXT("player-a");
    Choice.HeroicTargetId = TEXT("Alpha");
    Test.TestFalse(TEXT("Different candidate"), Read().IsSet());
    Choice.HeroicTargetId = TEXT("carrier");
    Test.TestFalse(TEXT("Different next decision"), ReadHeroicCharge(Serialize(Delta.ToSharedRef()), Range,
        Choice, TEXT("other"), bTarget).IsSet());
    Source->SetStringField(TEXT("source_decision_result_id"), TEXT("other"));
    Test.TestFalse(TEXT("Another result"), Read().IsSet());
    Source->SetStringField(TEXT("source_decision_result_id"), TEXT("chosen"));
    Budget->GetObjectField(TEXT("roll_limit"))->SetNumberField(TEXT("maximum"), 5);
    Test.TestFalse(TEXT("Wrong cap"), Read().IsSet());
    Budget->GetObjectField(TEXT("roll_limit"))->SetNumberField(TEXT("maximum"), 6);
    Roll->SetBoolField(TEXT("move_available"), !bTarget);
    Test.TestFalse(TEXT("Conflicting move status"), Read().IsSet());
    Roll->SetBoolField(TEXT("move_available"), bTarget);
    Delta->SetBoolField(TEXT("has_more"), true);
    Test.TestFalse(TEXT("Partial history"), Read().IsSet());
    Delta->SetBoolField(TEXT("has_more"), false);
    Test.TestTrue(TEXT("Original evidence restored"), Read().IsSet());
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingleMoveTest,
    "Warhammer.LiveCore.Unit.Charge.HeroicSingleMovePending494", LiveSessionTestFlags)
bool FLiveCoreHeroicSingleMoveTest::RunTest(const FString&) { return LiveCoreHeroicTest::CheckRoll(*this, true); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicSingleMissTest,
    "Warhammer.LiveCore.Unit.Charge.HeroicSingleMiss494", LiveSessionTestFlags)
bool FLiveCoreHeroicSingleMissTest::RunTest(const FString&) { return LiveCoreHeroicTest::CheckRoll(*this, false); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFray494Test,
    "Warhammer.LiveCore.Unit.Charge.IntoTheFray494", LiveSessionTestFlags)
bool FLiveCoreFray494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreHeroicTest::BuildPaid(*this, Root)) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("No 49.3 or unpinned use"), Read(ECoreProfile::Core493) && !Review.BeginIntoTheFray(State) &&
        !Read(ECoreProfile::Invalid) && !Review.BeginIntoTheFray(State))) { return false; }
    if (!TestTrue(TEXT("Only A's current rules unit and 1 + 1 CP proposal alongside the free response"),
        Read() && CanDeclineHeroic(State) && !ReviewableStratagem(State) && ReviewableIntoTheFray(State) &&
        ReviewableIntoTheFray(State)->UnitId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
        ReviewableIntoTheFray(State)->Cost == 2 && Review.Begin(State) && !Review.MatchesIntoTheFray(State) &&
        !Review.BeginIntoTheFray(State) && Review.Matches(State))) { return false; }
    Review.Cancel();
    const auto Previous = State.HeroicIntervention;
    const FString Id = TEXT("use-heroic-494");
    TestTrue(TEXT("A paid review cannot become a decline"), Review.BeginIntoTheFray(State) &&
        !Review.Begin(State) && !Review.BeginIntoTheFray(State) && Review.Matches(State) && Review.MatchesIntoTheFray(State));
    Review.Cancel();
    if (!TestTrue(TEXT("Cancel spends nothing and a repeated delivery requires another review"),
        !Review.Matches(State) && State.AcceptedActionCount == 0 && State.PublicPoints->CommandA == 2 &&
        Review.BeginIntoTheFray(State) && Read() && CanDeclineHeroic(State) && State.SessionRevision == Previous->Revision &&
        !Review.Matches(State) && MakeIntoTheFray(State, *Previous, Id).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Offer = State.HeroicIntervention;
    const auto Copy = *Offer;
    TestTrue(TEXT("No copied request, unsafe id or generic paid fallback"), MakeIntoTheFray(State, Copy, Id).IsEmpty() &&
        MakeIntoTheFray(State, *Offer, TEXT("bad id")).IsEmpty() && MakeStratagemUse(State, *Offer, Id).IsEmpty());
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("No paid fields in the free decline"),
        E01::ReadCommandEnvelope(MakeStratagemDecline(State, *Offer, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"))->Values.Num() == 1)) { return false; }
    if (!TestTrue(TEXT("Paid command uses the delivered request and viewer revision"),
        Review.BeginIntoTheFray(State) &&
        E01::ReadCommandEnvelope(MakeIntoTheFray(State, *Offer, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == Offer->Revision &&
        Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Envelope.RequestId &&
        Envelope.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) && Envelope.ResultId &&
        Envelope.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Sent = Body->GetObjectField(TEXT("proposal"));
    const auto Target = Sent->GetObjectField(TEXT("target_binding"));
    const auto Mode = Sent->GetObjectField(TEXT("effect_selection"));
    TestTrue(TEXT("Exactly one friendly unit and mode, with no cost, enemy, model or charge selection"),
        Body->Values.Num() == 1 && Sent->Values.Num() == 5 && Target->Values.Num() == 3 && Mode->Values.Num() == 1 &&
        Sent->GetStringField(TEXT("proposal_kind")).Equals(TEXT("stratagem_target_binding"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_kind")).Equals(TEXT("friendly_unit"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_player_id")).Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_unit_instance_id")).Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
        Mode->GetStringField(TEXT("mode")).Equals(TEXT("into_the_fray"), ESearchCase::CaseSensitive));
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    for (const TCHAR* Field : {TEXT("context"), TEXT("catalog_record")})
    {
        const auto Before = Issued->TryGetField(Field);
        const auto After = Sent->TryGetField(Field);
        TestTrue(TEXT("Preserve the full issued subtree"), Before && After && FJsonValue::CompareEqual(*Before, *After));
    }

    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Matches(Changed) && !ReviewableIntoTheFray(Changed) &&
            MakeIntoTheFray(Changed, *Offer, Id).IsEmpty());
    };
    Block(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Wrong request"), [](auto& S) { S.RequestId += TEXT("a"); });
    Block(TEXT("Wrong session"), [](auto& S) { S.SessionId += TEXT("a"); });
    Block(TEXT("Stale revision"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Stale delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Recovery"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Uncertain"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Different ledger viewer"), [](auto& S) { S.PublicPoints->ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Other ledger delivery"), [](auto& S) { ++S.PublicPoints->ProjectionVersion; });
    Block(TEXT("Different A balance"), [](auto& S) { --S.PublicPoints->CommandA; });
    Block(TEXT("Different B balance"), [](auto& S) { ++S.PublicPoints->CommandB; });
    Block(TEXT("Lost unit"), [](auto& S) { S.Models[0].PlacedUnitId.Reset(); });
    Block(TEXT("Other model"), [](auto& S) { S.Models[0].Id += TEXT("a"); });
    Block(TEXT("Missing wounds"), [](auto& S) { S.Models[0].Wounds.Reset(); });
    Block(TEXT("Removed unit"), [](auto& S) { S.Models.Pop(); });
    Review.Cancel();

    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    auto FreeOnly = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Field, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Original = Row->TryGetField(Field);
        Row->SetField(Field, Bad);
        TestTrue(Label, Read() && CanDeclineHeroic(State) && !Review.BeginIntoTheFray(State) &&
            MakeIntoTheFray(State, *State.HeroicIntervention, Id).IsEmpty() &&
            !MakeStratagemDecline(State, *State.HeroicIntervention, Id).IsEmpty());
        if (Original) { Row->SetField(Field, Original); }
        else { Row->RemoveField(Field); }
    };
    const auto Wrong = MakeShared<FJsonValueString>(TEXT("other"));
    const auto Hero = Models->GetObjectField(TEXT("m2"));
    // Both responses require the same battlefield request. Only the paid
    // proposal needs a fully verified target, balance and prior-use history.
    const auto Interaction = Board->GetObjectField(TEXT("interaction"));
    for (const TCHAR* Field : {TEXT("request_id"), TEXT("legal_candidate_refs")})
    {
        const auto Original = Interaction->TryGetField(Field);
        Interaction->SetField(Field, Wrong);
        TestTrue(FString::Printf(TEXT("No Heroic response for mismatched %s"), Field),
            Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.HeroicIntervention && !CanDeclineHeroic(State) && !Review.BeginIntoTheFray(State) &&
            MakeIntoTheFray(State, *Offer, Id).IsEmpty() && MakeStratagemDecline(State, *Offer, Id).IsEmpty());
        Interaction->SetField(Field, Original);
    }
    FreeOnly(TEXT("Different rules identity"), Hero, TEXT("rules_unit_instance_id"), Wrong);
    FreeOnly(TEXT("Different physical identity"), Hero, TEXT("unit_instance_id"), Wrong);
    FreeOnly(TEXT("Split identity"), Hero, TEXT("split_origin"), Wrong);
    FreeOnly(TEXT("Enemy unit"), Hero, TEXT("owner_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    FreeOnly(TEXT("Other hero"), Units->GetObjectField(TEXT("sentinel")), TEXT("datasheet_id"), Wrong);
    FreeOnly(TEXT("Other hero model"), Cards->GetObjectField(TEXT("m2")), TEXT("datasheet_id"), Wrong);
    FreeOnly(TEXT("Other Lord"), Units->GetObjectField(TEXT("carrier")), TEXT("datasheet_id"), Wrong);
    FreeOnly(TEXT("Injured hero"), Cards->GetObjectField(TEXT("m2")), TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(4));
    FreeOnly(TEXT("Injured Lord"), Cards->GetObjectField(TEXT("m1")), TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(23));
    FreeOnly(TEXT("Extra display"), Units, TEXT("unbound"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    FreeOnly(TEXT("Missing CP"), View, TEXT("public_command_point_ledgers"), Wrong);
    FreeOnly(TEXT("Other stratagem history"), View, TEXT("public_stratagem_use_records"), Wrong);
    TestTrue(TEXT("Original offer restored"), Read() && Review.BeginIntoTheFray(State));
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("No stale review after invalidation"), !Review.Matches(State) && !ReviewableIntoTheFray(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicOffer494Test,
    "Warhammer.LiveCore.Unit.Charge.HeroicOffer494", LiveSessionTestFlags)
bool FLiveCoreHeroicOffer494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreHeroicTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Window = Payload->GetObjectField(TEXT("reaction_window"));
    const auto Timing = Window->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Record = Proposal->GetObjectField(TEXT("catalog_record"));
    const auto Rule = Record->GetObjectField(TEXT("definition"));
    const auto Modes = Rule->GetObjectField(TEXT("effect_payload"))->GetArrayField(TEXT("modes"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    auto Blocked = [&](ECoreProfile Profile)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.CurrentDecline() && !State.HeroicIntervention && !CanDeclineHeroic(State) && State.Options.IsEmpty();
    };
    if (!TestTrue(TEXT("Only the free response is available"), Read() && CanDeclineHeroic(State) &&
        State.HeroicIntervention->BaseCost == 1 && !State.HeroicIntervention->Binding &&
        !State.Overwatch && !State.Counteroffensive && !ReviewableStratagem(State))) { return false; }
    TestTrue(TEXT("No diagnostic or unpinned Heroic fallback"), Blocked(ECoreProfile::Core493) && !Read(ECoreProfile::Invalid) && !CanDeclineHeroic(State));
    const auto Wrong = MakeShared<FJsonValueString>(TEXT("other"));
    const auto No = MakeShared<FJsonValueBoolean>(false);
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row,
        const TCHAR* Key, const TSharedPtr<FJsonValue>& Changed)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Changed);
        TestTrue(Label, Blocked(ECoreProfile::Core494));
        Row->SetField(Key, Original);
    };
    Block(TEXT("Other outer game"), Root, TEXT("game_id"), Wrong);
    Block(TEXT("Other phase"), View, TEXT("current_battle_phase"), Wrong);
    Block(TEXT("Other round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Active viewer"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Block(TEXT("Request drift"), Proposal, TEXT("request_id"), Wrong);
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Choice = Board->GetArrayField(TEXT("legal_candidate_refs"))[0];
    Block(TEXT("Earlier battlefield request"), Board, TEXT("request_id"), Wrong);
    Block(TEXT("Earlier selection"), Board, TEXT("selected_or_acting_entity_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Wrong}));
    Block(TEXT("No battlefield choice"), Board, TEXT("legal_candidate_refs"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Extra battlefield choice"), Board, TEXT("legal_candidate_refs"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Choice, Choice}));
    Block(TEXT("Wrong battlefield choice"), Choice->AsObject(), TEXT("reference_id"), Wrong);
    Block(TEXT("Wrong battlefield reference kind"), Choice->AsObject(), TEXT("reference_kind"), Wrong);
    Block(TEXT("Bound target"), Proposal, TEXT("target_binding"), Wrong);
    Block(TEXT("Bound mode"), Proposal, TEXT("effect_selection"), Wrong);
    Block(TEXT("Altered proposal copy"), View, TEXT("pending_proposal"), Wrong);
    Block(TEXT("Mandatory window"), Payload, TEXT("declinable"), No);
    Block(TEXT("Mandatory handler"), Payload->GetObjectField(TEXT("handler_payload")), TEXT("declinable"), No);
    Block(TEXT("Parent can continue"), Window, TEXT("blocks_parent"), No);
    Block(TEXT("Other reactor"), Window, TEXT("eligible_player_ids"), Wrong);
    Block(TEXT("Wrong parent"), Payload->GetObjectField(TEXT("parent")), TEXT("step"), Wrong);
    Block(TEXT("Unexpected trigger event"), Timing, TEXT("trigger_event_id"), Wrong);
    Block(TEXT("Wrong source"), Descriptor, TEXT("source_rule_id"), Wrong);
    Block(TEXT("Metadata drift"), Descriptor, TEXT("metadata"), Wrong);
    Block(TEXT("Other trigger"), Trigger, TEXT("trigger_window"), Wrong);
    Block(TEXT("Other window"), Trigger, TEXT("timing_window_id"), Wrong);
    Block(TEXT("Other turn owner"), Trigger, TEXT("active_player_id"), Wrong);
    Block(TEXT("Other reacting player"), Trigger, TEXT("reacting_player_id"), Wrong);
    Block(TEXT("Disabled catalog"), Record, TEXT("disabled"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Unscoped record"), Record, TEXT("record_id"), Wrong);
    Block(TEXT("Handler"), Rule, TEXT("handler_id"), Wrong);
    Block(TEXT("Wrong name"), Rule, TEXT("name"), Wrong);
    Block(TEXT("Wrong base CP"), Rule, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong target policy"), Rule->GetObjectField(TEXT("target_spec")), TEXT("target_policy_id"), Wrong);
    Block(TEXT("Other mode"), Modes[0]->AsObject(), TEXT("mode"), Wrong);
    Block(TEXT("Incorrect additional CP"), Modes[1]->AsObject(), TEXT("additional_command_point_cost"), No);
    Block(TEXT("Changed option"), Pending->GetArrayField(TEXT("options"))[0]->AsObject(), TEXT("option_id"), Wrong);
    Block(TEXT("Schema"), UI->GetObjectField(TEXT("constraints")), TEXT("proposal_schema_ref"), Wrong);
    Block(TEXT("Variant"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(), TEXT("proposal_schema_ref"), Wrong);
    Block(TEXT("Nested choices"), View, TEXT("nested_interaction_requests"), Wrong);
    TestTrue(TEXT("Restored reaction"), Read() && CanDeclineHeroic(State));
    Pending->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    TestTrue(TEXT("No control for a different actor"), Read() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.CurrentDecline());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHeroicDecline494Test,
    "Warhammer.LiveCore.Unit.Charge.HeroicDecline494", LiveSessionTestFlags)
bool FLiveCoreHeroicDecline494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreHeroicTest::Build(*this, Root)) { return false; }
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    auto Read = [&]()
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, ECoreProfile::Core494);
    };
    const FString Id = TEXT("heroic-decline-1");
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("Explicit review only"), Read() && CanDeclineHeroic(State) && !Review.Matches(State) &&
        Review.Begin(State) && Review.Matches(State) && !Review.Begin(State))) { return false; }
    const auto First = State.HeroicIntervention;
    Review.Cancel();
    TestTrue(TEXT("Cancel keeps the same free response"), !Review.Matches(State) &&
        State.AcceptedActionCount == 0 && CanDeclineHeroic(State) && Review.Begin(State));
    if (!TestTrue(TEXT("A refreshed offer invalidates review even at the same revision"),
        Read() && CanDeclineHeroic(State) && State.SessionRevision == First->Revision &&
        !Review.Matches(State) && MakeStratagemDecline(State, *First, Id).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Offer = State.HeroicIntervention;
    const auto Copy = *Offer;
    TestTrue(TEXT("No use, copied offer or malformed command"), MakeStratagemUse(State, *Offer, Id).IsEmpty() &&
        MakeStratagemDecline(State, Copy, Id).IsEmpty() && MakeStratagemDecline(State, *Offer, TEXT("bad id")).IsEmpty());
    if (!TestTrue(TEXT("Review the fresh delivery"), Review.Begin(State))) { return false; }
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Current request and viewer revision"),
        E01::ReadCommandEnvelope(MakeStratagemDecline(State, *Offer, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.ExpectedSessionRevision == Offer->Revision && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
    const auto Body = Submission->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Decline alone with no proposal, target, mode or cost"), Submission->Values.Num() == 2 &&
        Body->Values.Num() == 1 &&
        Body->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    const auto Block = [&](const TCHAR* Label, auto Change)
    {
        FLiveCoreState Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Matches(Changed) && !CanDeclineHeroic(Changed) &&
            MakeStratagemDecline(Changed, *Offer, Id).IsEmpty());
    };
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Block(TEXT("Pending command"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Uncertain completion"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Recovery"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Other request"), [](auto& S) { S.RequestId += TEXT("x"); });
    Block(TEXT("Other session"), [](auto& S) { S.SessionId += TEXT("x"); });
    Block(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Block(TEXT("Other revision"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Other delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Other phase"), [](auto& S) { S.Phase = TEXT("battle / fight"); });
    Block(TEXT("Overlapping offer"), [](auto& S) { S.Overwatch = S.HeroicIntervention; });
    Block(TEXT("Stale presentation"), [](auto& S) { S.DecisionPresentation = ELiveCoreDecisionPresentation::Overwatch; });
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears action and review"), !State.HeroicIntervention && !State.CurrentDecline() &&
        !Review.Matches(State) && MakeStratagemDecline(State, *Offer, Id).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMovementOrder494Test,
    "Warhammer.LiveCore.Unit.Movement.ReactionOrder494", LiveSessionTestFlags)
bool FLiveCoreMovementOrder494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreOverwatchTest::Build(*this, Root, TEXT("game-1"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('d'));
    Board->SetStringField(TEXT("request_id"), Request);
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    Board->SetArrayField(TEXT("legal_candidate_refs"), {});
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    View->SetNumberField(TEXT("battle_round"), 2);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    // List Rapid Ingress first. Neither the index nor a substring of the ID identifies the rule.
    FString Wire = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"$request","actor_id":"player-a",
        "decision_type":"resolve_sequencing_order","is_parameterized":false,
        "options":[{"option_id":"next:p1","label":"p1","payload":{"selected_participant_id":"p1",$choice}},
                   {"option_id":"next:p2","label":"p2","payload":{"selected_participant_id":"p2",$choice}}],
        "payload":{"sequencing_model":"select_next_participant","secret":false,"eligible_tier":3,
            "sequencing_source_rule_id":"gw-11e-core-sequencing:rules-sequencing","previously_selected_participant_ids":[],
            "sequencing_conflict":{"game_id":"game-1","conflict_id":"conflict-1","active_player_id":"player-b",
                "player_ids":["player-a","player-b"],"timing_window":$window,"sequence_exception_source_id":null},
            "participants":[
                {"participant_id":"p1","source_rule_id":"gw-11e-core-stratagems:core:rapid-ingress",$participant,
                    "payload":{"catalog_record_id":"record-1","context":{$context,"timing_window_id":"$ingress"}}},
                {"participant_id":"p2","source_rule_id":"gw-11e-core-stratagems:core:fire-overwatch",$participant,
                    "payload":{"catalog_record_id":"record-2","context":{$context,"timing_window_id":"$overwatch",
                        "trigger_payload":{"trigger_window":"end_opponent_movement_phase","timing_window_id":"$overwatch"}}}}]},
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"ordered_sequencing",
            "submission_kind":"finite","proposal_kind":null,"required_inputs":["ordered_options"],"selected_entity_ids":[],
            "display_hints":{"confirm_label":"Confirm Order","decline_label":null},
            "constraints":{"candidate_option_ids":["next:p1","next:p2"],"entity_kinds":[],"placement_kinds":[],
                "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null,
                "minimum_selections":null,"maximum_selections":null,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                "exact_model_count":null,"may_enter_engagement_range":null,"must_preserve_coherency":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"ordered_sequencing",
                "display_label":"Confirm Order","required_inputs":["ordered_options"],"proposal_schema_ref":null}]}})");
    Wire.ReplaceInline(TEXT("$request"), *Request);
    Wire.ReplaceInline(TEXT("$choice"), TEXT(R"("deciding_player_id":"player-a","previously_selected_participant_ids":[],
        "remaining_participant_ids":["p1","p2"],"sequencing_conflict_id":"conflict-1","timing_window":$window)"));
    Wire.ReplaceInline(TEXT("$window"), TEXT(R"({$timing,"window_id":"$boundary","trigger_event_id":null,
        "descriptor":{"descriptor_id":"boundary","source_step":"movement","trigger_kind":"end_phase",
            "source_rule_id":"core-rules-lifecycle-timing","phase":"movement","metadata":null}})"));
    Wire.ReplaceInline(TEXT("$participant"), TEXT(R"("player_id":"player-a","origin":"player","requirement":"optional","secret":false,"label":null)"));
    Wire.ReplaceInline(TEXT("$context"), TEXT(R"($timing,"trigger_kind":"end_phase","player_id":"player-a")"));
    Wire.ReplaceInline(TEXT("$timing"), TEXT(R"("game_id":"game-1","active_player_id":"player-b","battle_round":2,"phase":"movement")"));
    Wire.ReplaceInline(TEXT("$ingress"), *(TEXT("view-window-") + FString::ChrN(64, TEXT('a'))));
    Wire.ReplaceInline(TEXT("$overwatch"), *(TEXT("view-window-") + FString::ChrN(64, TEXT('b'))));
    Wire.ReplaceInline(TEXT("$boundary"), *(TEXT("view-window-") + FString::ChrN(64, TEXT('c'))));
    E01::FReadError ParseError;
    TSharedPtr<FJsonObject> Pending;
    if (!TestTrue(TEXT("Synthetic phase-end order"), E01::ParseObject(Wire, Pending, ParseError))) { return false; }
    View->SetObjectField(TEXT("pending_decision"), Pending);
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    auto Read = [&](ECoreProfile Profile)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    if (!TestTrue(TEXT("A chooses the next reaction without a target"), Read(ECoreProfile::Core494) &&
        State.CurrentMovementOrder() && !State.CurrentDecline() && State.Options.Num() == 2)) { return false; }
    TestEqualSensitive(TEXT("First choice"), State.FiniteOptionLabel(0), FString(TEXT("Rapid Ingress first")));
    TestEqualSensitive(TEXT("Second choice"), State.FiniteOptionLabel(1), FString(TEXT("Fire Overwatch first")));
    TestEqualSensitive(TEXT("Issued ID"), State.Options[1].Id, FString(TEXT("next:p2")));
    TestEqualSensitive(TEXT("Original label"), State.Options[1].Label, FString(TEXT("p2")));
    const auto First = State.MovementOrder;
    TestTrue(TEXT("Fresh delivery"), Read(ECoreProfile::Core494) && State.CurrentMovementOrder() && State.MovementOrder != First);
    TestTrue(TEXT("No captions on 49.3"), Read(ECoreProfile::Core493) && !State.MovementOrder &&
        State.FiniteOptionLabel(0).Equals(TEXT("p1"), ESearchCase::CaseSensitive));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without options"), Read(ECoreProfile::Core494) && !State.MovementOrder && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Pending->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"))->
        SetStringField(TEXT("selected_participant_id"), TEXT("p1"));
    TestTrue(TEXT("No captions for an inconsistent option"), Read(ECoreProfile::Core494) && !State.MovementOrder &&
        State.FiniteOptionLabel(1).Equals(TEXT("p2"), ESearchCase::CaseSensitive));
    return true;
}

namespace LiveCoreBraveryTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    // Reuse the synthetic selection descriptor and public model joins. The
    // direct Command decision has neither an interrupt nor a reaction window.
    TSharedPtr<FJsonObject> Pair;
    if (!LiveCoreHeroicTest::Build(Test, Root) || !LiveCoreChargePairTest::Build(Test, Pair)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Data = Pending->GetObjectField(TEXT("payload"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Rule = Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto PairView = Pair->GetObjectField(TEXT("projection"));
    for (const TCHAR* Key : {TEXT("battlefield_view"), TEXT("unit_display_by_id"), TEXT("model_display_by_id")})
    { View->SetObjectField(Key, PairView->GetObjectField(Key)); }
    const auto Surface = View->GetObjectField(TEXT("battlefield_view"));
    Surface->SetObjectField(TEXT("interaction"), Board);
    const auto Models = Surface->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    Models->RemoveField(TEXT("m5"));
    Units->RemoveField(TEXT("carrier"));
    Cards->RemoveField(TEXT("m5"));
    const auto Unit = Units->GetObjectField(TEXT("sentinel"));
    const auto Card = Cards->GetObjectField(TEXT("m2"));
    Unit->SetStringField(TEXT("datasheet_id"), TEXT("core-character-leader"));
    Unit->SetStringField(TEXT("unit_display_name"), TEXT("CORE Character Leader"));
    Card->SetStringField(TEXT("datasheet_id"), TEXT("core-character-leader"));
    Card->SetStringField(TEXT("model_profile_id"), TEXT("core-character-leader"));
    Card->SetNumberField(TEXT("starting_wounds"), 5);
    Card->SetNumberField(TEXT("wounds_remaining"), 2);
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("command"));
    for (const auto& Row : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Row->AsObject()->SetNumberField(TEXT("command_points"), 2); }
    for (const TCHAR* Key : {TEXT("handler_payload"), TEXT("interrupts_parent"), TEXT("parent"), TEXT("reaction_window")})
    { Data->RemoveField(Key); }
    Context->RemoveField(TEXT("trigger_payload"));
    Context->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    for (const auto& Row : {Context, Rule->GetObjectField(TEXT("timing"))})
    {
        Row->SetStringField(TEXT("phase"), TEXT("command"));
        Row->SetStringField(TEXT("trigger_kind"), TEXT("start_phase"));
    }
    Rule->SetStringField(TEXT("stratagem_id"), TEXT("insane-bravery"));
    Rule->SetStringField(TEXT("name"), TEXT("Insane Bravery"));
    Rule->SetStringField(TEXT("handler_id"), TEXT("core:insane-bravery"));
    Rule->SetStringField(TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:insane-bravery"));
    Rule->SetStringField(TEXT("category"), TEXT("epic_deed"));
    Rule->SetStringField(TEXT("when_descriptor"), TEXT("before a battle-shock test"));
    Rule->SetStringField(TEXT("target_descriptor"), TEXT("one unit from the player's army about to take the test"));
    Rule->SetStringField(TEXT("effect_descriptor"), TEXT("the battle-shock test is automatically passed"));
    Rule->SetStringField(TEXT("restrictions_descriptor"),
        TEXT("once per battle; No, as a unit's controlling player cannot target that unit with stratagems (01.07)."));
    Rule->SetField(TEXT("effect_payload"), MakeShared<FJsonValueNull>());
    Rule->GetObjectField(TEXT("target_spec"))->SetStringField(TEXT("target_policy_id"), TEXT("battle_shock_test_unit"));
    Rule->GetObjectField(TEXT("restriction_policy"))->SetBoolField(TEXT("once_per_battle"), true);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreInsaneBravery494Test,
    "Warhammer.LiveCore.Unit.Command.InsaneBravery494", LiveSessionTestFlags)
bool FLiveCoreInsaneBravery494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreBraveryTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Data = Pending->GetObjectField(TEXT("payload"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Rule = Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(TEXT("m2"));

    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    const FString Id = TEXT("bravery-decline-1");
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("The owner sees one free response and the wounded model"), Read() &&
        CanDeclineInsaneBravery(State) && State.InsaneBravery->UnitId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
        State.InsaneBravery->Wounds.Remaining == 2 && State.InsaneBravery->Wounds.Starting == 5 &&
        State.InsaneBravery->BaseCost == 1 && !State.InsaneBravery->Binding && State.Options.IsEmpty() &&
        !ReviewableStratagem(State) && !Review.BeginIntoTheFray(State) && !Review.Matches(State) &&
        !ReviewableInsaneBravery(State) && !Review.BeginInsaneBravery(State) &&
        MakeStratagemUse(State, *State.InsaneBravery, Id).IsEmpty() && Review.Begin(State) && !Review.Begin(State)))
    { return false; }
    TestEqualSensitive(TEXT("B owns and acts"), State.PlayerHeader(), FString(TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B")));
    const auto First = State.InsaneBravery;
    Review.Cancel();
    TestTrue(TEXT("Cancel is local"), !Review.Matches(State) && State.AcceptedActionCount == 0 &&
        State.PublicPoints && State.PublicPoints->CommandB == 2 && Review.Begin(State));
    if (!TestTrue(TEXT("Same-revision refresh replaces the offer"), Read() && CanDeclineInsaneBravery(State) &&
        !Review.Matches(State) && State.SessionRevision == First->Revision &&
        MakeStratagemDecline(State, *First, Id).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Offer = State.InsaneBravery;
    const auto Copy = *Offer;
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Only the original delivered offer under B's request and revision"),
        Review.Begin(State) && Review.Matches(State) && MakeStratagemDecline(State, Copy, Id).IsEmpty() &&
        E01::ReadCommandEnvelope(MakeStratagemDecline(State, *Offer, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Envelope.ExpectedSessionRevision == State.ProjectionRevision && Envelope.RequestId &&
        Envelope.RequestId->Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
    const auto Body = Submission->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("No binding, payment or proposal"), Submission->Values.Num() == 2 && Body->Values.Num() == 1 &&
        Body->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));

    const auto Stale = [&](const TCHAR* Label, auto Change)
    {
        FLiveCoreState Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Matches(Changed) && !CanDeclineInsaneBravery(Changed) &&
            MakeStratagemDecline(Changed, *Offer, Id).IsEmpty());
    };
    Stale(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Stale(TEXT("Pending"), [](auto& S) { S.bBusy = true; });
    Stale(TEXT("Uncertain"), [](auto& S) { S.bUnknown = true; });
    Stale(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Stale(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Stale(TEXT("Changed request"), [](auto& S) { S.RequestId += TEXT("x"); });
    Stale(TEXT("Changed turn"), [](auto& S) { S.BattleTurn.Reset(); });
    Stale(TEXT("Changed session"), [](auto& S) { S.SessionId += TEXT("x"); });
    Stale(TEXT("Changed revision"), [](auto& S) { ++S.SessionRevision; });
    Stale(TEXT("Changed wounds"), [](auto& S)
    {
        for (auto& M : S.Models) { if (M.Id == TEXT("m2")) { M.Wounds->Remaining = 1; } }
    });
    Stale(TEXT("Ambiguous friendly models"), [](auto& S)
    {
        for (auto& M : S.Models) { M.OwnerPlayerId = TEXT("player-b"); }
    });
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits without B's review"), Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !State.InsaneBravery && !State.CurrentDecline() && !Review.Matches(State) && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Review.Cancel();
    const auto Blocked = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.CurrentDecline() && !State.InsaneBravery && !Review.Begin(State) && State.Options.IsEmpty();
    };
    TestTrue(TEXT("No fallback to a different profile"), Blocked(ECoreProfile::Core493) &&
        !Read(ECoreProfile::Core495) && !Read(ECoreProfile::Invalid));
    const auto Block = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Replacement)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Replacement);
        TestTrue(Key, Blocked());
        if (Original) { Row->SetField(Key, Original); } else { Row->RemoveField(Key); }
    };
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    Block(Root, TEXT("game_id"), Other);
    Block(View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-a")));
    Block(Board, TEXT("request_id"), Other);
    Block(Data, TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Block(Data, TEXT("interrupts_parent"), MakeShared<FJsonValueBoolean>(true));
    TSharedPtr<FJsonObject> OtherCopy;
    if (!TestTrue(TEXT("Clone issued proposal"), E01::ParseObject(Serialize(Proposal.ToSharedRef()), OtherCopy, ParseError)))
    { return false; }
    OtherCopy->GetObjectField(TEXT("context"))->SetStringField(TEXT("timing_window_id"),
        TEXT("view-window-") + FString::ChrN(64, TEXT('d')));
    Block(Data, TEXT("proposal_request"), MakeShared<FJsonValueObject>(OtherCopy));
    Block(Proposal, TEXT("actor_id"), Other);
    Block(Proposal, TEXT("target_binding"), Other);
    Block(Proposal, TEXT("effect_selection"), Other);
    Block(Context, TEXT("game_id"), Other);
    Block(Context, TEXT("player_id"), Other);
    Block(Context, TEXT("timing_window_id"), Other);
    Block(Context, TEXT("trigger_payload"), MakeShared<FJsonValueNull>());
    Block(Rule, TEXT("handler_id"), MakeShared<FJsonValueString>(TEXT("core:rapid-ingress")));
    Block(Rule, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(Rule->GetObjectField(TEXT("restriction_policy")), TEXT("once_per_battle"), MakeShared<FJsonValueBoolean>(false));
    Block(Rule->GetObjectField(TEXT("target_spec")), TEXT("target_policy_id"), Other);
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    Block(Interaction->GetObjectField(TEXT("constraints")), TEXT("proposal_schema_ref"), Other);
    Block(Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject(), TEXT("proposal_schema_ref"), Other);
    Block(Card, TEXT("model_profile_id"), Other);
    Block(Card, TEXT("visible_status"), Other);
    Block(Card, TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(5));
    Block(Models->GetObjectField(TEXT("m2")), TEXT("rules_unit_instance_id"), Other);
    TestTrue(TEXT("Restored offer"), Read() && CanDeclineInsaneBravery(State) && Review.Begin(State));
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears private controls"), !State.InsaneBravery && !State.CurrentDecline() &&
        !Review.Matches(State) && MakeStratagemDecline(State, *Offer, Id).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePaidBravery494Test,
    "Warhammer.LiveCore.Unit.Command.PaidBravery494", LiveSessionTestFlags)
bool FLiveCorePaidBravery494Test::RunTest(const FString&)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LiveCoreBraveryTest::Build(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    const auto Vehicle = Cards->GetObjectField(TEXT("m1"));
    Units->GetObjectField(TEXT("Alpha"))->SetStringField(TEXT("datasheet_id"), TEXT("core-vehicle-monster"));
    Vehicle->SetStringField(TEXT("datasheet_id"), TEXT("core-vehicle-monster"));
    Vehicle->SetStringField(TEXT("model_profile_id"), TEXT("core-vehicle-monster"));
    Vehicle->SetNumberField(TEXT("starting_wounds"), 12);
    Vehicle->SetNumberField(TEXT("wounds_remaining"), 12);
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    const auto& Ledgers = View->GetArrayField(TEXT("public_command_point_ledgers"));
    for (const auto& Value : Ledgers)
    {
        const auto Ledger = Value->AsObject();
        const FString Owner = Ledger->GetStringField(TEXT("player_id"));
        TArray<TSharedPtr<FJsonValue>> Grants;
        for (const TCHAR* Turn : {TEXT("player-a"), TEXT("player-b")})
        {
            const auto Grant = MakeShared<FJsonObject>();
            Grant->SetStringField(TEXT("player_id"), Owner);
            Grant->SetStringField(TEXT("transaction_id"), Owner + TEXT("-grant-") + Turn);
            Grant->SetStringField(TEXT("source_kind"), TEXT("command_phase_start"));
            Grant->SetStringField(TEXT("source_id"), FString(TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-")) + Turn);
            Grant->SetNumberField(TEXT("battle_round"), 1);
            Grant->SetNumberField(TEXT("amount"), 1);
            Grant->SetBoolField(TEXT("cap_exempt"), true);
            Grants.Add(MakeShared<FJsonValueObject>(Grant));
        }
        Ledger->SetArrayField(TEXT("transactions"), Grants);
    }

    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    const FString Id = TEXT("bravery-use-1");
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("Only the 49.4 player can choose between spending and declining"),
        Read(ECoreProfile::Core493) && !Review.BeginInsaneBravery(State) && !Read(ECoreProfile::Core495) &&
        Read() && CanDeclineInsaneBravery(State) && ReviewableInsaneBravery(State) &&
        ReviewableInsaneBravery(State)->UnitId.Equals(TEXT("sentinel"), ESearchCase::CaseSensitive) &&
        ReviewableInsaneBravery(State)->Cost == 1 && !ReviewableStratagem(State) &&
        Review.Begin(State) && !Review.MatchesInsaneBravery(State) && !Review.BeginInsaneBravery(State)))
    { return false; }
    Review.Cancel();
    const auto First = State.InsaneBravery;
    if (!TestTrue(TEXT("A paid review cannot change intent or survive same-revision redelivery"),
        Review.BeginInsaneBravery(State) && Review.MatchesInsaneBravery(State) && !Review.Begin(State) &&
        !Review.BeginRapidIngress(State) && !Review.BeginIntoTheFray(State) &&
        Read() && State.SessionRevision == First->Revision && !Review.Matches(State) &&
        MakeInsaneBravery(State, *First, Id).IsEmpty())) { return false; }
    Review.Cancel();

    const auto Offer = State.InsaneBravery;
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Bind only the reviewed request, command and same-viewer revision"),
        Offer && Review.BeginInsaneBravery(State) && !Review.BeginInsaneBravery(State) &&
        MakeInsaneBravery(State, FLiveCoreInsaneBraveryOffer(*Offer), Id).IsEmpty() &&
        MakeInsaneBravery(State, *Offer, TEXT("bad id")).IsEmpty() && MakeStratagemUse(State, *Offer, Id).IsEmpty() &&
        E01::ReadCommandEnvelope(MakeInsaneBravery(State, *Offer, Id), Envelope, ParseError, E01::EWireProfile::Contract49) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == Offer->Revision &&
        Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) && Envelope.RequestId &&
        Envelope.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) && Envelope.ResultId &&
        Envelope.ResultId->Equals(Id + TEXT("-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Sent = Body->GetObjectField(TEXT("proposal"));
    const auto Target = Sent->GetObjectField(TEXT("target_binding"));
    const auto Selection = Sent->TryGetField(TEXT("effect_selection"));
    TestTrue(TEXT("One B rules unit, null effect selection and no payment, dice or model"),
        Body->Values.Num() == 1 && Sent->Values.Num() == 5 && Target->Values.Num() == 3 &&
        Selection && Selection->Type == EJson::Null &&
        Sent->GetStringField(TEXT("proposal_kind")).Equals(TEXT("stratagem_target_binding"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_kind")).Equals(TEXT("friendly_unit"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_player_id")).Equals(TEXT("player-b"), ESearchCase::CaseSensitive) &&
        Target->GetStringField(TEXT("target_unit_instance_id")).Equals(TEXT("sentinel"), ESearchCase::CaseSensitive));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    for (const TCHAR* Key : {TEXT("context"), TEXT("catalog_record")})
    {
        const auto Before = Issued->TryGetField(Key);
        const auto After = Sent->TryGetField(Key);
        TestTrue(TEXT("Preserve opaque viewer identities and the entire subtree"), Before && After && FJsonValue::CompareEqual(*Before, *After));
    }

    const auto Stale = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, !Review.Matches(Changed) && !ReviewableInsaneBravery(Changed) &&
            MakeInsaneBravery(Changed, *Offer, Id).IsEmpty());
    };
    Stale(TEXT("Another viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Stale(TEXT("Another session"), [](auto& S) { S.SessionId += TEXT("x"); });
    Stale(TEXT("Different request"), [](auto& S) { S.RequestId += TEXT("x"); });
    Stale(TEXT("New delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Stale(TEXT("New revision"), [](auto& S) { ++S.SessionRevision; });
    Stale(TEXT("No current turn"), [](auto& S) { S.BattleTurn.Reset(); });
    Stale(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Stale(TEXT("Pending"), [](auto& S) { S.bBusy = true; });
    Stale(TEXT("Uncertain"), [](auto& S) { S.bUnknown = true; });
    Stale(TEXT("Recovery"), [](auto& S) { S.bCanReconcile = true; });
    Stale(TEXT("Wrong ledger owner"), [](auto& S) { S.PublicPoints->ViewerPlayerId = TEXT("player-a"); });
    Stale(TEXT("Wrong ledger revision"), [](auto& S) { ++S.PublicPoints->Revision; });
    Stale(TEXT("Wrong ledger delivery"), [](auto& S) { ++S.PublicPoints->ProjectionVersion; });
    Stale(TEXT("Balance changed"), [](auto& S) { --S.PublicPoints->CommandB; });
    Stale(TEXT("No public balance"), [](auto& S) { S.PublicPoints.Reset(); });
    Stale(TEXT("Changed unit"), [](auto& S) { S.Models[0].PlacedUnitId += TEXT("x"); });
    Stale(TEXT("Changed model"), [](auto& S) { S.Models[1].Id += TEXT("x"); });
    Stale(TEXT("Changed wounds"), [](auto& S) { S.Models[0].Wounds.Reset(); });
    Stale(TEXT("Removed model"), [](auto& S) { S.Models.Pop(); });
    Stale(TEXT("Dispatch"), [](auto& S) { InvalidateDecisionPresentation(S); });
    const auto Supported = State;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits without a target or review"), Read() && !State.InsaneBravery && !Review.Matches(State) &&
        !ReviewableInsaneBravery(State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Review.Cancel();

    const auto FreeOnly = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Key, Read() && CanDeclineInsaneBravery(State) && !Review.BeginInsaneBravery(State) &&
            MakeInsaneBravery(State, *State.InsaneBravery, Id).IsEmpty() &&
            !MakeStratagemDecline(State, *State.InsaneBravery, Id).IsEmpty());
        if (Original) { Row->SetField(Key, Original); } else { Row->RemoveField(Key); }
    };
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    FreeOnly(Vehicle, TEXT("model_profile_id"), Other);
    FreeOnly(Vehicle, TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(11));
    FreeOnly(Cards->GetObjectField(TEXT("m2")), TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(1));
    FreeOnly(Ledgers[0]->AsObject(), TEXT("command_points"), MakeShared<FJsonValueNumber>(1));
    FreeOnly(Ledgers[1]->AsObject()->GetArrayField(TEXT("transactions"))[0]->AsObject(), TEXT("source_id"), Other);
    FreeOnly(View, TEXT("public_stratagem_use_records"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Other}));
    if (!TestTrue(TEXT("Original paid response restored"), Read() && ReviewableInsaneBravery(State))) { return false; }

    // Synthetic transport interception runs before token lookup, HTTP or any host access.
    for (const TCHAR* Mode : {TEXT("-WarhammerCoreVersion=49.3.0"), TEXT("-WarhammerCoreVersion=49.5.0"),
        TEXT("-WarhammerCoreVersion=49.6.0"), TEXT("-WarhammerCoreVersion=49.4.0 -DelayedSpectator")})
    {
        auto Client = MakeShared<FLiveCoreSession>(Mode);
        Client->State = Supported;
        Client->ExpectedViewerPlayerId = Supported.ViewerPlayerId;
        Client->VerifiedGameId = Offer->GameId;
        Client->RequestAttemptForTests = [&](const FString&, const FString&, bool, bool)
        { AddError(TEXT("Unexpected transport outside the 49.4 player session")); };
        TestTrue(TEXT("A copied state cannot enable this spend"), Review.BeginInsaneBravery(Supported) && !Review.Confirm(*Client));
        Client->Shutdown();
    }

    FString Bytes;
    TSharedPtr<FJsonObject> Receipt;
    if (!LoadReceiptControl(*this, TEXT("wire/movement_accepted/playerA.json"), Bytes) ||
        !E01::ParseObject(Bytes, Receipt, ParseError)) { return false; }
    const auto Meta = Receipt->GetObjectField(TEXT("session"));
    const auto Checkpoint = Receipt->GetObjectField(TEXT("checkpoint"));
    Meta->SetStringField(TEXT("session_id"), Supported.SessionId);
    Meta->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Meta->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    Meta->GetObjectField(TEXT("lifecycle_status"))->SetStringField(TEXT("actor_id"), Supported.ViewerPlayerId);
    Meta->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), Supported.ViewerPlayerId);
    Checkpoint->SetStringField(TEXT("viewer_player_id"), Supported.ViewerPlayerId);
    enum class EReply { Lost, WrongGame, NoAdvance, Rejected, Accepted };
    for (const auto Case : {EReply::Lost, EReply::WrongGame, EReply::NoAdvance, EReply::Rejected, EReply::Accepted})
    {
        int32 Posts = 0, Reads = 0;
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Client->State = Supported;
        Client->ExpectedViewerPlayerId = Supported.ViewerPlayerId;
        Client->VerifiedGameId = Offer->GameId;
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString&, bool bMutation, bool bAdmin)
        {
            TestTrue(TEXT("Player transport only"), !bAdmin && Verb == (bMutation ? TEXT("POST") : TEXT("GET")));
            if (bMutation) { ++Posts; } else { ++Reads; }
        };
        const auto& Current = Client->GetState();
        if (!TestTrue(TEXT("Review only"), Review.BeginInsaneBravery(Current))) { return false; }
        Review.Cancel();
        if (!TestTrue(TEXT("Cancel sends nothing. Confirm locks dispatch and retires the review"),
            !Review.Confirm(*Client) && !Posts && !Reads && Review.BeginInsaneBravery(Current) && Review.Confirm(*Client) &&
            !Review.Confirm(*Client) && !Current.CurrentDecline() && !Current.PublicPoints && !Client->CanRefresh() &&
            !Client->BeginPlayerHandoff() && Client->PendingCommand && Posts == 1 && Reads == 0)) { return false; }
        const FString Original = Client->PendingCommand->Body;
        const FString CommandId = Client->PendingCommand->Id;
        TestTrue(TEXT("Confirmed the paid payload, never the decline"), Client->PendingCommand->bInsaneBraveryUse &&
            !Client->PendingCommand->bStratagemDecline &&
            Original.Equals(MakeInsaneBravery(Supported, *Offer, CommandId), ESearchCase::CaseSensitive));
        const bool bRejected = Case == EReply::Rejected;
        if (Case == EReply::Lost) { Client->HandleCommandReply(503, FString()); }
        else
        {
            for (const auto& Row : {Meta, Checkpoint})
            { Row->SetNumberField(TEXT("session_revision"), Case == EReply::NoAdvance || bRejected ? 83 : 91); }
            Meta->SetStringField(TEXT("game_id"), Case == EReply::WrongGame ? FString(TEXT("other")) : Offer->GameId);
            Receipt->SetStringField(TEXT("command_id"), CommandId);
            Receipt->SetBoolField(TEXT("accepted"), !bRejected);
            Receipt->SetBoolField(TEXT("committed"), !bRejected);
            Receipt->SetStringField(TEXT("outcome_code"), bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"));
            Client->HandleCommandReply(bRejected ? 422 : 200, Serialize(Receipt.ToSharedRef()));
        }
        if (Case == EReply::Accepted)
        {
            TestTrue(TEXT("A committed advance fetches the projection without guessing a result"),
                Current.bLastCommandAccepted && Current.bLastCommandCommitted && Current.AcceptedActionCount == 1 &&
                Current.SessionRevision == 91 && !Current.InsaneBravery && !Current.PublicPoints &&
                !Client->PendingCommand && Posts == 1 && Reads == 1);
        }
        else
        {
            Client->Refresh();
            TestTrue(TEXT("Only a bound rejection is known. No automatic replay or replacement"),
                Current.bUnknown == !bRejected && Current.bCanReconcile == !bRejected &&
                Current.bLastCommandHasOutcome == bRejected && !Current.bLastCommandAccepted &&
                !Current.AcceptedActionCount && !Current.InsaneBravery && !Client->BeginPlayerHandoff() && Posts == 1 && !Reads);
            Client->ReconcileUnknown();
            TestTrue(TEXT("Only uncertainty permits explicit reconciliation of the exact original command"),
                Client->PendingCommand && Client->PendingCommand->Id.Equals(CommandId, ESearchCase::CaseSensitive) &&
                Client->PendingCommand->Body.Equals(Original, ESearchCase::CaseSensitive) &&
                Posts == (bRejected ? 1 : 2) && !Reads);
        }
        Client->Shutdown();
    }
    return true;
}

namespace LiveCoreRapidTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, FLiveCoreState& State)
{
    using namespace LiveCoreProtocol;
    if (!LiveCoreOverwatchTest::Build(Test, Root, TEXT("game-1"))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Data = Pending->GetObjectField(TEXT("payload"));
    const auto Window = Data->GetObjectField(TEXT("reaction_window"));
    const auto Timing = Window->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Rule = Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Spec = Rule->GetObjectField(TEXT("target_spec"));
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    const FString Occurrence = TEXT("view-window-") + FString::ChrN(64, TEXT('b'));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    for (const auto& Row : {View, Timing, Context})
    {
        Row->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        Row->SetNumberField(TEXT("battle_round"), 2);
    }
    for (const auto& Row : {Pending, Proposal})
    {
        Row->SetStringField(TEXT("request_id"), Request);
        Row->SetStringField(TEXT("actor_id"), TEXT("player-a"));
    }
    Board->SetStringField(TEXT("request_id"), Request);
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    const auto Ref = MakeShared<FJsonObject>();
    Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
    Ref->SetStringField(TEXT("reference_id"), TEXT("submit_parameterized_payload"));
    Board->SetArrayField(TEXT("legal_candidate_refs"), {MakeShared<FJsonValueObject>(Ref)});
    Window->SetArrayField(TEXT("eligible_player_ids"), {MakeShared<FJsonValueString>(TEXT("player-a"))});
    Timing->SetStringField(TEXT("window_id"), Occurrence);
    Context->SetStringField(TEXT("timing_window_id"), Occurrence);
    Context->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Context->GetObjectField(TEXT("trigger_payload"))->SetStringField(TEXT("timing_window_id"), Occurrence);
    Descriptor->SetObjectField(TEXT("metadata"), Context->GetObjectField(TEXT("trigger_payload")));
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    if (!Test.TestTrue(TEXT("A can only decline Overwatch in this variant"), Read() && State.Overwatch &&
        !State.RapidIngress && !ReviewableStratagem(State) && !CanReviewDecline(State))) { return false; }

    const FString NextRequest = TEXT("view-request-") + FString::ChrN(64, TEXT('c'));
    const FString NextWindow = TEXT("view-window-") + FString::ChrN(64, TEXT('d'));
    for (const auto& Row : {Pending, Proposal, Board}) { Row->SetStringField(TEXT("request_id"), NextRequest); }
    Timing->SetStringField(TEXT("window_id"), NextWindow);
    Context->SetStringField(TEXT("timing_window_id"), NextWindow);
    Context->RemoveField(TEXT("trigger_payload"));
    Descriptor->SetField(TEXT("metadata"), MakeShared<FJsonValueNull>());
    Descriptor->SetStringField(TEXT("source_step"), TEXT("move_units"));
    Descriptor->SetStringField(TEXT("source_rule_id"), TEXT("core:rapid-ingress"));
    Descriptor->SetStringField(TEXT("descriptor_id"), TEXT("core-rapid-ingress-end-movement"));
    Rule->SetStringField(TEXT("stratagem_id"), TEXT("rapid-ingress"));
    Rule->SetStringField(TEXT("handler_id"), TEXT("core:rapid-ingress"));
    Rule->SetStringField(TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:rapid-ingress"));
    Rule->SetStringField(TEXT("name"), TEXT("Rapid Ingress"));
    Rule->SetStringField(TEXT("target_descriptor"), TEXT("One friendly unit that is in strategic reserves (excluding AIRCRAFT)."));
    Rule->SetStringField(TEXT("effect_descriptor"), TEXT("Your unit makes an Ingress Move (20.04)."));
    Rule->SetStringField(TEXT("restrictions_descriptor"), TEXT("You cannot use this stratagem during the first battle round."));
    Spec->SetStringField(TEXT("target_policy_id"), TEXT("reserves_unit"));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidIngress494Test,
    "Warhammer.LiveCore.Unit.Movement.RapidIngress494", LiveSessionTestFlags)
bool FLiveCoreRapidIngress494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!LiveCoreRapidTest::Build(*this, Root, State)) { return false; }
    const auto Prior = State.Overwatch;
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Data = Pending->GetObjectField(TEXT("payload"));
    const auto Window = Data->GetObjectField(TEXT("reaction_window"));
    const auto Timing = Window->GetObjectField(TEXT("timing_window"));
    const auto Descriptor = Timing->GetObjectField(TEXT("descriptor"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Proposal->GetObjectField(TEXT("context"));
    const auto Rule = Proposal->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Spec = Rule->GetObjectField(TEXT("target_spec"));
    const FString Occurrence = TEXT("view-window-") + FString::ChrN(64, TEXT('b'));
    const FString NextRequest = Proposal->GetStringField(TEXT("request_id"));
    FString Error;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    const FString Command = TEXT("decline-ingress-1");
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("A may review only the free response"), Read() && CanDeclineRapidIngress(State) &&
        !State.Overwatch && !State.Counteroffensive && !State.HeroicIntervention && State.Options.IsEmpty() &&
        !State.RapidIngress->Binding && !ReviewableRapidIngress(State) && !ReviewableStratagem(State) && !Review.BeginIntoTheFray(State) &&
        MakeStratagemUse(State, *State.RapidIngress, Command).IsEmpty() &&
        MakeStratagemDecline(State, *Prior, Command).IsEmpty() && Review.Begin(State))) { return false; }
    TestEqualSensitive(TEXT("Owner and actor"), State.PlayerHeader(), FString(TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A")));
    const auto First = State.RapidIngress;
    Review.Cancel();
    TestTrue(TEXT("Cancel is local"), !Review.Matches(State) && Review.Begin(State) && !State.AcceptedActionCount);
    if (!TestTrue(TEXT("Same-revision refresh invalidates the review"), Read() && CanDeclineRapidIngress(State) &&
        !Review.Matches(State) && MakeStratagemDecline(State, *First, Command).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Offer = State.RapidIngress;
    E01::FCommandEnvelope Envelope;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Only the current request and visible revision"), Review.Begin(State) &&
        E01::ReadCommandEnvelope(MakeStratagemDecline(State, *Offer, Command), Envelope, ParseError,
            E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == Offer->Revision &&
        Envelope.RequestId && Envelope.RequestId->Equals(NextRequest, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
    const auto Body = Submission->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("One decline key without proposal or payment"), Submission->Values.Num() == 2 && Body->Values.Num() == 1 &&
        Body->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));
    for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bHandoffPending, &FLiveCoreState::bUnknown,
                      &FLiveCoreState::bCanReconcile, &FLiveCoreState::bDisplayDeclineSnapshot})
    {
        FLiveCoreState Changed = State;
        Changed.*Flag = true;
        TestTrue(TEXT("Stale review cannot submit"), !Review.Matches(Changed) &&
            MakeStratagemDecline(Changed, *Offer, Command).IsEmpty());
    }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Waiting = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            !State.CurrentDecline() && !State.RapidIngress && !Review.Matches(State) && State.Options.IsEmpty();
    };
    TestTrue(TEXT("B sees the turn while waiting for A"), Waiting() &&
        State.PlayerHeader().Equals(TEXT("PLAYER B   /   R2   /   TURN B   /   ACT A"), ESearchCase::CaseSensitive));
    TestTrue(TEXT("The null trigger exception is specific to 49.4"), Waiting(ECoreProfile::Core493) && !State.BattleTurn);
    Descriptor->RemoveField(TEXT("metadata"));
    TestTrue(TEXT("Rapid Ingress requires explicit null metadata"), Waiting() && !State.BattleTurn);
    Descriptor->SetObjectField(TEXT("metadata"), MakeShared<FJsonObject>());
    Context->SetObjectField(TEXT("trigger_payload"), MakeShared<FJsonObject>());
    TestTrue(TEXT("Rapid Ingress cannot fall back to ordinary trigger objects"), Waiting() && !State.BattleTurn);
    Context->RemoveField(TEXT("trigger_payload"));
    Descriptor->SetField(TEXT("metadata"), MakeShared<FJsonValueNull>());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    auto Blocked = [&](ECoreProfile Profile)
    {
        return Read(Profile) && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.CurrentDecline() && !State.RapidIngress && State.Options.IsEmpty();
    };
    TestTrue(TEXT("No old profile fallback"), Blocked(ECoreProfile::Core493) && !State.BattleTurn &&
        !Read(ECoreProfile::Invalid) && !State.RapidIngress);
    auto Block = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Replacement,
                     bool bPublicTurn = false)
    {
        const auto Original = Row->TryGetField(Key);
        Row->SetField(Key, Replacement);
        TestTrue(Key, Blocked(ECoreProfile::Core494) && State.BattleTurn.IsValid() == bPublicTurn);
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
        TestTrue(Key, Waiting() && State.BattleTurn.IsValid() == bPublicTurn);
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
        if (Original) { Row->SetField(Key, Original); } else { Row->RemoveField(Key); }
    };
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    Block(Root, TEXT("game_id"), Other);
    Block(Board, TEXT("request_id"), Other);
    Block(Proposal, TEXT("target_binding"), Other);
    Block(Data, TEXT("declinable"), MakeShared<FJsonValueBoolean>(false));
    Block(Data->GetObjectField(TEXT("handler_payload")), TEXT("proposal_request"), Other);
    Block(Data->GetObjectField(TEXT("parent")), TEXT("step"), MakeShared<FJsonValueString>(TEXT("move_units")));
    Block(Descriptor, TEXT("source_step"), MakeShared<FJsonValueString>(TEXT("end_movement_phase_reactions")));
    Block(Window, TEXT("blocks_parent"), MakeShared<FJsonValueBoolean>(false));
    Block(Timing, TEXT("trigger_event_id"), Other);
    Block(Timing, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    Block(Descriptor, TEXT("source_rule_id"), MakeShared<FJsonValueString>(TEXT("core:fire-overwatch")));
    Block(Descriptor, TEXT("metadata"), Other);
    Block(Context, TEXT("trigger_payload"), MakeShared<FJsonValueNull>());
    Block(Context, TEXT("timing_window_id"), MakeShared<FJsonValueString>(Occurrence));
    Block(Rule, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(2));
    Block(Rule, TEXT("handler_id"), MakeShared<FJsonValueString>(TEXT("core:fire-overwatch")));
    Block(Spec, TEXT("target_policy_id"), Other);
    // An unsupported submission schema disables A's controls without changing the public turn.
    Block(Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")), TEXT("proposal_schema_ref"), Other, true);
    TestTrue(TEXT("Restored offer"), Read() && CanDeclineRapidIngress(State));
    InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears the response"), !State.RapidIngress && !State.CurrentDecline());
    return true;
}

namespace LiveCoreRapidTest
{
bool Prepare(FAutomationTestBase& Test, const TSharedPtr<FJsonObject>& Root, TSharedPtr<FJsonObject>& LedgerA)
{
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    FString Text;
    TSharedPtr<FJsonObject> Example;
    E01::FReadError Error;
    if (!LoadSelected(Test, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text) ||
        !E01::ParseObject(Text, Example, Error)) { return false; }
    View->SetField(TEXT("public_army_rosters"), Example->TryGetField(TEXT("public_army_rosters")));
    // Synthetic snapshot. Deep Strike has arrived. No local placement is attempted.
    const auto Pose = Models->GetObjectField(TEXT("army-alpha:scout-redeploy-unit:core-intercessor-like:001"))->GetObjectField(TEXT("pose"));
    for (const auto& Pair : Models->Values)
    {
        const auto Member = Pair.Value->AsObject();
        if (Member->GetStringField(TEXT("unit_instance_id")) != TEXT("army-alpha:deep-strike-unit")) { continue; }
        Member->SetStringField(TEXT("state"), TEXT("placed"));
        Member->SetObjectField(TEXT("pose"), Pose);
    }
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    for (const auto& Value : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Value->AsObject();
        const FString Owner = Ledger->GetStringField(TEXT("player_id"));
        TArray<TSharedPtr<FJsonValue>> Grants;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const auto Grant = MakeShared<FJsonObject>();
            Grant->SetStringField(TEXT("player_id"), Owner);
            Grant->SetStringField(TEXT("transaction_id"), Owner + TEXT("-grant-") + LexToString(Index));
            Grant->SetStringField(TEXT("source_kind"), TEXT("command_phase_start"));
            Grant->SetStringField(TEXT("source_id"), FString::Printf(
                TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-%02d:active-player-%s"),
                Index / 2 + 1, Index % 2 == 0 ? TEXT("a") : TEXT("b")));
            Grant->SetNumberField(TEXT("battle_round"), Index / 2 + 1);
            Grant->SetNumberField(TEXT("amount"), 1);
            Grant->SetBoolField(TEXT("cap_exempt"), true);
            Grants.Add(MakeShared<FJsonValueObject>(Grant));
        }
        Ledger->SetArrayField(TEXT("transactions"), Grants);
        Ledger->SetNumberField(TEXT("command_points"), 4);
        if (Owner == TEXT("player-a")) { LedgerA = Ledger; }
    }
    return LedgerA.IsValid();
}

bool Issue(FAutomationTestBase& Test, const TSharedPtr<FJsonObject>& Root, const TSharedPtr<FJsonObject>& LedgerA,
    const FString& Unit, const FString& Model, const TSharedPtr<FJsonObject>& Binding)
{
    E01::FReadError ParseError;
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    TSharedPtr<FJsonObject> Placement, Use, Debit;
    if (!Test.TestTrue(TEXT("Synthetic 49.4 follow-up descriptors"), E01::ParseObject(TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "decision_type":"submit_placement_proposal","is_parameterized":true,
        "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
            "payload":{"submission_kind":"parameterized"}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"multi_model_placement",
            "submission_kind":"parameterized","proposal_kind":"strategic_reserves_placement","required_inputs":["model_poses"],
            "display_hints":{"confirm_label":"Submit Placement","decline_label":null},
            "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "minimum_selections":null,"maximum_selections":null,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                "exact_model_count":null,"must_preserve_coherency":true,"may_enter_engagement_range":null,
                "placement_kinds":["strategic_reserves"],"submission_schema_ref":"parameterized-submission.schema.json",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/generic_placement"},
            "submission_variants":[{"variant_id":"strategic_reserves_placement","interaction_kind":"multi_model_placement",
                "required_inputs":["model_poses"],"display_label":"Submit Placement",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/generic_placement"}]},
        "payload":{"proposal_request":{"decision_type":"submit_placement_proposal","actor_id":"player-a","game_id":"game-1",
            "battle_round":2,"phase":"movement","proposal_kind":"strategic_reserves_placement","movement_phase_action":null,
            "placement_kinds":["strategic_reserves"],"context":{"stratagem_handler_id":"core:rapid-ingress",
                "reserve_state":{"player_id":"player-a","reserve_origin":"declare_battle_formations",
                    "reserve_kind":"strategic_reserves","status":"in_reserves","arrived_battle_round":null,
                    "arrived_phase":null,"embarked_unit_instance_ids":[],"source_rule_ids":["strategic_reserves"],
                    "points_contribution":75,"declared_during_step":"declare_battle_formations",
                    "entered_reserves_battle_round":null,"entered_reserves_phase":null,"required_arrival_battle_round":null,
                    "required_arrival_phase":null,"required_arrival_source_rule_id":null,"required_arrival_placement_kind":null,
                    "destruction_deadline_policy":{"timing_kind":"end_of_battle_round_n","battle_round":3,
                        "exclude_during_battle_strategic_reserves":true,"only_declare_battle_formations":true,
                        "source_id":"mission:reserve-destruction"},
                    "destroyed_battle_round":null,"destroyed_at_end_of_battle":false,"large_model_exception_used":false,
                    "post_arrival_restrictions":[],"restriction_battle_round":null}}}}})"), Placement, ParseError) &&
        E01::ParseObject(TEXT(R"({
            "player_id":"player-a","active_player_id":"player-b","phase":"movement","battle_round":2,
            "use_id":"ingress-use","handler_id":"core:rapid-ingress","stratagem_id":"rapid-ingress",
            "source_id":"gw-11e-core-stratagems:core:rapid-ingress","selected_option_id":"submit_parameterized_payload",
            "command_point_cost":1,"command_point_transaction_id":"debit-a","command_point_modifier_ids":[],
            "command_point_modifier_source_ids":[],"effects_resolved":true,"unresolved_reason":null,
            "effect_selection":null,"effect_payload":null})"), Use, ParseError) &&
        E01::ParseObject(TEXT(R"({"player_id":"player-a","transaction_id":"debit-a","source_id":"ingress-use",
            "source_kind":"stratagem_spend","amount":-1,"cap_exempt":false,"battle_round":2})"), Debit, ParseError)))
    { return false; }
    const FString NextId = TEXT("view-request-") + FString::ChrN(64, TEXT('e'));
    const FString Result = TEXT("view-result-") + FString::ChrN(64, TEXT('f'));
    const auto Request = Placement->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto Context = Request->GetObjectField(TEXT("context"));
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const auto UnitValue = MakeShared<FJsonValueString>(Unit);
    for (const auto& Row : {Placement, Request, BoardUI}) { Row->SetStringField(TEXT("request_id"), NextId); }
    BoardUI->SetArrayField(TEXT("selected_or_acting_entity_ids"), {UnitValue});
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});
    Placement->GetObjectField(TEXT("interaction"))->SetArrayField(TEXT("selected_entity_ids"), {UnitValue});
    Request->SetStringField(TEXT("unit_instance_id"), Unit);
    Request->SetStringField(TEXT("spatial_context_hash"), FString::ChrN(64, TEXT('0')));
    Request->SetStringField(TEXT("source_decision_request_id"), Issued->GetStringField(TEXT("request_id")));
    Request->SetStringField(TEXT("source_decision_result_id"), Result);
    Context->SetArrayField(TEXT("model_instance_ids"), {MakeShared<FJsonValueString>(Model)});
    Context->SetArrayField(TEXT("component_unit_instance_ids"), {UnitValue});
    Context->GetObjectField(TEXT("reserve_state"))->SetStringField(TEXT("unit_instance_id"), Unit);
    Use->SetStringField(TEXT("request_id"), Issued->GetStringField(TEXT("request_id")));
    Use->SetStringField(TEXT("result_id"), Result);
    Use->SetStringField(TEXT("timing_window_id"), Issued->GetObjectField(TEXT("context"))->GetStringField(TEXT("timing_window_id")));
    Use->SetObjectField(TEXT("target_binding"), Binding);
    Use->SetArrayField(TEXT("targeted_unit_instance_ids"), {UnitValue});
    Use->SetArrayField(TEXT("affected_unit_instance_ids"), {UnitValue});
    Context->SetObjectField(TEXT("stratagem_use"), Use);
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Use)});
    View->SetObjectField(TEXT("pending_decision"), Placement);
    View->SetObjectField(TEXT("pending_proposal"), Request);
    auto Payments = LedgerA->GetArrayField(TEXT("transactions"));
    Payments.Add(MakeShared<FJsonValueObject>(Debit));
    LedgerA->SetArrayField(TEXT("transactions"), Payments);
    LedgerA->SetNumberField(TEXT("command_points"), 3);
    Root->SetNumberField(TEXT("session_revision"), 91);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidTarget494Test,
    "Warhammer.LiveCore.Unit.Movement.RapidTarget494", LiveSessionTestFlags)
bool FLiveCoreRapidTarget494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!LiveCoreRapidTest::Build(*this, Root, State)) { return false; }
    auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const FString Unit = TEXT("army-alpha:strategic-reserve-unit");
    const FString Model = TEXT("army-alpha:strategic-reserve-unit:core-vehicle-monster:001");
    const auto Reserve = Models->GetObjectField(Model);
    const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Model);
    const auto Squad = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Unit);
    TSharedPtr<FJsonObject> LedgerA;
    if (!LiveCoreRapidTest::Prepare(*this, Root, LedgerA)) { return false; }
    FString Error;
    const FString Id = TEXT("synthetic-ingress-1");
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Serialize(Root.ToSharedRef()), State.SessionId, State, Error,
            View->GetStringField(TEXT("viewer_player_id")), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    FLiveCoreStratagemReview Review;
    if (!TestTrue(TEXT("49.4 only, a paid response and a separate free response"), LedgerA &&
        Read(ECoreProfile::Core493) && !Review.BeginRapidIngress(State) && !Read(ECoreProfile::Core495) &&
        Read() && CanDeclineRapidIngress(State) && !ReviewableStratagem(State) && ReviewableRapidIngress(State) &&
        State.PlayerHeader().Equals(TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A"), ESearchCase::CaseSensitive) &&
        ReviewableRapidIngress(State)->UnitId.Equals(Unit, ESearchCase::CaseSensitive) && ReviewableRapidIngress(State)->Cost == 1 &&
        Review.Begin(State) && !Review.MatchesRapidIngress(State) && !Review.BeginRapidIngress(State))) { return false; }
    Review.Cancel();
    const auto First = State.RapidIngress;
    if (!TestTrue(TEXT("A paid review cannot become a decline or survive redelivery"), Review.BeginRapidIngress(State) &&
        !Review.Begin(State) && !Review.BeginIntoTheFray(State) && Review.MatchesRapidIngress(State) && Read() &&
        !Review.Matches(State) && MakeRapidIngress(State, *First, Id).IsEmpty())) { return false; }
    Review.Cancel();
    const auto Offer = State.RapidIngress;
    E01::FCommandEnvelope Command;
    E01::FReadError ParseError;
    if (!TestTrue(TEXT("Exactly the reviewed player request and revision"), Offer && Review.BeginRapidIngress(State) &&
        !Review.BeginRapidIngress(State) && MakeRapidIngress(State, *Offer, TEXT("bad id")).IsEmpty() &&
        MakeRapidIngress(State, FLiveCoreRapidIngressOffer(*Offer), Id).IsEmpty() &&
        MakeStratagemUse(State, *Offer, Id).IsEmpty() && !MakeStratagemDecline(State, *Offer, Id).IsEmpty() &&
        E01::ReadCommandEnvelope(MakeRapidIngress(State, *Offer, Id), Command, ParseError, E01::EWireProfile::Contract49) &&
        Command.RequestId && Command.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
        Command.ExpectedSessionRevision == Offer->Revision && Command.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
    const auto Body = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Proposal = Body->GetObjectField(TEXT("proposal"));
    const auto Binding = Proposal->GetObjectField(TEXT("target_binding"));
    const auto Issued = View->GetObjectField(TEXT("pending_proposal"));
    TestTrue(TEXT("No decline, pose or extra request fields. Core owns the catalog and window."),
        Body->Values.Num() == 1 && Proposal->Values.Num() == 5 && Binding->Values.Num() == 3 &&
        Proposal->GetStringField(TEXT("proposal_kind")) == TEXT("stratagem_target_binding") &&
        Proposal->TryGetField(TEXT("effect_selection"))->Type == EJson::Null &&
        Binding->GetStringField(TEXT("target_kind")) == TEXT("friendly_unit") &&
        Binding->GetStringField(TEXT("target_player_id")) == TEXT("player-a") &&
        Binding->GetStringField(TEXT("target_unit_instance_id")).Equals(Unit, ESearchCase::CaseSensitive) &&
        Proposal->GetObjectField(TEXT("context"))->GetStringField(TEXT("timing_window_id")).Equals(
            Issued->GetObjectField(TEXT("context"))->GetStringField(TEXT("timing_window_id")), ESearchCase::CaseSensitive) &&
        Proposal->GetObjectField(TEXT("catalog_record"))->GetStringField(TEXT("record_id")).Equals(
            Issued->GetObjectField(TEXT("catalog_record"))->GetStringField(TEXT("record_id")), ESearchCase::CaseSensitive));
    for (auto Flag : {&FLiveCoreState::bBusy, &FLiveCoreState::bHandoffPending, &FLiveCoreState::bUnknown,
                      &FLiveCoreState::bCanReconcile, &FLiveCoreState::bDisplayDeclineSnapshot})
    {
        auto Changed = State;
        Changed.*Flag = true;
        TestTrue(TEXT("No stale paid control"), !Review.Matches(Changed) && MakeRapidIngress(Changed, *Offer, Id).IsEmpty());
    }
    auto Changed = State;
    Changed.PublicPoints->CommandA = 3;
    TestTrue(TEXT("CP changed"), !Review.Matches(Changed));
    Changed = State;
    Changed.UnplacedModelCount = 0;
    TestTrue(TEXT("No remaining reserve"), !Review.Matches(Changed));
    Changed = State;
    Changed.BattleTurn.Reset();
    TestTrue(TEXT("Missing actor confirmation"), !Review.Matches(Changed));
    Review.Cancel();
    const auto Before = State;
    for (const TCHAR* Mode : {TEXT("-WarhammerCoreVersion=49.3.0"), TEXT("-WarhammerCoreVersion=49.5.0"),
        TEXT("-WarhammerCoreVersion=49.6.0"), TEXT("-WarhammerCoreVersion=49.4.0 -DelayedSpectator")})
    {
        auto Unsupported = MakeShared<FLiveCoreSession>(Mode);
        Unsupported->State = Before;
        Unsupported->VerifiedGameId = TEXT("game-1");
        Unsupported->RequestAttemptForTests = [&](const FString&, const FString&, bool, bool)
        { AddError(TEXT("Unexpected transport outside the 49.4 player client")); };
        TestTrue(TEXT("A copied state cannot override the session profile"),
            Review.BeginRapidIngress(Before) && !Review.Confirm(*Unsupported));
        Unsupported->Shutdown();
    }
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    const auto Drift = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Old = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Key, Read() && CanDeclineRapidIngress(State) && !ReviewableRapidIngress(State) &&
            !MakeStratagemDecline(State, *State.RapidIngress, Id).IsEmpty());
        if (Old) { Row->SetField(Key, Old); } else { Row->RemoveField(Key); }
    };
    Drift(Reserve, TEXT("rules_unit_instance_id"), Other);
    Drift(Reserve, TEXT("split_origin"), Other);
    Drift(Reserve, TEXT("owner_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
    Drift(Reserve->GetObjectField(TEXT("state_context")), TEXT("reserve_kind"), MakeShared<FJsonValueString>(TEXT("deep_strike")));
    Drift(Card, TEXT("model_profile_id"), Other);
    Drift(Card, TEXT("visible_status"), Other);
    Drift(Card->GetObjectField(TEXT("redaction")), TEXT("hidden"), MakeShared<FJsonValueBoolean>(true));
    Drift(Squad, TEXT("datasheet_id"), Other);
    Drift(Squad, TEXT("model_instance_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Drift(LedgerA, TEXT("command_points"), MakeShared<FJsonValueNumber>(3));
    Drift(LedgerA->GetArrayField(TEXT("transactions"))[0]->AsObject(), TEXT("source_id"), Other);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B sees the public turn without the paid offer"), Read() && !State.RapidIngress &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty() &&
        State.PlayerHeader().Equals(TEXT("PLAYER B   /   R2   /   TURN B   /   ACT A"), ESearchCase::CaseSensitive));
    TestTrue(TEXT("B never receives the control"), Read() && !State.CurrentDecline() && !ReviewableRapidIngress(State));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));

    if (!LiveCoreRapidTest::Issue(*this, Root, LedgerA, Unit, Model, Binding)) { return false; }
    const auto Request = View->GetObjectField(TEXT("pending_proposal"));
    const auto Context = Request->GetObjectField(TEXT("context"));
    const auto Use = Context->GetObjectField(TEXT("stratagem_use"));
    const auto Debit = LedgerA->GetArrayField(TEXT("transactions")).Last()->AsObject();
    const auto UnitValue = MakeShared<FJsonValueString>(Unit);
    const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
    const FString NextId = Request->GetStringField(TEXT("request_id"));
    if (!TestTrue(TEXT("New request, one payment and a separate mandatory placement"), Read() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.RapidPlacement &&
        State.Deployment && State.Deployment->RapidPlacement == State.RapidPlacement && State.Options.IsEmpty() && !State.CurrentDecline() && State.PublicPoints &&
        State.PublicPoints->CommandA == 3 && State.PublicPoints->CommandB == 4 && State.UnplacedModelCount == 1 &&
        State.PlayerHeader() == TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A"))) { return false; }
    const auto Damage = [&](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TSharedPtr<FJsonValue>& Value)
    {
        const auto Old = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Key, Read() && !State.RapidPlacement && !State.Deployment && !State.CurrentDecline() &&
            State.Options.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Row->SetField(Key, Old);
    };
    Damage(LedgerA, TEXT("command_points"), MakeShared<FJsonValueNumber>(4));
    Damage(Debit, TEXT("source_id"), Other);
    Damage(Debit, TEXT("amount"), MakeShared<FJsonValueNumber>(-2));
    Damage(Use, TEXT("command_point_transaction_id"), Other);
    Damage(Binding, TEXT("target_unit_instance_id"), Other);
    Damage(Request, TEXT("source_decision_result_id"), Other);
    Damage(Context, TEXT("stratagem_handler_id"), Other);
    Damage(Context, TEXT("model_instance_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{UnitValue}));
    Damage(Context->GetObjectField(TEXT("reserve_state")), TEXT("status"), MakeShared<FJsonValueString>(TEXT("arrived")));
    Damage(BoardUI, TEXT("request_id"), Other);
    Damage(Request, TEXT("source_decision_request_id"), MakeShared<FJsonValueString>(NextId));
    Damage(Context->GetObjectField(TEXT("reserve_state")), TEXT("large_model_exception_used"), MakeShared<FJsonValueBoolean>(true));
    Damage(Reserve->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape")), TEXT("radius_inches"),
        MakeShared<FJsonValueNumber>(0));
    Damage(View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("interaction"))
        ->GetObjectField(TEXT("constraints")), TEXT("proposal_schema_ref"), Other);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without the private placement panel"), Read() && !State.RapidPlacement && !State.Deployment &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));

    // Block transport before HTTP or credentials. A confirmation can issue exactly one POST.
    FString Bytes;
    TSharedPtr<FJsonObject> Receipt;
    if (!LoadReceiptControl(*this, TEXT("wire/movement_accepted/playerA.json"), Bytes) ||
        !E01::ParseObject(Bytes, Receipt, ParseError)) { return false; }
    const auto Meta = Receipt->GetObjectField(TEXT("session"));
    const auto Checkpoint = Receipt->GetObjectField(TEXT("checkpoint"));
    const auto Lifecycle = Meta->GetObjectField(TEXT("lifecycle_status"));
    Meta->SetStringField(TEXT("session_id"), Before.SessionId);
    Meta->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
    Meta->SetStringField(TEXT("engine_build_id"),
        TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));
    Lifecycle->SetStringField(TEXT("decision_type"), TEXT("submit_placement_proposal"));
    Root->SetStringField(TEXT("event_cursor"), Meta->GetStringField(TEXT("event_cursor")));
    for (const auto& Part : {Root, View})
    { Part->SetStringField(TEXT("projection_state_hash"), Meta->GetStringField(TEXT("projection_state_hash"))); }
    enum class EReply { Transport, Bare, WrongGame, WrongProfile, WrongRequest, NoAdvance, Rejected, Recorded, Accepted };
    for (const auto Case : {EReply::Transport, EReply::Bare, EReply::WrongGame, EReply::WrongProfile,
                           EReply::WrongRequest, EReply::NoAdvance,
                           EReply::Rejected, EReply::Recorded, EReply::Accepted})
    {
        int32 Posts = 0, Reads = 0;
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString&, bool bMutation, bool bAdmin)
        {
            TestTrue(TEXT("Player transport only"), !bAdmin && Verb == (bMutation ? TEXT("POST") : TEXT("GET")));
            if (bMutation) { ++Posts; } else { ++Reads; }
        };
        Client->State = Before;
        Client->VerifiedGameId = TEXT("game-1");
        const auto& Current = Client->GetState();
        if (!TestTrue(TEXT("Local cancel"), Review.BeginRapidIngress(Current))) { return false; }
        Review.Cancel();
        if (!TestTrue(TEXT("No double confirmation or stale controls"), Posts == 0 && Reads == 0 && !Review.Confirm(*Client) &&
            Review.BeginRapidIngress(Current) && Review.Confirm(*Client) && Posts == 1 && !Review.Confirm(*Client) &&
            !Current.PublicPoints && !Current.RapidIngress && !Client->BeginPlayerHandoff() && Client->PendingCommand))
        { return false; }
        const FString Original = Client->PendingCommand->Body;
        const bool bRejected = Case == EReply::Recorded || Case == EReply::Rejected;
        const FString OriginalId = Client->PendingCommand->Id;
        const auto ReplyBody = [&](EReply Kind)
        {
            const int32 Revision = Kind == EReply::NoAdvance || Kind == EReply::Rejected ? 83 : 91;
            for (const auto& Row : {Meta, Checkpoint}) { Row->SetNumberField(TEXT("session_revision"), Revision); }
            Lifecycle->SetStringField(TEXT("pending_request_id"), Kind == EReply::WrongRequest ? Offer->RequestId : NextId);
            Meta->SetStringField(TEXT("server_contract_version"), Kind == EReply::WrongProfile ? TEXT("49.3.0") : TEXT("49.4.0"));
            Meta->SetStringField(TEXT("game_id"), Kind == EReply::WrongGame ? TEXT("other") : TEXT("game-1"));
            Receipt->SetStringField(TEXT("command_id"), OriginalId);
            Receipt->SetBoolField(TEXT("accepted"), !bRejected);
            Receipt->SetBoolField(TEXT("committed"), Kind != EReply::Rejected);
            Receipt->SetStringField(TEXT("outcome_code"), bRejected ? TEXT("proposal_invalid") : TEXT("command_committed"));
            return Serialize(Receipt.ToSharedRef());
        };
        if (Case == EReply::Transport) { Client->HandleCommandReply(503, FString()); }
        else if (Case == EReply::Bare)
        {
            Client->HandleCommandReply(422, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                "error":{"code":"proposal_invalid","message":"Synthetic refusal."}})"));
        }
        else
        {
            Client->HandleCommandReply(bRejected ? 422 : 200, ReplyBody(Case));
        }
        const bool bUncertain = !bRejected && Case != EReply::Accepted;
        if (Case != EReply::Accepted)
        {
            Client->Refresh();
            if (!TestTrue(TEXT("No automatic retry, handoff, replacement or new review"),
                Current.bUnknown == bUncertain && Current.bLastCommandHasOutcome == bRejected && Current.bCanReconcile == bUncertain &&
                Current.AcceptedActionCount == 0 && !Client->BeginPlayerHandoff() && !Current.RapidIngress &&
                !Review.BeginRapidIngress(Current) && !Review.Confirm(*Client) &&
                Client->PendingCommand && Client->PendingCommand->Body == Original && Posts == 1 && Reads == 0 &&
                (Case != EReply::Bare || Current.Error.Contains(TEXT("HTTP 422"))))) { return false; }
        }
        if (bUncertain)
        {
            Client->BlockedReplyForTests.Emplace();
            Client->ReconcileUnknown();
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Only one explicit reconciliation in flight with the retained command"),
                Current.bBusy && Posts == 2 && Reads == 0 && Client->PendingCommand &&
                Client->PendingCommand->Id == OriginalId && Client->PendingCommand->Body == Original &&
                Client->PendingCommand->ExpectedRevision == Before.SessionRevision &&
                Client->PendingCommand->ViewerPlayerId == Before.ViewerPlayerId && Client->BlockedReplyForTests.GetValue()))
            { return false; }
            auto Reply = MoveTemp(Client->BlockedReplyForTests.GetValue());
            Client->BlockedReplyForTests.Reset();
            Client->State.bBusy = false;
            Client->State.LastHttpStatus = 200;
            Reply(200, ReplyBody(EReply::Accepted));
        }
        Client->ReconcileUnknown();
        if (bRejected)
        {
            TestTrue(TEXT("A bound refusal blocks replay"), Posts == 1 && Reads == 0 && !Current.bCanReconcile);
        }
        else
        {
            TestTrue(TEXT("Strict receipt, now verify the new delivery"), Current.AcceptedActionCount == 1 &&
                !Current.bUnknown && !Current.bCanReconcile && Current.SessionRevision == 91 && !Client->PendingCommand && !Client->BeginPlayerHandoff() && Reads == 1);
            LedgerA->SetNumberField(TEXT("command_points"), 4);
            Client->HandleProjectionReply(200, Serialize(Root.ToSharedRef()), {});
            TestTrue(TEXT("No actionable state on payment drift"), !Current.Error.IsEmpty() && !Current.RapidPlacement &&
                !Current.Deployment && !Current.CurrentDecline() && !Client->BeginPlayerHandoff() && Client->CanRefresh());
            LedgerA->SetNumberField(TEXT("command_points"), 3);
            Client->Refresh();
            const FString Cursor = Root->GetStringField(TEXT("event_cursor"));
            Root->SetStringField(TEXT("event_cursor"), FString::ChrN(64, TEXT('z')));
            Client->HandleProjectionReply(200, Serialize(Root.ToSharedRef()), {});
            TestTrue(TEXT("Even a valid placement must match the receipt"),
                !Current.RapidPlacement && !Current.Error.IsEmpty() && !Client->BeginPlayerHandoff());
            Root->SetStringField(TEXT("event_cursor"), Cursor);
            Client->Refresh();
            Client->HandleProjectionReply(200, Serialize(Root.ToSharedRef()), {});
            TestTrue(TEXT("GET only, one accepted target, no placement post, handoff clears details"),
                Current.RapidPlacement && Current.Deployment && Current.AcceptedActionCount == 1 && Current.Error.IsEmpty() &&
                Reads == 3 && Posts == (bUncertain ? 2 : 1) && Client->BeginPlayerHandoff() && !Current.RapidPlacement && !Current.Deployment &&
                !Current.PublicPoints);
        }
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidPlacement494Test,
    "Warhammer.LiveCore.Unit.Movement.RapidPlacement494", LiveSessionTestFlags)
bool FLiveCoreRapidPlacement494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    const FString Unit = TEXT("army-alpha:strategic-reserve-unit");
    const FString Model = TEXT("army-alpha:strategic-reserve-unit:core-vehicle-monster:001");
    const FString Retry = TEXT("view-request-") + FString::ChrN(64, TEXT('1'));
    const FString Shooting = TEXT("view-request-") + FString::ChrN(64, TEXT('2'));
    TSharedPtr<FJsonObject> Root, LedgerA;
    FLiveCoreState State;
    if (!LiveCoreRapidTest::Build(*this, Root, State) || !LiveCoreRapidTest::Prepare(*this, Root, LedgerA)) { return false; }
    const auto Binding = MakeShared<FJsonObject>();
    Binding->SetStringField(TEXT("target_kind"), TEXT("friendly_unit"));
    Binding->SetStringField(TEXT("target_player_id"), TEXT("player-a"));
    Binding->SetStringField(TEXT("target_unit_instance_id"), Unit);
    if (!LiveCoreRapidTest::Issue(*this, Root, LedgerA, Unit, Model, Binding)) { return false; }
    const FString Paid = Serialize(Root.ToSharedRef());
    FString Error, Example;
    auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(Paid, State.SessionId, State, Error, TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, Profile);
    };
    if (!TestTrue(TEXT("One paid mandatory placement, no ordinary or alternate method fallback"),
        Read(ECoreProfile::Core493) && !State.Deployment && !Read(ECoreProfile::Core495) && Read() &&
        State.Deployment && State.RapidPlacement && State.Deployment->IsStrategicReserves() &&
        State.Deployment->HasPlacementContext() && !State.Deployment->ArrivalMethods && !State.CurrentDecline() &&
        State.Deployment->Members.Num() == 1 && State.Deployment->Members[0].ModelId == Model &&
        !State.Deployment->RequiresPlacedStart() && !State.Deployment->SupportsWaypoints())) { return false; }

    const auto Original = *State.Deployment;
    FDeploymentDraft Draft;
    const FDeploymentRow Good{Model, TEXT("7"), TEXT("57"), TEXT("0")};
    const FDeploymentRow Invalid{Model, TEXT("7"), TEXT("55"), TEXT("0")};
    if (!TestTrue(TEXT("Edit keeps the text locally and clears the proposed pose"),
        !Draft.Review(Original, {Good, Good}) && !Draft.Review(Original, {{Model, TEXT("7"), TEXT("55x")}}) &&
        !Draft.SelectArrivalMethod(Original, ELiveCorePlacementChoice::DeepStrike) &&
        Draft.Review(Original, {Good}) && Draft.Poses.Num() == 1 &&
        Draft.Poses[0].PositionInches == FVector2D(7, 57) && Draft.Poses[0].FacingDegrees == 0)) { return false; }
    Draft.Edit();
    const auto Poses = TArray<FLiveCoreDeploymentPose>{{Model, FVector2D(7, 57), 0}};
    auto Altered = Original;
    Altered.ProposalDigest += TEXT("changed");
    if (!TestTrue(TEXT("Same revision redelivery retires the prior review"),
        Draft.Rows.Num() == 1 && Draft.Rows[0].Y == TEXT("57") && Draft.Poses.IsEmpty() &&
        Draft.Review(Original, {Invalid}) && Read() && State.Deployment && !Original.Matches(*State.Deployment) &&
        MakeDeploymentCommand(Original, TEXT("test"), Poses, ELiveCorePlacementChoice::DeepStrike).IsEmpty() &&
        MakeDeploymentCommand(Altered, TEXT("test"), Poses).IsEmpty())) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("The fresh editor has no inherited coordinates"), Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() && !Draft.Offer);
    for (const TCHAR* Mode : {TEXT("-WarhammerCoreVersion=49.3.0"), TEXT("-WarhammerCoreVersion=49.5.0"),
        TEXT("-WarhammerCoreVersion=49.6.0"), TEXT("-WarhammerCoreVersion=49.4.0 -DelayedSpectator")})
    {
        auto Other = MakeShared<FLiveCoreSession>(Mode);
        Other->RequestAttemptForTests = [&](const FString&, const FString&, bool, bool) { AddError(TEXT("Outside 49.4 player mode")); };
        Other->State = State;
        Other->VerifiedGameId = TEXT("game-1");
        TestFalse(TEXT("Cannot borrow the reviewed player delivery"), Other->SubmitDeployment(*State.Deployment, Poses));
        Other->Shutdown();
    }
    if (!LoadReceiptControl(*this, TEXT("wire/movement_accepted/playerA.json"), Example)) { return false; }
    enum class EPath { Direct, Corrected, WrongRetry, Bare };
    for (const auto Path : {EPath::Direct, EPath::Corrected, EPath::WrongRetry, EPath::Bare})
    {
        E01::FReadError ParseError;
        TSharedPtr<FJsonObject> Page, Receipt;
        if (!E01::ParseObject(Paid, Page, ParseError) || !E01::ParseObject(Example, Receipt, ParseError)) { return false; }
        const auto View = Page->GetObjectField(TEXT("projection"));
        const auto Board = View->GetObjectField(TEXT("battlefield_view"));
        const auto BoardUI = Board->GetObjectField(TEXT("interaction"));
        const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
        const auto Meta = Receipt->GetObjectField(TEXT("session"));
        const auto Status = Meta->GetObjectField(TEXT("lifecycle_status"));
        const auto Range = Receipt->GetObjectField(TEXT("event_range"));
        Meta->SetStringField(TEXT("session_id"), State.SessionId);
        Meta->SetStringField(TEXT("game_id"), TEXT("game-1"));
        Meta->SetStringField(TEXT("server_contract_version"), TEXT("49.4.0"));
        Meta->SetStringField(TEXT("engine_build_id"),
            TEXT("warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"));

        int32 Posts = 0, Reads = 0;
        auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.4.0"));
        Client->RequestAttemptForTests = [&](const FString& Verb, const FString&, bool bMutation, bool bAdmin)
        {
            TestTrue(TEXT("Only player commands and projection reads"), !bAdmin && Verb == (bMutation ? TEXT("POST") : TEXT("GET")));
            if (bMutation) { ++Posts; } else { ++Reads; }
        };
        Client->VerifiedGameId = TEXT("game-1");
        const auto& Current = Client->GetState();
        auto Block = [&](const TCHAR* Label, auto Change)
        {
            Client->State = State;
            Change(Client->State);
            TestTrue(Label, !Client->SubmitDeployment(*State.Deployment, Poses) && !Posts && !Reads);
        };
        Block(TEXT("Redelivery"), [&](auto& S) { S.Deployment = Original; });
        Block(TEXT("Stale session"), [](auto& S) { ++S.SessionRevision; });
        Block(TEXT("Wrong player"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
        Block(TEXT("Other projection"), [](auto& S) { ++S.ProjectionVersion; });
        Block(TEXT("Board changed"), [](auto& S) { S.Models[0].PositionInches.X += 1; });
        Block(TEXT("Payment changed"), [](auto& S) { S.PublicPoints->CommandA = 4; });
        Block(TEXT("Missing turn"), [](auto& S) { S.BattleTurn.Reset(); });
        Client->State = State;
        const bool bDirect = Path == EPath::Direct;
        const double ExpectedX = bDirect ? 7.25 : 7.0;
        const double ExpectedFacing = bDirect ? 45.0 : 0.0;
        auto Confirm = [&](const FDeploymentRow& Row, int32 Y)
        {
            FDeploymentDraft Local;
            if (!Current.Deployment || !Local.Review(*Current.Deployment, {Row})) { return false; }
            const auto Offer = *Local.Offer;
            const int32 Before = Posts;
            if (!Client->SubmitDeployment(Offer, Local.Poses) || !Client->PendingCommand ||
                Client->SubmitDeployment(Offer, Local.Poses) || Posts != Before + 1 || Current.Deployment ||
                Current.RapidPlacement || Client->BeginPlayerHandoff()) { return false; }
            E01::FCommandEnvelope Command;
            if (!E01::ReadCommandEnvelope(Client->PendingCommand->Body, Command, ParseError, E01::EWireProfile::Contract49) ||
                !Command.RequestId || *Command.RequestId != Offer.RequestId || Command.ExpectedSessionRevision != Offer.Revision ||
                Command.SubmissionKind != TEXT("parameterized_payload")) { return false; }
            const auto Payload = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
            const auto Attempt = Payload->GetObjectField(TEXT("attempted_placement"));
            const auto& Members = Attempt->GetArrayField(TEXT("model_placements"));
            if (Members.Num() != 1) { return false; }
            const auto Member = Members[0]->AsObject();
            const auto Pose = Member->GetObjectField(TEXT("pose"));
            const auto Position = Pose->GetObjectField(TEXT("position"));
            return Payload->Values.Num() == 5 && Payload->GetStringField(TEXT("proposal_request_id")) == Offer.RequestId &&
                Payload->GetStringField(TEXT("proposal_kind")) == TEXT("strategic_reserves_placement") &&
                Payload->GetStringField(TEXT("placement_kind")) == TEXT("strategic_reserves") &&
                Payload->GetStringField(TEXT("unit_instance_id")) == Unit &&
                Member->GetStringField(TEXT("model_instance_id")) == Model && Attempt->GetStringField(TEXT("army_id")) == TEXT("army-alpha") &&
                Member->GetStringField(TEXT("player_id")) == TEXT("player-a") && Member->GetStringField(TEXT("unit_instance_id")) == Unit &&
                Position->GetNumberField(TEXT("x")) == ExpectedX && Position->GetNumberField(TEXT("y")) == Y &&
                Position->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == ExpectedFacing;
        };
        auto Advance = [&](bool bSuccess)
        {
            const int32 Revision = bSuccess ? 124 : 97;
            const FString Hash = FString::ChrN(64, bSuccess ? TEXT('a') : TEXT('b'));
            const FString Cursor = FString::ChrN(64, bSuccess ? TEXT('X') : TEXT('Y'));
            Range->SetStringField(TEXT("from_cursor"), Page->GetStringField(TEXT("event_cursor")));
            Range->SetStringField(TEXT("to_cursor"), Cursor);
            const auto Checkpoint = Receipt->GetObjectField(TEXT("checkpoint"));
            for (const auto& Part : {Meta, Checkpoint, Page})
            {
                Part->SetNumberField(TEXT("session_revision"), Revision);
                Part->SetStringField(TEXT("event_cursor"), Cursor);
                Part->SetStringField(TEXT("projection_state_hash"), Hash);
            }
            View->SetStringField(TEXT("projection_state_hash"), Hash);
            Receipt->SetStringField(TEXT("command_id"), Client->PendingCommand->Id);
            Receipt->SetBoolField(TEXT("accepted"), bSuccess);
            Receipt->SetBoolField(TEXT("committed"), true);
            Receipt->SetStringField(TEXT("outcome_code"), bSuccess ? TEXT("command_committed") : TEXT("proposal_invalid"));
        };
        if (Path != EPath::Direct)
        {
            if (!TestTrue(TEXT("Core alone decides whether Y 55 is valid"), Confirm(Invalid, 55))) { return false; }
            const FString OriginalBytes = Client->PendingCommand->Body;
            if (Path == EPath::Bare)
            {
                Client->HandleCommandReply(422, TEXT(R"({"schema_version":"error-envelope-v2-diagnostics",
                    "error":{"code":"proposal_invalid","message":"Synthetic refusal."}})"));
            }
            else
            {
                Advance(false);
                TSharedPtr<FJsonObject> Payload;
                if (!E01::ParseObject(TEXT(R"({"phase_body_status":"rapid_ingress_placement_invalid",
                    "game_id":"game-1","battle_round":2,"phase":"movement","player_id":"player-a","active_player_id":"player-b",
                    "proposal_kind":"strategic_reserves_placement","placement_kind":"strategic_reserves",
                    "violations":[{"violation_code":"strategic_reserves_edge_distance","message":"Synthetic edge failure.",
                    "blocker_id":"never-display"}]})"), Payload, ParseError)) { return false; }
                Payload->SetStringField(TEXT("request_id"), Original.RequestId);
                Payload->SetStringField(TEXT("result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('4')));
                Payload->SetStringField(TEXT("unit_instance_id"), Unit);
                Payload->SetStringField(TEXT("next_request_id"), Path == EPath::WrongRetry ? Original.RequestId : Retry);
                Payload->GetArrayField(TEXT("violations"))[0]->AsObject()->SetStringField(TEXT("model_instance_id"), Model);
                Status->SetObjectField(TEXT("payload"), Payload);
                Status->SetStringField(TEXT("status_kind"), TEXT("invalid"));
                Status->SetStringField(TEXT("message"), TEXT("Rapid Ingress placement is invalid."));
                for (const TCHAR* Key : {TEXT("pending_request_id"), TEXT("decision_type"), TEXT("actor_id")})
                { Status->SetField(Key, MakeShared<FJsonValueNull>()); }
                Client->HandleCommandReply(422, Serialize(Receipt.ToSharedRef()));
            }
            if (Path != EPath::Corrected)
            {
                Client->Refresh();
                TestTrue(TEXT("Unbound or stale rejection cannot reopen the editor"), Current.bUnknown && Current.bCanReconcile &&
                    Client->PendingCommand && Client->PendingCommand->Body == OriginalBytes && !Current.Deployment &&
                    Posts == 1 && Reads == 0 && !Client->BeginPlayerHandoff());
                Client->ReconcileUnknown();
                TestTrue(TEXT("Only explicit reconciliation repeats the same command"), Client->PendingCommand &&
                    Client->PendingCommand->Body == OriginalBytes && Posts == 2 && Reads == 0);
                Client->Shutdown();
                continue;
            }
            Client->ReconcileUnknown();
            if (!TestTrue(TEXT("Recorded rejection is final for this command. Only GET can deliver a replacement."),
                Current.bLastCommandCommitted && !Current.bLastCommandAccepted && Current.AcceptedActionCount == 0 &&
                !Current.bUnknown && !Client->PendingCommand && !Current.Deployment && Posts == 1 && Reads == 1 &&
                Current.Error.Contains(TEXT("HTTP 422")) && Current.Error.Contains(TEXT("rapid_ingress_placement_invalid")) &&
                Current.Error.Contains(TEXT("strategic_reserves_edge_distance")) && !Current.Error.Contains(TEXT("never-display")))) { return false; }
            const auto Request = View->GetObjectField(TEXT("pending_proposal"));
            const auto Decision = View->GetObjectField(TEXT("pending_decision"));
            for (const auto& Row : {Request, BoardUI, Decision}) { Row->SetStringField(TEXT("request_id"), Retry); }
            const auto Use = Request->GetObjectField(TEXT("context"))->GetObjectField(TEXT("stratagem_use"));
            // Re-parsing the paid snapshot split the duplicate proposal and use records.
            // Keep the wire copies in sync as we vary the replacement request and debit.
            const auto StandalonePlacement = [&]()
            {
                FLiveCoreState Fresh;
                Fresh.bHasSession = true;
                Fresh.SessionId = State.SessionId;
                FString Failure;
                return ReadProjection(Serialize(Page.ToSharedRef()), State.SessionId, Fresh, Failure,
                    TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, ECoreProfile::Core494) &&
                    Fresh.Deployment && Fresh.RapidPlacement && Fresh.RequestId == Retry;
            };
            TestFalse(TEXT("A stale nested proposal cannot open the replacement editor"), StandalonePlacement());
            Decision->GetObjectField(TEXT("payload"))->SetObjectField(TEXT("proposal_request"), Request);
            View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Use)});
            const auto& Ledgers = View->GetArrayField(TEXT("public_command_point_ledgers"));
            for (const auto& Row : Ledgers)
            {
                if (Row->AsObject()->GetStringField(TEXT("player_id")) != TEXT("player-a")) { continue; }
                const auto Spend = Row->AsObject()->GetArrayField(TEXT("transactions")).Last()->AsObject();
                Spend->SetStringField(TEXT("source_id"), TEXT("other-use"));
                Use->SetStringField(TEXT("use_id"), TEXT("other-use"));
                TestTrue(TEXT("The alternate payment is valid outside the prior checkpoint"), StandalonePlacement());
                Client->HandleProjectionReply(200, Serialize(Page.ToSharedRef()), {});
                TestTrue(TEXT("Another internally consistent payment cannot take over"), !Current.Deployment &&
                    !Client->BeginPlayerHandoff() && Client->CanRefresh() && Posts == 1);
                Spend->SetStringField(TEXT("source_id"), TEXT("ingress-use"));
                Use->SetStringField(TEXT("use_id"), TEXT("ingress-use"));
            }
            const auto OriginalBoard = Board->GetStringField(TEXT("battlefield_id"));
            Board->SetStringField(TEXT("battlefield_id"), TEXT("another-board"));
            TestTrue(TEXT("The alternate board is readable outside the prior checkpoint"), StandalonePlacement());
            Client->Refresh();
            Client->HandleProjectionReply(200, Serialize(Page.ToSharedRef()), {});
            TestTrue(TEXT("The replacement cannot change the board"), !Current.Deployment &&
                !Client->BeginPlayerHandoff() && Client->CanRefresh() && Posts == 1);
            Board->SetStringField(TEXT("battlefield_id"), OriginalBoard);
            Client->Refresh();
            Client->HandleProjectionReply(200, Serialize(Page.ToSharedRef()), {});
            if (!TestTrue(TEXT("Replacement requires a separate review and no additional spend"),
                Current.Deployment && Current.RapidPlacement && Current.RequestId == Retry && Current.SessionRevision == 97 &&
                !Current.Deployment->Matches(Original) && Current.PublicPoints && Current.PublicPoints->CommandA == 3 &&
                Current.PublicPoints->CommandB == 4 && Current.Error.Contains(TEXT("HTTP 422")) && Reads == 3 && Posts == 1))
            { return false; }
        }
        const FDeploymentRow Rotated{Model, TEXT("7.25"), TEXT("57"), TEXT("45")};
        if (!TestTrue(TEXT("Single reviewed attempt at Y 57"), Confirm(bDirect ? Rotated : Good, 57))) { return false; }
        Advance(true);
        Status->SetStringField(TEXT("status_kind"), TEXT("waiting_for_decision"));
        Status->SetStringField(TEXT("decision_type"), TEXT("select_shooting_unit"));
        Status->SetStringField(TEXT("actor_id"), TEXT("player-b"));
        Status->SetStringField(TEXT("pending_request_id"), Shooting);
        Status->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
        Status->SetField(TEXT("payload"), MakeShared<FJsonValueNull>());
        Client->HandleCommandReply(200, Serialize(Receipt.ToSharedRef()));
        TestTrue(TEXT("Arrival is checked before handoff"), Current.AcceptedActionCount == 1 &&
            !Current.Deployment && !Client->BeginPlayerHandoff() && !Client->PendingCommand);

        TSharedPtr<FJsonObject> Pending, Pose;
        if (!E01::ParseObject(TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
            "decision_type":"select_shooting_unit","is_parameterized":false,"actor_id":"player-b",
            "payload":{"phase":"shooting","battle_round":2,"game_id":"game-1","active_player_id":"player-b"},
            "options":[{"option_id":"army-beta:scout-redeploy-unit","label":"Scouts",
                "payload":{"unit_instance_id":"army-beta:scout-redeploy-unit"}}]})"), Pending, ParseError) ||
            !E01::ParseObject(TEXT(R"({"position":{"x_inches":7,"y_inches":55,"z_inches":0},"facing_degrees":0})"),
                Pose, ParseError)) { return false; }
        Pending->SetStringField(TEXT("request_id"), Shooting);
        BoardUI->SetStringField(TEXT("request_id"), Shooting);
        View->SetObjectField(TEXT("pending_decision"), Pending);
        View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
        View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
        Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), ExpectedX);
        Pose->SetNumberField(TEXT("facing_degrees"), ExpectedFacing);
        Models->GetObjectField(Model)->SetObjectField(TEXT("pose"), Pose);
        Models->GetObjectField(Model)->SetStringField(TEXT("state"), TEXT("placed"));
        Client->HandleProjectionReply(200, Serialize(Page.ToSharedRef()), {});
        TestTrue(TEXT("Wrong projected pose gives no action or replay"), !Current.Deployment &&
            !Client->BeginPlayerHandoff() && Client->CanRefresh() && !Current.Error.IsEmpty());
        Pose->GetObjectField(TEXT("position"))->SetNumberField(TEXT("y_inches"), 57);
        Client->Refresh();
        Client->HandleProjectionReply(200, Serialize(Page.ToSharedRef()), {});
        TestTrue(TEXT("All 14 models, one spend and B's Shooting unit still unanswered"), Current.Error.IsEmpty() &&
            Current.bLastCommandAccepted && Current.AcceptedActionCount == 1 && !Current.RapidPlacement && !Current.Deployment &&
            Current.PublicPoints && Current.PublicPoints->CommandA == 3 && Current.PublicPoints->CommandB == 4 &&
            Current.Models.Num() == 14 && !Current.UnplacedModelCount && Current.SessionRevision == 124 &&
            Current.RequestId == Shooting && Current.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
            Current.Options.IsEmpty() && Posts == (Path == EPath::Direct ? 1 : 2) && Client->BeginPlayerHandoff());
        Client->Shutdown();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchDeclineTest, "Warhammer.LiveCore.Unit.Overwatch.Decline", LiveSessionTestFlags)
bool FLiveCoreOverwatchDeclineTest::RunTest(const FString& Parameters)
{
    TSharedPtr<FJsonObject> Root;
    if (!LoadOverwatchControl(*this, Root)) { return false; }
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    const FString Text = Serialize(Root.ToSharedRef());
    const FString CommandId = TEXT("decline-Test.7");
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Text, State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493) && State.Overwatch.IsValid(); };
    if (!TestTrue(TEXT("Initial offer"), Read())) { return false; }
    FLiveCoreState Unsupported = State;
    TestTrue(TEXT("49.4 clears a stale diagnostic when both schema references are still 49.3"),
        LiveCoreProtocol::ReadProjection(Text, State.SessionId, Unsupported, Error, TEXT("player-b"), TEXT("game-1"),
            nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494) &&
        Unsupported.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
        !Unsupported.CurrentDecline() && Unsupported.Options.IsEmpty());
    const auto Previous = State.Overwatch;
    if (!TestTrue(TEXT("Identical projection refresh"), Read())) { return false; }
    TestTrue(TEXT("Old control is stale at the same revision"), LiveCoreProtocol::MakeStratagemDecline(State, *Previous, CommandId).IsEmpty());
    const auto Current = State.Overwatch;
    const FString Body = LiveCoreProtocol::MakeStratagemDecline(State, *Current, CommandId);
    E01::FCommandEnvelope Envelope;
    E01::FReadError ReadError;
    if (!TestTrue(TEXT("Diagnostic uses the v3 parameterized envelope"),
        E01::ReadCommandEnvelope(Body, Envelope, ReadError, E01::EWireProfile::Contract49) &&
        Envelope.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
    TestEqualSensitive(TEXT("Session preserved"), Envelope.SessionId, State.SessionId);
    TestEqualSensitive(TEXT("Command preserved"), Envelope.CommandId, CommandId);
    TestEqualSensitive(TEXT("Result bound to command"), Envelope.ResultId.GetValue(), CommandId + TEXT("-result"));
    TestEqualSensitive(TEXT("Issued request alias preserved"), Envelope.RequestId.GetValue(), FString(TEXT("viewer-B:Rx.41")));
    TestEqual(TEXT("B's exact visible event count"), Envelope.ExpectedSessionRevision, int64(83));
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestTrue(TEXT("Documented decline only, without target or proposal"), Payload->Values.Num() == 1 &&
        Payload->GetStringField(TEXT("submission_kind")).Equals(TEXT("decline_stratagem_window"), ESearchCase::CaseSensitive));

    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, LiveCoreProtocol::MakeStratagemDecline(Changed, *Current, CommandId).IsEmpty());
    };
    Block(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Block(TEXT("Different session"), [](auto& S) { S.SessionId = TEXT("other"); });
    Block(TEXT("Replaced request"), [](auto& S) { S.RequestId = TEXT("other"); });
    Block(TEXT("Newer receipt"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("Different delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("In flight"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Unresolved"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Privacy curtain"), [](auto& S) { S.bHandoffPending = true; });
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears the action"), !State.Overwatch.IsValid() &&
        LiveCoreProtocol::MakeStratagemDecline(State, *Current, CommandId).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDecisionInvalidationTest, "Warhammer.LiveCore.Unit.DecisionPresentationInvalidation", LiveSessionTestFlags)
bool FLiveCoreDecisionInvalidationTest::RunTest(const FString& Parameters)
{
    FString Text, Other, Error;
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text) || !Load(*this, TEXT("wire/view_initial/playerB.json"), Other)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { AddError(TEXT("Committed projection fixture is invalid.")); return false; }
    const FString Session = Root->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    if (!TestTrue(TEXT("Seed real actionable snapshot"), LiveCoreProtocol::ReadProjection(Text, Session, State, Error))) { return false; }
    const FString Request = State.RequestId;
    const uint64 Version = State.ProjectionVersion;
    TestFalse(TEXT("Foreign session cannot publish a presentation"), LiveCoreProtocol::ReadProjection(Text, TEXT("foreign-session"), State, Error));
    TestFalse(TEXT("Foreign viewer cannot publish a presentation"), LiveCoreProtocol::ReadProjection(Other, Session, State, Error));
    State.SessionRevision = 2;
    TestFalse(TEXT("Stale projection cannot publish a presentation"), LiveCoreProtocol::ReadProjection(Text, Session, State, Error));
    TestTrue(TEXT("Rejected projections preserve the last atomic presentation"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions);
    TestEqual(TEXT("Rejected projections preserve original request identity"), State.RequestId, Request);
    TestEqual(TEXT("Rejected projections do not advance delivery version"), State.ProjectionVersion, Version);

    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Production refresh/unknown invalidation is not no-pending"), State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
    TestTrue(TEXT("Invalidation clears stale request identity and type"), State.RequestId.IsEmpty() && State.RequestType.IsEmpty());
    TestEqual(TEXT("Invalidation clears actionable options"), State.Options.Num(), 0);
    TestEqual(TEXT("Local invalidation does not change authoritative revision"), State.SessionRevision, int64(2));
    TestEqual(TEXT("Local invalidation does not pretend a new projection arrived"), State.ProjectionVersion, Version);
    State.SessionRevision = 1;
    const auto Pending = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    Pending->SetStringField(TEXT("decision_type"), TEXT("hidden_decision"));
    Pending->SetStringField(TEXT("schema_version"), TEXT("invalid-hidden-schema"));
    TestFalse(TEXT("Malformed hidden projection cannot replace cleared controls"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    TestTrue(TEXT("Failed parse leaves decision information unavailable"), State.DecisionPresentation == ELiveCoreDecisionPresentation::Unavailable);
    TestTrue(TEXT("Failed parse cannot restore old or hidden identities"), State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty());
    TestTrue(TEXT("Fresh authenticated projection recovers after invalidation"), LiveCoreProtocol::ReadProjection(Text, Session, State, Error));
    TestTrue(TEXT("Recovered controls use current finite presentation"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions);
    TestEqual(TEXT("Recovered original request identity"), State.RequestId, Request);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOutcomeTest, "Warhammer.LiveCore.Unit.OutcomeAndUncertainErrors", LiveSessionTestFlags)
bool FLiveCoreOutcomeTest::RunTest(const FString& Parameters)
{
    FString Text, Error; if (!LoadReceiptControl(*this, TEXT("wire/finite_accepted/playerA.json"), Text)) { return false; }
    E01::FOutcome Base; E01::FReadError ReadError;
    if (!E01::ReadOutcome(200, Text, Base, ReadError, E01::EWireProfile::Contract49)) { AddError(TEXT("Committed outcome fixture could not be read.")); return false; }
    const FString Session = Base.Json->GetObjectField(TEXT("session"))->GetStringField(TEXT("session_id"));
    LiveCoreProtocol::FOutcome Outcome;
    TestTrue(TEXT("Derived receipt control binds original command/viewer/revision"), LiveCoreProtocol::ReadOutcome(Text, 200, Base.CommandId, Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    TestTrue(TEXT("Accepted and committed"), Outcome.bAccepted && Outcome.bCommitted && !Outcome.bRequiresReconciliation);
    TestEqual(TEXT("Returned synthetic visible-event count"), Outcome.Revision, int64(2));
    for (const FString& Incompatible : {
        Text.Replace(TEXT("session-command-outcome-v47-contract"), TEXT("session-command-outcome-v46-contract")),
        Text.Replace(TEXT("session-metadata-v47-contract"), TEXT("session-metadata-v46-contract")),
        Text.Replace(TEXT("49.4.0"), TEXT("49.2.0")),
        Text.Replace(TEXT("0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021"), TEXT("730bd603be5fa6d67b3b9460ce47902c57da9639759263b892c67810e4b21051"))})
    {
        TestFalse(TEXT("Mixed schema, sample build or different minor contract is refused"),
            LiveCoreProtocol::ReadOutcome(Incompatible, 200, Base.CommandId, Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    }
    TestFalse(TEXT("Wrong command receipt refused"), LiveCoreProtocol::ReadOutcome(Text, 200, TEXT("wrong-command"), Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    TestFalse(TEXT("Receipt cannot regress its retained viewer revision"), LiveCoreProtocol::ReadOutcome(Text, 200, Base.CommandId, Session, 3, false, TEXT("submit_finite_decision"), Outcome, Error));
    TestFalse(TEXT("Player receipt cannot stand in for administrator scope"), LiveCoreProtocol::ReadOutcome(Text, 200, Base.CommandId, Session, 1, true, TEXT("submit_finite_decision"), Outcome, Error));
    FString PreviousReceipt;
    if (!Load(*this, TEXT("wire/finite_accepted/playerA.json"), PreviousReceipt)) { return false; }
    TestFalse(TEXT("Original previous-Core receipt cannot be applied to the selected runtime"), LiveCoreProtocol::ReadOutcome(PreviousReceipt, 200, Base.CommandId, Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    const FString ErrorEnvelope(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"proposal_invalid\",\"message\":\"Actual engine message\"}}"));
    TestTrue(TEXT("Actual 422 error envelope retained"), LiveCoreProtocol::ReadOutcome(ErrorEnvelope, 422, Base.CommandId, Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    TestTrue(TEXT("422 without commit flags requires reconciliation, not assumed rollback"), Outcome.bError && Outcome.bRequiresReconciliation);
    TestTrue(TEXT("Actual supplied message preserved"), Outcome.Message.StartsWith(TEXT("Actual engine message")));
    TestTrue(TEXT("Missing detailed fidelity is explicit"), Outcome.Message.Contains(TEXT("Detailed engine reasons were not supplied")));
    TestTrue(TEXT("Received 500 is still not rollback proof"), LiveCoreProtocol::ReadOutcome(ErrorEnvelope, 500, Base.CommandId, Session, 1, false, TEXT("submit_finite_decision"), Outcome, Error) && Outcome.bRequiresReconciliation);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreProjectionVersionTest, "Warhammer.LiveCore.Unit.ProjectionVersionAndReadRecovery", LiveSessionTestFlags)
bool FLiveCoreProjectionVersionTest::RunTest(const FString& Parameters)
{
    FString Before, After, Receipt, Rejection, Error;
    if (!Load(*this, TEXT("wire/movement_before/playerA.json"), Before) || !Load(*this, TEXT("wire/movement_after/playerA.json"), After) ||
        !LoadReceiptControl(*this, TEXT("wire/movement_accepted/playerA.json"), Receipt) || !LoadReceiptControl(*this, TEXT("wire/movement_recorded_invalid/playerA.json"), Rejection)) { return false; }
    E01::FOutcome Original; E01::FReadError ReadError;
    if (!E01::ReadOutcome(200, Receipt, Original, ReadError, E01::EWireProfile::Contract49)) { AddError(TEXT("Committed movement receipt fixture is invalid.")); return false; }
    const FString Session = Original.Json->GetObjectField(TEXT("session"))->GetStringField(TEXT("session_id"));
    FLiveCoreState State;
    if (!TestTrue(TEXT("Actual pre-move DTO snapshot applied"), LiveCoreProtocol::ReadProjection(Before, Session, State, Error))) { return false; }
    const FLiveCoreState BeforeState = State;
    TMap<FString, FVector> OldPositions;
    for (const auto& Model : State.Models) { OldPositions.Add(Model.Id, Model.PositionInches); }
    LiveCoreProtocol::FOutcome Outcome;
    if (!TestTrue(TEXT("Derived accepted-move receipt control parsed"), LiveCoreProtocol::ReadOutcome(Receipt, 200, Original.CommandId, Session,
        Original.SessionRevision.GetValue() - 1, false, TEXT("submit_parameterized_decision"), Outcome, Error))) { return false; }
    TestTrue(TEXT("Production receipt-application path succeeds"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 200, true, State));
    TestEqual(TEXT("Receipt advances session lower bound"), State.SessionRevision, Outcome.Revision);
    TestEqual(TEXT("Receipt alone does not advance DTO revision"), State.ProjectionRevision, BeforeState.ProjectionRevision);
    TestEqual(TEXT("Receipt alone does not advance render cache version"), State.ProjectionVersion, BeforeState.ProjectionVersion);
    TestFalse(TEXT("Pre-receipt old projection remains rejected"), LiveCoreProtocol::ReadProjection(Before, Session, State, Error));
    TestEqual(TEXT("Rejected projection preserves cache version"), State.ProjectionVersion, BeforeState.ProjectionVersion);
    State.Error = TEXT("A prior projection GET failed.");
    if (!TestTrue(TEXT("Actual changed post-move DTO snapshot applied"), LiveCoreProtocol::ReadProjection(After, Session, State, Error))) { return false; }
    TestEqual(TEXT("DTO revision catches up only after valid parse"), State.ProjectionRevision, Outcome.Revision);
    TestEqual(TEXT("New DTO delivery advances render cache version"), State.ProjectionVersion, BeforeState.ProjectionVersion + 1);
    TestTrue(TEXT("Successful projection clears prior read failure"), State.Error.IsEmpty());
    bool bActualModelChanged = false;
    for (const auto& Model : State.Models)
    {
        const FVector* Old = OldPositions.Find(Model.Id);
        if (Old && !Old->Equals(Model.PositionInches, 0.000001)) { bActualModelChanged = true; }
    }
    TestTrue(TEXT("Regression fixture includes actual authoritative model movement"), bActualModelChanged);
    E01::FOutcome RejectedOriginal;
    if (!E01::ReadOutcome(422, Rejection, RejectedOriginal, ReadError, E01::EWireProfile::Contract49)) { AddError(TEXT("Recorded rejection fixture is invalid.")); return false; }
    LiveCoreProtocol::FOutcome Rejected;
    TestTrue(TEXT("Derived recorded-rejection control parsed"), LiveCoreProtocol::ReadOutcome(Rejection, 422, RejectedOriginal.CommandId, Session,
        RejectedOriginal.SessionRevision.GetValue() - 1, false, TEXT("submit_parameterized_decision"), Rejected, Error));
    FLiveCoreState RejectedState = BeforeState;
    TestTrue(TEXT("Derived known-rejection control applied"), LiveCoreProtocol::ApplyKnownCommandOutcome(Rejected, 422, true, RejectedState));
    const FString RecordedError = RejectedState.RecordedCommandError;
    TestFalse(TEXT("Recorded rejection detail exists"), RecordedError.IsEmpty());
    RejectedState.bHasSession = true;
    RejectedState.SessionId = Session;
    LiveCoreProtocol::InvalidateProjectionPresentation(RejectedState);
    RejectedState.Error = TEXT("A subsequent projection GET failed.");
    TestFalse(TEXT("A failed projection read cannot expose the old inventory"), Warhammer::LiveCore::CanInspect(RejectedState));
    TestTrue(TEXT("Fresh valid read recovers after the GET failure"), LiveCoreProtocol::ReadProjection(After, Session, RejectedState, Error));
    TestEqual(TEXT("Recovery preserves known recorded rejection details"), RejectedState.Error, RecordedError);
    if (!TestTrue(TEXT("Refreshed inventory is available despite the retained command diagnostic"),
        Warhammer::LiveCore::CanInspect(RejectedState) && !RejectedState.Models.IsEmpty())) { return false; }
    const FVector Above = Warhammer::LiveCore::DisplayPoint(RejectedState.Models[0].PositionInches,
        RejectedState.BoardBoundsInches.GetCenter()) + FVector(0, 0, 100);
    const int32 Hit = Warhammer::LiveCore::PickModel(RejectedState, Above, FVector(0, 0, -1));
    TestTrue(TEXT("Current tokens can be inspected again"), RejectedState.Models.IsValidIndex(Hit));
    TestTrue(TEXT("Recovery restores the unplaced count"), Warhammer::LiveCore::ModelSummary(RejectedState, Hit).Contains(TEXT("4 unplaced")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnedDiagnosticsTest, "Warhammer.LiveCore.Unit.ReturnedRejectionDiagnostics", LiveSessionTestFlags)
bool FLiveCoreReturnedDiagnosticsTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!LoadReceiptControl(*this, TEXT("wire/movement_recorded_invalid/playerA.json"), Text)) { return false; }
    E01::FOutcome Original; E01::FReadError ReadError;
    if (!E01::ReadOutcome(422, Text, Original, ReadError, E01::EWireProfile::Contract49)) { AddError(TEXT("Recorded rejection fixture could not be read.")); return false; }
    const FString Session = Original.Json->GetObjectField(TEXT("session"))->GetStringField(TEXT("session_id"));
    const int64 ExpectedRevision = Original.SessionRevision.GetValue() - 1;
    LiveCoreProtocol::FOutcome Outcome;
    if (!TestTrue(TEXT("Derived scoped-rejection control parsed"), LiveCoreProtocol::ReadOutcome(Text, 422, Original.CommandId, Session,
        ExpectedRevision, false, TEXT("submit_parameterized_decision"), Outcome, Error))) { return false; }
    TestEqual(TEXT("Actual returned lifecycle message retained"), Outcome.ReturnedLifecycleMessage, FString(TEXT("Normal Move path is invalid.")));
    if (!TestEqual(TEXT("Actual returned violation count"), Outcome.ReturnedViolations.Num(), 1)) { return false; }
    TestEqual(TEXT("Actual returned violation code retained"), Outcome.ReturnedViolations[0].Code, FString(TEXT("movement_distance_exceeded")));
    TestTrue(TEXT("Nullable violation field has its supplied value"), Outcome.ReturnedViolations[0].Field.IsSet() && Outcome.ReturnedViolations[0].Field.GetValue() == TEXT("witness"));
    FLiveCoreState State; State.SessionRevision = ExpectedRevision;
    TestTrue(TEXT("Known rejection applied"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State));
    TestTrue(TEXT("UI preserves actual supplied lifecycle message"), State.Error.Contains(TEXT("Normal Move path is invalid.")));
    TestTrue(TEXT("UI preserves actual supplied violation code"), State.Error.Contains(TEXT("movement_distance_exceeded")));
    TestTrue(TEXT("Lifecycle text is labelled as returned status, not invented current cause"), State.Error.Contains(TEXT("Returned lifecycle status:")));
    TestFalse(TEXT("No false missing-detail claim when diagnostics exist"), State.Error.Contains(TEXT("not supplied")));
    LiveCoreProtocol::FOutcome Foreign;
    TestFalse(TEXT("Scope validation precedes diagnostic extraction"), LiveCoreProtocol::ReadOutcome(Text, 422, Original.CommandId, Session,
        ExpectedRevision, true, TEXT("submit_parameterized_decision"), Foreign, Error));
    TestTrue(TEXT("Failed-scope output receives no lifecycle diagnostic"), Foreign.ReturnedLifecycleMessage.IsEmpty() && Foreign.ReturnedViolations.IsEmpty());
    const auto Lifecycle = Original.Json->GetObjectField(TEXT("session"))->GetObjectField(TEXT("lifecycle_status"));
    Lifecycle->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
    const auto Payload = Lifecycle->GetObjectField(TEXT("payload"));
    Payload->RemoveField(TEXT("proposal_validation")); Payload->RemoveField(TEXT("violation_code"));
    TestTrue(TEXT("Known outcome can legitimately omit diagnostic detail"), LiveCoreProtocol::ReadOutcome(Serialize(Original.Json.ToSharedRef()), 422,
        Original.CommandId, Session, ExpectedRevision, false, TEXT("submit_parameterized_decision"), Outcome, Error));
    TestTrue(TEXT("Known detail-free rejection still applied"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State));
    TestTrue(TEXT("Missing detail explicitly stated only when absent"), State.Error.Contains(TEXT("Detailed engine reasons were not supplied")));
    const FString ErrorEnvelope(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"proposal_invalid\",\"message\":\"Actual error message\"}}"));
    TestTrue(TEXT("Flagless 422 still requires same-command reconciliation"), LiveCoreProtocol::ReadOutcome(ErrorEnvelope, 422, Original.CommandId,
        Session, ExpectedRevision, false, TEXT("submit_parameterized_decision"), Outcome, Error) && Outcome.bRequiresReconciliation);
    const FString PreservedError = State.Error;
    TestFalse(TEXT("Flagless error cannot be promoted to a known recorded rejection"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State));
    TestEqual(TEXT("Unknown receipt does not overwrite recorded diagnostics"), State.Error, PreservedError);

    Payload->SetStringField(TEXT("phase_body_status"), TEXT("reinforcement_placement_invalid"));
    Payload->SetStringField(TEXT("placement_kind"), TEXT("deep_strike"));
    Payload->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    const auto Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("violation_code"), TEXT("end_on_model_overlap"));
    Row->SetStringField(TEXT("message"), TEXT("Synthetic overlap."));
    Row->SetStringField(TEXT("blocker_id"), TEXT("do-not-display"));
    Row->SetField(TEXT("battlefield_edge"), MakeShared<FJsonValueNull>());
    Row->SetField(TEXT("model_instance_id"), MakeShared<FJsonValueNull>());
    Payload->SetArrayField(TEXT("violations"), TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Row)});
    const auto ReadArrival = [&]()
    {
        return LiveCoreProtocol::ReadOutcome(Serialize(Original.Json.ToSharedRef()), 422, Original.CommandId, Session,
            ExpectedRevision, false, TEXT("submit_parameterized_decision"), Outcome, Error);
    };
    if (!TestTrue(TEXT("Direct arrival failure has no field"), ReadArrival() && Outcome.ReturnedViolations.Num() == 1 &&
        !Outcome.ReturnedViolations[0].Field.IsSet())) { return false; }
    TestTrue(TEXT("Report the supplied code and message only"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State) &&
        State.Error.Contains(TEXT("end_on_model_overlap")) && State.Error.Contains(TEXT("Synthetic overlap.")) &&
        !State.Error.Contains(TEXT("do-not-display")));
    Payload->SetStringField(TEXT("placement_kind"), TEXT("special_arrival"));
    TestTrue(TEXT("Do not assume other arrival details use this contract"), ReadArrival() && Outcome.ReturnedViolations.IsEmpty());
    Payload->SetStringField(TEXT("placement_kind"), TEXT("strategic_reserves"));
    Row->SetStringField(TEXT("violation_code"), TEXT("strategic_reserves_edge_distance"));
    Row->SetStringField(TEXT("message"), TEXT("Synthetic edge failure."));
    Row->SetStringField(TEXT("battlefield_edge"), TEXT("do-not-display-edge"));
    TestTrue(TEXT("Strategic Reserves uses only returned code and message"), ReadArrival() &&
        Outcome.ReturnedViolations.Num() == 1 && LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State) &&
        State.Error.Contains(TEXT("strategic_reserves_edge_distance")) && State.Error.Contains(TEXT("Synthetic edge failure.")) &&
        !State.Error.Contains(TEXT("do-not-display")));
    Payload->RemoveField(TEXT("placement_kind"));
    Payload->SetStringField(TEXT("phase_body_status"), TEXT("disembark_placement_invalid"));
    Row->SetStringField(TEXT("violation_code"), TEXT("disembark_distance"));
    Row->SetStringField(TEXT("message"), TEXT("Synthetic passenger distance failure."));
    Row->SetStringField(TEXT("source_rule_id"), TEXT("do-not-display-rule"));
    TestTrue(TEXT("Tactical Disembark shows the supplied reason without IDs"), ReadArrival() &&
        Outcome.ReturnedViolations.Num() == 1 && LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 422, true, State) &&
        State.Error.Contains(TEXT("disembark_distance")) && State.Error.Contains(TEXT("Synthetic passenger distance failure.")) &&
        !State.Error.Contains(TEXT("do-not-display")));
    Payload->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Do not use another player's direct details"), ReadArrival() && Outcome.ReturnedViolations.IsEmpty());
    Payload->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    Row->RemoveField(TEXT("message"));
    TestFalse(TEXT("Reject malformed arrival detail"), ReadArrival());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreVisibleCounterTest, "Warhammer.LiveCore.Unit.Core49.VisibleEventCounters", LiveSessionTestFlags)
bool FLiveCoreVisibleCounterTest::RunTest(const FString& Parameters)
{
    FString Text, Historical, Error;
    if (!LoadReceiptControl(*this, TEXT("wire/finite_accepted/playerA.json"), Text) ||
        !LoadHistorical(*this, TEXT("wire/finite_accepted/playerA.json"), Historical)) { return false; }
    E01::FOutcome Parsed; E01::FReadError ReadError;
    TestTrue(TEXT("Historical proof reader still accepts original44 receipt"), E01::ReadOutcome(200, Historical, Parsed, ReadError));
    TestFalse(TEXT("Historical proof reader does not silently adopt 49.4"), E01::ReadOutcome(200, Text, Parsed, ReadError));
    if (!E01::ReadOutcome(200, Text, Parsed, ReadError, E01::EWireProfile::Contract49)) { AddError(TEXT("Synthetic 49.4 receipt is invalid.")); return false; }
    const auto Metadata = Parsed.Json->GetObjectField(TEXT("session"));
    const auto Checkpoint = Parsed.Json->GetObjectField(TEXT("checkpoint"));
    const FString SessionId = Metadata->GetStringField(TEXT("session_id"));
    for (int64 Returned : {int64(1), int64(7)})
    {
        Metadata->SetNumberField(TEXT("session_revision"), static_cast<double>(Returned));
        Checkpoint->SetNumberField(TEXT("session_revision"), static_cast<double>(Returned));
        LiveCoreProtocol::FOutcome Outcome;
        TestTrue(TEXT("Committed player outcome can retain count or add multiple visible events"), LiveCoreProtocol::ReadOutcome(
            Serialize(Parsed.Json.ToSharedRef()), 200, Parsed.CommandId, SessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
        TestEqual(TEXT("Returned count is preserved without local arithmetic"), Outcome.Revision, Returned);
        FLiveCoreState State; State.SessionRevision = 1; State.ProjectionRevision = 1; State.ProjectionVersion = 9;
        TestTrue(TEXT("Known returned count applies in the same viewer namespace"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 200, true, State));
        TestEqual(TEXT("Receipt cannot fabricate a delivered projection"), State.ProjectionVersion, uint64(9));
        TestEqual(TEXT("Only returned session counter advances"), State.SessionRevision, Returned);
        State.SessionRevision = Returned + 1;
        TestFalse(TEXT("Historical retained receipt cannot roll back a newer same-viewer state"), LiveCoreProtocol::ApplyKnownCommandOutcome(Outcome, 200, true, State));
    }
    Metadata->SetNumberField(TEXT("session_revision"), 0); Checkpoint->SetNumberField(TEXT("session_revision"), 0);
    LiveCoreProtocol::FOutcome Outcome;
    TestFalse(TEXT("Receipt cannot regress its retained viewer's expected count"), LiveCoreProtocol::ReadOutcome(
        Serialize(Parsed.Json.ToSharedRef()), 200, Parsed.CommandId, SessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    Metadata->SetNumberField(TEXT("session_revision"), 1); Checkpoint->SetNumberField(TEXT("session_revision"), 1);
    Parsed.Json->SetBoolField(TEXT("accepted"), false); Parsed.Json->SetBoolField(TEXT("committed"), false);
    Parsed.Json->SetStringField(TEXT("outcome_code"), TEXT("proposal_invalid"));
    TestTrue(TEXT("Uncommitted player rejection preserves its expected viewer count"), LiveCoreProtocol::ReadOutcome(
        Serialize(Parsed.Json.ToSharedRef()), 422, Parsed.CommandId, SessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    Metadata->SetNumberField(TEXT("session_revision"), 2); Checkpoint->SetNumberField(TEXT("session_revision"), 2);
    TestFalse(TEXT("Uncommitted receipt cannot claim new committed work"), LiveCoreProtocol::ReadOutcome(
        Serialize(Parsed.Json.ToSharedRef()), 422, Parsed.CommandId, SessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSelectedPublicExampleTest, "Warhammer.LiveCore.Unit.Core49.SelectedPublicExample", LiveSessionTestFlags)
bool FLiveCoreSelectedPublicExampleTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!LoadSelected(*this, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), Text)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> View;
    if (!E01::ParseObject(Text, View, ReadError)) { AddError(TEXT("Selected public GameView example is invalid.")); return false; }
    AddInfo(TEXT("The entire exact selected public 49.3 GameView is parsed unchanged inside a synthetic session envelope; this is a source-example regression, not live HTTP evidence."));
    const FString Before = Serialize(View.ToSharedRef());
    const FString SessionId(TEXT("session-selected-public-example"));
    const auto Envelope = MakeShared<FJsonObject>();
    Envelope->SetStringField(TEXT("schema_version"), TEXT("session-projection-v10-viewer-identities"));
    Envelope->SetStringField(TEXT("session_id"), SessionId);
    Envelope->SetStringField(TEXT("game_id"), View->GetStringField(TEXT("game_id")));
    Envelope->SetNumberField(TEXT("session_revision"), 7);
    Envelope->SetStringField(TEXT("visibility_role"), View->GetStringField(TEXT("viewer_role")));
    Envelope->SetStringField(TEXT("projection_state_hash"), View->GetStringField(TEXT("projection_state_hash")));
    Envelope->SetStringField(TEXT("event_cursor"), TEXT("synthetic-opaque-cursor"));
    Envelope->SetNumberField(TEXT("retention_limit"), 4096);
    Envelope->SetNumberField(TEXT("revision_retention_limit"), 128);
    Envelope->SetObjectField(TEXT("projection"), View);
    FLiveCoreState State; State.SessionId = SessionId;
    if (!TestTrue(TEXT("Whole selected 49.3 GameView parses without schema or field rewriting"), LiveCoreProtocol::ReadProjection(
        Serialize(Envelope), SessionId, State, Error, View->GetStringField(TEXT("viewer_player_id")),
        FString(), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493)))
    { AddError(TEXT("Selected public example parse failed: ") + Error); return false; }
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto& Options = Pending->GetArrayField(TEXT("options"));
    TestEqual(TEXT("Selected example is the actual 49.3 request family"), Pending->GetStringField(TEXT("schema_version")), FString(TEXT("decision-request-view-v6-viewer-identities")));
    TestEqual(TEXT("Issued request alias remains byte-for-byte text"), State.RequestId, Pending->GetStringField(TEXT("request_id")));
    TestEqual(TEXT("Only the selected example's offered options are retained"), State.Options.Num(), Options.Num());
    for (int32 Index = 0; Index < State.Options.Num() && Index < Options.Num(); ++Index)
    {
        const auto Option = Options[Index]->AsObject();
        TestEqual(TEXT("Every issued option ID remains unchanged"), State.Options[Index].Id, Option->GetStringField(TEXT("option_id")));
        TestEqual(TEXT("Every supplied option label remains unchanged"), State.Options[Index].Label, Option->GetStringField(TEXT("label")));
    }
    TestTrue(TEXT("The complete public example object was not changed by parsing"), Serialize(View.ToSharedRef()).Equals(Before, ESearchCase::CaseSensitive));
    TestTrue(TEXT("Selected public rosters and actual battlefield bounds are available"), State.bHasPublicArmyRosters && State.PublicArmyRosters.Num() == View->GetArrayField(TEXT("public_army_rosters")).Num() && State.BoardBoundsInches.bIsValid);
    TestTrue(TEXT("All ten supplied 49.3 setup models are unplaced"), State.Models.IsEmpty() && State.UnplacedModelCount == 10);
    Pending->SetStringField(TEXT("schema_version"), TEXT("decision-request-view-v5-phase17n-step4"));
    TestFalse(TEXT("Historical pending-request family is rejected in the 49.3 reader"), LiveCoreProtocol::ReadProjection(
        Serialize(Envelope), SessionId, State, Error, TEXT("player-a"), FString(), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core493));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreViewerAliasTest, "Warhammer.LiveCore.Unit.Core49.ViewerAliases", LiveSessionTestFlags)
bool FLiveCoreViewerAliasTest::RunTest(const FString& Parameters)
{
    FString Text, Error;
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), Text)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root;
    if (!E01::ParseObject(Text, Root, ReadError)) { return false; }
    const auto Projection = Root->GetObjectField(TEXT("projection"));
    const auto Request = Projection->GetObjectField(TEXT("pending_decision"));
    const FString RequestAlias(TEXT("viewer-issued-request:opaque_009"));
    const FString OptionAlias(TEXT("viewer-issued-option:opaque_321"));
    Request->SetStringField(TEXT("request_id"), RequestAlias);
    Request->GetArrayField(TEXT("options"))[0]->AsObject()->SetStringField(TEXT("option_id"), OptionAlias);
    FLiveCoreState State;
    if (!TestTrue(TEXT("Viewer-issued request and option aliases parse without reconstruction"), LiveCoreProtocol::ReadProjection(
        Serialize(Root.ToSharedRef()), Root->GetStringField(TEXT("session_id")), State, Error))) { return false; }
    if (!TestTrue(TEXT("The synthetic current request has a supplied option"), !State.Options.IsEmpty())) { return false; }
    E01::FCommandEnvelope Envelope;
    if (!TestTrue(TEXT("Finite command retains JSON-safe aliases"), E01::ReadCommandEnvelope(LiveCoreProtocol::MakeFiniteCommand(
        Root->GetStringField(TEXT("session_id")), TEXT("alias-roundtrip-command"), State.SessionRevision, State.RequestId, State.Options[0].Id), Envelope, ReadError, E01::EWireProfile::Contract49))) { return false; }
    TestEqual(TEXT("Exact issued request reaches command unchanged"), Envelope.RequestId.GetValue(), RequestAlias);
    TestEqual(TEXT("Exact issued option reaches command unchanged"), Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")), OptionAlias);
    Projection->SetStringField(TEXT("projection_schema"), TEXT("game-view-v13-phase17n-step4"));
    TestFalse(TEXT("Old inner projection family is not silently accepted"), LiveCoreProtocol::ReadProjection(
        Serialize(Root.ToSharedRef()), Root->GetStringField(TEXT("session_id")), State, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreErrorDiagnosticsTest, "Warhammer.LiveCore.Unit.Core49.ErrorDiagnostics", LiveSessionTestFlags)
bool FLiveCoreErrorDiagnosticsTest::RunTest(const FString& Parameters)
{
    const FString Proposal(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"proposal_invalid\",\"message\":\"Core rejected supplied proposal\",\"diagnostics\":{\"kind\":\"proposal_validation\",\"violations\":[{\"violation_code\":\"movement_distance_exceeded\",\"field\":\"witness\"},{\"violation_code\":\"another_supplied_code\",\"field\":null}]}}}"));
    FString Error; LiveCoreProtocol::FOutcome Outcome;
    TestTrue(TEXT("Actual typed proposal diagnostics parse with their HTTP error"), LiveCoreProtocol::ReadOutcome(
        Proposal, 422, TEXT("retained-command"), TEXT("synthetic-session"), 7, false, TEXT("submit_parameterized_decision"), Outcome, Error));
    TestTrue(TEXT("Flagless diagnostics still require exact-command reconciliation"), Outcome.bError && Outcome.bRequiresReconciliation);
    TestTrue(TEXT("Supplied violation codes and nullable fields are displayed"), Outcome.Message.Contains(TEXT("movement_distance_exceeded [witness]")) && Outcome.Message.Contains(TEXT("another_supplied_code")));
    TestFalse(TEXT("Typed diagnostic detail is not mislabeled absent"), Outcome.Message.Contains(TEXT("not supplied")));
    TestFalse(TEXT("An error envelope cannot become an HTTP200 success"), LiveCoreProtocol::ReadOutcome(
        Proposal, 200, TEXT("retained-command"), TEXT("synthetic-session"), 7, false, TEXT("submit_parameterized_decision"), Outcome, Error));
    TestFalse(TEXT("Wrong diagnostic kind is rejected"), LiveCoreProtocol::ReadOutcome(Proposal.Replace(TEXT("proposal_validation"), TEXT("unsupported_reason")),
        422, TEXT("retained-command"), TEXT("synthetic-session"), 7, false, TEXT("submit_parameterized_decision"), Outcome, Error));
    TestFalse(TEXT("Malformed diagnostic field is rejected"), LiveCoreProtocol::ReadOutcome(Proposal.Replace(TEXT("\"field\":null"), TEXT("\"field\":3")),
        422, TEXT("retained-command"), TEXT("synthetic-session"), 7, false, TEXT("submit_parameterized_decision"), Outcome, Error));
    const FString Unsupported(TEXT("{\"schema_version\":\"error-envelope-v2-diagnostics\",\"error\":{\"code\":\"rule_path_unsupported\",\"message\":\"Core cannot resolve this path\",\"diagnostics\":{\"kind\":\"unsupported_reason\",\"reason_code\":\"supplied_unsupported_path\"}}}"));
    TestTrue(TEXT("Supplied unsupported reason is retained"), LiveCoreProtocol::ReadOutcome(Unsupported, 422, TEXT("retained-command"),
        TEXT("synthetic-session"), 7, false, TEXT("submit_parameterized_decision"), Outcome, Error) && Outcome.Message.Contains(TEXT("supplied_unsupported_path")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePublicRosterTest, "Warhammer.LiveCore.Unit.PublicRosterDisclosure", LiveSessionTestFlags)
bool FLiveCorePublicRosterTest::RunTest(const FString& Parameters)
{
    FString HistoricalProjection, SelectedExample, Error;
    if (!Load(*this, TEXT("wire/view_initial/playerA.json"), HistoricalProjection) ||
        !LoadSelected(*this, TEXT("contracts/examples/projections/initial_setup_view_player1.json"), SelectedExample)) { return false; }
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Root, Example;
    if (!E01::ParseObject(HistoricalProjection, Root, ReadError) || !E01::ParseObject(SelectedExample, Example, ReadError))
    { AddError(TEXT("Public roster parser-control inputs are invalid.")); return false; }
    AddInfo(TEXT("Derived parser controls combine the historical envelope/board with selected Core public roster example data; no runtime transition is claimed."));
    const FString Session = Root->GetStringField(TEXT("session_id"));
    const auto Projection = Root->GetObjectField(TEXT("projection"));
    const TArray<TSharedPtr<FJsonValue>> Rosters = Example->GetArrayField(TEXT("public_army_rosters"));
    if (!TestEqual(TEXT("Selected public example has both scoped roster rows"), Rosters.Num(), 2)) { return false; }
    const auto Own = Rosters[0]->AsObject();
    FLiveCoreState State;
    if (!TestTrue(TEXT("A synthetic current projection without optional roster data remains valid"), LiveCoreProtocol::ReadProjection(HistoricalProjection, Session, State, Error))) { return false; }
    TestFalse(TEXT("Absent optional roster inventory is unavailable"), State.bHasPublicArmyRosters);
    Projection->SetArrayField(TEXT("public_army_rosters"), Rosters);
    if (!TestTrue(TEXT("Selected public roster rows parse in the authenticated scope"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error))) { return false; }
    TestTrue(TEXT("Present optional inventory has explicit availability"), State.bHasPublicArmyRosters);
    if (!TestEqual(TEXT("Only the supplied roster rows are retained"), State.PublicArmyRosters.Num(), 2)) { return false; }
    const auto& OwnDto = State.PublicArmyRosters[0];
    if (!TestEqual(TEXT("Selected example contains one unit selection"), OwnDto.UnitSelectionIds.Num(), 1) ||
        !TestEqual(TEXT("Selected example contains one detachment"), OwnDto.DetachmentIds.Num(), 1)) { return false; }
    TestEqual(TEXT("Original army identity"), OwnDto.ArmyId, Own->GetStringField(TEXT("army_id")));
    TestEqual(TEXT("Original player identity"), OwnDto.PlayerId, Own->GetStringField(TEXT("player_id")));
    TestEqual(TEXT("Original faction identity"), OwnDto.FactionId, Own->GetObjectField(TEXT("detachment_selection"))->GetStringField(TEXT("faction_id")));
    TestEqual(TEXT("Original detachment identity"), OwnDto.DetachmentIds[0], Own->GetObjectField(TEXT("detachment_selection"))->GetArrayField(TEXT("detachment_ids"))[0]->AsString());
    TestEqual(TEXT("Original unit-selection identity"), OwnDto.UnitSelectionIds[0], Own->GetArrayField(TEXT("unit_selections"))[0]->AsObject()->GetStringField(TEXT("unit_selection_id")));
    TestTrue(TEXT("Own empty formations are disclosed, not unknown"), OwnDto.bAttachmentsDisclosed && OwnDto.bStartingCargoDisclosed && OwnDto.Attachments.IsEmpty() && OwnDto.StartingCargo.IsEmpty());
    TestFalse(TEXT("Opposing attachment null is not filled from config or own state"), State.PublicArmyRosters[1].bAttachmentsDisclosed);
    TestFalse(TEXT("Opposing cargo null is not filled from config or own state"), State.PublicArmyRosters[1].bStartingCargoDisclosed);
    TestFalse(TEXT("A null Warlord is not guessed from the unit list"), OwnDto.Warlord.IsSet());

    // Synthetic identity/disclosure controls: never infer these joins from a
    // placed model, array position, current casualties or colon-delimited IDs.
    const auto Warlord = MakeShared<FJsonObject>();
    Warlord->SetStringField(TEXT("unit_selection_id"), TEXT("selection:original-leader"));
    Warlord->SetStringField(TEXT("model_profile_id"), TEXT("profile:original-bearer"));
    Warlord->SetNumberField(TEXT("model_index"), 2);
    Warlord->SetStringField(TEXT("source_id"), TEXT("source:original-warlord"));
    Own->SetObjectField(TEXT("warlord_selection"), Warlord);
    const auto Enhancement = MakeShared<FJsonObject>();
    Enhancement->SetStringField(TEXT("target_unit_selection_id"), TEXT("selection:original-bodyguard"));
    Enhancement->SetStringField(TEXT("model_profile_id"), TEXT("profile:original-bearer"));
    Enhancement->SetNumberField(TEXT("model_index"), 3);
    Enhancement->SetStringField(TEXT("enhancement_id"), TEXT("enhancement:original"));
    Enhancement->SetStringField(TEXT("source_id"), TEXT("source:original-enhancement"));
    Own->SetArrayField(TEXT("enhancement_assignments"), { MakeShared<FJsonValueObject>(Enhancement) });
    const auto Attachment = MakeShared<FJsonObject>();
    Attachment->SetStringField(TEXT("source_unit_selection_id"), TEXT("selection:original-leader"));
    Attachment->SetStringField(TEXT("bodyguard_unit_selection_id"), TEXT("selection:original-bodyguard"));
    Own->SetArrayField(TEXT("attachment_declarations"), { MakeShared<FJsonValueObject>(Attachment) });
    const auto Cargo = MakeShared<FJsonObject>();
    Cargo->SetStringField(TEXT("transport_unit_selection_id"), TEXT("selection:original-transport"));
    Cargo->SetArrayField(TEXT("embarked_unit_selection_ids"), { MakeShared<FJsonValueString>(TEXT("selection:original-bodyguard")) });
    Own->SetArrayField(TEXT("dedicated_transport_manifests"), { MakeShared<FJsonValueObject>(Cargo) });
    if (!TestTrue(TEXT("Disclosed physical selection identities parse"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error))) { return false; }
    const auto& IdentityDto = State.PublicArmyRosters[0];
    if (!TestTrue(TEXT("Supplied Warlord is retained"), IdentityDto.Warlord.IsSet()) ||
        !TestEqual(TEXT("Supplied Enhancement count"), IdentityDto.Enhancements.Num(), 1) ||
        !TestEqual(TEXT("Supplied attachment count"), IdentityDto.Attachments.Num(), 1) ||
        !TestEqual(TEXT("Supplied cargo count"), IdentityDto.StartingCargo.Num(), 1)) { return false; }
    TestEqual(TEXT("Warlord original unit selection"), IdentityDto.Warlord->UnitSelectionId, FString(TEXT("selection:original-leader")));
    TestEqual(TEXT("Warlord original one-based model index"), IdentityDto.Warlord->ModelIndex, int64(2));
    TestEqual(TEXT("Warlord original source identity"), IdentityDto.Warlord->SourceId, FString(TEXT("source:original-warlord")));
    TestEqual(TEXT("Enhancement original profile"), IdentityDto.Enhancements[0].Bearer.ModelProfileId, FString(TEXT("profile:original-bearer")));
    TestEqual(TEXT("Enhancement original one-based index"), IdentityDto.Enhancements[0].Bearer.ModelIndex, int64(3));
    TestEqual(TEXT("Enhancement original identity"), IdentityDto.Enhancements[0].EnhancementId, FString(TEXT("enhancement:original")));
    TestEqual(TEXT("Attachment original physical selection"), IdentityDto.Attachments[0].SourceUnitSelectionId, FString(TEXT("selection:original-leader")));
    TestEqual(TEXT("Cargo original physical selection"), IdentityDto.StartingCargo[0].EmbarkedUnitSelectionIds[0], FString(TEXT("selection:original-bodyguard")));

    Own->SetField(TEXT("attachment_declarations"), MakeShared<FJsonValueNull>());
    Own->SetField(TEXT("dedicated_transport_manifests"), MakeShared<FJsonValueNull>());
    if (!TestTrue(TEXT("A fresh undisclosed projection replaces formerly visible formation data"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error))) { return false; }
    TestTrue(TEXT("Null clears all earlier formation rows without substituting empty-visible"),
        !State.PublicArmyRosters[0].bAttachmentsDisclosed && !State.PublicArmyRosters[0].bStartingCargoDisclosed &&
        State.PublicArmyRosters[0].Attachments.IsEmpty() && State.PublicArmyRosters[0].StartingCargo.IsEmpty());
    const uint64 Version = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Production refresh/unknown invalidation clears prior roster disclosure"), !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty());
    TestEqual(TEXT("Invalidation does not invent a new applied projection"), State.ProjectionVersion, Version);
    Own->SetStringField(TEXT("attachment_declarations"), TEXT("invalid"));
    TestFalse(TEXT("Malformed present disclosure rejects the complete snapshot"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    TestEqual(TEXT("Malformed disclosure cannot publish a partial DTO"), State.ProjectionVersion, Version);
    TestTrue(TEXT("Malformed refresh cannot restore invalidated roster rows"), !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty());
    Own->SetField(TEXT("attachment_declarations"), MakeShared<FJsonValueNull>());
    Warlord->SetNumberField(TEXT("model_index"), 0);
    TestFalse(TEXT("A zero model index is not converted to a different physical bearer"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    Warlord->SetNumberField(TEXT("model_index"), 2.5);
    TestFalse(TEXT("A fractional model index is not rounded"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    Warlord->SetNumberField(TEXT("model_index"), 2);
    Projection->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    FLiveCoreState Foreign;
    TestFalse(TEXT("Foreign viewer is rejected before public roster extraction"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, Foreign, Error));
    TestTrue(TEXT("Rejected foreign projection leaves no roster DTO"), !Foreign.bHasPublicArmyRosters && Foreign.PublicArmyRosters.IsEmpty());
    Projection->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Projection->SetField(TEXT("public_army_rosters"), MakeShared<FJsonValueNull>());
    TestFalse(TEXT("Present null inventory is malformed, distinct from absence"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    Projection->SetArrayField(TEXT("public_army_rosters"), {});
    TestTrue(TEXT("A supported empty inventory parses"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    TestTrue(TEXT("Empty inventory clears all previous roster rows"), State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty());
    Projection->RemoveField(TEXT("public_army_rosters"));
    TestTrue(TEXT("Optional data can become unavailable on a later snapshot"), LiveCoreProtocol::ReadProjection(Serialize(Root.ToSharedRef()), Session, State, Error));
    TestTrue(TEXT("Unavailable inventory clears previous availability and rows"), !State.bHasPublicArmyRosters && State.PublicArmyRosters.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreExplicitPlayerScopeTest,
    "Warhammer.LiveCore.Unit.Handoff.ExpectedPlayerScope", LiveSessionTestFlags)
bool FLiveCoreExplicitPlayerScopeTest::RunTest(const FString& Parameters)
{
    FString MetadataText, ProjectionText, ReceiptText, Error;
    if (!LoadRuntimeMetadataControl(*this, MetadataText) ||
        !Load(*this, TEXT("wire/view_initial/playerA.json"), ProjectionText) ||
        !LoadReceiptControl(*this, TEXT("wire/finite_accepted/playerA.json"), ReceiptText)) { return false; }
    AddInfo(TEXT("Derived two-player parser controls retain committed shapes; these are not real handoff observations."));
    E01::FReadError ReadError; TSharedPtr<FJsonObject> Metadata, Projection, Receipt;
    if (!E01::ParseObject(MetadataText, Metadata, ReadError) || !E01::ParseObject(ProjectionText, Projection, ReadError) ||
        !E01::ParseObject(ReceiptText, Receipt, ReadError)) { AddError(TEXT("Committed parser controls are invalid.")); return false; }
    const FString SessionId = Metadata->GetStringField(TEXT("session_id"));
    Metadata->SetStringField(TEXT("session_state"), TEXT("active")); Metadata->SetNumberField(TEXT("session_revision"), 1);
    Metadata->SetField(TEXT("last_activity_at"), MakeShared<FJsonValueNull>());
    const auto Visibility = Metadata->GetObjectField(TEXT("visibility"));
    Visibility->SetStringField(TEXT("role"), TEXT("player")); Visibility->SetStringField(TEXT("player_id"), TEXT("player-b"));
    Visibility->SetNumberField(TEXT("delay_revisions"), 0); Visibility->SetBoolField(TEXT("may_mutate_lifecycle"), false);
    Visibility->SetBoolField(TEXT("may_submit_decision"), true); Visibility->SetBoolField(TEXT("omniscient"), false);
    LiveCoreProtocol::FMetadata ParsedMetadata;
    TestTrue(TEXT("Metadata accepts only explicitly expected player-b"), LiveCoreProtocol::ReadExistingSession(
        Serialize(Metadata.ToSharedRef()), SessionId, ParsedMetadata, Error, TEXT("player-b")));
    TestFalse(TEXT("Default player-a read rejects player-b metadata"), LiveCoreProtocol::ReadExistingSession(
        Serialize(Metadata.ToSharedRef()), SessionId, ParsedMetadata, Error));
    TestFalse(TEXT("Arbitrary expected player cannot authorize a read"), LiveCoreProtocol::ReadExistingSession(
        Serialize(Metadata.ToSharedRef()), SessionId, ParsedMetadata, Error, TEXT("player-c")));

    Projection->SetStringField(TEXT("session_id"), SessionId);
    const auto View = Projection->GetObjectField(TEXT("projection"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    View->GetObjectField(TEXT("pending_decision"))->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    TArray<TSharedPtr<FJsonValue>> Choices;
    for (const TCHAR* Player : {TEXT("player-a"), TEXT("player-b")})
    {
        const auto Choice = MakeShared<FJsonObject>(); Choice->SetStringField(TEXT("player_id"), Player);
        Choice->SetBoolField(TEXT("hidden"), false); Choice->SetStringField(TEXT("mode"), Player);
        Choice->SetArrayField(TEXT("fixed_mission_ids"), TArray<TSharedPtr<FJsonValue>>());
        Choices.Add(MakeShared<FJsonValueObject>(Choice));
    }
    View->SetArrayField(TEXT("public_secondary_mission_choices"), Choices);
    FLiveCoreState State;
    TestTrue(TEXT("Expected player-b projection is independently accepted"), LiveCoreProtocol::ReadProjection(
        Serialize(Projection.ToSharedRef()), SessionId, State, Error, TEXT("player-b")));
    TestEqual(TEXT("Viewer identity derives from the bound expected player"), State.ViewerPlayerId, FString(TEXT("player-b")));
    TestEqual(TEXT("Only expected player's own mission summary is selected"), State.MissionSummary, FString(TEXT("player-b")));
    TestTrue(TEXT("Expected player's finite request is actionable"), State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && !State.Options.IsEmpty());
    const uint64 Version = State.ProjectionVersion;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestFalse(TEXT("Old viewer projection cannot replace new viewer state"), LiveCoreProtocol::ReadProjection(
        Serialize(Projection.ToSharedRef()), SessionId, State, Error, TEXT("player-b")));
    TestEqual(TEXT("Wrong-viewer rejection remains atomic"), State.ProjectionVersion, Version);
    TestEqual(TEXT("Wrong-viewer rejection preserves validated new viewer"), State.ViewerPlayerId, FString(TEXT("player-b")));

    const FString CommandId = Receipt->GetStringField(TEXT("command_id"));
    const auto ReceiptMetadata = Receipt->GetObjectField(TEXT("session"));
    const FString ReceiptSessionId = ReceiptMetadata->GetStringField(TEXT("session_id"));
    ReceiptMetadata->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), TEXT("player-b"));
    Receipt->GetObjectField(TEXT("checkpoint"))->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    LiveCoreProtocol::FOutcome Outcome;
    TestTrue(TEXT("Receipt is bound to retained player-b command scope"), LiveCoreProtocol::ReadOutcome(Serialize(Receipt.ToSharedRef()),
        200, CommandId, ReceiptSessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error, TEXT("player-b")));
    TestFalse(TEXT("Player-b receipt is refused for retained player-a scope"), LiveCoreProtocol::ReadOutcome(Serialize(Receipt.ToSharedRef()),
        200, CommandId, ReceiptSessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error));
    ReceiptMetadata->GetObjectField(TEXT("visibility"))->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Receipt->GetObjectField(TEXT("checkpoint"))->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestFalse(TEXT("Old player's valid receipt cannot satisfy new player's command"), LiveCoreProtocol::ReadOutcome(Serialize(Receipt.ToSharedRef()),
        200, CommandId, ReceiptSessionId, 1, false, TEXT("submit_finite_decision"), Outcome, Error, TEXT("player-b")));
    return true;
}

#endif
