#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreFuryTest
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr const TCHAR* Use = TEXT("use-stratagem:goaded-to-fury:target:Defender-B");
constexpr const TCHAR* Surge = TEXT("surge:Defender-B:target:Shooter-A");
constexpr const TCHAR* Pass = TEXT("decline_stratagem_window");
constexpr const TCHAR* Stay = TEXT("decline_triggered_movement");

// Synthetic public projection with the fields consumed for this reaction.
// Neither the wire fixtures nor the command tests depend on a saved game.
FString Wire(bool bSelection, bool bReverse = false, bool bMissingRow = false, bool bMissingAction = false, bool bPath = false)
{
    FString Result = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","game_id":"Game","session_id":"session-Game",
        "visibility_role":"player","session_revision":87,"projection_state_hash":"snapshot",
        "projection":{
            "projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"snapshot",
            "viewer_role":"player","viewer_player_id":"player-b","game_id":"Game",
            "stage":"battle","current_setup_step":null,"current_battle_phase":"shooting",
            "battle_round":1,"active_player_id":"player-a","public_secondary_mission_choices":[],
            "unit_display_by_id":{
                "Shooter-A":{"unit_instance_id":"Shooter-A","owner_player_id":"player-a","datasheet_id":"000000592",
                    "model_instance_ids":["A1","A2","A3","A4","A5"],@visible},
                "Defender-B":{"unit_instance_id":"Defender-B","owner_player_id":"player-b","datasheet_id":"000002638",
                    "model_instance_ids":["B"],@visible}},
            "model_display_by_id":{@rangerCards,"B":{"model_instance_id":"B","unit_instance_id":"Defender-B","datasheet_id":"000002638",@visible}},
            "battlefield_view":{
                "coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"min_y_inches":0,"max_x_inches":44,"max_y_inches":60},
                "interaction":{"request_id":"@request","selected_or_acting_entity_ids":[],"legal_candidate_refs":[]},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{
                    @rangers,
                    "B":{"model_instance_id":"B","owner_player_id":"player-b","entity_kind":"model","state":"placed",
                        "unit_instance_id":"Defender-B","rules_unit_instance_id":"Defender-B",@model,
                        "pose":{"position":{"x_inches":41,"y_inches":58,"z_inches":0},"facing_degrees":180}}
                }}
            },
            @pending
        }
    })");
    if (bPath)
    {
        Result.ReplaceInline(TEXT(R"("selected_or_acting_entity_ids":[])"), TEXT(R"("selected_or_acting_entity_ids":["Defender-B"])"));
        Result.ReplaceInline(TEXT("@pending"), TEXT(R"("public_army_rosters":[{
                "army_id":"army-B","player_id":"player-b","detachment_selection":{"faction_id":"f","detachment_ids":[]},
                "unit_selections":[{"unit_selection_id":"vehicle"}],"enhancement_assignments":[],"warlord_selection":null,
                "attachment_declarations":null,"dedicated_transport_manifests":null}],
            "pending_proposal":@proposal,"nested_interaction_requests":[],"pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-b","request_id":"@request",
                "decision_type":"submit_movement_proposal","is_parameterized":true,
                "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
                    "payload":{"submission_kind":"parameterized"}}],
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"path_editor",
                    "submission_kind":"parameterized","proposal_kind":"surge_move","selected_entity_ids":["Defender-B"],
                    "required_inputs":["model_paths","final_poses"],"display_hints":{"confirm_label":"Submit Paths","decline_label":null},
                    "submission_variants":[{"variant_id":"surge_move","interaction_kind":"path_editor","display_label":"Submit Paths",
                        "required_inputs":["model_paths","final_poses"],"proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement"}],
                    "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                        "minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"placement_kinds":[],
                        "must_preserve_coherency":true,"may_enter_engagement_range":false,
                        "submission_schema_ref":"parameterized-submission.schema.json",
                        "proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement"}},
                "payload":{"proposal_request":@proposal}
            })"));
        Result.ReplaceInline(TEXT("@proposal"), TEXT(R"({
            "request_id":"@request","decision_type":"submit_movement_proposal","actor_id":"player-b",
            "game_id":"Game","battle_round":1,"phase":"shooting","unit_instance_id":"Defender-B",
            "proposal_kind":"surge_move","movement_phase_action":"surge_move","placement_kinds":[],
            "source_decision_request_id":"view-request-@hex","source_decision_result_id":"view-result-@hex",
            "spatial_context_hash":"@hex","context":{"context_kind":"triggered_movement","descriptor":@descriptor,
                "selected_unit":@eligible,"take_to_the_skies":false,"selection_request_id":"view-request-@hex",
                "selection_result_id":"view-result-@hex","selection_option_id":"@use","surge_target_unit_instance_id":"Shooter-A"}
        })"));
    }
    else
    {
        Result.ReplaceInline(TEXT("@pending"), TEXT(R"("pending_proposal":null,"nested_interaction_requests":[],"pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","request_id":"@request",
                "decision_type":"@type","actor_id":"player-b","is_parameterized":false,
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
                    "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
                    "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                        "required_inputs":["selected_option"],"proposal_schema_ref":null}],
                    "constraints":{"candidate_option_ids":[@ids],"minimum_selections":1,"maximum_selections":1,
                        "submission_schema_ref":"finite-submission.schema.json"}},
                "payload":@payload,"options":[@options]
            })"));
    }
    FString Rangers, Cards;
    for (int32 Index = 1; Index <= 5; ++Index)
    {
        if (Index > 1) { Rangers += TEXT(","); Cards += TEXT(","); }
        Rangers += FString::Printf(TEXT(R"("A%d":{"model_instance_id":"A%d","owner_player_id":"player-a",
            "entity_kind":"model","state":"placed","unit_instance_id":"Shooter-A","rules_unit_instance_id":"Shooter-A",
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "geometry":{"support_shape":{"kind":"circle","length_inches":null,"width_inches":null,
                "radius_inches":0.55,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}},
            "pose":{"position":{"x_inches":%s,"y_inches":%d,"z_inches":0},"facing_degrees":0}})"),
            Index, Index, Index == 1 ? TEXT("3.75") : TEXT("1.25"), Index == 1 ? 58 : 62 - 2 * Index);
        Cards += FString::Printf(TEXT(R"("A%d":{"model_instance_id":"A%d","unit_instance_id":"Shooter-A","datasheet_id":"000000592",@visible})"),
            Index, Index);
    }
    if (bMissingRow) { Rangers.LeftInline(Rangers.Find(TEXT(R"(,"A5":)"))); }
    Result.ReplaceInline(TEXT("@rangers"), *Rangers);
    Result.ReplaceInline(TEXT("@rangerCards"), *Cards);
    Result.ReplaceInline(TEXT("@visible"), TEXT(R"("visible_status":"visible","redaction":{"hidden":false,"reason":null})"));
    Result.ReplaceInline(TEXT("@model"), TEXT(R"("state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
        "geometry":{"support_shape":{"kind":"ellipse","length_inches":4.75,"width_inches":3.625,
            "radius_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}})"));
    Result.ReplaceInline(TEXT("@ids"), bReverse ? TEXT(R"("@pass","@use")") : TEXT(R"("@use","@pass")"));
    Result.ReplaceInline(TEXT("@options"), bMissingAction ? TEXT("@skip") : bReverse ? TEXT("@skip,@action") : TEXT("@action,@skip"));
    if (bSelection)
    {
        Result.ReplaceInline(TEXT("@type"), TEXT("select_triggered_movement"));
        Result.ReplaceInline(TEXT("@payload"), TEXT(R"({"game_id":"Game","battle_round":1,"active_player_id":"player-a",
            "current_phase":"shooting","player_id":"player-b",@details,"requires_movement_proposal":true,
            "movement_phase_action":"surge_move","eligible_units":[@eligible]})"));
        Result.ReplaceInline(TEXT("@skip"), TEXT(R"({"option_id":"@pass","label":"Decline Triggered Movement","payload":{
            @details,"displacement_kind":"surge_move","movement_phase_action":null,"requires_movement_proposal":false,"declined":true}})"));
        Result.ReplaceInline(TEXT("@action"), TEXT(R"({"option_id":"@use","label":"Surge Defender-B towards Shooter-A","payload":{
            @details,"displacement_kind":"surge_move","movement_phase_action":"surge_move","requires_movement_proposal":true,
            "unit_instance_id":"Defender-B","eligible_unit":@eligible,"take_to_the_skies":false,
            "flying_model_instance_ids":[],"flight_penalty_inches":0.0,"surge_target_unit_instance_id":"Shooter-A",
            "closest_target_unit_instance_ids":["Shooter-A"]}})"));
        Result.ReplaceInline(TEXT("@details"), TEXT(R"("triggered_movement_kind":"surge","descriptor":@descriptor,
            "source_rule_id":"@source","trigger_timing":@timing)"));
        Result.ReplaceInline(TEXT("@descriptor"), TEXT(R"({
            "movement_kind":"surge","source_rule_id":"@source","trigger_timing":@timing,"max_distance_inches":4.0,
            "movement_mode":"normal","allow_battle_shocked":false,"allow_within_engagement_range":false,
            "one_per_phase":true,"optional":true})"));
        Result.ReplaceInline(TEXT("@timing"), TEXT(R"({"phase":"shooting","source_step":"just_after_enemy_unit_has_shot",
            "window_kind":"rule_trigger","source_event_id":"view-event-@hex"})"));
        Result.ReplaceInline(TEXT("@eligible"), TEXT(R"({"unit_instance_id":"Defender-B","source_id":"@source",
            "hook_id":"generic:rule-ir","decision_effect_payload":null,"distance_roll_state":null,
            "distance_reroll_permission":null,"distance_roll_bonus_inches":0,"replay_payload":{
                "effect_kind":"generic_rule_ir_triggered_normal_move","stratagem_use_id":"Use-B",
                "generic_rule_execution_result":{"source_id":"@source","status":"applied","effect_payloads":[@grant],
                    "rule_id":"@source:rule","rule_ir_hash":"@ruleHash","applied_clause_ids":["targeted-vehicle-surge"],
                    "command_point_transactions":[],"victory_point_transactions":[]},
                "generic_rule_effect":@grant,
                "distance_roll":{"original_result":{"roll_id":"view-roll-@hex","source":"rng","spec":{
                    "expression":{"quantity":1,"sides":6,"modifier":0},"actor_id":"player-b",
                    "roll_type":"generic_rule_ir_triggered_normal_move"},"values":[4],"total":4},
                    "current_total":4,"current_values":[4],"rerolls":[],"result_override":null}}})"));
    }
    else
    {
        Result.ReplaceInline(TEXT("@type"), TEXT("use_stratagem"));
        Result.ReplaceInline(TEXT("@payload"), TEXT(R"({"finite":true,"timing_participant_id":"view-derived-@hex","stratagem_context":@context})"));
        Result.ReplaceInline(TEXT("@skip"), TEXT(R"({"option_id":"@pass","label":"Decline Stratagem Window",
            "payload":{"submission_kind":"decline_stratagem_window"}})"));
        Result.ReplaceInline(TEXT("@action"), TEXT(R"({"option_id":"@use","label":"Goaded to Fury","payload":{
            "submission_kind":"use_stratagem","context":@context,"effect_selection":null,
            "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-b","target_unit_instance_id":"Defender-B"},
            "catalog_record":{"record_id":"view-record-@hex","availability_kind":"detachment","detachment_id":"brazen-engines",
                "disabled":false,"definition":{"name":"Goaded to Fury","stratagem_id":"goaded-to-fury","source_id":"@source",
                    "handler_id":"generic:rule-ir","category":"strategic_ploy","command_point_cost":1,
                    "timing":{"trigger_kind":"just_after_enemy_unit_has_shot","phase":"shooting","timing_window_id":null},
                    "target_spec":{"target_kind":"friendly_unit","target_policy_id":"canonical_friendly_rules_unit","enumerable":true,
                        "required_keywords":["DAEMON","VEHICLE"],"excluded_keywords":["TITANIC"],
                        "excluded_faction_keywords":[],"required_faction_keywords":[],"required_keywords_any":[]},
                    "effect_payload":{"target_required_trigger_context_list_key":"targeted_unit_instance_ids","requires_opponent_turn":true,
                        "target_requires_surge_eligibility":true,"rule_ir":{"source_id":"@source","rule_id":"@source:rule",
                            "ir_hash":"@ruleHash","diagnostics":[],
                            "clauses":[{"clause_id":"targeted-vehicle-surge","target":{"kind":"friendly_unit","parameters":[]},"unsupported_reason":null,
                                "template_id":"phase17c:grant-ability","diagnostics":[],"conditions":[],"trigger":null,"duration":null,
                                "effects":[{"kind":"grant_ability","parameters":[
                                    @parameters]}]}]}}}}}})"));
    }
    Result.ReplaceInline(TEXT("@grant"), TEXT(R"({"source_id":"@source","clause_id":"targeted-vehicle-surge",
        "rule_id":"@source:rule","rule_ir_hash":"@ruleHash","effect_kind":"generic_rule_execution","effect_index":0,
        "target":{"kind":"friendly_unit"},"target_unit_instance_ids":["Defender-B"],"effect":{"kind":"grant_ability","parameters":[@parameters]},
        "context":{"game_id":"Game","player_id":"player-b","active_player_id":"player-a","battle_round":1,
            "phase":"shooting","source_unit_instance_id":"Defender-B","timing_window_id":"view-window-@hex",
            "target_player_id":"player-b","target_unit_instance_ids":["Defender-B"],
            "trigger_payload":{"stratagem_use_id":"Use-B","stratagem_id":"goaded-to-fury",
                "effect_selection":null,@shot,"stratagem_context":@context}}})"));
    Result.ReplaceInline(TEXT("@parameters"), TEXT(R"({"key":"ability","value":"triggered_normal_move"},
        {"key":"movement_kind","value":"surge"},{"key":"one_per_phase","value":true},{"key":"roll_sides","value":6},
        {"key":"source_step","value":"just_after_enemy_unit_has_shot"})"));
    Result.ReplaceInline(TEXT("@context"), TEXT(R"({"game_id":"Game","phase":"shooting","battle_round":1,
            "player_id":"player-b","active_player_id":"player-a","trigger_kind":"just_after_enemy_unit_has_shot",
            "timing_window_id":"view-window-@hex","trigger_payload":{@shot}})"));
    Result.ReplaceInline(TEXT("@shot"), TEXT(R"("shooting_player_id":"player-a","attack_sequence_id":"Attack",
        "shot_unit_instance_id":"Shooter-A","targeted_unit_instance_ids":["Defender-B"],
        "hit_target_unit_instance_ids":[],"destroyed_target_unit_instance_ids":[],"destroyed_enemy_unit_instance_ids":[])"));
    Result.ReplaceInline(TEXT("@request"), bSelection && !bPath ? TEXT("view-request-@hex") : TEXT("view-request-@other"));
    Result.ReplaceInline(TEXT("@ruleHash"), TEXT("52593b25af76583a164c5a647cd57bc0324457d9eb3c435612e3dd54410188aa"));
    Result.ReplaceInline(TEXT("@hex"), *FString::ChrN(64, TEXT('a')));
    Result.ReplaceInline(TEXT("@other"), *FString::ChrN(64, TEXT('b')));
    Result.ReplaceInline(TEXT("@use"), bSelection ? Surge : Use);
    Result.ReplaceInline(TEXT("@pass"), bSelection ? Stay : Pass);
    Result.ReplaceInline(TEXT("@source"), TEXT("gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:goaded-to-fury"));
    return Result;
}

FString PathWire()
{
    return Wire(true, false, false, false, true);
}

bool Read(FLiveCoreState& State, const FString& Input, const TCHAR* Viewer = TEXT("player-b"))
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Input, TEXT("session-Game"), State, Error, Viewer, TEXT("Game"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryPaymentTest,
    "Warhammer.LiveCore.Unit.Shooting.FuryPayment", LiveCoreFuryTest::Flags)
bool FLiveCoreFuryPaymentTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    FLiveCoreState State;
    for (bool bReverse : {false, true})
    {
        if (!TestTrue(TEXT("Targeted even on a miss"), Read(State, Wire(false, bReverse)) && State.FuryReaction &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2)) { return false; }
        TestTrue(TEXT("One CP only, no prediction"), State.FuryReaction->Cost == 1 && State.FuryReaction->DistanceInches == 0);
        TestEqualSensitive(TEXT("Shooter"), State.FuryReaction->OpponentId, FString(TEXT("Shooter-A")));
        TestEqualSensitive(TEXT("Reacting unit"), State.FuryReaction->UnitId, FString(TEXT("Defender-B")));
        TestEqualSensitive(TEXT("Use ID"), State.Options[bReverse ? 1 : 0].Id, FString(Use));
        TestEqualSensitive(TEXT("Pass ID"), State.Options[bReverse ? 0 : 1].Id, FString(Pass));
        TestEqualSensitive(TEXT("Use label"), State.FiniteOptionLabel(bReverse ? 1 : 0), FString(TEXT("Goaded to Fury")));
        TestEqualSensitive(TEXT("Pass label"), State.FiniteOptionLabel(bReverse ? 0 : 1), FString(TEXT("Decline stratagem")));
    }
    const FString Hit = Wire(false).Replace(TEXT(R"("hit_target_unit_instance_ids":[])"),
        TEXT(R"("hit_target_unit_instance_ids":["Defender-B"])"));
    TestTrue(TEXT("A hit on the same target remains eligible"), Read(State, Hit) && State.FuryReaction);
    const FString Other = Wire(false).Replace(TEXT("000000592"), TEXT("Other"));
    TestTrue(TEXT("Other shooters retain generic issued options"), Read(State, Other) && !State.FuryReaction &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2);
    const FString Unrelated = Wire(false).Replace(TEXT("goaded-to-fury"), TEXT("another-rule"))
        .Replace(TEXT("Goaded to Fury"), TEXT("Other rule"));
    TestTrue(TEXT("Unrelated finite choices are unchanged"), Read(State, Unrelated) && !State.FuryReaction &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2);
    const FString SameName = Unrelated.Replace(TEXT("Other rule"), TEXT("Goaded to Fury"));
    TestTrue(TEXT("An unrelated display label cannot claim the window"), Read(State, SameName) &&
        !State.FuryReaction && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 2);
    TestTrue(TEXT("Return to the offered stratagem"), Read(State, Wire(false)) && State.FuryReaction);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh or submission clears the offer"), !State.FuryReaction && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFurySelectionTest,
    "Warhammer.LiveCore.Unit.Shooting.FurySelection", LiveCoreFuryTest::Flags)
bool FLiveCoreFurySelectionTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Initial payment"), Read(State, Wire(false)) && State.FuryReaction)) { return false; }
    const FString Request = State.RequestId;
    for (bool bReverse : {false, true})
    {
        if (!TestTrue(TEXT("Separate Surge request"), Read(State, Wire(true, bReverse)) && State.FuryReaction && !State.Deployment &&
            !State.RangerReaction && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            !Request.Equals(State.RequestId, ESearchCase::CaseSensitive) && State.Options.Num() == 2)) { return false; }
        TestTrue(TEXT("Issued allowance and no old price"), State.FuryReaction->Cost == 0 && State.FuryReaction->DistanceInches == 4);
        TestEqualSensitive(TEXT("Closest target"), State.FuryReaction->OpponentId, FString(TEXT("Shooter-A")));
        TestEqualSensitive(TEXT("Target choice ID"), State.Options[bReverse ? 1 : 0].Id, FString(Surge));
        TestEqualSensitive(TEXT("Decline ID"), State.Options[bReverse ? 0 : 1].Id, FString(Stay));
        TestEqualSensitive(TEXT("Choose label"), State.FiniteOptionLabel(bReverse ? 1 : 0), FString(TEXT("Choose target")));
        TestEqualSensitive(TEXT("Decline label"), State.FiniteOptionLabel(bReverse ? 0 : 1), FString(TEXT("Decline Surge")));
    }
    for (bool bSelection : {true, false})
    {
        const FString Waiting = Wire(bSelection).Replace(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
        TestTrue(TEXT("A has neither details nor actions"), Read(State, Waiting, TEXT("player-a")) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.FuryReaction && State.Options.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.FuryScope", LiveCoreFuryTest::Flags)
bool FLiveCoreFuryScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    FLiveCoreState State;
    for (bool bSelection : {false, true})
    {
        const FString Input = Wire(bSelection);
        if (!TestTrue(TEXT("Baseline"), Read(State, Input) && State.FuryReaction)) { return false; }
        auto Block = [&](const TCHAR* Label, const TCHAR* Old, const TCHAR* New, bool bOne = false)
        {
            const int32 At = Input.Find(Old, ESearchCase::CaseSensitive);
            if (!TestTrue(Label, At != INDEX_NONE)) { return; }
            const FString Changed = bOne ? Input.Left(At) + New + Input.Mid(At + FCString::Strlen(Old)) :
                Input.Replace(Old, New, ESearchCase::CaseSensitive);
            TestTrue(Label, Read(State, Changed) && State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedFuryReaction &&
                !State.FuryReaction && State.Options.IsEmpty() && !State.Deployment);
        };
        TestTrue(TEXT("Incomplete public board cannot grant generic actions"), Read(State, Wire(bSelection, false, true)) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedFuryReaction &&
            State.Options.IsEmpty() && !State.FuryReaction);
        Block(TEXT("Extra card cannot claim A1"), TEXT(R"("unit_display_by_id":{)"),
            TEXT(R"("unit_display_by_id":{"Ghost":{"unit_instance_id":"Ghost","owner_player_id":"player-a","datasheet_id":"Other","model_instance_ids":["A1"],"visible_status":"visible","redaction":{"hidden":false,"reason":null}},)"));
        Block(TEXT("Only the unit card changes sheet"), TEXT("000000592"), TEXT("Other"), true);
        Block(TEXT("Only the model changes sheet"), TEXT(R"("unit_instance_id":"Defender-B","datasheet_id":"000002638")"),
            TEXT(R"("unit_instance_id":"Defender-B","datasheet_id":"Other")"));
        Block(TEXT("Missing defender datasheet"), TEXT(R"("datasheet_id":"000002638",)"), TEXT(""));
        Block(TEXT("Missing attacker datasheet"), TEXT(R"("datasheet_id":"000000592",)"), TEXT(""));
        Block(TEXT("Wrong event type"), TEXT(R"("attack_sequence_id":"Attack")"),
            TEXT(R"("attack_sequence_id":"Attack","attack_sequence_completed_event_id":"view-request-invalid")"));
        Block(TEXT("Destroyed defender"), TEXT(R"("destroyed_target_unit_instance_ids":[])"), TEXT(R"("destroyed_target_unit_instance_ids":["Defender-B"])"));
        Block(TEXT("Inconsistent casualties"), TEXT(R"("destroyed_enemy_unit_instance_ids":[])"), TEXT(R"("destroyed_enemy_unit_instance_ids":["Defender-B"])"));
        // Keep the candidate IDs but remove the action. Even the decline
        // must be withheld when only the candidate list identifies Fury.
        TestTrue(TEXT("Missing action cannot enable a generic decline"),
            Read(State, Wire(bSelection, false, false, true)) && State.Options.IsEmpty() && !State.FuryReaction &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedFuryReaction);
        Block(TEXT("Envelope game"), TEXT(R"("game_id":"Game")"), TEXT(R"("game_id":"game")"), true);
        Block(TEXT("Nested interaction"), TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
        Block(TEXT("Different active player"), TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
        Block(TEXT("Unplaced squad member"), TEXT(R"("state":"placed")"), TEXT(R"("state":"destroyed")"), true);
        Block(TEXT("Hidden card"), TEXT(R"("hidden":false)"), TEXT(R"("hidden":true)"), true);
        Block(TEXT("One Ranger missing from roster"), TEXT(R"("A4","A5")"), TEXT(R"("A4")"));
        Block(TEXT("Wrong Ranger rules unit"), TEXT(R"("rules_unit_instance_id":"Shooter-A")"), TEXT(R"("rules_unit_instance_id":"Other")"), true);
        Block(TEXT("Wrong attacker"), TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
        Block(TEXT("Conflicting target membership"), TEXT(R"("rules_unit_instance_id":"Defender-B")"), TEXT(R"("rules_unit_instance_id":"Split")"));
        Block(TEXT("Stale board request"), TEXT("view-request-"), TEXT("view-other-"), true);
        Block(TEXT("Stale options"), TEXT(R"("candidate_option_ids":[")"), TEXT(R"("candidate_option_ids":["old-)"));
        Block(TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"shooting")"), TEXT(R"("current_battle_phase":"fight")"));
        Block(TEXT("Misnamed decision"), bSelection ? TEXT("select_triggered_movement") : TEXT("use_stratagem"), TEXT("other"), true);
        Block(TEXT("Conflicting source"), TEXT("v1.3:p2:goaded-to-fury"), TEXT("v1.3:p2:other"), true);
        if (bSelection)
        {
            Block(TEXT("All outer echoes disagree with the nested trigger"), TEXT(R"("effect_selection":null,"shooting_player_id":"player-a","attack_sequence_id":"Attack")"),
                TEXT(R"("effect_selection":null,"shooting_player_id":"player-a","attack_sequence_id":"Other")"));
            Block(TEXT("Missing grant recipient"), TEXT(R"("target_player_id":"player-b",)"), TEXT(""));
            Block(TEXT("Other recipient in all contexts"), TEXT(R"("target_player_id":"player-b")"), TEXT(R"("target_player_id":"player-a")"));
            Block(TEXT("Other unit in all contexts"), TEXT(R"("target_player_id":"player-b","target_unit_instance_ids":["Defender-B"])"),
                TEXT(R"("target_player_id":"player-b","target_unit_instance_ids":["Shooter-A"])"));
            Block(TEXT("Other execution rule"), TEXT(R"("rule_id":")"), TEXT(R"("rule_id":"unknown-)"), true);
            Block(TEXT("Changed payment reference"), TEXT(R"("stratagem_use_id":"Use-B")"), TEXT(R"("stratagem_use_id":"Other")"), true);
            Block(TEXT("Wrong replay target"), TEXT(R"("target_unit_instance_ids":["Defender-B"])"), TEXT(R"("target_unit_instance_ids":["Other"])"));
            Block(TEXT("Conflicting execution"), TEXT(R"("status":"applied")"), TEXT(R"("status":"unavailable")"));
            Block(TEXT("Different closest target"), TEXT(R"("closest_target_unit_instance_ids":["Shooter-A"])"), TEXT(R"("closest_target_unit_instance_ids":["Other"])"));
            Block(TEXT("Different option binding"), TEXT("surge:Defender-B:target:Shooter-A"), TEXT("surge:Defender-B:target:Other"));
            Block(TEXT("Unknown descriptor"), TEXT(R"("movement_kind":"surge")"), TEXT(R"("movement_kind":"triggered")"));
            Block(TEXT("Stale distance in one copy"), TEXT("4.0"), TEXT("3.0"), true);
            Block(TEXT("Distance disagrees with roll"), TEXT("4.0"), TEXT("5.0"));
            Block(TEXT("Changed original roll"), TEXT(R"("values":[4])"), TEXT(R"("values":[2])"));
            Block(TEXT("Flight"), TEXT(R"("take_to_the_skies":false)"), TEXT(R"("take_to_the_skies":true)"));
            Block(TEXT("Invalid decline"), TEXT(R"("declined":true)"), TEXT(R"("declined":false)"));
        }
        else
        {
            Block(TEXT("Missing timing participant"), TEXT("view-derived-"), TEXT("other-"));
            Block(TEXT("Rule diagnostic"), TEXT(R"("diagnostics":[])"), TEXT(R"("diagnostics":[{}])"), true);
            Block(TEXT("Clause diagnostic"), TEXT(R"("diagnostics":[],"conditions":[])"), TEXT(R"("diagnostics":[{}],"conditions":[])"));
            Block(TEXT("Override of the reviewed clause"), TEXT(R"("rule_ir":{)"), TEXT(R"("runtime_clause_id":"unknown","rule_ir":{)"));
            Block(TEXT("Spoofed price"), TEXT(R"("command_point_cost":1)"), TEXT(R"("command_point_cost":2)"));
            Block(TEXT("Disabled"), TEXT(R"("disabled":false)"), TEXT(R"("disabled":true)"));
            Block(TEXT("Wrong defender"), TEXT(R"("target_player_id":"player-b")"), TEXT(R"("target_player_id":"player-a")"));
            Block(TEXT("Context drift"), TEXT(R"("attack_sequence_id":"Attack")"), TEXT(R"("attack_sequence_id":"New")"), true);
            Block(TEXT("Wrong target set"), TEXT(R"("targeted_unit_instance_ids":["Defender-B"])"), TEXT(R"("targeted_unit_instance_ids":[])"));
            Block(TEXT("Other payment ID"), Use, TEXT("use-stratagem:goaded-to-fury:target:Other"));
            Block(TEXT("Unexpected grant"), TEXT("triggered_normal_move"), TEXT("other"));
            Block(TEXT("Wrong die"), TEXT(R"("roll_sides","value":6)"), TEXT(R"("roll_sides","value":3)"));
            Block(TEXT("Invalid decline"), TEXT(R"("submission_kind":"decline_stratagem_window")"), TEXT(R"("submission_kind":"other")"));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryPathTest,
    "Warhammer.LiveCore.Unit.Movement.FuryPath", LiveCoreFuryTest::Flags)
bool FLiveCoreFuryPathTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    State.SessionId = TEXT("session-Game");
    State.bHasSession = true;
    if (!TestTrue(TEXT("Issued target first"), Read(State, Wire(true)) && State.FuryReaction && State.Options.Num() == 2))
    { return false; }
    const FString Selection = State.RequestId;
    const FString Input = PathWire();
    if (!TestTrue(TEXT("B's path replaces the finite choice"), Read(State, Input) && State.Deployment &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        !State.FuryReaction && !State.RangerReaction && !State.BattleFocus && !State.RequestId.Equals(Selection, ESearchCase::CaseSensitive)))
    { return false; }
    const auto Original = *State.Deployment;
    if (!TestTrue(TEXT("One direct path for the reacting oval"), Original.IsFurySurge() && Original.IsPathMove() &&
        !Original.IsNormalMove() && !Original.IsRangerMove() && !Original.SupportsWaypoints() && !Original.AllowsStay() &&
        Original.HasPlacementContext() && Original.Members.Num() == 1 && Original.Members[0].Ellipse &&
        Original.Members[0].StartInches == FVector2D(41, 58) && Original.Members[0].StartFacingDegrees == 180 &&
        Original.FuryLimitInches == 4 && !Original.FuryBoardDigest.IsEmpty())) { return false; }
    TestEqualSensitive(TEXT("Issued target"), Original.FuryTargetId, FString(TEXT("Shooter-A")));
    TestEqualSensitive(TEXT("Issued mover"), Original.UnitId, FString(TEXT("Defender-B")));
    TestEqualSensitive(TEXT("B's army"), Original.ArmyId, FString(TEXT("army-B")));

    FDeploymentAim Aim;
    FDeploymentDraft Draft;
    TArray<FDeploymentRow> Rows{{TEXT("B"), TEXT("37"), TEXT("58"), TEXT("180")}};
    TestFalse(TEXT("No waypoint pick"), Aim.Arm(State, 0, 0));
    TestFalse(TEXT("No Stay"), Draft.ReviewStay(Original, Rows));
    TestTrue(TEXT("Review a destination"), Aim.Arm(State, 0) && Draft.Review(Original, Rows));
    if (!TestTrue(TEXT("Fresh delivery restores the same proposal"), Read(State, Input) && State.Deployment &&
        Original.Matches(*State.Deployment))) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Refresh clears review and picking"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty() &&
        Aim.ActiveRow(State) == INDEX_NONE);
    const FString ChangedBoard = Input.Replace(TEXT(R"("x_inches":3.75)"), TEXT(R"("x_inches":3.5)"));
    TestTrue(TEXT("A target pose change invalidates the same-revision draft"), Read(State, ChangedBoard) &&
        State.Deployment && !Original.Matches(*State.Deployment));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears all path controls"), !State.Deployment && State.RequestId.IsEmpty() && State.Options.IsEmpty());
    const FString Waiting = Input.Replace(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
    TestTrue(TEXT("No path for A"), Read(State, Waiting, TEXT("player-a")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !State.Deployment &&
        !State.FuryReaction && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryPathScopeTest,
    "Warhammer.LiveCore.Unit.Movement.FuryPathScope", LiveCoreFuryTest::Flags)
bool FLiveCoreFuryPathScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    FLiveCoreState State;
    const FString Input = PathWire();
    if (!TestTrue(TEXT("Direct reopen"), Read(State, Input) && State.Deployment && State.Deployment->IsFurySurge()))
    { return false; }
    auto Block = [&](const TCHAR* Label, const TCHAR* Old, const TCHAR* New, bool bOne = false)
    {
        const int32 At = Input.Find(Old, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bOne ? Input.Left(At) + New + Input.Mid(At + FCString::Strlen(Old)) :
            Input.Replace(Old, New, ESearchCase::CaseSensitive);
        TestTrue(Label, Read(State, Changed) && State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.FuryReaction && !State.RangerReaction && State.Options.IsEmpty() && !State.Deployment);
    };
    Block(TEXT("Other envelope game"), TEXT(R"("game_id":"Game")"), TEXT(R"("game_id":"Other")"), true);
    Block(TEXT("Different active player"), TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"shooting")"), TEXT(R"("current_battle_phase":"movement")"));
    Block(TEXT("Wrong actor in proposal"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), true);
    Block(TEXT("Unrelated rule"), TEXT("v1.3:p2:goaded-to-fury"), TEXT("v1.3:p2:other"));
    Block(TEXT("Mismatched proposal copies"), TEXT("view-result-a"), TEXT("view-result-b"), true);
    Block(TEXT("Unbound selection"), TEXT(R"("selection_request_id":"view-request-a)"), TEXT(R"("selection_request_id":"view-request-c)"));
    Block(TEXT("Missing original result alias"), TEXT(R"("selection_result_id":"view-result-)"), TEXT(R"("selection_result_id":"other-)"));
    Block(TEXT("Other target"), TEXT(R"("surge_target_unit_instance_id":"Shooter-A")"), TEXT(R"("surge_target_unit_instance_id":"Other")"));
    Block(TEXT("Other selection"), Surge, TEXT("surge:Defender-B:target:Other"));
    Block(TEXT("Other board selection"), TEXT(R"("selected_or_acting_entity_ids":["Defender-B"])"), TEXT(R"("selected_or_acting_entity_ids":["Other"])"));
    Block(TEXT("Unrelated replay grant"), TEXT(R"("target_unit_instance_ids":["Defender-B"])"), TEXT(R"("target_unit_instance_ids":["Other"])"));
    Block(TEXT("Unbacked distance"), TEXT(R"("max_distance_inches":4.0)"), TEXT(R"("max_distance_inches":5.0)"));
    Block(TEXT("No flight"), TEXT(R"("take_to_the_skies":false)"), TEXT(R"("take_to_the_skies":true)"));
    Block(TEXT("Extra context"), TEXT(R"("context_kind":"triggered_movement")"), TEXT(R"("context_kind":"triggered_movement","extra":1)"));
    Block(TEXT("Split rules unit"), TEXT(R"("rules_unit_instance_id":"Defender-B")"), TEXT(R"("rules_unit_instance_id":"Other")"));
    Block(TEXT("Incomplete opposing roster"), TEXT(R"("A4","A5")"), TEXT(R"("A4")"));
    Block(TEXT("Different support"), TEXT(R"("kind":"ellipse")"), TEXT(R"("kind":"rectangle")"));
    Block(TEXT("Wrong path descriptor"), TEXT("Submit Paths"), TEXT("Submit Placement"));
    Block(TEXT("Different schema"), TEXT("#/$defs/movement"), TEXT("#/$defs/charge_move"));
    Block(TEXT("Different option"), TEXT("submit_parameterized_payload"), TEXT("other_payload"));
    Block(TEXT("Unresolved interaction"), TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFuryPathCommandTest,
    "Warhammer.LiveCore.Unit.Movement.FuryPathCommand", LiveCoreFuryTest::Flags)
bool FLiveCoreFuryPathCommandTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreFuryTest;
    using namespace Warhammer::LiveCore;
    using namespace Warhammer::Migration;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Game");
    const FString Input = PathWire();
    if (!TestTrue(TEXT("Current editor"), Read(State, Input) && State.Deployment)) { return false; }
    const auto Offer = *State.Deployment;
    const FString Id = TEXT("cmd-surge");
    FDeploymentDraft Draft;
    TArray<FDeploymentRow> Rows{{TEXT("B"), TEXT("37"), TEXT("58"), TEXT("180")}};
    auto Indirect = Rows;
    Indirect[0].Waypoints.Add(FWaypointRow{TEXT("38"), TEXT("58"), TEXT("180")});
    TestFalse(TEXT("No intermediate point"), Draft.Review(Offer, Indirect));
    if (!TestTrue(TEXT("Direct destination"), Draft.Review(Offer, Rows) && Draft.Poses.Num() == 1)) { return false; }
    const FString Command = LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, Draft.Poses);
    E01::FCommandEnvelope Envelope;
    E01::FReadError Error;
    if (!TestTrue(TEXT("B's exact command, revision and request"), E01::ReadCommandEnvelope(Command, Envelope, Error,
        E01::EWireProfile::Contract49) && Envelope.ExpectedSessionRevision == 87 && Envelope.RequestId &&
        Envelope.RequestId->Equals(Offer.RequestId, ESearchCase::CaseSensitive) && Envelope.CommandId.Equals(Id, ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(State.SessionId, ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    const auto Body = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    if (!TestTrue(TEXT("Only the proposal identity, action and witness"), Body->Values.Num() == 5 &&
        !Body->HasField(TEXT("movement_mode")) && !Body->HasField(TEXT("surge_target_unit_instance_id")) &&
        Body->GetStringField(TEXT("proposal_request_id")).Equals(Offer.RequestId, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("unit_instance_id")).Equals(Offer.UnitId, ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("surge_move"), ESearchCase::CaseSensitive) &&
        Body->GetStringField(TEXT("proposal_kind")).Equals(TEXT("surge_move"), ESearchCase::CaseSensitive) &&
        Body->HasTypedField<EJson::Object>(TEXT("witness")))) { return false; }
    const auto Witness = Body->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("One path"), Witness->Values.Num() == 1 && Paths.Num() == 1)) { return false; }
    const auto Path = Paths[0]->AsObject();
    const auto& Poses = Path->GetArrayField(TEXT("poses"));
    auto At = [&](int32 Index, double X)
    {
        const auto Pose = Poses[Index]->AsObject();
        const auto Position = Pose->GetObjectField(TEXT("position"));
        return Position->GetNumberField(TEXT("x")) == X && Position->GetNumberField(TEXT("y")) == 58 &&
            Position->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == 180;
    };
    TestTrue(TEXT("Issued start, reviewed endpoint"), Path->Values.Num() == 2 &&
        Path->GetStringField(TEXT("model_id")).Equals(TEXT("B"), ESearchCase::CaseSensitive) &&
        Poses.Num() == 2 && At(0, 41) && At(1, 37));
    auto Bad = Draft.Poses;
    Bad[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(38, 58), 180});
    TestTrue(TEXT("No hidden waypoint"), LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, Bad).IsEmpty());
    Bad = Draft.Poses;
    Bad[0].ModelId = TEXT("A1");
    TestTrue(TEXT("No other mover"), LiveCoreProtocol::MakeDeploymentCommand(Offer, Id, Bad).IsEmpty());
    auto Stale = Offer;
    Stale.FuryTargetId.Reset();
    TestTrue(TEXT("No lost target"), !Offer.Matches(Stale) && LiveCoreProtocol::MakeDeploymentCommand(Stale, Id, Draft.Poses).IsEmpty());
    Stale = Offer;
    Stale.FuryLimitInches = 0;
    TestTrue(TEXT("No lost allowance"), !Offer.Matches(Stale) && LiveCoreProtocol::MakeDeploymentCommand(Stale, Id, Draft.Poses).IsEmpty());
    Stale = Offer;
    Stale.FuryBoardDigest.Reset();
    TestTrue(TEXT("No lost board"), !Offer.Matches(Stale) && LiveCoreProtocol::MakeDeploymentCommand(Stale, Id, Draft.Poses).IsEmpty());

    // Core decides whether a shorter path is legal.
    Draft.Edit();
    Rows[0].X = TEXT("40");
    if (!TestTrue(TEXT("Can review a shorter path"), Draft.Review(Offer, Rows))) { return false; }
    Draft.Stage = FDeploymentDraft::EStage::Submitted;
    LiveCoreProtocol::FOutcome Rejected;
    Rejected.Code = TEXT("proposal_invalid");
    Rejected.bCommitted = true;
    Rejected.Revision = 92;
    TestTrue(TEXT("Committed rejection"), LiveCoreProtocol::ApplyKnownCommandOutcome(Rejected, 422, true, State));
    const FString Fresh = TEXT("view-request-") + FString::ChrN(64, TEXT('c'));
    const FString Retry = Input.Replace(*Offer.RequestId, *Fresh, ESearchCase::CaseSensitive)
        .Replace(TEXT(R"("source_decision_result_id":"view-result-a)"), TEXT(R"("source_decision_result_id":"view-result-d)"))
        .Replace(TEXT(R"("session_revision":87)"), TEXT(R"("session_revision":92)"));
    if (!TestTrue(TEXT("Fresh path keeps the target and original selection"), Read(State, Retry) && State.Deployment &&
        State.Error.Contains(TEXT("HTTP 422")) && !State.AcceptedActionCount && !State.Deployment->Matches(Offer) &&
        State.Deployment->FuryTargetId.Equals(Offer.FuryTargetId, ESearchCase::CaseSensitive))) { return false; }
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("No automatic retry or retained review"), !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Poses.IsEmpty());
    return true;
}
#endif
