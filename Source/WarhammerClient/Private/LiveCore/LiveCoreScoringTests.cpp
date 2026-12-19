#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreScoringTest
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr const TCHAR* Primary = TEXT("primary-scoring:player-b:objective-control:round-01:player-b:fight:turn_end");
constexpr const TCHAR* Secondary = TEXT("secondary-scoring:player-b:bring-it-down:objective-control:round-01:player-b:fight:turn_end");
constexpr const TCHAR* Request = TEXT("view-request-1111111111111111111111111111111111111111111111111111111111111111");

// Synthetic 49.3 projection. Request, record and timing aliases intentionally
// differ. Both options repeat the timing window and the full issued order.
FString Projection()
{
    const TCHAR* Window = TEXT(R"({"game_id":"score-Test","battle_round":1,"active_player_id":"player-b",
        "phase":null,"trigger_event_id":null,"window_id":"view-window-2222222222222222222222222222222222222222222222222222222222222222",
        "descriptor":{"descriptor_id":"$boundary:descriptor","source_step":"mission_rules","trigger_kind":"end_turn",
            "source_rule_id":"gw-11e-core-sequencing:end-turn-mission-order","phase":null,"metadata":null}})");
    const FString Option = TEXT(R"({"option_id":"next:$id","label":"$id","payload":{"selected_participant_id":"$id",
        "deciding_player_id":"player-b","previously_selected_participant_ids":[],"remaining_participant_ids":["$first","$second"],
        "timing_window":$window,"sequencing_conflict_id":"$conflict"}})");
    FString Wire = TEXT(R"({"schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "session_id":"session-Test","session_revision":81,"projection_state_hash":"test","projection":{
        "projection_schema":"game-view-v14-viewer-identities","viewer_role":"player","viewer_player_id":"player-b",
        "projection_state_hash":"test","game_id":"score-Test","current_battle_phase":"fight","current_setup_step":null,
        "stage":"battle","battle_round":1,"active_player_id":"player-b","pending_proposal":null,"nested_interaction_requests":[],
        "mission_setup":{"source_id":"$pack","primary_mission_assignments":[
            {"player_id":"player-b","primary_mission_id":"primary-outmaneuver"}]},
        "public_secondary_mission_choices":[{"player_id":"player-b","mode":"fixed","hidden":false,"selected":true,
            "fixed_mission_ids":["assassination","bring_it_down"]}],
        "public_secondary_mission_card_states":[{"player_id":"player-b","mode":"fixed","secondary_mission_id":"bring-it-down",
            "battle_round":1,"status":"active","hidden":false}],
        "battlefield_view":{"coordinate_space":"battlefield_inches_right_handed_z_up",
            "bounds":{"min_x_inches":0,"min_y_inches":0,"max_x_inches":44,"max_y_inches":60},
            "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{}},
            "interaction":{"request_id":"$request","selected_or_acting_entity_ids":[],"legal_candidate_refs":[]}},
        "pending_decision":{"request_id":"$request","actor_id":"player-b","decision_type":"resolve_sequencing_order",
            "schema_version":"decision-request-view-v6-viewer-identities","is_parameterized":false,
            "options":[$option1,$option2],"payload":{
                "sequencing_model":"select_next_participant","secret":false,"eligible_tier":5,
                "sequencing_source_rule_id":"gw-11e-core-sequencing:rules-sequencing","previously_selected_participant_ids":[],
                "sequencing_conflict":{"game_id":"score-Test","conflict_id":"$conflict","active_player_id":"player-b",
                    "player_ids":["player-a","player-b"],"timing_window":$window,
                    "sequence_exception_source_id":"gw-11e-core-sequencing:end-turn-mission-order"},
                "participants":[
                    {"participant_id":"$first","player_id":"player-b","origin":"mission","requirement":"mandatory",
                        "secret":false,"label":null,"source_rule_id":"$pack:scoring:player-b:primary-outmaneuver",
                        "payload":{"primary_mission_id":"primary-outmaneuver","objective_control_record_id":"$record"}},
                    {"participant_id":"$second","player_id":"player-b","origin":"mission","requirement":"mandatory",
                        "secret":false,"label":null,"source_rule_id":"$pack:secondary:bring-it-down:scoring-rule:bring-it-down-fixed",
                        "payload":{"secondary_mission_id":"bring-it-down","mode":"fixed","objective_control_record_id":"$record"}}]},
            "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"ordered_sequencing",
                "submission_kind":"finite","proposal_kind":null,"required_inputs":["ordered_options"],"selected_entity_ids":[],
                "display_hints":{"confirm_label":"Confirm Order","decline_label":null},
                "constraints":{"candidate_option_ids":["next:$first","next:$second"],"entity_kinds":[],"placement_kinds":[],
                    "submission_schema_ref":"finite-submission.schema.json","proposal_schema_ref":null,
                    "minimum_selections":null,"maximum_selections":null,"maximum_distance_in":null,"minimum_enemy_distance_in":null,
                    "exact_model_count":null,"may_enter_engagement_range":null,"must_preserve_coherency":null},
                "submission_variants":[{"variant_id":"finite_option","interaction_kind":"ordered_sequencing",
                    "display_label":"Confirm Order","required_inputs":["ordered_options"],"proposal_schema_ref":null}]}}}})");
    Wire.ReplaceInline(TEXT("$option1"), *Option.Replace(TEXT("$id"), Primary));
    Wire.ReplaceInline(TEXT("$option2"), *Option.Replace(TEXT("$id"), Secondary));
    Wire.ReplaceInline(TEXT("$first"), Primary);
    Wire.ReplaceInline(TEXT("$second"), Secondary);
    Wire.ReplaceInline(TEXT("$window"), Window);
    Wire.ReplaceInline(TEXT("$conflict"), TEXT("timing-batch:$boundary:generation-0:tier-5"));
    Wire.ReplaceInline(TEXT("$boundary"), TEXT("timing-window:score-Test:round-01:turn:player-b:end:mission-rules"));
    Wire.ReplaceInline(TEXT("$request"), Request);
    Wire.ReplaceInline(TEXT("$record"), TEXT("view-record-3333333333333333333333333333333333333333333333333333333333333333"));
    Wire.ReplaceInline(TEXT("$pack"), TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12"));
    return Wire;
}

bool Read(const FString& Wire, FLiveCoreState& State, const TCHAR* Viewer = TEXT("player-b"), const TCHAR* Game = TEXT("score-Test"))
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, Viewer, Game);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoringOrderTest,
    "Warhammer.LiveCore.Unit.Scoring.EndTurnOrder", LiveCoreScoringTest::Flags)
bool FLiveCoreScoringOrderTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreScoringTest;
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    if (!TestTrue(TEXT("B has one finite selection"), Read(Projection(), State) && State.bEndTurnScoring &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2)) { return false; }
    for (int32 I = 0; I < 2; ++I)
    {
        const FString Id = I == 0 ? Primary : Secondary;
        TestTrue(TEXT("Selectable"), State.Options[I].bAvailable);
        TestEqualSensitive(TEXT("Raw label retained"), State.Options[I].Label, Id);
        TestEqualSensitive(TEXT("Exact option in order"), State.Options[I].Id, TEXT("next:") + Id);
        TestEqualSensitive(TEXT("Mission name"), State.FiniteOptionLabel(I),
            FString(I == 0 ? TEXT("Outmanoeuvre first") : TEXT("Bring It Down first")));
        const FString Body = LiveCoreProtocol::MakeFiniteCommand(TEXT("session-Test"), TEXT("score-choice"),
            State.SessionRevision, State.RequestId, State.Options[I].Id);
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError Error;
        if (!TestTrue(TEXT("Finite command"), Boundary::ReadCommandEnvelope(Body, Envelope, Error, Boundary::EWireProfile::Contract49) &&
            Envelope.RequestId.IsSet() && Envelope.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive))) { return false; }
        TestEqualSensitive(TEXT("Issued request alias"), Envelope.RequestId.GetValue(), FString(Request));
        TestEqual(TEXT("Viewer revision"), Envelope.ExpectedSessionRevision, int64(81));
        const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
        TestEqual(TEXT("No authored ordering, scoring or timing payload"), Submission->Values.Num(), 2);
        TestEqualSensitive(TEXT("One exact option"), Submission->GetStringField(TEXT("option_id")), State.Options[I].Id);
    }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears offer"), !State.bEndTurnScoring && State.Options.IsEmpty() &&
        State.RequestId.IsEmpty() && State.FiniteOptionLabel(0).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoringIntegrityTest,
    "Warhammer.LiveCore.Unit.Scoring.Integrity", LiveCoreScoringTest::Flags)
bool FLiveCoreScoringIntegrityTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreScoringTest;
    FLiveCoreState State;
    const FString Wire = Projection();
    auto Blocked = [&]()
    {
        return !State.bEndTurnScoring && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedScoringOrder;
    };
    if (!TestTrue(TEXT("Valid before replacement"), Read(Wire, State) && State.bEndTurnScoring)) { return false; }
    auto Reject = [&](const TCHAR* What, const TCHAR* From, const TCHAR* To)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(What, At != INDEX_NONE)) { return; }
        const FString Changed = Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From));
        TestTrue(What, Read(Changed, State) && Blocked());
    };
    Reject(TEXT("Wrong request copy"), TEXT("view-request-11"), TEXT("view-request-12"));
    Reject(TEXT("Wrong active player"), TEXT(R"("active_player_id":"player-b")"), TEXT(R"("active_player_id":"player-a")"));
    Reject(TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"fight")"), TEXT(R"("current_battle_phase":"command")"));
    Reject(TEXT("Wrong round"), TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":true)"));
    Reject(TEXT("Missing mission"), TEXT("primary-outmaneuver"), TEXT("primary-different"));
    Reject(TEXT("Wrong fixed setup"), TEXT("bring_it_down"), TEXT("cleanse"));
    Reject(TEXT("Inactive card"), TEXT(R"("status":"active")"), TEXT(R"("status":"discarded")"));
    Reject(TEXT("Hidden card"), TEXT(R"("status":"active","hidden":false)"), TEXT(R"("status":"active","hidden":true)"));
    Reject(TEXT("Wrong record"), TEXT("view-record-33"), TEXT("view-record-34"));
    Reject(TEXT("Unbound option alias"), TEXT("next:primary-scoring"), TEXT("next:unknown"));
    Reject(TEXT("Unbound label"), TEXT(R"("label":"secondary-scoring)"), TEXT(R"("label":"other)"));
    Reject(TEXT("Different participant"), TEXT(R"("participant_id":"primary-)"), TEXT(R"("participant_id":"other-)"));
    Reject(TEXT("Unsupported model"), TEXT("select_next_participant"), TEXT("all_at_once"));
    Reject(TEXT("Unrelated source"), TEXT("bring-it-down-fixed"), TEXT("bring-it-down-tactical"));
    Reject(TEXT("Optional participant"), TEXT("mandatory"), TEXT("optional"));
    Reject(TEXT("Invalid participant"), TEXT(R"("origin":"mission")"), TEXT(R"("origin":"player")"));
    Reject(TEXT("Hidden participant"), TEXT(R"("secret":false,"label":null)"), TEXT(R"("secret":true,"label":null)"));
    Reject(TEXT("Unsupported tier"), TEXT(R"("eligible_tier":5)"), TEXT(R"("eligible_tier":4)"));
    Reject(TEXT("Private decision"), TEXT(R"("secret":false,"eligible_tier")"), TEXT(R"("secret":true,"eligible_tier")"));
    Reject(TEXT("Wrong timing"), TEXT("view-window-22"), TEXT("view-window-23"));
    Reject(TEXT("Wrong timing owner"), TEXT(R"("deciding_player_id":"player-b")"), TEXT(R"("deciding_player_id":"player-a")"));
    Reject(TEXT("Wrong conflict"), TEXT("generation-0"), TEXT("generation-1"));
    Reject(TEXT("Wrong choice"), TEXT(R"("selected_participant_id":"secondary-)"), TEXT(R"("selected_participant_id":"other-)"));
    Reject(TEXT("Wrong inventory"), TEXT(R"("remaining_participant_ids":["primary-)"), TEXT(R"("remaining_participant_ids":["other-)"));
    Reject(TEXT("Existing prefix"), TEXT(R"("previously_selected_participant_ids":[])"), TEXT(R"("previously_selected_participant_ids":["earlier"])"));
    Reject(TEXT("Extra proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
    Reject(TEXT("Wrong input"), TEXT("ordered_options"), TEXT("selected_option"));
    Reject(TEXT("Wrong variant"), TEXT("finite_option"), TEXT("another"));
    Reject(TEXT("Wrong constraints"), TEXT(R"("candidate_option_ids":["next:)"), TEXT(R"("candidate_option_ids":["x:)"));
    const TCHAR* July = TEXT("gw-11e-warhammer-event-companion-v1-1-2026-07");
    const TCHAR* December = TEXT("gw-11e-warhammer-event-companion-v1-4-2026-12");
    TestTrue(TEXT("Consistent July inventory"), Read(Wire.Replace(December, July), State) &&
        State.bEndTurnScoring && State.Options.Num() == 2);
    Reject(TEXT("Mixed pack and scoring sources"), December, July);
    // Remove the second option and participant but keep the IDs repeated
    // by the remaining option and the interaction descriptor.
    const int32 SecondRow = Wire.Find(TEXT(R"(,{"option_id":"next:secondary-scoring:)"), ESearchCase::CaseSensitive);
    const int32 OptionsEnd = Wire.Find(TEXT(R"(],"payload":{)"), ESearchCase::CaseSensitive, ESearchDir::FromStart, SecondRow);
    const int32 SecondMission = Wire.Find(TEXT(R"({"participant_id":"secondary-scoring:)"), ESearchCase::CaseSensitive);
    const int32 Control = Wire.Find(TEXT(R"("interaction":{"schema_version")"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Two scoring entries"), SecondRow >= 0 && OptionsEnd > SecondRow &&
        SecondMission > OptionsEnd && Control > SecondMission)) { return false; }
    const FString Short = Wire.Left(SecondRow) + Wire.Mid(OptionsEnd, SecondMission - OptionsEnd).TrimEnd().LeftChop(1) +
        TEXT("]},") + Wire.Mid(Control);
    TestTrue(TEXT("Missing participant and option"), Read(Short, State) && Blocked());
    TestTrue(TEXT("Canonical fixed mission spelling"), Read(Wire.Replace(TEXT("bring_it_down"), TEXT("bring-it-down")), State) &&
        State.bEndTurnScoring && State.FiniteOptionLabel(1).Equals(TEXT("Bring It Down first"), ESearchCase::CaseSensitive));
    TestTrue(TEXT("Duplicate setup aliases"), Read(Wire.Replace(TEXT("assassination"), TEXT("bring-it-down")), State) && Blocked());
    const FString WrongRound = FString(Secondary).Replace(TEXT("round-01"), TEXT("round-02"));
    TestTrue(TEXT("All secondary identity copies disagree with primary and timing"),
        Read(Wire.Replace(Secondary, *WrongRound), State) && Blocked());
    auto Continued = [&](const FString& Entries)
    {
        const FString Replacement = FString(TEXT(R"("previously_selected_participant_ids":[)")) + Entries + TEXT("]");
        return Wire.Replace(TEXT(R"("previously_selected_participant_ids":[])"), *Replacement);
    };
    const FString Earlier = TEXT(R"("secondary-scoring:player-b:assassination:objective-control:round-01:player-b:fight:turn_end")");
    TestTrue(TEXT("Consistent continuation retains both issued controls"), Read(Continued(Earlier), State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.FiniteOptionLabel(1).Equals(Secondary, ESearchCase::CaseSensitive));
    TestTrue(TEXT("Duplicate completed participant"), Read(Continued(Earlier + TEXT(",") + Earlier), State) && Blocked());
    TestTrue(TEXT("Completed participant still offered"),
        Read(Continued(FString::Printf(TEXT(R"("%s")"), Primary)), State) && Blocked());
    TestTrue(TEXT("No authenticated game"), Read(Wire, State, TEXT("player-b"), TEXT("")) && Blocked());
    TestTrue(TEXT("Malformed alias in both copies"), Read(Wire.Replace(TEXT("view-record-"), TEXT("view-window-")), State) && Blocked());
    TestTrue(TEXT("All references from another game"),
        Read(Wire.Replace(TEXT("timing-window:score-Test"), TEXT("timing-window:score-other")), State) && Blocked());
    TestTrue(TEXT("Mismatched boundary in all three windows"),
        Read(Wire.Replace(TEXT("end_turn"), TEXT("end_phase")), State) && Blocked());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoringScopeTest,
    "Warhammer.LiveCore.Unit.Scoring.Scope", LiveCoreScoringTest::Flags)
bool FLiveCoreScoringScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreScoringTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Wire = Projection();
    FLiveCoreState State;
    if (!TestTrue(TEXT("Initial offer"), Read(Wire, State) && State.bEndTurnScoring)) { return false; }
    const uint64 Version = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Wrong authenticated viewer"), Read(Wire, State, TEXT("player-a")));
    TestFalse(TEXT("Wrong game"), Read(Wire, State, TEXT("player-b"), TEXT("score-Other")));
    TestFalse(TEXT("Stale response"), Read(Wire.Replace(TEXT(R"("session_revision":81)"), TEXT(R"("session_revision":80)")), State));
    TestTrue(TEXT("No stale labels"), !State.bEndTurnScoring && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    TestTrue(TEXT("Refresh"), Read(Wire, State) && State.bEndTurnScoring && State.ProjectionVersion > Version);
    const FString ForA = Wire.Replace(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
    TestTrue(TEXT("Non-acting viewer waits"), Read(ForA, State, TEXT("player-a")) &&
        State.DecisionPresentation == Presentation::OtherActor && !State.bEndTurnScoring && State.Options.IsEmpty());
    const int32 At = Wire.Find(TEXT("\"pending_decision\":"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic pending decision"), At != INDEX_NONE)) { return false; }
    const FString Prefix = Wire.Left(At) + TEXT("\"pending_decision\":");
    const FString Hidden = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities","decision_type":"hidden_decision"}}})");
    TestTrue(TEXT("Hidden replacement"), Read(Wire, State) && Read(Hidden, State) && !State.bEndTurnScoring &&
        State.DecisionPresentation == Presentation::Hidden && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    TestTrue(TEXT("No pending request"), Read(Wire, State) && Read(Prefix + TEXT("null}}"), State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::NoPending && State.Options.IsEmpty());
    const FString Unrelated = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"order-A","decision_type":"resolve_sequencing_order","actor_id":"player-b","is_parameterized":false,
        "payload":{"sequencing_conflict":{"timing_window":{"descriptor":{"trigger_kind":"end_phase","source_step":"fight"}}}},
        "options":[{"option_id":"issued","label":"Other rule","payload":{}}]}}})");
    TestTrue(TEXT("Other sequencing retains ordinary finite choices"), Read(Wire, State) && Read(Unrelated, State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 1 && State.FiniteOptionLabel(0).Equals(TEXT("Other rule"), ESearchCase::CaseSensitive));
    // The non-mission boundary shares both the end_turn trigger and the
    // exception source with mission sequencing. It retains its own options.
    const FString Turn = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"order-B","decision_type":"resolve_sequencing_order","actor_id":"player-b","is_parameterized":false,
        "payload":{"participants":[{"participant_id":"faction:one","origin":"player","payload":{}},
                                   {"participant_id":"faction:two","origin":"player","payload":{}}],
            "sequencing_conflict":{"sequence_exception_source_id":"gw-11e-core-sequencing:end-turn-mission-order",
            "timing_window":{"descriptor":{"trigger_kind":"end_turn","source_step":"player_turn",
                "source_rule_id":"core-rules-lifecycle-timing"}}}},
        "options":[{"option_id":"next:faction:one","label":"First rule","payload":{}},
                   {"option_id":"next:faction:two","label":"Second rule","payload":{}}]}}})");
    TestTrue(TEXT("Non-mission turn order stays playable"), Read(Wire, State) && Read(Turn, State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[0].Id.Equals(TEXT("next:faction:one"), ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(1).Equals(TEXT("Second rule"), ESearchCase::CaseSensitive));
    // Two delayed Actions also resolve through mission_rules. Replace both
    // the participants and every option reference, retaining the boundary.
    const int32 Start = Wire.Find(TEXT(R"("participants":[)"), ESearchCase::CaseSensitive);
    const int32 End = Wire.Find(TEXT(R"("interaction":{"schema_version")"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Mission inventory fixture"), Start >= 0 && End > Start)) { return false; }
    const FString Actions = (Wire.Left(Start) + TEXT(R"("participants":[
        {"participant_id":"secondary-action:one","player_id":"player-b","origin":"mission","requirement":"mandatory",
            "source_rule_id":"cleanse","label":null,"secret":false,"payload":{"action_id":"one"}},
        {"participant_id":"secondary-action:two","player_id":"player-b","origin":"mission","requirement":"mandatory",
            "source_rule_id":"cleanse","label":null,"secret":false,"payload":{"action_id":"two"}}]},)") +
        Wire.Mid(End)).Replace(Primary, TEXT("secondary-action:one")).Replace(Secondary, TEXT("secondary-action:two"));
    TestTrue(TEXT("Action sequencing at the same mission boundary"), Read(Wire, State) && Read(Actions, State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[0].Id.Equals(TEXT("next:secondary-action:one"), ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(1).Equals(TEXT("secondary-action:two"), ESearchCase::CaseSensitive));
    const FString OtherPair = Wire.Replace(TEXT("bring-it-down"), TEXT("different-secondary"));
    TestTrue(TEXT("Another mission pair retains its finite choices"), Read(OtherPair, State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable);
    TestTrue(TEXT("Primary identity is independent of its mission"), Read(
        Wire.Replace(TEXT("primary-outmaneuver"), TEXT("primary-other")), State) &&
        !State.bEndTurnScoring && State.DecisionPresentation == Presentation::FiniteOptions &&
        State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable);
    const int32 BeginConflict = Wire.Find(TEXT(R"("sequencing_conflict":)"), ESearchCase::CaseSensitive);
    const int32 EndConflict = Wire.Find(TEXT(R"("participants":)"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Conflict fixture"), BeginConflict >= 0 && EndConflict > BeginConflict)) { return false; }
    const FString Mixed = Wire.Left(BeginConflict) +
        TEXT(R"("sequencing_conflict":{"timing_window":{"descriptor":{"trigger_kind":"end_phase","source_step":"fight"}}},)") +
        Wire.Mid(EndConflict);
    TestTrue(TEXT("Mismatched mission and phase conflict"), Read(Mixed, State) &&
        !State.bEndTurnScoring && State.Options.IsEmpty() && State.DecisionPresentation == Presentation::UnsupportedScoringOrder);
    const FString Disguised = Wire.Replace(TEXT("mission_rules"), TEXT("player_turn")).Replace(
        TEXT("gw-11e-core-sequencing:end-turn-mission-order"), TEXT("core-rules-lifecycle-timing"));
    TestTrue(TEXT("Scoring options cannot bypass timing checks"), Read(Disguised, State) &&
        !State.bEndTurnScoring && State.Options.IsEmpty() && State.DecisionPresentation == Presentation::UnsupportedScoringOrder);
    return true;
}
#endif
