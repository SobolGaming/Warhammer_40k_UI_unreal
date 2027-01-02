#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "LiveCore/LiveCoreDeploymentAim.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include <limits>

namespace LiveCoreDeploymentTest
{
constexpr EAutomationTestFlags ProtocolFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr const TCHAR* RectangleSupport = TEXT(R"({"kind":"rectangle","center":{"x_inches":0,"y_inches":0},
    "length_inches":7.5,"width_inches":5,"rotation_degrees":0,"radius_inches":null,"vertices":[]})");

// Synthetic reader controls only. Keep map insertion order opposite the
// proposal and vary the footprints so a positional join cannot pass.
FString ProposalModelIds(int32 Count)
{
    TArray<FString> Ids;
    for (int32 Number = Count; Number > 0; --Number)
    {
        Ids.Add(FString::Printf(TEXT(R"("model-%d")"), Number));
    }
    return FString::Join(Ids, TEXT(","));
}

FString Projection(int32 Count)
{
    TArray<FString> Models;
    for (int32 Number = 1; Number <= Count; ++Number)
    {
        Models.Add(FString::Printf(TEXT(R"("model-%d":{"entity_kind":"model","model_instance_id":"model-%d","owner_player_id":"player-a",
            "unit_instance_id":"unit-1","rules_unit_instance_id":"unit-1","state":"undeployed","pose":null,
            "geometry":{"support_shape":{"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":%d.125}}})"),
            Number, Number, Number));
    }
    FString Json = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"session-test",
        "visibility_role":"player","session_revision":29,"projection_state_hash":"synthetic",
        "projection":{
            "projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"synthetic",
            "viewer_role":"player","viewer_player_id":"player-a","game_id":"game-1",
            "stage":"setup","current_setup_step":"deploy_armies","mission_setup":$mission,
            "public_secondary_mission_choices":[],
            "public_army_rosters":[{
                "army_id":"army-1","player_id":"player-a",
                "detachment_selection":{"faction_id":"f","detachment_ids":[]},
                "unit_selections":[{"unit_selection_id":"original-selection"}],
                "enhancement_assignments":[],"warlord_selection":null,
                "attachment_declarations":null,"dedicated_transport_manifests":null
            }],
            "battlefield_view":{
                "coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"min_y_inches":0,"max_x_inches":44,"max_y_inches":60},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{$models}}
            },
            "pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
                "request_id":"request-1","decision_type":"submit_deployment_placement","is_parameterized":true,
                "options":[{"option_id":"submit_parameterized_payload","label":"Submit"}],
                "payload":{"proposal_request":$proposal}
            },
            "pending_proposal":$proposal
        }
    })");
    Json.ReplaceInline(TEXT("$proposal"), TEXT(R"({
        "request_id":"request-1","decision_type":"submit_deployment_placement","actor_id":"player-a",
        "player_id":"player-a","game_id":"game-1","setup_step":"deploy_armies",
        "proposal_kind":"deployment_placement","placement_kind":"deployment",
        "unit_instance_id":"unit-1","component_unit_instance_ids":["unit-1"],"model_instance_ids":[$ids],
        "ruleset_descriptor_hash":"rules-1","source_decision_request_id":"choice-1","source_decision_result_id":"result-1",
        "context":{"is_attached_rules_unit":false,"source_rule_id":"core_rules_deploy_armies"},
        "deployment_zone_ids":["zone-1"],"legal_deployment_zones":[$zone],
        "mission_pack_id":"pack","source_id":"source","deployment_map_id":"map","terrain_layout_id":"layout",
        "mission_setup":$mission
    })"));
    Json.ReplaceInline(TEXT("$models"), *FString::Join(Models, TEXT(",")));
    Json.ReplaceInline(TEXT("$ids"), *ProposalModelIds(Count));
    Json.ReplaceInline(TEXT("$mission"), TEXT(R"({
        "mission_pack_id":"pack","source_id":"source","deployment_map_id":"map","terrain_layout_id":"layout",
        "deployment_zones":[$zone]
    })"));
    Json.ReplaceInline(TEXT("$zone"), TEXT(R"({"deployment_zone_id":"zone-1","player_id":"player-a",
        "shape":{"polygons":[{"vertices":[{"x":1.0000000000000002,"y":2}]}],"cutouts":[]}})"));
    return Json;
}

constexpr TCHAR PlacedGroundModel[] =
    TEXT(R"("state":"placed","pose":{"position":{"x_inches":2,"y_inches":3,"z_inches":0},"facing_degrees":90})");

FString RedeployProjection(int32 Count)
{
    FString Body = Projection(Count);
    Body.ReplaceInline(TEXT("submit_deployment_placement"), TEXT("submit_redeploy_placement"));
    Body.ReplaceInline(TEXT("deploy_armies"), TEXT("redeploy_units"));
    Body.ReplaceInline(TEXT(R"("proposal_kind":"deployment_placement","placement_kind":"deployment")"),
        TEXT(R"("proposal_kind":"redeploy_placement","placement_kind":"redeploy")"));
    Body.ReplaceInline(TEXT(R"("source_rule_id":"core_rules_redeploy_units")"),
        TEXT(R"("source_rule_id":"core_rules:redeploy","action_kind":"redeploy")"));
    Body.ReplaceInline(TEXT(R"("mission_pack_id":"pack","source_id":"source","deployment_map_id":"map","terrain_layout_id":"layout",
        "mission_setup":)"), TEXT(R"("source_rule_id":"core_rules:redeploy","action_kind":"redeploy","scout_distance_inches":null,"mission_setup":)"));
    Body.ReplaceInline(TEXT(R"("state":"undeployed","pose":null)"), PlacedGroundModel);
    return Body;
}

FString ScoutReserveProjection(int32 Count)
{
    FString Body = RedeployProjection(Count);
    Body.ReplaceInline(TEXT("submit_redeploy_placement"), TEXT("submit_scout_reserve_setup"));
    Body.ReplaceInline(TEXT("redeploy_units"), TEXT("resolve_prebattle_actions"));
    Body.ReplaceInline(TEXT("core_rules:redeploy"), TEXT("core_rules:scouts"));
    Body.ReplaceInline(TEXT(R"("action_kind":"redeploy")"), TEXT(R"("action_kind":"scout_reserve_setup")"));
    Body.ReplaceInline(TEXT(R"("proposal_kind":"redeploy_placement","placement_kind":"redeploy")"),
        TEXT(R"("proposal_kind":"scout_reserve_setup","placement_kind":"strategic_reserves")"));
    Body.ReplaceInline(PlacedGroundModel, TEXT(R"("state":"reserves","pose":null,
            "state_context":{"reserve_kind":"strategic_reserves","transport_unit_instance_id":null})"));
    Body.ReplaceInline(TEXT(R"("label":"Submit"}])"), TEXT(R"("label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
        "interaction":{
            "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"multi_model_placement",
            "proposal_kind":"scout_reserve_setup","required_inputs":["model_poses"],
            "selected_entity_ids":["unit-1"],"submission_kind":"parameterized",
            "display_hints":{"confirm_label":"Submit Placement","decline_label":null},
            "constraints":{
                "candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "exact_model_count":$count,"maximum_distance_in":null,"maximum_selections":$count,
                "minimum_enemy_distance_in":null,"minimum_selections":$count,"may_enter_engagement_range":null,
                "must_preserve_coherency":true,"placement_kinds":["strategic_reserves"],
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/prebattle_placement",
                "submission_schema_ref":"parameterized-submission.schema.json"
            },
            "submission_variants":[{"display_label":"Submit Placement","interaction_kind":"multi_model_placement",
                "required_inputs":["model_poses"],"variant_id":"scout_reserve_setup",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/prebattle_placement"}]
        })"));
    Body.ReplaceInline(TEXT("$count"), *FString::FromInt(Count));
    return Body;
}

FString ScoutProjection(int32 Count)
{
    FString Body = RedeployProjection(Count);
    Body.ReplaceInline(TEXT("submit_redeploy_placement"), TEXT("submit_scout_move"));
    Body.ReplaceInline(TEXT("redeploy_units"), TEXT("resolve_prebattle_actions"));
    Body.ReplaceInline(TEXT("core_rules:redeploy"), TEXT("core_rules:scouts"));
    Body.ReplaceInline(TEXT(R"("action_kind":"redeploy")"), TEXT(R"("action_kind":"scout_move")"));
    Body.ReplaceInline(TEXT(R"("proposal_kind":"redeploy_placement","placement_kind":"redeploy")"),
        TEXT(R"("proposal_kind":"scout_move","placement_kind":null)"));
    Body.ReplaceInline(TEXT(R"("scout_distance_inches":null)"), TEXT(R"("scout_distance_inches":6)"));

    // Model 1 is first in the map and last in the requested move order.
    const FString Start = TEXT(R"("x_inches":2,"y_inches":3,"z_inches":0},"facing_degrees":90)");
    const int32 At = Body.Find(Start, ESearchCase::CaseSensitive);
    if (At != INDEX_NONE)
    {
        Body = Body.Left(At) + TEXT(R"("x_inches":9.123456789012345,"y_inches":7.25,"z_inches":0},"facing_degrees":21.5)")
            + Body.Mid(At + Start.Len());
    }
    return Body;
}

// A battle request supplies a rules-unit actor but no component/model IDs.
// Reuse only the synthetic board and roster, then supply the public v6 variant.
FString NormalProjection(int32 Count)
{
    FString Body = ScoutProjection(Count);
    const int32 At = Body.Find(TEXT("\"pending_decision\""), ESearchCase::CaseSensitive);
    if (At == INDEX_NONE) { return {}; }
    Body.LeftInline(At);
    Body.ReplaceInline(TEXT(R"("stage":"setup","current_setup_step":"resolve_prebattle_actions")"),
        TEXT(R"("stage":"battle","current_setup_step":null,"current_battle_phase":"movement","active_player_id":"player-a","battle_round":1)"));
    Body += TEXT(R"("pending_decision":{
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "request_id":"move-1","decision_type":"submit_movement_proposal","is_parameterized":true,
        "options":[{"option_id":"submit_parameterized_payload","label":"Submit","payload":{"submission_kind":"parameterized"}}],
        "interaction":{
            "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"path_editor",
            "proposal_kind":"normal_move","required_inputs":["model_paths","final_poses"],
            "selected_entity_ids":["unit-1"],"submission_kind":"parameterized",
            "display_hints":{"confirm_label":"Submit Paths","decline_label":null},
            "constraints":{
                "candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "exact_model_count":null,"maximum_distance_in":null,"maximum_selections":null,
                "minimum_enemy_distance_in":null,"minimum_selections":null,"may_enter_engagement_range":false,
                "must_preserve_coherency":true,"placement_kinds":[],
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement",
                "submission_schema_ref":"parameterized-submission.schema.json"
            },
            "submission_variants":[{"display_label":"Submit Paths","interaction_kind":"path_editor",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/movement",
                "required_inputs":["model_paths","final_poses"],"variant_id":"normal_move"}]
        },
        "payload":{"proposal_request":$proposal}
    },"pending_proposal":$proposal}})");
    Body.ReplaceInline(TEXT("$proposal"), TEXT(R"({
        "request_id":"move-1","decision_type":"submit_movement_proposal","actor_id":"player-a","game_id":"game-1",
        "battle_round":1,"phase":"movement","unit_instance_id":"unit-1","proposal_kind":"normal_move",
        "source_decision_request_id":"source-1","source_decision_result_id":"result-1",
        "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "movement_phase_action":"normal_move","placement_kinds":[],
        "context":{"source_selected_option_id":"normal_move","movement_mode":"normal",
            "selected_movement_action_grant_hook_ids":[],"selected_movement_action_grants":[]}
    })"));
    return Body;
}

FString AdvanceProjection(int32 Count, int32 Bonus = 4)
{
    FString Body = NormalProjection(Count);
    Body.ReplaceInline(TEXT("normal_move"), TEXT("advance"));
    Body.ReplaceInline(TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"advance","advance_roll":{
        "request":{"request_id":"result-1:advance-roll","game_id":"game-1","battle_round":1,
            "player_id":"player-a","unit_instance_id":"unit-1","spec":$spec,"roll_modifiers":[],"reroll_permission":null},
        "roll_state":{"original_result":{"roll_id":"die-1","spec":$spec,"values":[$die],"total":$die,"source":"rng"},
            "current_values":[$die],"current_total":$die,"rerolls":[],"result_override":null},
        "value":$die,"modified_roll":{
            "unmodified":{"roll_id":"die-1","roll_type":"advance_roll","value":$die,
                "component_values":[$die],"result_override":null},
            "intrinsic_offset":0,"modifiers":[],"unbounded_value":$die,"modified_value":$die,
            "final_value":$die,"applied_modifier_ids":[]}
    })"));
    Body.ReplaceInline(TEXT("$spec"), TEXT(R"({"expression":{"quantity":1,"sides":6,"modifier":0},
        "reason":"Advance roll for unit-1","roll_type":"advance_roll","actor_id":"unit-1","reroll_forbidden_rule_ids":[]})"));
    Body.ReplaceInline(TEXT("$die"), *FString::FromInt(Bonus));
    return Body;
}

// Supply the trace as separate fixture data. Keep the original and current
// die at six, including the copy inside the unmodified result.
constexpr TCHAR AdvanceBoostRecord[] = TEXT(R"({"modifier_id":"boost","source_id":"rule-boost","operation":"add","operand":2,"priority":0})");
FString ModifiedSix(FString Body, const TCHAR* Records = AdvanceBoostRecord, const TCHAR* Applied = TEXT(R"("boost")"),
    int32 Unbounded = 8, int32 Settled = 8)
{
    Body.ReplaceInline(TEXT(R"("roll_modifiers":[])"), *FString::Printf(TEXT(R"("roll_modifiers":[%s])"), Records));
    Body.ReplaceInline(TEXT(R"("value":6,"modified_roll")"), *FString::Printf(TEXT(R"("value":%d,"modified_roll")"), Settled));
    Body.ReplaceInline(TEXT(R"("modifiers":[],"unbounded_value":6,"modified_value":6)"),
        *FString::Printf(TEXT(R"("modifiers":[%s],"unbounded_value":%d,"modified_value":%d)"), Records, Unbounded, Settled));
    Body.ReplaceInline(TEXT(R"("final_value":6,"applied_modifier_ids":[])"),
        *FString::Printf(TEXT(R"("final_value":%d,"applied_modifier_ids":[%s])"), Settled, Applied));
    return Body;
}

// Synthetic Movement placements. The ordered inventory is nested in
// context, so the top-level interaction carries no exact model count.
FString MovementPlacementProjection(int32 Count, const TCHAR* Kind, int32 Round, const TCHAR* ModelState, const TCHAR* Context)
{
    FString Body = Projection(Count);
    const int32 At = Body.Find(TEXT("\"pending_decision\""), ESearchCase::CaseSensitive);
    if (At == INDEX_NONE) { return {}; }
    Body.LeftInline(At);
    Body.ReplaceInline(TEXT(R"("stage":"setup","current_setup_step":"deploy_armies")"),
        TEXT(R"("stage":"battle","current_setup_step":null,"current_battle_phase":"movement","active_player_id":"player-a","battle_round":$round)"));
    Body.ReplaceInline(TEXT(R"("state":"undeployed")"), ModelState);
    Body += TEXT(R"("pending_decision":{
        "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
        "request_id":"arrival-1","decision_type":"submit_placement_proposal","is_parameterized":true,
        "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
            "payload":{"submission_kind":"parameterized"}}],
        "interaction":{
            "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"multi_model_placement",
            "proposal_kind":"$kind_placement","required_inputs":["model_poses"],
            "selected_entity_ids":["unit-1"],"submission_kind":"parameterized",
            "display_hints":{"confirm_label":"Submit Placement","decline_label":null},
            "constraints":{
                "candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "exact_model_count":null,"maximum_distance_in":null,"maximum_selections":null,
                "minimum_enemy_distance_in":null,"minimum_selections":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":true,"placement_kinds":["$kind"],
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/generic_placement",
                "submission_schema_ref":"parameterized-submission.schema.json"
            },
            "submission_variants":[{"display_label":"Submit Placement","interaction_kind":"multi_model_placement",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/generic_placement",
                "required_inputs":["model_poses"],"variant_id":"$kind_placement"}]
        },
        "payload":{"proposal_request":$proposal}
    },"pending_proposal":$proposal}})");
    Body.ReplaceInline(TEXT("$proposal"), TEXT(R"({
        "request_id":"arrival-1","decision_type":"submit_placement_proposal","actor_id":"player-a","game_id":"game-1",
        "battle_round":$round,"phase":"movement","unit_instance_id":"unit-1","proposal_kind":"$kind_placement",
        "source_decision_request_id":"source-1","source_decision_result_id":"result-1",
        "spatial_context_hash":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "movement_phase_action":null,"placement_kinds":["$kind"],
        "context":$context
    })"));
    Body.ReplaceInline(TEXT("$round"), *FString::FromInt(Round));
    Body.ReplaceInline(TEXT("$context"), Context);
    Body.ReplaceInline(TEXT("$ids"), *ProposalModelIds(Count));
    Body.ReplaceInline(TEXT("$kind"), Kind);
    return Body;
}

FString ReserveProjection(int32 Count, const TCHAR* Kind)
{
    return MovementPlacementProjection(Count, Kind, 2, TEXT(R"("state":"reserves",
        "state_context":{"reserve_kind":"$kind","transport_unit_instance_id":null})"),
        TEXT(R"({"step":"move_units","component_unit_instance_ids":["unit-1"],"model_instance_ids":[$ids],
            "reserve_state":{
                "player_id":"player-a","unit_instance_id":"unit-1","reserve_origin":"declare_battle_formations",
                "reserve_kind":"$kind","source_rule_ids":["$kind"],"points_contribution":0,
                "declared_during_step":"declare_battle_formations","entered_reserves_battle_round":null,
                "entered_reserves_phase":null,"required_arrival_battle_round":null,"required_arrival_phase":null,
                "required_arrival_source_rule_id":null,"required_arrival_placement_kind":null,
                "destruction_deadline_policy":{"timing_kind":"end_of_battle_round_n","battle_round":3,
                    "exclude_during_battle_strategic_reserves":true,"only_declare_battle_formations":true,
                    "source_id":"mission:reserve-destruction"},
                "status":"in_reserves","embarked_unit_instance_ids":[],"arrived_battle_round":null,
                "arrived_phase":null,"destroyed_battle_round":null,"destroyed_at_end_of_battle":false,
                "large_model_exception_used":false,"post_arrival_restrictions":[],"restriction_battle_round":null
            }
        })"));
}

FString DisembarkProjection(int32 Count, ELiveCoreGroundAction Action)
{
    const bool bRapid = Action == ELiveCoreGroundAction::RapidDisembark;
    FString Body = MovementPlacementProjection(Count, TEXT("disembark"), 1, TEXT(R"("state":"embarked",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":"carrier"})"),
        TEXT(R"({"component_unit_instance_ids":["unit-1"],"model_instance_ids":[$ids],
            "transport_unit_instance_id":"carrier","disembark_mode":"$mode",
            "allowed_disembark_modes":[$allowed],
            "transport_movement_status":"$status","restriction_overrides":[]})"));
    Body.ReplaceInline(TEXT("$mode"), bRapid ? TEXT("rapid_disembark") : TEXT("tactical_disembark"));
    Body.ReplaceInline(TEXT("$allowed"), bRapid ? TEXT(R"("rapid_disembark")") : TEXT(R"("tactical_disembark","combat_disembark")"));
    Body.ReplaceInline(TEXT("$status"), bRapid ? TEXT("normal_move") : TEXT("not_moved"));
    Body.ReplaceInline(TEXT(R"("models_by_id":{)"), TEXT(R"("models_by_id":{
        "vehicle":{"entity_kind":"model","model_instance_id":"vehicle","owner_player_id":"player-a",
            "unit_instance_id":"carrier","rules_unit_instance_id":"carrier","state":"placed",
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "pose":{"position":{"x_inches":7,"y_inches":57,"z_inches":0},"facing_degrees":0},
            "geometry":{"support_shape":{"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.75}}},
        )"));
    return Body;
}

FString DeepStrikeProjection(int32 Count)
{
    return ReserveProjection(Count, TEXT("deep_strike"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalOfferTest, "Warhammer.LiveCore.Unit.NormalMove.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreNormalOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    const FString Original = LiveCoreDeploymentTest::NormalProjection(5);
    if (!TestTrue(TEXT("Standard Normal Move"), Read(Original) && State.Deployment.IsSet())) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("Ground members use model map order and original poses"), State.Options.IsEmpty() &&
        Offer.IsNormalMove() && Offer.IsPathMove() && !Offer.IsPrebattle() && Offer.HasPlacementContext() &&
        Offer.ScoutDistanceInches == 0 && Offer.Members.Num() == 5 && Offer.Members[0].ModelId == TEXT("model-1") &&
        Offer.Members[0].StartInches == FVector2D(9.123456789012345, 7.25) && Offer.Members[0].StartFacingDegrees == 21.5 &&
        Offer.Members.Last().ModelId == TEXT("model-5") && Offer.Members.Last().RadiusInches == 5.125);

    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Read(Changed) && !State.Deployment.IsSet() &&
            State.Options.IsEmpty() && State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
    };
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("stage":"battle")"), TEXT(R"("stage":"setup")"));
    Block(TEXT(R"("current_setup_step":null)"), TEXT(R"("current_setup_step":"deploy_armies")"));
    Block(TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"charge")"));
    Block(TEXT(R"("battle_round":1,"phase")"), TEXT(R"("battle_round":2,"phase")"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":0)"));
    Block(TEXT(R"("phase":"movement")"), TEXT(R"("phase":"fight")"));
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT(R"("option_id":"submit_parameterized_payload")"), TEXT(R"("option_id":"other")"));
    Block(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["unit-2"])"));
    Block(TEXT(R"("variant_id":"normal_move")"), TEXT(R"("variant_id":"advance")"));
    Block(TEXT(R"("maximum_distance_in":null)"), TEXT(R"("maximum_distance_in":6)"));
    Block(TEXT(R"("movement_phase_action":"normal_move")"), TEXT(R"("movement_phase_action":"advance")"));
    Block(TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"fly")"));
    Block(TEXT(R"("source_selected_option_id":"normal_move")"), TEXT(R"("source_selected_option_id":"fall_back")"));
    Block(TEXT(R"("source-1")"), TEXT(R"("move-1")"));
    Block(TEXT(R"("result-1")"), TEXT("null"));
    Block(TEXT(R"("spatial_context_hash":"0)"), TEXT(R"("spatial_context_hash":"A)"));
    Block(TEXT(R"("selected_movement_action_grants":[])"), TEXT(R"("selected_movement_action_grants":[{}])"));
    Block(TEXT(R"("selected_movement_action_grant_hook_ids":[])"), TEXT(R"("selected_movement_action_grant_hook_ids":["grant"])"));
    Block(TEXT("normal_move"), TEXT("advance"));
    Block(TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.125})"),
        LiveCoreDeploymentTest::RectangleSupport);
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"placed","split_origin":{})"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"reserves")"));
    Block(TEXT(R"("unit_instance_id":"unit-1","rules_unit_instance_id")"), TEXT(R"("unit_instance_id":"attached","rules_unit_instance_id")"));
    Block(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":null)"));
    TestTrue(TEXT("No empty inventory"), Read(LiveCoreDeploymentTest::NormalProjection(0)) && !State.Deployment.IsSet());
    for (int32 Count : {1, 6, 12})
    {
        if (!TestTrue(FString::Printf(TEXT("Normal Move retains all %d models"), Count),
            Read(LiveCoreDeploymentTest::NormalProjection(Count)) && State.Deployment &&
            State.Deployment->Members.Num() == Count &&
            State.Deployment->Members.Last().ModelId == FString::Printf(TEXT("model-%d"), Count)))
        { return false; }
    }

    const FString Row = TEXT(R"("state":"placed")");
    const int32 At = Original.Find(Row, ESearchCase::CaseSensitive);
    if (At == INDEX_NONE) { return false; }
    TestTrue(TEXT("A retained casualty pose is not an active member"), Read(Original.Left(At) +
        TEXT(R"("state":"destroyed")") + Original.Mid(At + Row.Len())) && State.Deployment.IsSet() &&
        State.Deployment->Members.Num() == 4 && State.Deployment->Members[0].ModelId == TEXT("model-2"));
    TestTrue(TEXT("A changed source invalidates the old draft"), Read(Original.Replace(TEXT("result-1"), TEXT("result-2"))) &&
        State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("A changed spatial token invalidates the old draft"), Read(Original.Replace(TEXT("01234567"), TEXT("11234567"))) &&
        State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    const int32 Mismatch = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive);
    if (Mismatch == INDEX_NONE) { return false; }
    TestTrue(TEXT("Duplicate proposal mismatch"), Read(Original.Left(Mismatch) + TEXT("result-2") + Original.Mid(Mismatch + 8)) &&
        !State.Deployment.IsSet());
    return true;
}

namespace LiveCoreDeploymentTest
{
FString RectangleNormalProjection(int32 Count = 1)
{
    return NormalProjection(Count)
        .Replace(TEXT(R"("session_id":"session-test")"), TEXT(R"("session_id":"session-test","game_id":"game-1")"))
        .Replace(TEXT(R"("battlefield_view":{)"), TEXT(R"("battlefield_view":{
            "interaction":{"request_id":"move-1","selected_or_acting_entity_ids":["unit-1"],"legal_candidate_refs":[]},)"))
        .Replace(TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.125})"),
            RectangleSupport, ESearchCase::CaseSensitive)
        .Replace(TEXT(R"("state":"placed")"), TEXT(R"("state":"placed","state_context":{"reserve_kind":null,"transport_unit_instance_id":null})"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectangularNormalTest, "Warhammer.LiveCore.Unit.NormalMove.RectangularOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRectangularNormalTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    const auto Original = LiveCoreDeploymentTest::RectangleNormalProjection();
    auto Read = [&](const FString& Wire)
    { return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    TestTrue(TEXT("Own game metadata is required"), LiveCoreProtocol::ReadProjection(Original, TEXT("session-test"), State, Error)
        && !State.Deployment.IsSet() && State.Options.IsEmpty());
    if (!TestTrue(TEXT("Single centered rectangle"), Read(Original) && State.Deployment.IsSet() &&
        State.Deployment->IsRectangularNormalMove() && State.Deployment->HasPlacementContext())) { return false; }
    const auto Offer = *State.Deployment;
    const FString Mixed = LiveCoreDeploymentTest::RectangleNormalProjection(2);
    const FString Both = Mixed.Replace(
        TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":2.125})"),
        LiveCoreDeploymentTest::RectangleSupport, ESearchCase::CaseSensitive);
    TestTrue(TEXT("A mixed group stays read-only with valid board and game"),
        Read(Mixed) && !State.Deployment && State.Options.IsEmpty() && State.Models.Num() == 2 &&
        State.Models[0].Rectangle.IsSet() != State.Models[1].Rectangle.IsSet());
    TestTrue(TEXT("No group of rectangular movers"),
        Read(Both) && !State.Deployment && State.Options.IsEmpty() && State.Models.Num() == 2 &&
        State.Models[0].Rectangle.IsSet() && State.Models[1].Rectangle.IsSet());
    const auto& Member = Offer.Members[0];
    TestTrue(TEXT("Ordinary direct ground movement with an issued start and support"),
        Offer.IsPathMove() && !Offer.SupportsWaypoints() && !Offer.AllowsStay() && !Offer.OrdinaryBoardDigest.IsEmpty() &&
        Member.HasSupport() && Member.Rectangle->LengthInches == 7.5 && Member.Rectangle->WidthInches == 5 &&
        Member.StartInches == FVector2D(9.123456789012345, 7.25) && Member.StartFacingDegrees == 21.5);
    auto Reject = [&](const TCHAR* Before, const TCHAR* After)
    {
        const auto Wire = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Wire.Equals(Original, ESearchCase::CaseSensitive) &&
            (!Read(Wire) || (!State.Deployment.IsSet() && State.Options.IsEmpty())));
    };
    Reject(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test")"));
    Reject(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test","game_id":"other")"));
    Reject(TEXT(R"("interaction":{"request_id":"move-1",)"), TEXT(R"("interaction":{)"));
    Reject(TEXT(R"("interaction":{"request_id":"move-1")"), TEXT(R"("interaction":{"request_id":"other")"));
    Reject(TEXT(R"("selected_or_acting_entity_ids":["unit-1"],)"), TEXT(""));
    Reject(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":["other"])"));
    Reject(TEXT(R"("legal_candidate_refs":[])"), TEXT(R"("legal_candidate_refs":["other"])"));
    Reject(TEXT(R"("selected_movement_action_grant_hook_ids":[],)"), TEXT(""));
    Reject(TEXT(R"(,"selected_movement_action_grants":[])"), TEXT(""));
    Reject(TEXT("result-1"), TEXT("source-1"));
    Reject(TEXT("result-1"), TEXT("move-1"));
    Reject(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"other")"));
    Reject(TEXT(R"("reserve_kind":null)"), TEXT(R"("reserve_kind":"reserves")"));
    Reject(TEXT(R"("center":{"x_inches":0)"), TEXT(R"("center":{"x_inches":1)"));
    Reject(TEXT(R"("width_inches":5)"), TEXT(R"("width_inches":0)"));
    Reject(TEXT(R"("selected_movement_action_grants":[])"), TEXT(R"("selected_movement_action_grants":[{}])"));
    Reject(TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"fly")"));
    Reject(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":"other")"));
    for (const FString& Next : {
        Original.Replace(TEXT(R"("max_x_inches":44)"), TEXT(R"("max_x_inches":45)")),
        Original.Replace(TEXT(R"("rotation_degrees":0)"), TEXT(R"("rotation_degrees":90)")),
        Original.Replace(TEXT("21.5"), TEXT("21.75")), Original.Replace(TEXT("result-1"), TEXT("result-2"))})
    {
        TestTrue(TEXT("Board, orientation, pose or origin change invalidates review"),
            Read(Next) && State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectangularWitnessTest, "Warhammer.LiveCore.Unit.NormalMove.RectangularWitness", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRectangularWitnessTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!TestTrue(TEXT("Bound move"), LiveCoreProtocol::ReadProjection(LiveCoreDeploymentTest::RectangleNormalProjection(),
        TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")) && State.Deployment.IsSet())) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Ends = {{TEXT("model-1"), FVector2D(10.5, 8), 123.5}};
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Ends); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Public ground movement envelope"), Boundary::ReadCommandEnvelope(Encode(), Envelope, ReadError,
        Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Witness = Payload->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("Single original path"), Payload->Values.Num() == 6 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == TEXT("move-1") &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("normal_move") &&
        Payload->GetStringField(TEXT("movement_phase_action")) == TEXT("normal_move") &&
        Payload->GetStringField(TEXT("movement_mode")) == TEXT("normal") &&
        Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") && Witness->Values.Num() == 1 &&
        Paths.Num() == 1 && Paths[0]->AsObject()->GetStringField(TEXT("model_id")) == TEXT("model-1"))) { return false; }
    const auto& Poses = Paths[0]->AsObject()->GetArrayField(TEXT("poses"));
    if (!TestEqual(TEXT("Direct path only"), Poses.Num(), 2)) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Pose = Poses[Index]->AsObject();
        const auto Point = Pose->GetObjectField(TEXT("position"));
        TestTrue(TEXT("Exact ground poses"), Point->GetNumberField(TEXT("x")) == (Index == 0 ? 9.123456789012345 : 10.5) &&
            Point->GetNumberField(TEXT("y")) == (Index == 0 ? 7.25 : 8.0) && Point->GetNumberField(TEXT("z")) == 0 &&
            Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == (Index == 0 ? 21.5 : 123.5));
    }
    Ends[0].Waypoints.AddDefaulted();
    TestTrue(TEXT("No intermediate pose"), Encode().IsEmpty());
    Ends[0].Waypoints.Reset();
    Offer.OrdinaryBoardDigest.Reset();
    TestTrue(TEXT("No missing board"), Encode().IsEmpty() && !Offer.Matches(*State.Deployment));
    Offer = *State.Deployment;
    Offer.Action = ELiveCoreGroundAction::Advance;
    TestTrue(TEXT("No Advance substitution"), !Offer.HasPlacementContext() && Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.Members[0].RadiusInches = 1;
    TestTrue(TEXT("No mixed support"), Encode().IsEmpty());
    return true;
}

namespace LiveCoreDeploymentTest
{
// Retain a precise start, a nonzero local rotation and an independent model facing.
constexpr const TCHAR* OvalMoverSupport = TEXT(R"({"kind":"ellipse","center":{"x_inches":0,"y_inches":0},
    "length_inches":4.75,"width_inches":3.625,"rotation_degrees":17.5,"radius_inches":null,"vertices":[]})");

FString EllipticalNormalProjection(int32 Count = 1)
{
    return RectangleNormalProjection(Count).Replace(RectangleSupport, OvalMoverSupport, ESearchCase::CaseSensitive);
}

// Keep the authenticated vehicle board and both copies of the issued Advance.
FString VehicleAdvanceProjection(bool bOval, int32 Count, int32 Bonus = 4)
{
    const auto Board = bOval ? EllipticalNormalProjection(Count) : RectangleNormalProjection(Count);
    const auto Advance = AdvanceProjection(Count, Bonus);
    constexpr const TCHAR* Pending = TEXT(R"("pending_decision":)");
    const int32 BoardAt = Board.Find(Pending, ESearchCase::CaseSensitive);
    const int32 AdvanceAt = Advance.Find(Pending, ESearchCase::CaseSensitive);
    if (BoardAt == INDEX_NONE || AdvanceAt == INDEX_NONE) { return {}; }
    return Board.Left(BoardAt) + Advance.Mid(AdvanceAt);
}

bool ReadOvalMove(const FString& Wire, FLiveCoreState& State)
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalMoveOfferTest,
    "Warhammer.LiveCore.Unit.NormalMove.EllipticalOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreOvalMoveOfferTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    const auto Original = EllipticalNormalProjection();
    FLiveCoreState State;
    FString Error;
    TestFalse(TEXT("Wrong viewer"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-b"), TEXT("game-1")));
    TestFalse(TEXT("Wrong game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-2")));
    TestTrue(TEXT("Missing authenticated game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error) && !State.Deployment && State.Options.IsEmpty());
    if (!TestTrue(TEXT("Direct Normal Move for one placed ellipse"), ReadOvalMove(Original, State) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        State.Models.Num() == 1 && State.Deployment && State.Deployment->IsEllipticalNormalMove() &&
        State.Deployment->HasPlacementContext())) { return false; }
    const auto& Offer = *State.Deployment;
    const auto& Member = Offer.Members[0];
    TestTrue(TEXT("Board, pose and centered support are bound without a radius or rectangle"),
        Offer.IsPathMove() && !Offer.SupportsWaypoints() && !Offer.AllowsStay() && !Offer.IsEllipticalDeployment() &&
        !Offer.OrdinaryBoardDigest.IsEmpty() && !Offer.ProposalDigest.IsEmpty() && !Member.PlacedPoseDigest.IsEmpty() &&
        Member.ModelId.Equals(State.Models[0].Id, ESearchCase::CaseSensitive) && Member.HasSupport() &&
        Member.Ellipse == State.Models[0].Ellipse && !Member.Rectangle && Member.RadiusInches == 0.0 &&
        *Member.Ellipse == FLiveCoreEllipse{4.75, 3.625, 17.5} &&
        Member.StartInches == FVector2D(9.123456789012345, 7.25) && Member.StartFacingDegrees == 21.5);

    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const auto Wire = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        FLiveCoreState Trial;
        TestTrue(Before, !Wire.Equals(Original, ESearchCase::CaseSensitive) && ReadOvalMove(Wire, Trial) &&
            !Trial.Deployment && Trial.Options.IsEmpty() && Trial.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
    };
    Block(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test")"));
    Block(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test","game_id":"other")"));
    Block(TEXT(R"("interaction":{"request_id":"move-1")"), TEXT(R"("interaction":{"request_id":"other")"));
    Block(TEXT(R"("selected_or_acting_entity_ids":["unit-1"],)"), TEXT(""));
    Block(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":["other"])"));
    Block(TEXT(R"("legal_candidate_refs":[])"), TEXT(R"("legal_candidate_refs":["other"])"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["other"])"));
    Block(TEXT(R"("variant_id":"normal_move")"), TEXT(R"("variant_id":"advance")"));
    Block(TEXT(R"("selected_movement_action_grant_hook_ids":[],)"), TEXT(""));
    Block(TEXT(R"(,"selected_movement_action_grants":[])"), TEXT(""));
    Block(TEXT(R"("selected_movement_action_grant_hook_ids":[])"), TEXT(R"("selected_movement_action_grant_hook_ids":["extra"])"));
    Block(TEXT(R"("selected_movement_action_grants":[])"), TEXT(R"("selected_movement_action_grants":[{}])"));
    Block(TEXT(R"("movement_mode":"normal")"), TEXT(R"("movement_mode":"fly_take_to_skies")"));
    Block(TEXT("result-1"), TEXT("source-1"));
    Block(TEXT("result-1"), TEXT("move-1"));
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":"UNIT-1")"));
    Block(TEXT(R"("unit_instance_id":"unit-1","rules_unit_instance_id")"), TEXT(R"("unit_instance_id":"other","rules_unit_instance_id")"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"placed","split_origin":{})"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"destroyed")"));
    Block(TEXT(R"("reserve_kind":null)"), TEXT(R"("reserve_kind":"reserves")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));
    Block(TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    const int32 At = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive);
    FLiveCoreState Drift;
    TestTrue(TEXT("Both proposal copies must agree"), At != INDEX_NONE &&
        ReadOvalMove(Original.Left(At) + TEXT("result-2") + Original.Mid(At + 8), Drift) && !Drift.Deployment);

    auto InvalidSupport = [&](const TCHAR* Before, const TCHAR* After)
    {
        FLiveCoreState Trial;
        TestFalse(Before, ReadOvalMove(Original.Replace(Before, After, ESearchCase::CaseSensitive), Trial));
        TestTrue(TEXT("No invented geometry or controls"), Trial.Models.IsEmpty() && !Trial.Deployment && Trial.Options.IsEmpty());
    };
    InvalidSupport(TEXT(R"("center":{"x_inches":0)"), TEXT(R"("center":{"x_inches":1)"));
    InvalidSupport(TEXT(R"("length_inches":4.75)"), TEXT(R"("length_inches":3)"));
    InvalidSupport(TEXT(R"("width_inches":3.625)"), TEXT(R"("width_inches":0)"));
    InvalidSupport(TEXT(R"("rotation_degrees":17.5)"), TEXT(R"("rotation_degrees":360)"));
    InvalidSupport(TEXT(R"("radius_inches":null)"), TEXT(R"("radius_inches":1)"));
    InvalidSupport(TEXT(R"("vertices":[])"), TEXT(R"("vertices":[{}])"));
    const auto Mixed = EllipticalNormalProjection(2);
    constexpr const TCHAR* Second = TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":2.125})");
    for (const TCHAR* Other : {Second, RectangleSupport, OvalMoverSupport})
    {
        FLiveCoreState Pair;
        TestTrue(TEXT("No partial editor with a circle, rectangle or second ellipse"), Mixed.Contains(Second) &&
            ReadOvalMove(Mixed.Replace(Second, Other, ESearchCase::CaseSensitive), Pair) && Pair.Models.Num() == 2 &&
            !Pair.Deployment && Pair.Options.IsEmpty() && Pair.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalMoveWitnessTest,
    "Warhammer.LiveCore.Unit.NormalMove.EllipticalWitness", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreOvalMoveWitnessTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    using namespace Warhammer::LiveCore;
    using namespace LiveCoreDeploymentTest;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-test");
    if (!TestTrue(TEXT("Current ellipse"), ReadOvalMove(EllipticalNormalProjection(), State) &&
        State.Deployment && State.Deployment->IsEllipticalNormalMove())) { return false; }
    auto Offer = *State.Deployment;
    FDeploymentAim Aim;
    FDeploymentDraft Draft;
    TArray<FDeploymentRow> Rows = {{TEXT("model-1"), TEXT(""), TEXT(""), TEXT("123.5")}};
    if (!TestTrue(TEXT("Single destination only, with an independently chosen facing"),
        !Aim.Arm(State, 0, 0) && Aim.Arm(State, 0) && Aim.Apply(State, FVector2D(10.5, 8), Rows) &&
        !Draft.ReviewStay(Offer, Rows) && Draft.Review(Offer, Rows) && Draft.Offer && Draft.Offer->Matches(Offer) &&
        Draft.Poses.Num() == 1 && Draft.Poses[0].Waypoints.IsEmpty() && State.AcceptedActionCount == 0))
    { return false; }
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Public command"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Witness = Payload->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("One physical model, no setup or shape fields"),
        Envelope.CommandId == TEXT("cmd") && Envelope.SessionId == State.SessionId &&
        Envelope.ExpectedSessionRevision == Offer.Revision && Envelope.RequestId && *Envelope.RequestId == Offer.RequestId &&
        Payload->Values.Num() == 6 && Payload->GetStringField(TEXT("proposal_request_id")) == TEXT("move-1") &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("normal_move") &&
        Payload->GetStringField(TEXT("movement_phase_action")) == TEXT("normal_move") &&
        Payload->GetStringField(TEXT("movement_mode")) == TEXT("normal") &&
        Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") &&
        Witness->Values.Num() == 1 && Paths.Num() == 1 && Paths[0]->AsObject()->Values.Num() == 2 &&
        Paths[0]->AsObject()->GetStringField(TEXT("model_id")).Equals(TEXT("model-1"), ESearchCase::CaseSensitive)))
    { return false; }
    const auto& Poses = Paths[0]->AsObject()->GetArrayField(TEXT("poses"));
    if (!TestEqual(TEXT("One direct segment"), Poses.Num(), 2)) { return false; }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto Pose = Poses[Index]->AsObject();
        const auto Point = Pose->GetObjectField(TEXT("position"));
        TestTrue(TEXT("Preserve start and endpoint, without applying local support rotation to model facing"),
            Pose->Values.Num() == 2 && Point->Values.Num() == 3 && Pose->GetObjectField(TEXT("facing"))->Values.Num() == 1 &&
            Point->GetNumberField(TEXT("x")) == (Index == 0 ? 9.123456789012345 : 10.5) &&
            Point->GetNumberField(TEXT("y")) == (Index == 0 ? 7.25 : 8.0) && Point->GetNumberField(TEXT("z")) == 0 &&
            Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == (Index == 0 ? 21.5 : 123.5));
    }
    auto Block = [&](const TCHAR* Label)
    {
        FDeploymentDraft Invalid;
        TestTrue(Label, !Offer.HasPlacementContext() && !Offer.Matches(*Draft.Offer) && Encode().IsEmpty() &&
            !Invalid.Review(Offer, Rows) && !Invalid.Offer && Invalid.Poses.IsEmpty());
        Offer = *State.Deployment;
    };
    Offer.OrdinaryBoardDigest.Reset(); Block(TEXT("Missing board"));
    Offer.Members[0].PlacedPoseDigest.Reset(); Block(TEXT("Missing placed start"));
    Offer.Members[0].StartFacingDegrees = 360; Block(TEXT("Invalid original facing"));
    Offer.Members[0].RadiusInches = 1; Block(TEXT("Contradictory radius"));
    Offer.Members[0].Rectangle = FLiveCoreRectangle{4.75, 3.625, 17.5}; Block(TEXT("Contradictory rectangle"));
    Offer.Members[0].Ellipse->LengthInches = 3; Block(TEXT("Length smaller than width"));
    Offer.Members[0].Ellipse->WidthInches = std::numeric_limits<double>::infinity(); Block(TEXT("Nonfinite axis"));
    Offer.Members[0].Ellipse->RotationDegrees = -1; Block(TEXT("Invalid local rotation"));
    Offer.Action = ELiveCoreGroundAction::Advance;
    Offer.OrdinaryBoardDigest.Reset();
    Offer.AdvanceBonusInches = 4;
    Offer.AdvanceRollDigest = TEXT("roll");
    Block(TEXT("Advancing on an ellipse requires a bound board"));
    Offer.Action = ELiveCoreGroundAction::ChargeMove;
    Offer.OrdinaryBoardDigest.Reset();
    Offer.ChargeTargetId = TEXT("other");
    Offer.ChargeBoardDigest = TEXT("board");
    Offer.ChargeLimitInches = 6;
    Block(TEXT("No ellipse through a single-model Charge"));
    FDeploymentDraft Invalid;
    Rows[0].Waypoints.Add({TEXT("10"), TEXT("7"), TEXT("90")});
    Draft.Poses[0].Waypoints.Add({FVector2D(10, 7), 90});
    TestTrue(TEXT("No intermediate pose in review or submission"), !Invalid.Review(Offer, Rows) &&
        Invalid.Poses.IsEmpty() && Encode().IsEmpty());
    Draft.Poses[0].Waypoints.Reset();
    Draft.Poses[0].ModelId = TEXT("MODEL-1");
    TestTrue(TEXT("Exact model identity"), Encode().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalMoveRecoveryTest,
    "Warhammer.LiveCore.Unit.NormalMove.EllipticalRecovery", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreOvalMoveRecoveryTest::RunTest(const FString& Parameters)
{
    using namespace Warhammer::LiveCore;
    using namespace LiveCoreDeploymentTest;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-test");
    const auto Original = EllipticalNormalProjection();
    if (!TestTrue(TEXT("Initial projection"), ReadOvalMove(Original, State) &&
        State.Deployment && State.Deployment->IsEllipticalNormalMove())) { return false; }
    const auto& Offer = *State.Deployment;
    TArray<FDeploymentRow> Rows = {{TEXT("model-1"), TEXT("10.5"), TEXT("8"), TEXT("123.5")}};
    FDeploymentDraft Reviewed;
    FDeploymentAim Aim;
    if (!TestTrue(TEXT("Local input"), Reviewed.Review(Offer, Rows) && Aim.Arm(State, 0))) { return false; }
    FLiveCoreState Fresh = State;
    if (!TestTrue(TEXT("Identical delivery invalidates old pick"), ReadOvalMove(Original, Fresh) &&
        Fresh.Deployment && Offer.Matches(*Fresh.Deployment) && !Aim.Apply(Fresh, FVector2D(20, 30), Rows) &&
        Rows[0].X == TEXT("10.5") && Rows[0].Y == TEXT("8"))) { return false; }
    auto Cancelled = Reviewed;
    Cancelled.OnSessionChanged(Fresh);
    TestTrue(TEXT("Refresh clears a local review"), !Cancelled.Offer && Cancelled.Rows.IsEmpty() && Cancelled.Poses.IsEmpty());

    // Distinguish a returned rejection in the original context from a replacement offer.
    auto Submitted = Reviewed;
    Submitted.Stage = FDeploymentDraft::EStage::Submitted;
    Fresh.bLastCommandHasOutcome = true;
    auto Retry = Submitted;
    Retry.OnSessionChanged(Fresh);
    TestTrue(TEXT("Same offer restores inputs only"), Retry.Stage == FDeploymentDraft::EStage::Editing &&
        !Retry.Offer && Retry.Poses.IsEmpty() && Retry.Rows.Num() == 1 && Retry.Rows[0].X == TEXT("10.5") &&
        Retry.Rows[0].Y == TEXT("8") && Retry.Rows[0].Facing == TEXT("123.5"));
    auto Stale = [&](const TCHAR* Label, const FLiveCoreState& Changed)
    {
        auto Rejected = Submitted;
        Rejected.OnSessionChanged(Changed);
        TestTrue(Label, Changed.Deployment && !Offer.Matches(*Changed.Deployment) &&
            Aim.Arm(State, 0) && Aim.ActiveRow(Changed) == INDEX_NONE &&
            !Rejected.Offer && Rejected.Rows.IsEmpty() && Rejected.Poses.IsEmpty());
    };
    auto Change = [&](const TCHAR* Before, const TCHAR* After)
    {
        FLiveCoreState Changed = State;
        const auto Wire = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        if (!TestTrue(Before, ReadOvalMove(Wire, Changed) && Changed.Deployment &&
            Changed.Deployment->IsEllipticalNormalMove())) { return; }
        Stale(Before, Changed);
    };
    Change(TEXT(R"("max_x_inches":44)"), TEXT(R"("max_x_inches":45)"));
    Change(TEXT("9.123456789012345"), TEXT("9.125"));
    Change(TEXT("21.5"), TEXT("21.75"));
    Change(TEXT("17.5"), TEXT("19.5"));
    Change(TEXT("4.75"), TEXT("4.5"));
    Change(TEXT("3.625"), TEXT("3.5"));
    Change(TEXT("result-1"), TEXT("result-2"));
    Change(TEXT("01234567"), TEXT("11234567"));
    Change(TEXT("move-1"), TEXT("move-2"));
    Change(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":30)"));

    // Isolate typed bindings from the digest and delivery count.
    auto Changed = State;
    Changed.Deployment->Members[0].Ellipse->RotationDegrees += 1;
    Stale(TEXT("Typed orientation drift"), Changed);
    Changed = State;
    Changed.Deployment->Members[0].Ellipse->WidthInches += 0.125;
    Stale(TEXT("Typed dimension drift"), Changed);
    Changed = State;
    Changed.Deployment->Members[0].StartInches.X += 0.25;
    Stale(TEXT("Typed start drift"), Changed);
    Changed = State;
    Changed.Deployment->GameId = TEXT("game-2");
    Stale(TEXT("Changed game"), Changed);
    Changed = State;
    Changed.ViewerPlayerId = TEXT("player-b");
    Changed.Deployment->PlayerId = Changed.ViewerPlayerId;
    Stale(TEXT("Another viewer"), Changed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreVehicleAdvanceTest,
    "Warhammer.LiveCore.Unit.Advance.Vehicle", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreVehicleAdvanceTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    using namespace Warhammer::LiveCore;
    using namespace LiveCoreDeploymentTest;
    for (const bool bOval : {false, true})
    {
        const FString Shape = bOval ? TEXT("Ellipse ") : TEXT("Rectangle ");
        const FString Original = VehicleAdvanceProjection(bOval, 1);
        FLiveCoreState State;
        State.bHasSession = true;
        State.SessionId = TEXT("session-test");
        if (!TestTrue(Shape + TEXT("offers one settled Advance"), ReadOvalMove(Original, State) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
            State.Models.Num() == 1 && State.Deployment && State.Deployment->Members.Num() == 1 &&
            State.Deployment->IsEllipticalAdvance() == bOval && State.Deployment->IsRectangularAdvance() == !bOval &&
            State.Deployment->HasPlacementContext())) { return false; }
        const auto& Offer = *State.Deployment;
        const auto& Member = Offer.Members[0];
        LiveCoreProtocol::FOutcome Receipt;
        Receipt.GameId = Offer.GameId;
        Receipt.bAccepted = Receipt.bCommitted = true;
        Receipt.Revision = Offer.Revision + 3;
        auto MatchesReceipt = [&](int32 Status)
        {
            return LiveCoreProtocol::MatchesMovementReceipt(Receipt, Status, Offer.GameId, Offer.Revision);
        };
        TestTrue(Shape + TEXT("requires HTTP 200 and allows a multi-event advance"),
            MatchesReceipt(200) && !MatchesReceipt(201));
        Receipt.GameId = Offer.GameId.ToUpper();
        TestFalse(Shape + TEXT("rejects game identity drift"), MatchesReceipt(200));
        Receipt.GameId = Offer.GameId;
        Receipt.bCommitted = false;
        TestFalse(Shape + TEXT("rejects uncommitted acceptance"), MatchesReceipt(200));
        Receipt.bCommitted = true;
        Receipt.Revision = Offer.Revision;
        TestFalse(Shape + TEXT("rejects a stale acceptance"), MatchesReceipt(200));
        Receipt.bCommitted = Receipt.bAccepted = false;
        TestTrue(Shape + TEXT("same-game rejection needs no advance"), MatchesReceipt(422));

        TestTrue(Shape + TEXT("binds board, support, start and die"),
            Offer.IsAdvance() && !Offer.IsNormalMove() && Offer.IsBattleMove() && Offer.IsPathMove() &&
            !Offer.SupportsWaypoints() && !Offer.AllowsStay() && Offer.RequiresOrdinaryBoard() &&
            !Offer.OrdinaryBoardDigest.IsEmpty() && !Offer.ProposalDigest.IsEmpty() &&
            Offer.AdvanceBonusInches == 4 && !Offer.AdvanceRollDigest.IsEmpty() &&
            Member.HasSupport() && Member.RadiusInches == 0.0 && !Member.PlacedPoseDigest.IsEmpty() &&
            Member.Rectangle == State.Models[0].Rectangle && Member.Ellipse == State.Models[0].Ellipse &&
            Member.StartInches == FVector2D(9.123456789012345, 7.25) && Member.StartFacingDegrees == 21.5);

        FDeploymentAim Aim;
        FDeploymentDraft Draft;
        TArray<FDeploymentRow> Rows = {{TEXT("model-1"), TEXT(""), TEXT(""), TEXT("123.5")}};
        if (!TestTrue(Shape + TEXT("reviews only a direct destination"),
            !Aim.Arm(State, 0, 0) && Aim.Arm(State, 0) && Aim.Apply(State, FVector2D(10.5, 8), Rows) &&
            !Draft.ReviewStay(Offer, Rows) && Draft.Review(Offer, Rows) && Draft.Offer && Draft.Offer->Matches(Offer) &&
            Draft.Poses.Num() == 1 && Draft.Poses[0].Waypoints.IsEmpty() && State.AcceptedActionCount == 0))
        { return false; }
        auto Encode = [&](const FLiveCoreDeploymentRequest& Request)
        { return LiveCoreProtocol::MakeDeploymentCommand(Request, TEXT("cmd"), Draft.Poses); };
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError ReadError;
        if (!TestTrue(Shape + TEXT("public command"), Boundary::ReadCommandEnvelope(
            Encode(Offer), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
        const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto Witness = Payload->GetObjectField(TEXT("witness"));
        const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
        if (!TestTrue(Shape + TEXT("submits the issued movement fields without geometry or roll data"),
            Envelope.CommandId == TEXT("cmd") && Envelope.SessionId == State.SessionId &&
            Envelope.ExpectedSessionRevision == Offer.Revision && Envelope.RequestId && *Envelope.RequestId == Offer.RequestId &&
            Payload->Values.Num() == 6 &&
            Payload->GetStringField(TEXT("proposal_request_id")).Equals(TEXT("move-1"), ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("unit-1"), ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("proposal_kind")).Equals(TEXT("advance"), ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("movement_phase_action")).Equals(TEXT("advance"), ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("movement_mode")).Equals(TEXT("advance"), ESearchCase::CaseSensitive) &&
            Witness->Values.Num() == 1 && Paths.Num() == 1 && Paths[0]->AsObject()->Values.Num() == 2 &&
            Paths[0]->AsObject()->GetStringField(TEXT("model_id")).Equals(TEXT("model-1"), ESearchCase::CaseSensitive)))
        { return false; }
        const auto& Poses = Paths[0]->AsObject()->GetArrayField(TEXT("poses"));
        if (!TestEqual(Shape + TEXT("has one direct segment"), Poses.Num(), 2)) { return false; }
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const auto Pose = Poses[Index]->AsObject();
            const auto Point = Pose->GetObjectField(TEXT("position"));
            const auto Facing = Pose->GetObjectField(TEXT("facing"));
            TestTrue(Shape + TEXT("preserves both ground poses and independent model facings"),
                Pose->Values.Num() == 2 && Point->Values.Num() == 3 && Facing->Values.Num() == 1 &&
                Point->GetNumberField(TEXT("x")) == (Index == 0 ? 9.123456789012345 : 10.5) &&
                Point->GetNumberField(TEXT("y")) == (Index == 0 ? 7.25 : 8.0) && Point->GetNumberField(TEXT("z")) == 0 &&
                Facing->GetNumberField(TEXT("degrees")) == (Index == 0 ? 21.5 : 123.5));
        }

        auto Invalid = Offer;
        auto Reject = [&](const TCHAR* Label)
        {
            FDeploymentDraft Trial;
            TestTrue(Shape + Label, !Invalid.HasPlacementContext() && !Invalid.Matches(Offer) &&
                !Trial.Review(Invalid, Rows) && !Trial.Offer && Trial.Poses.IsEmpty() && Encode(Invalid).IsEmpty());
            Invalid = Offer;
        };
        Invalid.OrdinaryBoardDigest.Reset(); Reject(TEXT("requires the board"));
        Invalid.AdvanceRollDigest.Reset(); Reject(TEXT("requires a settled roll"));
        Invalid.AdvanceBonusInches = 0; Reject(TEXT("requires a positive bonus"));
        Invalid.Members[0].PlacedPoseDigest.Reset(); Reject(TEXT("requires a placed start"));
        Invalid.Members[0].RadiusInches = 1; Reject(TEXT("rejects mixed support"));
        Invalid.Action = ELiveCoreGroundAction::NormalMove; Reject(TEXT("cannot carry the roll into a Normal Move"));

        auto Stale = [&](const TCHAR* Label, const FString& Wire, int32 Bonus = 4)
        {
            auto Changed = State;
            if (!TestTrue(Shape + Label, ReadOvalMove(Wire, Changed) && Changed.Deployment &&
                Changed.Deployment->AdvanceBonusInches == Bonus && !Offer.Matches(*Changed.Deployment))) { return; }
            auto Submitted = Draft;
            Submitted.Stage = FDeploymentDraft::EStage::Submitted;
            Changed.bLastCommandHasOutcome = true;
            Submitted.OnSessionChanged(Changed);
            TestTrue(Shape + TEXT("discards the old pick and submitted coordinates"),
                Aim.Arm(State, 0) && Aim.ActiveRow(Changed) == INDEX_NONE &&
                !Submitted.Offer && Submitted.Rows.IsEmpty() && Submitted.Poses.IsEmpty());
        };
        Stale(TEXT("changed board"), Original.Replace(TEXT(R"("max_x_inches":44)"), TEXT(R"("max_x_inches":45)")));
        Stale(TEXT("changed start"), Original.Replace(TEXT("21.5"), TEXT("21.75")));
        Stale(TEXT("changed support"), Original.Replace(bOval ? TEXT("3.625") : TEXT(R"("width_inches":5)"),
            bOval ? TEXT("3.5") : TEXT(R"("width_inches":4.5)")));
        Stale(TEXT("new die with the same result"), Original.Replace(TEXT("die-1"), TEXT("die-2")));
        Stale(TEXT("a modified six settles above the raw die"), ModifiedSix(VehicleAdvanceProjection(bOval, 1, 6)), 8);

        FDeploymentDraft Detour;
        Rows[0].Waypoints.Add({TEXT("10"), TEXT("7"), TEXT("90")});
        Draft.Poses[0].Waypoints.Add({FVector2D(10, 7), 90});
        TestTrue(Shape + TEXT("rejects intermediate poses in review and submission"),
            !Detour.Review(Offer, Rows) && Detour.Poses.IsEmpty() && Encode(Offer).IsEmpty());

        FLiveCoreState Unbound;
        FString Error;
        TestTrue(Shape + TEXT("requires authenticated game metadata"),
            LiveCoreProtocol::ReadProjection(Original, TEXT("session-test"), Unbound, Error) &&
            !Unbound.Deployment && Unbound.Options.IsEmpty());
        auto Block = [&](const TCHAR* Before, const TCHAR* After)
        {
            const auto Wire = Original.Replace(Before, After, ESearchCase::CaseSensitive);
            FLiveCoreState Trial;
            TestTrue(Shape + Before, !Wire.Equals(Original, ESearchCase::CaseSensitive) && ReadOvalMove(Wire, Trial) &&
                !Trial.Deployment && Trial.Options.IsEmpty() && Trial.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
        };
        Block(TEXT(R"("interaction":{"request_id":"move-1")"), TEXT(R"("interaction":{"request_id":"other")"));
        Block(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":["other"])"));
        Block(TEXT(R"("legal_candidate_refs":[])"), TEXT(R"("legal_candidate_refs":["other"])"));
        Block(TEXT(R"("reserve_kind":null)"), TEXT(R"("reserve_kind":"reserves")"));
        Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));
        Block(TEXT(R"("selected_movement_action_grant_hook_ids":[],)"), TEXT(""));
        Block(TEXT(R"(,"selected_movement_action_grants":[])"), TEXT(""));
        Block(TEXT(R"("selected_movement_action_grant_hook_ids":[])"), TEXT(R"("selected_movement_action_grant_hook_ids":["grant"])"));
        Block(TEXT(R"("selected_movement_action_grants":[])"), TEXT(R"("selected_movement_action_grants":[{}])"));
        Block(TEXT(R"("advance_roll":)"), TEXT(R"("unknown_roll":)"));
        Block(TEXT(R"("actor_id":"unit-1")"), TEXT(R"("actor_id":"other")"));
        Block(TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
        Block(TEXT(R"("final_value":4)"), TEXT(R"("final_value":3)"));
        for (const auto& Wire : {
            Original.Replace(TEXT(R"("center":{"x_inches":0)"), TEXT(R"("center":{"x_inches":1)")),
            Original.Replace(TEXT(R"("radius_inches":null)"), TEXT(R"("radius_inches":1)"))})
        {
            FLiveCoreState Trial;
            TestTrue(Shape + TEXT("rejects malformed support"), !ReadOvalMove(Wire, Trial) &&
                Trial.Models.IsEmpty() && !Trial.Deployment && Trial.Options.IsEmpty());
        }
        const auto Pair = VehicleAdvanceProjection(bOval, 2);
        constexpr const TCHAR* Circle = TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":2.125})");
        for (const TCHAR* Other : {Circle, RectangleSupport, OvalMoverSupport})
        {
            FLiveCoreState Trial;
            TestTrue(Shape + TEXT("keeps a two-model unit read-only"), Pair.Contains(Circle, ESearchCase::CaseSensitive) &&
                ReadOvalMove(Pair.Replace(Circle, Other, ESearchCase::CaseSensitive), Trial) && Trial.Models.Num() == 2 &&
                !Trial.Deployment && Trial.Options.IsEmpty() &&
                Trial.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAdvanceOfferTest, "Warhammer.LiveCore.Unit.Advance.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreAdvanceOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    const FString Original = LiveCoreDeploymentTest::AdvanceProjection(5);
    if (!TestTrue(TEXT("Ordinary settled Advance"), Read(Original) && State.Deployment.IsSet())) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("The issued bonus belongs to the placed unit"), State.Options.IsEmpty() &&
        Offer.IsAdvance() && Offer.IsBattleMove() && Offer.IsPathMove() && !Offer.IsNormalMove() && !Offer.IsPrebattle() &&
        Offer.HasPlacementContext() && Offer.Members.Num() == 5 && Offer.ScoutDistanceInches == 0 &&
        Offer.AdvanceBonusInches == 4 && !Offer.AdvanceRollDigest.IsEmpty());

    auto Withheld = [&](const FString& Body)
    {
        return Read(Body) && !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment;
    };
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"charge")"));
    Block(TEXT(R"("variant_id":"advance")"), TEXT(R"("variant_id":"normal_move")"));
    Block(TEXT(R"("movement_phase_action":"advance")"), TEXT(R"("movement_phase_action":"normal_move")"));
    Block(TEXT(R"("movement_mode":"advance")"), TEXT(R"("movement_mode":"normal")"));
    Block(TEXT(R"("source_selected_option_id":"advance")"), TEXT(R"("source_selected_option_id":"normal_move")"));
    Block(TEXT(R"("selected_movement_action_grants":[])"), TEXT(R"("selected_movement_action_grants":[{}])"));
    Block(TEXT(R"("selected_movement_action_grant_hook_ids":[])"), TEXT(R"("selected_movement_action_grant_hook_ids":["grant"])"));
    Block(TEXT(R"("advance_roll":)"), TEXT(R"("unknown_roll":)"));
    Block(TEXT(R"("result-1:advance-roll")"), TEXT(R"("")"));
    Block(TEXT(R"("result-1:advance-roll")"), TEXT(R"(" ")"));
    Block(TEXT(R"("die-1")"), TEXT(R"(" ")"));
    Block(TEXT(R"("Advance roll for unit-1")"), TEXT(R"(" ")"));
    Block(TEXT(R"("source-1")"), TEXT(R"(" ")"));
    Block(TEXT(R"("result-1")"), TEXT(R"(" ")"));
    Block(TEXT(R"("game_id":"game-1","battle_round":1)"), TEXT(R"("game_id":"game-2","battle_round":1)"));
    Block(TEXT(R"("game_id":"game-1","battle_round":1)"), TEXT(R"("game_id":"game-1","battle_round":2)"));
    Block(TEXT(R"("player_id":"player-a","unit_instance_id")"), TEXT(R"("player_id":"player-b","unit_instance_id")"));
    Block(TEXT(R"("unit_instance_id":"unit-1","spec")"), TEXT(R"("unit_instance_id":"unit-2","spec")"));
    Block(TEXT(R"("actor_id":"unit-1")"), TEXT(R"("actor_id":"unit-2")"));
    Block(TEXT(R"("roll_type":"advance_roll")"), TEXT(R"("roll_type":"charge_roll")"));
    Block(TEXT(R"("sides":6)"), TEXT(R"("sides":3)"));
    Block(TEXT(R"("roll_modifiers":[])"), TEXT(R"("roll_modifiers":[{}])"));
    Block(TEXT(R"("reroll_permission":null)"), TEXT(R"("reroll_permission":{})"));
    Block(TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Block(TEXT(R"("result_override":null)"), TEXT(R"("result_override":{})"));
    Block(TEXT(R"("source":"rng")"), TEXT(R"("source":"injected")"));
    Block(TEXT(R"("values":[4])"), TEXT(R"("values":[3])"));
    Block(TEXT(R"("current_values":[4])"), TEXT(R"("current_values":[4,4])"));
    Block(TEXT(R"("current_total":4)"), TEXT(R"("current_total":3)"));
    Block(TEXT(R"("value":4,"modified_roll")"), TEXT(R"("value":4.5,"modified_roll")"));
    Block(TEXT(R"("roll_id":"die-1","roll_type")"), TEXT(R"("roll_id":"die-2","roll_type")"));
    Block(TEXT(R"("component_values":[4])"), TEXT(R"("component_values":["4"])"));
    Block(TEXT(R"("modifiers":[])"), TEXT(R"("modifiers":[{}])"));
    Block(TEXT(R"("final_value":4)"), TEXT(R"("final_value":3)"));
    TestTrue(TEXT("Outside the ordinary D6 range"), Withheld(LiveCoreDeploymentTest::AdvanceProjection(5, 0)) &&
        Withheld(LiveCoreDeploymentTest::AdvanceProjection(5, 7)));

    const FString RollRequest = TEXT("result-1:advance-roll");
    const int32 At = Original.Find(RollRequest, ESearchCase::CaseSensitive);
    if (At == INDEX_NONE) { return false; }
    TestTrue(TEXT("The two projected copies must agree on the roll request"),
        Withheld(Original.Left(At) + TEXT("other-1:advance-roll") + Original.Mid(At + RollRequest.Len())));
    TestTrue(TEXT("Same roll and proposal retain the offer"), Read(Original) && State.Deployment.IsSet() &&
        Offer.Matches(*State.Deployment));
    TestTrue(TEXT("New roll identity with the same value invalidates the offer"),
        Read(Original.Replace(TEXT("die-1"), TEXT("die-2"))) && State.Deployment.IsSet() &&
        State.Deployment->AdvanceBonusInches == 4 && Offer.AdvanceRollDigest != State.Deployment->AdvanceRollDigest &&
        !Offer.Matches(*State.Deployment));
    for (int32 Bonus : {1, 6})
    {
        TestTrue(TEXT("Changed settled bonus invalidates the offer"), Read(LiveCoreDeploymentTest::AdvanceProjection(5, Bonus)) &&
            State.Deployment.IsSet() && State.Deployment->AdvanceBonusInches == Bonus && !Offer.Matches(*State.Deployment));
    }

    using namespace LiveCoreDeploymentTest;
    const FString Six = AdvanceProjection(2, 6);
    const FString Modified = ModifiedSix(Six);
    if (!TestTrue(TEXT("A raw six may grant eight inches"), Read(Modified) && State.Deployment &&
        State.Deployment->AdvanceBonusInches == 8 && !State.Deployment->AdvanceRollDigest.IsEmpty())) { return false; }
    const auto Boosted = *State.Deployment;
    TestTrue(TEXT("A new source for the same result invalidates the old review"),
        Read(Modified.Replace(TEXT("rule-boost"), TEXT("other-source"))) && State.Deployment &&
        State.Deployment->AdvanceBonusInches == 8 && !Boosted.Matches(*State.Deployment) &&
        !Boosted.AdvanceRollDigest.Equals(State.Deployment->AdvanceRollDigest, ESearchCase::CaseSensitive));
    const FString Records = FString(TEXT(R"({"modifier_id":"slow","source_id":null,"operation":"add","operand":-9,"priority":-1},)"))
        + AdvanceBoostRecord;
    TestTrue(TEXT("Different applied order and a negative trace ending at one"),
        Read(ModifiedSix(Six, *Records, TEXT(R"("boost","slow")"), -1, 1)) && State.Deployment &&
        State.Deployment->AdvanceBonusInches == 1);
    auto InvalidTrace = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Modified.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Modified, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    InvalidTrace(TEXT(R"("roll_modifiers":[{"modifier_id":"boost")"), TEXT(R"("roll_modifiers":[{"modifier_id":"other")"));
    InvalidTrace(TEXT(R"("source_id":"rule-boost")"), TEXT(R"("source_id":" ")"));
    InvalidTrace(TEXT(R"("priority":0)"), TEXT(R"("priority":0.25)"));
    InvalidTrace(TEXT(R"("operand":2)"), TEXT(R"("operand":"2")"));
    InvalidTrace(TEXT(R"("operation":"add","operand":2)"), TEXT(R"("operation":"divide","operand":0)"));
    InvalidTrace(TEXT(R"("applied_modifier_ids":["boost"])"), TEXT(R"("applied_modifier_ids":["Boost"])"));
    InvalidTrace(TEXT(R"("unbounded_value":8)"), TEXT(R"("unbounded_value":7)"));
    InvalidTrace(TEXT(R"("modified_value":8)"), TEXT(R"("modified_value":7)"));
    InvalidTrace(TEXT(R"("value":8,"modified_roll")"), TEXT(R"("value":6,"modified_roll")"));
    TestTrue(TEXT("Missing or repeated applied records cannot bind an Advance"),
        Withheld(ModifiedSix(Six, AdvanceBoostRecord, TEXT(""))) &&
        Withheld(ModifiedSix(Six, *(FString(AdvanceBoostRecord) + TEXT(",") + AdvanceBoostRecord), TEXT(R"("boost","slow")"))));

    if (!TestTrue(TEXT("An Advance retains every circular model beyond the original fixture"),
        Read(ModifiedSix(AdvanceProjection(12, 6))) && State.Deployment && State.Deployment->Members.Num() == 12 &&
        State.Deployment->Members.Last().ModelId == TEXT("model-12"))) { return false; }
    TArray<FLiveCoreDeploymentPose> Poses;
    for (const auto& Member : State.Deployment->Members)
    { Poses.Add({Member.ModelId, Member.StartInches, Member.StartFacingDegrees}); }
    for (int32 Index = 0; Index < 9; ++Index)
    { Poses.Last().Waypoints.Add({FVector2D(3 + Index, 8), 0}); }
    TestTrue(TEXT("A ninth waypoint on the final Advance row can be sent"),
        !LiveCoreProtocol::MakeDeploymentCommand(*State.Deployment, TEXT("cmd"), Poses).IsEmpty());
    return true;
}

namespace LiveCoreDeploymentTest
{
bool CheckBattleEnvelope(FAutomationTestBase& Test, const FString& Body, const TCHAR* Kind, const TCHAR* Mode)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!Test.TestTrue(TEXT("Two-model battle move"), LiveCoreProtocol::ReadProjection(
        Body, TEXT("session-test"), State, Error) && State.Deployment.IsSet() &&
        State.Deployment->Members.Num() == 2)) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Ends = {
        {TEXT("model-1"), FVector2D(10.5, 8), 123.5, {{FVector2D(9.5, 7.125), 91.5}}},
        {TEXT("model-2"), FVector2D(2, 3), 90}
    };
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Ends); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!Test.TestTrue(TEXT("Public parameterized proposal"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Witness = Payload->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!Test.TestTrue(TEXT("Only the six movement fields, without setup, roll or spatial annotations"), Payload->Values.Num() == 6 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == TEXT("move-1") &&
        Payload->GetStringField(TEXT("proposal_kind")).Equals(Kind, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("movement_phase_action")).Equals(Kind, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("movement_mode")).Equals(Mode, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") &&
        Witness->Values.Num() == 1 && Paths.Num() == 2)) { return false; }
    auto Check = [&](int32 Index, int32 At, FVector2D XY, double Degrees)
    {
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        if (!Test.TestTrue(TEXT("Model and pose count"), Path->Values.Num() == 2 &&
            Path->GetStringField(TEXT("model_id")) == Ends[Index].ModelId && Poses.Num() == Ends[Index].Waypoints.Num() + 2))
        { return; }
        const auto Pose = Poses[At]->AsObject();
        const auto Point = Pose->GetObjectField(TEXT("position"));
        Test.TestTrue(TEXT("Exact ground pose and facing"), Pose->Values.Num() == 2 && Point->Values.Num() == 3 &&
            Pose->GetObjectField(TEXT("facing"))->Values.Num() == 1 && Point->GetNumberField(TEXT("x")) == XY.X &&
            Point->GetNumberField(TEXT("y")) == XY.Y && Point->GetNumberField(TEXT("z")) == 0 &&
            Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Degrees);
    };
    Check(0, 0, FVector2D(9.123456789012345, 7.25), 21.5);
    Check(0, 1, FVector2D(9.5, 7.125), 91.5);
    Check(0, 2, FVector2D(10.5, 8), 123.5);
    Check(1, 0, FVector2D(2, 3), 90);
    Check(1, 1, FVector2D(2, 3), 90);
    if (Offer.IsAdvance())
    {
        Offer.AdvanceBonusInches = 5;
        Test.TestFalse(TEXT("Typed bonus drift"), Offer.Matches(*State.Deployment));
        Offer.AdvanceBonusInches = 0;
        Test.TestTrue(TEXT("Missing bonus rejected"), Encode().IsEmpty());
        Offer = *State.Deployment;
        Offer.AdvanceRollDigest = TEXT("stale");
        Test.TestFalse(TEXT("Typed roll identity drift"), Offer.Matches(*State.Deployment));
        Offer.AdvanceRollDigest.Reset();
        Test.TestTrue(TEXT("Missing roll rejected"), !Offer.Matches(*State.Deployment) && Encode().IsEmpty());
    }
    else
    {
        Offer.AdvanceBonusInches = 4;
        Test.TestTrue(TEXT("Normal Move cannot carry an Advance bonus"), Encode().IsEmpty());
    }
    Offer = *State.Deployment;
    Offer.RulesetHash = TEXT("setup");
    Test.TestTrue(TEXT("Mixed setup context rejected"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Ends.Swap(0, 1);
    Test.TestTrue(TEXT("Row order protected"), Encode().IsEmpty());
    Ends.Pop();
    Test.TestTrue(TEXT("Incomplete inventory rejected"), Encode().IsEmpty());
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalEnvelopeTest, "Warhammer.LiveCore.Unit.NormalMove.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreNormalEnvelopeTest::RunTest(const FString& Parameters)
{
    return LiveCoreDeploymentTest::CheckBattleEnvelope(*this, LiveCoreDeploymentTest::NormalProjection(2),
        TEXT("normal_move"), TEXT("normal"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAdvanceEnvelopeTest, "Warhammer.LiveCore.Unit.Advance.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreAdvanceEnvelopeTest::RunTest(const FString& Parameters)
{
    return LiveCoreDeploymentTest::CheckBattleEnvelope(*this, LiveCoreDeploymentTest::AdvanceProjection(2),
        TEXT("advance"), TEXT("advance"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeOfferTest, "Warhammer.LiveCore.Unit.DeepStrike.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeepStrikeOfferTest::RunTest(const FString& Parameters)
{
    const FString Original = LiveCoreDeploymentTest::DeepStrikeProjection(3);
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-b"), TEXT("game-1")));
    TestFalse(TEXT("Wrong authenticated game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-2")));
    TestTrue(TEXT("The proposal alone cannot establish the game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error) && !State.Deployment.IsSet() && State.Options.IsEmpty());
    if (!TestTrue(TEXT("Ordinary round-two Deep Strike"), Read(Original) && State.Deployment.IsSet() &&
        State.Deployment->Members.Num() == 3)) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("Only a ground placement, with no placed tokens or finite submissions"),
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        State.UnplacedModelCount == 3 && State.Models.IsEmpty() && Offer.IsDeepStrike() && Offer.HasPlacementContext() &&
        Offer.IsReserveArrival() && !Offer.IsStrategicReserves() &&
        FString(Offer.ReserveKind()).Equals(TEXT("deep_strike"), ESearchCase::CaseSensitive) &&
        !Offer.IsPathMove() && !Offer.IsPrebattle() && Offer.GameId == TEXT("game-1"));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const auto& Member = Offer.Members[Index];
        TestTrue(TEXT("Issuing order and per-model radii without fabricated starts"),
            Member.ModelId.Equals(FString::Printf(TEXT("model-%d"), 3 - Index), ESearchCase::CaseSensitive) &&
            Member.RadiusInches == 3.125 - Index && Member.PlacedPoseDigest.IsEmpty());
    }

    auto Withheld = [&](const FString& Body)
    {
        return Read(Body) && !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment;
    };
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"charge")"));
    Block(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":1)"));
    Block(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":3)"));
    Block(TEXT(R"("battle_round":2,"phase")"), TEXT(R"("battle_round":3,"phase")"));
    Block(TEXT(R"("actor_id":"player-a","game_id":"game-1")"), TEXT(R"("actor_id":"player-a","game_id":"game-2")"));
    Block(TEXT(R"("source-1")"), TEXT(R"("arrival-1")"));
    Block(TEXT(R"("result-1")"), TEXT(R"(" ")"));
    Block(TEXT(R"("spatial_context_hash":"0)"), TEXT(R"("spatial_context_hash":"G)"));
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT(R"("option_id":"submit_parameterized_payload")"), TEXT(R"("option_id":"other")"));
    Block(TEXT("Submit Parameterized Payload"), TEXT("Submit"));
    Block(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["unit-2"])"));
    Block(TEXT(R"("variant_id":"deep_strike_placement")"), TEXT(R"("variant_id":"reinforcement_placement")"));
    Block(TEXT("generic_placement"), TEXT("movement"));
    Block(TEXT("model_poses"), TEXT("model_paths"));
    Block(TEXT(R"("exact_model_count":null)"), TEXT(R"("exact_model_count":3)"));
    Block(TEXT(R"("may_enter_engagement_range":null)"), TEXT(R"("may_enter_engagement_range":false)"));
    Block(TEXT(R"("must_preserve_coherency":true)"), TEXT(R"("must_preserve_coherency":false)"));
    Block(TEXT(R"("must_preserve_coherency":true,"placement_kinds":["deep_strike"])"),
        TEXT(R"("must_preserve_coherency":true,"placement_kinds":[])"));
    Block(TEXT(R"("movement_phase_action":null)"), TEXT(R"("movement_phase_action":"normal_move")"));
    Block(TEXT(R"("movement_phase_action":null,"placement_kinds":["deep_strike"])"),
        TEXT(R"("movement_phase_action":null,"placement_kinds":["deep_strike","strategic_reserves"])"));
    Block(TEXT("deep_strike_placement"), TEXT("strategic_reserves_placement"));
    Block(TEXT(R"("step":"move_units")"), TEXT(R"("step":"move_units","ingress_placement_kind":"deep_strike")"));
    Block(TEXT(R"("player_id":"player-a","unit_instance_id")"), TEXT(R"("player_id":"player-b","unit_instance_id")"));
    Block(TEXT(R"("unit_instance_id":"unit-1","reserve_origin")"), TEXT(R"("unit_instance_id":"unit-2","reserve_origin")"));
    Block(TEXT(R"("reserve_origin":"declare_battle_formations")"), TEXT(R"("reserve_origin":"during_battle_stratagem")"));
    Block(TEXT(R"("reserve_kind":"deep_strike","source_rule_ids")"), TEXT(R"("reserve_kind":"strategic_reserves","source_rule_ids")"));
    Block(TEXT(R"("source_rule_ids":["deep_strike"])"), TEXT(R"("source_rule_ids":[])"));
    Block(TEXT(R"("status":"in_reserves")"), TEXT(R"("status":"arrived")"));
    Block(TEXT("end_of_battle_round_n"), TEXT("end_of_battle"));
    Block(TEXT(R"("arrived_battle_round":null)"), TEXT(R"("arrived_battle_round":2)"));
    Block(TEXT(R"("embarked_unit_instance_ids":[])"), TEXT(R"("embarked_unit_instance_ids":["cargo"])"));
    Block(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","leader"])"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","MODEL-1")"));
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("unit_instance_id":"unit-1","rules_unit_instance_id")"), TEXT(R"("unit_instance_id":"leader","rules_unit_instance_id")"));
    Block(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":null)"));
    Block(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")"));
    Block(TEXT(R"("reserve_kind":"deep_strike","transport_unit_instance_id")"), TEXT(R"("reserve_kind":null,"transport_unit_instance_id")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));
    Block(TEXT(R"("pose":null)"), TEXT(R"("pose":{"position":{"x_inches":2,"y_inches":3,"z_inches":0},"facing_degrees":90})"));
    Block(TEXT(R"("radius_inches":1.125)"), TEXT(R"("radius_inches":0)"));
    TestTrue(TEXT("No empty or over-capacity group"), Withheld(LiveCoreDeploymentTest::DeepStrikeProjection(0)) &&
        Withheld(LiveCoreDeploymentTest::DeepStrikeProjection(6)));

    FString Divergent = Original;
    const int32 LastResult = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (LastResult == INDEX_NONE) { return false; }
    Divergent[LastResult] = TEXT('R');
    TestTrue(TEXT("Proposal copies must agree on the source result"), Withheld(Divergent));
    TestTrue(TEXT("Identical offer"), Read(Original) && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    auto Stale = [&](const TCHAR* Before, const TCHAR* After)
    {
        TestTrue(Before, Read(Original.Replace(Before, After, ESearchCase::CaseSensitive)) &&
            State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    };
    Stale(TEXT("arrival-1"), TEXT("arrival-2"));
    Stale(TEXT("result-1"), TEXT("result-2"));
    Stale(TEXT("01234567"), TEXT("11234567"));
    Stale(TEXT("mission:reserve-destruction"), TEXT("other:reserve-destruction"));
    Stale(TEXT(R"("model-2","model-1")"), TEXT(R"("model-1","model-2")"));
    Stale(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":30)"));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestFalse(TEXT("No arrival after invalidation"), State.Deployment.IsSet());
    return true;
}

namespace LiveCoreDeploymentTest
{
bool CheckPlacementEnvelope(FAutomationTestBase& Test, const FLiveCoreDeploymentRequest& Offer,
    const TArray<FLiveCoreDeploymentPose>& Reviewed, const TCHAR* PlayerId, const TCHAR* Kind, const TCHAR* ProposalKind,
    ELiveCorePlacementChoice Choice = ELiveCorePlacementChoice::Offered, const TCHAR* ExpectedRequest = TEXT("arrival-1"))
{
    namespace Boundary = Warhammer::Migration::E01;
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    const FString Command = LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed, Choice);
    if (!Test.TestTrue(TEXT("One v3 parameterized command"), Boundary::ReadCommandEnvelope(
        Command, Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    Test.TestTrue(TEXT("Current session, request, result and revision"),
        Envelope.CommandId.Equals(TEXT("cmd"), ESearchCase::CaseSensitive) &&
        Envelope.SessionId.Equals(TEXT("session-test"), ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == 29 &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(ExpectedRequest, ESearchCase::CaseSensitive) &&
        Envelope.ResultId.IsSet() && Envelope.ResultId->Equals(TEXT("cmd-result"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive));
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const TSharedPtr<FJsonObject>* Attempt = nullptr;
    const bool bDisembark = FString(Kind).Equals(TEXT("disembark"), ESearchCase::CaseSensitive);
    if (!Test.TestTrue(TEXT("Exactly the expected generic placement fields"),
        Payload->Values.Num() == (bDisembark ? 9 : 5) && Payload->TryGetObjectField(TEXT("attempted_placement"), Attempt) &&
        Payload->GetStringField(TEXT("proposal_request_id")).Equals(ExpectedRequest, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("proposal_kind")).Equals(ProposalKind, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("placement_kind")).Equals(Kind, ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("unit-1"), ESearchCase::CaseSensitive))) { return false; }
    if (bDisembark)
    {
        const TArray<TSharedPtr<FJsonValue>>* Overrides = nullptr;
        const bool bRapid = Offer.Action == ELiveCoreGroundAction::RapidDisembark;
        const TCHAR* ExpectedMode = Choice == ELiveCorePlacementChoice::Combat ? TEXT("combat_disembark") :
            (bRapid ? TEXT("rapid_disembark") : TEXT("tactical_disembark"));
        const TCHAR* ExpectedStatus = bRapid ? TEXT("normal_move") : TEXT("not_moved");
        Test.TestTrue(TEXT("Issued carrier, disembark mode, movement status and explicitly empty overrides"),
            Payload->GetStringField(TEXT("transport_unit_instance_id")).Equals(TEXT("carrier"), ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("disembark_mode")).Equals(ExpectedMode, ESearchCase::CaseSensitive) &&
            Payload->GetStringField(TEXT("transport_movement_status")).Equals(ExpectedStatus, ESearchCase::CaseSensitive) &&
            Payload->TryGetArrayField(TEXT("restriction_overrides"), Overrides) && Overrides->IsEmpty());
    }
    auto MatchesUnit = [PlayerId](const TSharedPtr<FJsonObject>& Row)
    {
        return Row.IsValid() && Row->GetStringField(TEXT("army_id")).Equals(TEXT("army-1"), ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("player_id")).Equals(PlayerId, ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("unit-1"), ESearchCase::CaseSensitive);
    };
    if (!Test.TestTrue(TEXT("One physical unit placement"), MatchesUnit(*Attempt) && (*Attempt)->Values.Num() == 4)) { return false; }
    const auto& Rows = (*Attempt)->GetArrayField(TEXT("model_placements"));
    if (!Test.TestEqual(TEXT("Complete ordered inventory"), Rows.Num(), Reviewed.Num())) { return false; }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const auto Row = Rows[Index]->AsObject();
        const auto& Expected = Reviewed[Index];
        if (!Test.TestTrue(TEXT("Each physical model retains the issued aliases"), MatchesUnit(Row) && Row->Values.Num() == 5 &&
            Row->GetStringField(TEXT("model_instance_id")).Equals(Expected.ModelId, ESearchCase::CaseSensitive))) { return false; }
        const auto Pose = Row->GetObjectField(TEXT("pose"));
        const auto Point = Pose->GetObjectField(TEXT("position"));
        const auto Facing = Pose->GetObjectField(TEXT("facing"));
        Test.TestTrue(TEXT("Only the reviewed ground pose and explicit facing"), Pose->Values.Num() == 2 &&
            Point->Values.Num() == 3 && Facing->Values.Num() == 1 &&
            Point->GetNumberField(TEXT("x")) == Expected.PositionInches.X &&
            Point->GetNumberField(TEXT("y")) == Expected.PositionInches.Y && Point->GetNumberField(TEXT("z")) == 0 &&
            Facing->GetNumberField(TEXT("degrees")) == Expected.FacingDegrees);
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeEnvelopeTest, "Warhammer.LiveCore.Unit.DeepStrike.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeepStrikeEnvelopeTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    const FString Body = LiveCoreDeploymentTest::DeepStrikeProjection(3).Replace(TEXT("player-a"), TEXT("player-b"));
    if (!TestTrue(TEXT("Player B arrival"), LiveCoreProtocol::ReadProjection(
        Body, TEXT("session-test"), State, Error, TEXT("player-b"), TEXT("game-1")) &&
        State.Deployment.IsSet() && State.Deployment->Members.Num() == 3)) { return false; }
    auto Offer = *State.Deployment;
    const TArray<FLiveCoreDeploymentPose> Reviewed = {
        {TEXT("model-3"), FVector2D(2.123456789012345, 56), 0},
        {TEXT("model-2"), FVector2D(4, 56.25), 45.5},
        {TEXT("model-1"), FVector2D(6, 56), 359.125}
    };
    if (!LiveCoreDeploymentTest::CheckPlacementEnvelope(*this, Offer, Reviewed, TEXT("player-b"),
        TEXT("deep_strike"), TEXT("deep_strike_placement"))) { return false; }
    auto Poses = Reviewed;
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses); };
    Poses.Swap(0, 2);
    TestTrue(TEXT("Reordered poses rejected"), Encode().IsEmpty());
    Poses = Reviewed; Poses.Pop();
    TestTrue(TEXT("Missing final pose rejected"), Encode().IsEmpty());
    Poses = Reviewed; Poses.Last().FacingDegrees = 360;
    TestTrue(TEXT("Invalid final facing rejected"), Encode().IsEmpty());
    Poses = Reviewed; Poses.Last().PositionInches.Y = std::numeric_limits<double>::quiet_NaN();
    TestTrue(TEXT("Nonfinite coordinate rejected"), Encode().IsEmpty());
    Poses = Reviewed; Poses.Last().Waypoints.Add(FLiveCoreWaypoint{FVector2D(4, 56), 0});
    TestTrue(TEXT("Arrival cannot contain a path"), Encode().IsEmpty());
    Poses = Reviewed; Offer.Members.Last().PlacedPoseDigest = TEXT("placed");
    TestTrue(TEXT("Already placed model rejected"), Encode().IsEmpty());
    Offer = *State.Deployment; Offer.RulesetHash = TEXT("setup");
    TestTrue(TEXT("Mixed deployment context rejected"), Encode().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreStrategicReservesTest, "Warhammer.LiveCore.Unit.StrategicReserves.OfferAndEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreStrategicReservesTest::RunTest(const FString& Parameters)
{
    const FString Original = LiveCoreDeploymentTest::ReserveProjection(1, TEXT("strategic_reserves"));
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1"),
        nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494); };
    TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-b"), TEXT("game-1")));
    TestFalse(TEXT("Wrong authenticated game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-2")));
    if (!TestTrue(TEXT("One ordinary round-two Strategic Reserves model"), Read(Original) &&
        State.Deployment.IsSet() && State.Deployment->Members.Num() == 1)) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("A single unplaced member with no path or finite options"),
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        State.UnplacedModelCount == 1 && State.Models.IsEmpty() && Offer.HasPlacementContext() &&
        Offer.Action == ELiveCoreGroundAction::StrategicReserves && Offer.IsStrategicReserves() &&
        Offer.IsReserveArrival() && !Offer.IsDeepStrike() && !Offer.IsPrebattle() && !Offer.IsPathMove() &&
        FString(Offer.ReserveKind()).Equals(TEXT("strategic_reserves"), ESearchCase::CaseSensitive) &&
        Offer.Members[0].ModelId.Equals(TEXT("model-1"), ESearchCase::CaseSensitive) &&
        Offer.Members[0].RadiusInches == 1.125 && Offer.Members[0].PlacedPoseDigest.IsEmpty());

    TArray<FLiveCoreDeploymentPose> Reviewed = {{TEXT("model-1"), FVector2D(7, 57), 0}};
    if (!LiveCoreDeploymentTest::CheckPlacementEnvelope(*this, Offer, Reviewed, TEXT("player-a"),
        TEXT("strategic_reserves"), TEXT("strategic_reserves_placement"))) { return false; }
    Reviewed[0].PositionInches.Y = 55;
    TestFalse(TEXT("Edge legality belongs to Core"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed).IsEmpty());
    Reviewed[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(7, 56), 0});
    TestTrue(TEXT("No paths on arrival"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed).IsEmpty());
    Reviewed[0].Waypoints.Reset();
    auto Extra = Offer;
    Extra.Members.Add(FLiveCoreDeploymentMember{TEXT("model-2"), 2.125});
    Reviewed.Add(FLiveCoreDeploymentPose{TEXT("model-2"), FVector2D(9, 57), 0});
    TestTrue(TEXT("Encoder also refuses a matching second member and pose"),
        LiveCoreProtocol::MakeDeploymentCommand(Extra, TEXT("cmd"), Reviewed).IsEmpty());

    auto Withheld = [&](const FString& Body)
    {
        return Read(Body) && !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment;
    };
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":3)"));
    Block(TEXT(R"("variant_id":"strategic_reserves_placement")"), TEXT(R"("variant_id":"deep_strike_placement")"));
    Block(TEXT(R"("must_preserve_coherency":true,"placement_kinds":["strategic_reserves"])"),
        TEXT(R"("must_preserve_coherency":true,"placement_kinds":["deep_strike"])"));
    Block(TEXT(R"("movement_phase_action":null,"placement_kinds":["strategic_reserves"])"),
        TEXT(R"("movement_phase_action":null,"placement_kinds":["strategic_reserves","deep_strike"])"));
    Block(TEXT(R"("placement_kinds":["strategic_reserves"])"), TEXT(R"("placement_kinds":["strategic_reserves","deep_strike"])"));
    Block(TEXT("strategic_reserves_placement"), TEXT("deep_strike_placement"));
    Block(TEXT(R"("reserve_kind":"strategic_reserves","source_rule_ids")"), TEXT(R"("reserve_kind":"deep_strike","source_rule_ids")"));
    Block(TEXT(R"("source_rule_ids":["strategic_reserves"])"), TEXT(R"("source_rule_ids":["deep_strike"])"));
    Block(TEXT(R"("reserve_kind":"strategic_reserves","transport_unit_instance_id")"),
        TEXT(R"("reserve_kind":"deep_strike","transport_unit_instance_id")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));
    Block(TEXT(R"("embarked_unit_instance_ids":[])"), TEXT(R"("embarked_unit_instance_ids":["cargo"])"));
    Block(TEXT(R"("large_model_exception_used":false)"), TEXT(R"("large_model_exception_used":true)"));
    Block(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","leader"])"));
    Block(TEXT(R"("model_instance_ids":["model-1"])"), TEXT(R"("model_instance_ids":["other"])"));
    Block(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")"));
    Block(TEXT(R"("radius_inches":1.125)"), TEXT(R"("radius_inches":0)"));
    FString Divergent = Original;
    const int32 LastResult = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (LastResult == INDEX_NONE) { return false; }
    Divergent[LastResult] = TEXT('R');
    TestTrue(TEXT("A stale second proposal withholds the editor"), Withheld(Divergent));

    TestTrue(TEXT("Unchanged offer matches"), Read(Original) && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    auto Stale = [&](const TCHAR* Before, const TCHAR* After)
    {
        TestTrue(Before, Read(Original.Replace(Before, After, ESearchCase::CaseSensitive)) &&
            State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    };
    Stale(TEXT("arrival-1"), TEXT("arrival-2"));
    Stale(TEXT("result-1"), TEXT("result-2"));
    Stale(TEXT("01234567"), TEXT("11234567"));
    TestTrue(TEXT("The same single model offered for Deep Strike invalidates Strategic Reserves"),
        Read(LiveCoreDeploymentTest::DeepStrikeProjection(1)) && State.Deployment.IsSet() &&
        State.Deployment->IsDeepStrike() && !Offer.Matches(*State.Deployment));
    Stale(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":30)"));
    TestFalse(TEXT("An older projection cannot restore the offer"), Read(Original));
    return true;
}

namespace LiveCoreDeploymentTest
{
// Synthetic round-two Ingress. One variant and two methods, with no committed method.
// Keep the request's model order opposite the battlefield map's insertion order.
FString ArrivalProjection494(int32 Count)
{
    FString Body = ReserveProjection(Count, TEXT("strategic_reserves"));
    Body.ReplaceInline(TEXT(R"("session_id":"session-test")"), TEXT(R"("session_id":"session-test","game_id":"game-1")"));
    Body.ReplaceInline(TEXT(R"("battlefield_view":{)"), TEXT(R"("nested_interaction_requests":[],"battlefield_view":{
        "interaction":{"request_id":"arrival-1","selected_or_acting_entity_ids":["unit-1"],"legal_candidate_refs":[],
            "measurement_overlays":[],"path_overlays":[]},)"));
    Body.ReplaceInline(TEXT("arrival-1"), *(TEXT("view-request-") + FString::ChrN(64, TEXT('a'))));
    Body.ReplaceInline(TEXT("source-1"), *(TEXT("view-request-") + FString::ChrN(64, TEXT('b'))));
    Body.ReplaceInline(TEXT("result-1"), *(TEXT("view-result-") + FString::ChrN(64, TEXT('c'))));
    Body.ReplaceInline(TEXT(R"("placement_kinds":["strategic_reserves"])"),
        TEXT(R"("placement_kinds":["deep_strike","strategic_reserves"])"));
    return Body;
}

bool ReadArrival494(FLiveCoreState& State, const FString& Body)
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error,
        TEXT("player-a"), TEXT("game-1"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494);
}

TArray<Warhammer::LiveCore::FDeploymentRow> ArrivalRows494()
{
    return {
        {TEXT("model-3"), TEXT("2"), TEXT("56"), TEXT("0")},
        {TEXT("model-2"), TEXT("4"), TEXT("56"), TEXT("45.5")},
        {TEXT("model-1"), TEXT("6"), TEXT("56"), TEXT("359.125")}
    };
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivalBindings494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.Bindings494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreArrivalBindings494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    using Profile = LiveCoreProtocol::ECoreProfile;
    const FString Body = ArrivalProjection494(3);
    FLiveCoreState State;
    if (!TestTrue(TEXT("One Strategic Reserves offer for three unplaced models"),
        ReadArrival494(State, Body) && State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment &&
        State.Deployment && State.Deployment->ArrivalMethods && State.Deployment->Members.Num() == 3 &&
        State.Deployment->IsStrategicReserves() && State.Deployment->HasPlacementContext() &&
        State.Options.IsEmpty() && State.Models.IsEmpty() && State.UnplacedModelCount == 3)) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("The choice belongs to this delivery and these physical models"),
        Offer.ArrivalMethods->ProjectionVersion == State.ProjectionVersion &&
        !Offer.ArrivalMethods->BoardDigest.IsEmpty() && !Offer.IsPathMove() &&
        Offer.Members[0].ModelId == TEXT("model-3") && Offer.Members[0].RadiusInches == 3.125 &&
        Offer.Members[1].ModelId == TEXT("model-2") && Offer.Members[2].ModelId == TEXT("model-1"));

    auto Withheld = [&](const FString& Input)
    {
        return ReadArrival494(State, Input) && !State.Deployment && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    FString Error;
    TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"),
        State, Error, TEXT("player-b"), TEXT("game-1"), nullptr, nullptr, Profile::Core494));
    TestTrue(TEXT("An offer cannot establish its own game"), LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"),
        State, Error, TEXT("player-a"), FString(), nullptr, nullptr, Profile::Core494) && !State.Deployment);
    TestTrue(TEXT("No single model or oversized group"), Withheld(ArrivalProjection494(1)) && Withheld(ArrivalProjection494(6)));
    for (const int32 Count : {2, 5})
    {
        FLiveCoreState Boundary;
        TestTrue(TEXT("Both supported group size limits preserve every member and both arrival choices"),
            ReadArrival494(Boundary, ArrivalProjection494(Count)) && Boundary.Deployment &&
            Boundary.Deployment->Members.Num() == Count && Boundary.UnplacedModelCount == Count &&
            Boundary.Deployment->AllowsArrivalMethod(ELiveCorePlacementChoice::DeepStrike) &&
            Boundary.Deployment->AllowsArrivalMethod(ELiveCorePlacementChoice::StrategicReserves));
    }
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Body.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Body, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test","game_id":"game-2")"));
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":1)"));
    Block(TEXT("view-request-b"), TEXT("view-request-G"));
    Block(TEXT("view-result-c"), TEXT("view-result-G"));
    Block(TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    Block(TEXT(R"("interaction":{"request_id":"view-request-a)"), TEXT(R"("interaction":{"request_id":"view-request-d)"));
    Block(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":[])"));
    Block(TEXT(R"("legal_candidate_refs":[])"), TEXT(R"("legal_candidate_refs":[{}])"));
    Block(TEXT(R"("variant_id":"strategic_reserves_placement")"), TEXT(R"("variant_id":"deep_strike_placement")"));
    Block(TEXT(R"("deep_strike","strategic_reserves")"), TEXT(R"("strategic_reserves","deep_strike")"));
    Block(TEXT(R"("deep_strike","strategic_reserves")"), TEXT(R"("deep_strike","deep_strike")"));
    Block(TEXT(R"("deep_strike","strategic_reserves")"), TEXT(R"("deep_strike","strategic_reserves","other")"));
    Block(TEXT(R"("must_preserve_coherency":true,"placement_kinds":["deep_strike",)"),
        TEXT(R"("must_preserve_coherency":true,"placement_kinds":[)"));
    Block(TEXT(R"("movement_phase_action":null,"placement_kinds":["deep_strike",)"),
        TEXT(R"("movement_phase_action":null,"placement_kinds":[)"));
    Block(TEXT(R"("step":"move_units")"), TEXT(R"("step":"move_units","ingress_placement_kind":"deep_strike")"));
    Block(TEXT(R"("required_arrival_placement_kind":null)"), TEXT(R"("required_arrival_placement_kind":"deep_strike")"));
    Block(TEXT(R"("source_rule_ids":["strategic_reserves"])"), TEXT(R"("source_rule_ids":["deep_strike"])"));
    Block(TEXT(R"("large_model_exception_used":false)"), TEXT(R"("large_model_exception_used":true)"));
    Block(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","attached"])"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2")"));
    Block(TEXT(R"("reserve_kind":"strategic_reserves","transport_unit_instance_id")"),
        TEXT(R"("reserve_kind":"deep_strike","transport_unit_instance_id")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));
    FString Different = Body;
    const int32 Last = Body.Find(TEXT("view-result-c"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (Last == INDEX_NONE) { return false; }
    Different[Last + FCString::Strlen(TEXT("view-result-"))] = TEXT('d');
    TestTrue(TEXT("The two proposal copies must agree even on valid aliases"), Withheld(Different));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivalDraft494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.MethodSwitch494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreArrivalDraft494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    using Warhammer::LiveCore::FDeploymentDraft;
    using Choice = ELiveCorePlacementChoice;
    const FString Body = ArrivalProjection494(3);
    FLiveCoreState State;
    if (!TestTrue(TEXT("Current dual offer"), ReadArrival494(State, Body) && State.Deployment &&
        State.Deployment->ArrivalMethods)) { return false; }
    const auto Offer = *State.Deployment;
    const auto Rows = ArrivalRows494();
    FDeploymentDraft Draft;
    TestTrue(TEXT("Even complete rows require an explicit choice"), !Draft.Review(Offer, Rows) &&
        !Draft.Error.IsEmpty() && !Draft.Offer && Draft.Poses.IsEmpty() && Draft.PlacementChoice() == Choice::Offered);
    TestTrue(TEXT("No unrelated choices"), !Draft.SelectArrivalMethod(Offer, Choice::Combat) &&
        !Draft.SelectArrivalMethod(Offer, Choice::Stay) && !Draft.SelectArrivalMethod(Offer, Choice::DeclineCharge));
    if (!TestTrue(TEXT("Review freezes Deep Strike and all three poses"),
        Draft.SelectArrivalMethod(Offer, Choice::DeepStrike) && Draft.Error.IsEmpty() &&
        Draft.Review(Offer, Rows) && Draft.Poses.Num() == 3 && !Draft.SelectArrivalMethod(Offer, Choice::StrategicReserves) &&
        Draft.PlacementChoice() == Choice::DeepStrike && Draft.Stage == FDeploymentDraft::EStage::Review)) { return false; }
    Draft.Edit();
    TestTrue(TEXT("Editing keeps the same method and coordinates without preview"), Draft.Rows.Num() == 3 &&
        Draft.Rows.Last().Facing == TEXT("359.125") && Draft.Poses.IsEmpty() && Draft.Offer &&
        Draft.PlacementChoice() == Choice::DeepStrike && !Draft.SelectArrivalMethod(Offer, Choice::DeepStrike));
    auto Partial = Rows;
    Partial.Last().X.Reset();
    TestTrue(TEXT("An incomplete row keeps the fields private"), !Draft.Review(Offer, Partial) &&
        !Draft.Error.IsEmpty() && Draft.Rows.Num() == 3 && Draft.Poses.IsEmpty());
    TestTrue(TEXT("Switching clears every field and the old validation error"),
        Draft.SelectArrivalMethod(Offer, Choice::StrategicReserves) && Draft.Rows.IsEmpty() &&
        Draft.Poses.IsEmpty() && Draft.Error.IsEmpty() && Draft.PlacementChoice() == Choice::StrategicReserves &&
        !Draft.Review(Offer, {}) && Draft.Review(Offer, Rows));
    Draft.Edit();
    if (!TestTrue(TEXT("A same-revision refresh delivers a separate choice"),
        ReadArrival494(State, Body) && State.Deployment && Offer.Matches(*State.Deployment) &&
        State.Deployment->ArrivalMethods != Offer.ArrivalMethods)) { return false; }
    TestTrue(TEXT("Previous selection cannot bind to the refreshed delivery"),
        !Draft.Review(*State.Deployment, Rows) && !Draft.SelectArrivalMethod(*State.Deployment, Choice::DeepStrike));
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("New delivery requires a new choice"),
        !Draft.Offer && Draft.Rows.IsEmpty() && Draft.Error.IsEmpty() && Draft.PlacementChoice() == Choice::Offered &&
        !Draft.Review(*State.Deployment, Rows) && Draft.SelectArrivalMethod(*State.Deployment, Choice::StrategicReserves) &&
        Draft.Review(*State.Deployment, Rows));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Invalidation also clears a frozen review"), !Draft.Offer && Draft.Rows.IsEmpty() &&
        Draft.Poses.IsEmpty() && Draft.PlacementChoice() == Choice::Offered && Draft.Stage == FDeploymentDraft::EStage::Editing);
    TestTrue(TEXT("The same request on a changed board is ineligible for recovery"),
        ReadArrival494(State, Body.Replace(TEXT("max_x_inches\":44"), TEXT("max_x_inches\":45"))) &&
        State.Deployment && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivalEnvelope494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.Envelopes494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreArrivalEnvelope494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    using Choice = ELiveCorePlacementChoice;
    FLiveCoreState State;
    if (!TestTrue(TEXT("Dual offer"), ReadArrival494(State, ArrivalProjection494(3)) &&
        State.Deployment && State.Deployment->ArrivalMethods)) { return false; }
    const auto Offer = *State.Deployment;
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    for (const auto Method : {Choice::DeepStrike, Choice::StrategicReserves})
    {
        Warhammer::LiveCore::FDeploymentDraft Draft;
        if (!TestTrue(TEXT("Review the chosen placement"), Draft.SelectArrivalMethod(Offer, Method) &&
            Draft.Review(Offer, ArrivalRows494()) && Draft.Offer && Draft.Poses.Num() == 3 &&
            Draft.PlacementChoice() == Method && Draft.Offer->IsStrategicReserves())) { return false; }
        const TCHAR* Kind = Method == Choice::DeepStrike ? TEXT("deep_strike") : TEXT("strategic_reserves");
        if (!CheckPlacementEnvelope(*this, *Draft.Offer, Draft.Poses, TEXT("player-a"), Kind,
            TEXT("strategic_reserves_placement"), Draft.PlacementChoice(), *Request)) { return false; }
        for (const auto Invalid : {Choice::Offered, Choice::Combat, Choice::Stay, Choice::DeclineCharge})
        {
            TestTrue(TEXT("No implicit, cross-editor or no-move submission"),
                LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses, Invalid).IsEmpty());
        }
        Draft.Poses.Swap(0, 2);
        TestTrue(TEXT("Order is binding"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses, Method).IsEmpty());
        Draft.Poses.Swap(0, 2);
        Draft.Poses.Pop();
        TestTrue(TEXT("Every pose is required"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses, Method).IsEmpty());
    }
    return true;
}

namespace LiveCoreDeploymentTest
{
FString SquadProjection494(int32 Count)
{
    return ArrivalProjection494(Count).Replace(TEXT(R"("deep_strike","strategic_reserves")"),
        TEXT(R"("strategic_reserves")"), ESearchCase::CaseSensitive);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveSquadBindings494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.SquadBindings494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreReserveSquadBindings494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeploymentTest;
    using Profile = LiveCoreProtocol::ECoreProfile;
    const FString Body = SquadProjection494(5);
    const auto Withheld = [](const FString& Input)
    {
        FLiveCoreState State;
        return ReadArrival494(State, Input) && !State.Deployment && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    TestTrue(TEXT("No oversized squad"), Withheld(SquadProjection494(6)));
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Body.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, Changed != Body && Withheld(Changed));
    };
    Block(TEXT(R"("measurement_overlays":[])"), TEXT(R"("measurement_overlays":null)"));
    Block(TEXT(R"("path_overlays":[])"), TEXT(R"("path_overlays":[{}])"));
    Block(TEXT(R"("model-5","model-4")"), TEXT(R"("model-5","model-5")"));
    Block(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":3)"));
    Block(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")"));
    Block(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":[])"));
    Block(TEXT(R"("placement_kinds":["strategic_reserves"])"), TEXT(R"("placement_kinds":["deep_strike"])"));
    Block(TEXT(R"("must_preserve_coherency":true,"placement_kinds":["strategic_reserves"])"),
        TEXT(R"("must_preserve_coherency":true,"placement_kinds":["deep_strike","strategic_reserves"])"));
    FString Drift = Body;
    const int32 Last = Drift.Find(TEXT("view-result-c"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (Last == INDEX_NONE) { return false; }
    Drift[Last + 12] = TEXT('e');
    TestTrue(TEXT("Divergent proposal copies"), Withheld(Drift));
    FLiveCoreState State;
    FString Error;
    TestTrue(TEXT("Only a verified game can deliver the squad editor"),
        LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), FString(),
            nullptr, nullptr, Profile::Core494) && !State.Deployment);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveSquadReview494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.SquadReview494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreReserveSquadReview494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeploymentTest;
    using Choice = ELiveCorePlacementChoice;
    using FDraft = Warhammer::LiveCore::FDeploymentDraft;
    for (const int32 Count : {2, 3, 4, 5})
    {
        FLiveCoreState State;
        const FString Body = SquadProjection494(Count);
        if (!TestTrue(TEXT("Single-method group, ordinary position editor"), ReadArrival494(State, Body) &&
            State.Deployment && State.Deployment->IsStrategicReserves() && State.Deployment->ArrivalMethods &&
            !State.Deployment->RequiresArrivalChoice() && State.Deployment->Members.Num() == Count &&
            State.Deployment->HasPlacementContext() && State.UnplacedModelCount == Count)) { return false; }
        const auto Offer = *State.Deployment;
        FDraft Draft;
        TArray<Warhammer::LiveCore::FDeploymentRow> Rows;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Rows.Add(Warhammer::LiveCore::FDeploymentRow{FString::Printf(TEXT("model-%d"), Count - Index),
                FString::FromInt(Index + 2), TEXT("56"), TEXT("0")});
        }
        if (!TestTrue(TEXT("No picker, direct review and original request order"),
            !Draft.SelectArrivalMethod(Offer, Choice::DeepStrike) &&
            !Draft.SelectArrivalMethod(Offer, Choice::StrategicReserves) &&
            Draft.Review(Offer, Rows) && Draft.PlacementChoice() == Choice::Offered &&
            Draft.Offer && Draft.Offer->Matches(Offer) && Draft.Poses.Num() == Count &&
            CheckPlacementEnvelope(*this, Offer, Draft.Poses, TEXT("player-a"), TEXT("strategic_reserves"),
                TEXT("strategic_reserves_placement"), Choice::Offered, *Offer.RequestId))) { return false; }
        for (const auto Invalid : {Choice::StrategicReserves, Choice::DeepStrike, Choice::Combat, Choice::Stay, Choice::DeclineCharge})
        {
            TestTrue(TEXT("Never override an issued sole method"),
                LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses, Invalid).IsEmpty());
        }
        Draft.Edit();
        if (!TestTrue(TEXT("Same delivery retains positions"), Draft.Rows.Num() == Count && Draft.Review(Offer, Rows)))
        { return false; }
        Draft.Edit();
        if (!TestTrue(TEXT("Refresh retires an identical review"), ReadArrival494(State, Body) && State.Deployment &&
            !Draft.Review(*State.Deployment, Rows))) { return false; }
        Draft.OnSessionChanged(State);
        TestTrue(TEXT("Fresh direct review after clearing"), !Draft.Offer && Draft.Rows.IsEmpty() &&
            Draft.Review(*State.Deployment, Rows));
        TestTrue(TEXT("Board drift invalidates the reviewed offer"),
            ReadArrival494(State, Body.Replace(TEXT("max_x_inches\":44"), TEXT("max_x_inches\":45"))) &&
            State.Deployment && !Offer.Matches(*State.Deployment));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSingleMethod494Test,
    "Warhammer.LiveCore.Unit.StrategicReserves.SingleMethods494", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreSingleMethod494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    using Choice = ELiveCorePlacementChoice;
    FLiveCoreState State;
    for (const bool bDeep : {true, false})
    {
        const FString Body = bDeep ? DeepStrikeProjection(3) : ReserveProjection(1, TEXT("strategic_reserves"));
        auto Rows = ArrivalRows494();
        if (!bDeep) { Rows.RemoveAt(0, 2); }
        Warhammer::LiveCore::FDeploymentDraft Draft;
        if (!TestTrue(TEXT("Single-method offers keep ordinary review"),
            ReadArrival494(State, Body) && State.Deployment && !State.Deployment->ArrivalMethods &&
            Draft.Review(*State.Deployment, Rows) && Draft.PlacementChoice() == Choice::Offered &&
            !LiveCoreProtocol::MakeDeploymentCommand(*State.Deployment, TEXT("cmd"), Draft.Poses).IsEmpty()))
        { return false; }
        const auto Reviewed = Draft.Poses;
        Draft.Edit();
        for (const auto Method : {Choice::DeepStrike, Choice::StrategicReserves})
        {
            TestTrue(TEXT("Only the new two-method proposal can override the offered method"),
                !Draft.SelectArrivalMethod(*State.Deployment, Method) &&
                LiveCoreProtocol::MakeDeploymentCommand(*State.Deployment, TEXT("cmd"), Reviewed, Method).IsEmpty());
        }
    }
    TestTrue(TEXT("A reserve squad requires verified aliases and board interaction"),
        ReadArrival494(State, ReserveProjection(3, TEXT("strategic_reserves"))) && !State.Deployment);
    TestTrue(TEXT("A Deep Strike proposal still cannot offer two methods"),
        ReadArrival494(State, ArrivalProjection494(3).Replace(TEXT("strategic_reserves_placement"),
            TEXT("deep_strike_placement"))) && !State.Deployment);
    return true;
}

namespace LiveCoreDeploymentTest
{
bool CheckDisembark(FAutomationTestBase& Test, ELiveCoreGroundAction ExpectedAction)
{
    const bool bRapid = ExpectedAction == ELiveCoreGroundAction::RapidDisembark;
    const auto OtherAction = bRapid ? ELiveCoreGroundAction::TacticalDisembark : ELiveCoreGroundAction::RapidDisembark;
    const FString Original = DisembarkProjection(1, ExpectedAction);
    const FString Other = DisembarkProjection(1, OtherAction);
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    Test.TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-b"), TEXT("game-1")));
    Test.TestFalse(TEXT("Wrong authenticated game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-2")));
    Test.TestTrue(TEXT("Proposal alone cannot establish the game"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error) && !State.Deployment.IsSet() && State.Options.IsEmpty());
    if (!Test.TestTrue(TEXT("Round-one disembark"), Read(Original) &&
        State.Deployment.IsSet() && State.Deployment->Members.Num() == 1)) { return false; }
    const auto Offer = *State.Deployment;
    Test.TestTrue(TEXT("Only the embarked passenger is editable and only the carrier is placed"),
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        State.UnplacedModelCount == 1 && State.Models.Num() == 1 && State.Models[0].Id == TEXT("vehicle") &&
        Offer.Action == ExpectedAction && Offer.IsDisembark() &&
        Offer.IsRapidDisembark() == bRapid && Offer.IsTacticalDisembark() != bRapid &&
        Offer.HasPlacementContext() && !Offer.IsReserveArrival() && !Offer.IsPrebattle() && !Offer.IsPathMove() &&
        Offer.TransportUnitId.Equals(TEXT("carrier"), ESearchCase::CaseSensitive) && !Offer.TransportDigest.IsEmpty() &&
        Offer.Members[0].ModelId.Equals(TEXT("model-1"), ESearchCase::CaseSensitive) &&
        Offer.Members[0].RadiusInches == 1.125 && Offer.Members[0].PlacedPoseDigest.IsEmpty());

    TArray<FLiveCoreDeploymentPose> Reviewed = {{TEXT("model-1"), FVector2D(10.5, 57), 0}};
    if (!CheckPlacementEnvelope(Test, Offer, Reviewed, TEXT("player-a"),
        TEXT("disembark"), TEXT("disembark_placement"))) { return false; }
    auto Candidate = Offer;
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Candidate, TEXT("cmd"), Reviewed); };
    Candidate.Action = OtherAction;
    Test.TestFalse(TEXT("An action change alone invalidates the draft"), Offer.Matches(Candidate));
    Candidate = Offer;
    Candidate.TransportUnitId.Reset();
    Test.TestTrue(TEXT("Missing carrier identity"), Encode().IsEmpty() && !Offer.Matches(Candidate));
    Candidate.TransportUnitId = Offer.UnitId;
    Test.TestTrue(TEXT("Passenger cannot be its own carrier"), Encode().IsEmpty());
    Candidate = Offer; Candidate.TransportDigest.Reset();
    Test.TestTrue(TEXT("Missing carrier snapshot"), Encode().IsEmpty() && !Offer.Matches(Candidate));
    Candidate = Offer; Candidate.Action = ELiveCoreGroundAction::DeepStrike;
    Test.TestTrue(TEXT("No carrier fields on an arrival"), Encode().IsEmpty());
    Candidate = Offer;
    Reviewed[0].PositionInches.X = 15;
    Test.TestFalse(TEXT("Distance legality belongs to Core"), Encode().IsEmpty());
    Reviewed[0].Waypoints.Add(FLiveCoreWaypoint{FVector2D(9, 57), 0});
    Test.TestTrue(TEXT("No path for a passenger"), Encode().IsEmpty());
    Reviewed[0].Waypoints.Reset();
    Reviewed.Add(FLiveCoreDeploymentPose{TEXT("model-2"), FVector2D(11, 57), 0});
    Candidate.Members.Add(FLiveCoreDeploymentMember{TEXT("model-2"), 2.125});
    Test.TestTrue(TEXT("Encoder rejects a second passenger model"), Encode().IsEmpty());

    auto Withheld = [&](const FString& Body)
    {
        return Read(Body) && !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment;
    };
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        Test.TestTrue(FString::Printf(TEXT("Withhold after replacing %s with %s"), Before, After),
            !Changed.Equals(Original, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"));
    Block(TEXT(R"("current_battle_phase":"movement")"), TEXT(R"("current_battle_phase":"charge")"));
    Block(TEXT(R"("variant_id":"disembark_placement")"), TEXT(R"("variant_id":"deep_strike_placement")"));
    Block(TEXT(R"("submission_variants":[)"), TEXT(R"("submission_variants":[{},)"));
    Block(TEXT(R"("placement_kinds":["disembark"])"), TEXT(R"("placement_kinds":["disembark","deep_strike"])"));
    Block(TEXT(R"("movement_phase_action":null)"), TEXT(R"("movement_phase_action":"normal_move")"));
    if (bRapid)
    {
        Block(TEXT(R"("disembark_mode":"rapid_disembark")"), TEXT(R"("disembark_mode":"tactical_disembark")"));
        Block(TEXT(R"("disembark_mode":"rapid_disembark")"), TEXT(R"("disembark_mode":null)"));
        Block(TEXT(R"(["rapid_disembark"])"), TEXT(R"(["rapid_disembark","assault_disembark"])"));
        Block(TEXT(R"(["rapid_disembark"])"), TEXT(R"(["rapid_disembark","rapid_disembark"])"));
        Block(TEXT(R"(["rapid_disembark"])"), TEXT(R"(["tactical_disembark","combat_disembark"])"));
        Block(TEXT(R"(["rapid_disembark"])"), TEXT(R"("rapid_disembark")"));
        Block(TEXT(R"(["rapid_disembark"])"), TEXT("[]"));
        Block(TEXT(R"("transport_movement_status":"normal_move")"), TEXT(R"("transport_movement_status":"not_moved")"));
        Block(TEXT(R"("transport_movement_status":"normal_move")"), TEXT(R"("transport_movement_status":"advance")"));
        Block(TEXT("rapid_disembark"), TEXT("assault_disembark"));
    }
    else
    {
        Block(TEXT(R"("disembark_mode":"tactical_disembark")"), TEXT(R"("disembark_mode":"combat_disembark")"));
        Block(TEXT(R"("tactical_disembark","combat_disembark")"), TEXT(R"("combat_disembark","tactical_disembark")"));
        Block(TEXT(R"("tactical_disembark","combat_disembark")"), TEXT(R"("tactical_disembark")"));
        Block(TEXT(R"("combat_disembark")"), TEXT(R"("Combat_disembark")"));
        Block(TEXT(R"("combat_disembark")"), TEXT(R"("combat_disembark","combat_disembark")"));
        Block(TEXT(R"("combat_disembark")"), TEXT("null"));
        Block(TEXT(R"("transport_movement_status":"not_moved")"), TEXT(R"("transport_movement_status":"normal_move")"));
    }
    Block(TEXT(R"("restriction_overrides":[])"), TEXT(R"("restriction_overrides":null)"));
    Block(TEXT(R"("restriction_overrides":[])"), TEXT(R"("restriction_overrides":[{}])"));
    Block(TEXT(R"("restriction_overrides":[])"), TEXT(R"("restriction_overrides":[],"step":"move_units")"));

    const FString Group = DisembarkProjection(2, ExpectedAction);
    Test.TestTrue(TEXT("No multi-model passenger"), Withheld(Group));
    Test.TestTrue(TEXT("No unlisted passenger model"), Withheld(Group.Replace(TEXT(R"("model-2","model-1")"), TEXT(R"("model-1")"))));
    Block(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","leader"])"));
    Block(TEXT(R"("model_instance_ids":["model-1"])"), TEXT(R"("model_instance_ids":["vehicle"])"));
    Block(TEXT(R"("model_instance_id":"model-1","owner_player_id":"player-a")"),
        TEXT(R"("model_instance_id":"model-1","owner_player_id":"player-b")"));
    Block(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":"leader")"));
    Block(TEXT(R"("state":"embarked")"), TEXT(R"("state":"reserves")"));
    Block(TEXT(R"("pose":null)"), TEXT(R"("pose":{"position":{"x_inches":7,"y_inches":57,"z_inches":0},"facing_degrees":0})"));
    Block(TEXT(R"("radius_inches":1.125)"), TEXT(R"("radius_inches":0)"));
    Block(TEXT(R"("reserve_kind":null,"transport_unit_instance_id":"carrier")"),
        TEXT(R"("reserve_kind":"deep_strike","transport_unit_instance_id":"carrier")"));
    Block(TEXT(R"("transport_unit_instance_id":"carrier"})"), TEXT(R"("transport_unit_instance_id":"CARRIER"})"));
    Block(TEXT(R"("transport_unit_instance_id":"carrier")"), TEXT(R"("transport_unit_instance_id":"absent")"));
    Block(TEXT(R"("model_instance_id":"vehicle","owner_player_id":"player-a")"),
        TEXT(R"("model_instance_id":"vehicle","owner_player_id":"player-b")"));
    Block(TEXT(R"("rules_unit_instance_id":"carrier")"), TEXT(R"("rules_unit_instance_id":"other")"));
    Block(TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.75})"),
        LiveCoreDeploymentTest::RectangleSupport);
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"destroyed")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"other")"));
    Block(TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    Block(TEXT(R"("models_by_id":{)"), TEXT(R"("models_by_id":{
        "extra":{"entity_kind":"model","model_instance_id":"extra","owner_player_id":"player-a",
            "unit_instance_id":"carrier","rules_unit_instance_id":"carrier","state":"placed",
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "pose":{"position":{"x_inches":8,"y_inches":57,"z_inches":0},"facing_degrees":0},
            "geometry":{"support_shape":{"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1}}},)"));

    // Each copy is individually valid, but the two copies must agree on the mode.
    const int32 Split = Original.Find(TEXT("\"pending_proposal\""), ESearchCase::CaseSensitive);
    const int32 OtherSplit = Other.Find(TEXT("\"pending_proposal\""), ESearchCase::CaseSensitive);
    if (Split == INDEX_NONE || OtherSplit == INDEX_NONE) { return false; }
    Test.TestTrue(TEXT("Mixed disembark proposals withhold the editor"), Withheld(Original.Left(Split) + Other.Mid(OtherSplit)));
    Test.TestTrue(TEXT("A different mode at the same revision invalidates the draft"), Read(Other) &&
        State.Deployment.IsSet() && State.Deployment->Action == OtherAction && !Offer.Matches(*State.Deployment));

    FString Divergent = Original;
    const int32 LastResult = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (LastResult == INDEX_NONE) { return false; }
    Divergent[LastResult] = TEXT('R');
    Test.TestTrue(TEXT("A stale second proposal withholds the editor"), Withheld(Divergent));
    Test.TestTrue(TEXT("Unchanged offer matches"), Read(Original) && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    auto Stale = [&](const TCHAR* Before, const TCHAR* After)
    {
        Test.TestTrue(Before, Read(Original.Replace(Before, After, ESearchCase::CaseSensitive)) &&
            State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    };
    Stale(TEXT("arrival-1"), TEXT("arrival-2"));
    Stale(TEXT("01234567"), TEXT("11234567"));
    Stale(TEXT("carrier"), TEXT("new-carrier"));
    Stale(TEXT("vehicle"), TEXT("new-vehicle"));
    Stale(TEXT(R"("x_inches":7)"), TEXT(R"("x_inches":7.125)"));
    Stale(TEXT(R"("facing_degrees":0)"), TEXT(R"("facing_degrees":180)"));
    Stale(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":30)"));
    Test.TestFalse(TEXT("An older projection cannot restore the offer"), Read(Original));
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreTacticalDisembarkTest, "Warhammer.LiveCore.Unit.TacticalDisembark.OfferAndEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreTacticalDisembarkTest::RunTest(const FString& Parameters)
{
    return LiveCoreDeploymentTest::CheckDisembark(*this, ELiveCoreGroundAction::TacticalDisembark);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRapidDisembarkTest, "Warhammer.LiveCore.Unit.RapidDisembark.OfferAndEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRapidDisembarkTest::RunTest(const FString& Parameters)
{
    return LiveCoreDeploymentTest::CheckDisembark(*this, ELiveCoreGroundAction::RapidDisembark);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreCombatDisembarkTest, "Warhammer.LiveCore.Unit.CombatDisembark.ExplicitChoice", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreCombatDisembarkTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto ReadOffer = [&](const FString& Body)
    {
        return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")) &&
            State.Deployment.IsSet();
    };
    const auto Combat = ELiveCorePlacementChoice::Combat;
    const TArray<FLiveCoreDeploymentPose> Reviewed = {{TEXT("model-1"), FVector2D(10.5, 57), 90}};
    if (!TestTrue(TEXT("Only the exact Tactical pair enables Combat"), ReadOffer(
        LiveCoreDeploymentTest::DisembarkProjection(1, ELiveCoreGroundAction::TacticalDisembark)) &&
        State.Deployment->AllowsCombatDisembark())) { return false; }
    const auto Tactical = *State.Deployment;
    if (!LiveCoreDeploymentTest::CheckPlacementEnvelope(*this, Tactical, Reviewed, TEXT("player-a"),
        TEXT("disembark"), TEXT("disembark_placement"), Combat)) { return false; }
    if (!LiveCoreDeploymentTest::CheckPlacementEnvelope(*this, Tactical, Reviewed, TEXT("player-a"),
        TEXT("disembark"), TEXT("disembark_placement"))) { return false; }
    TestTrue(TEXT("Unknown choice cannot fall back to Tactical"), LiveCoreProtocol::MakeDeploymentCommand(
        Tactical, TEXT("cmd"), Reviewed, static_cast<ELiveCorePlacementChoice>(255)).IsEmpty());
    auto Changed = Tactical;
    Changed.bCombatDisembarkOffered = false;
    TestTrue(TEXT("A missing alternative invalidates the reviewed offer"), !Tactical.Matches(Changed) &&
        !Changed.AllowsCombatDisembark() && !Changed.HasPlacementContext() &&
        LiveCoreProtocol::MakeDeploymentCommand(Changed, TEXT("cmd"), Reviewed, Combat).IsEmpty());

    auto RejectCombat = [&](const FString& Body)
    {
        if (!ReadOffer(Body)) { return false; }
        const auto& Offer = *State.Deployment;
        auto Forged = Offer;
        Forged.bCombatDisembarkOffered = true;
        return !Offer.AllowsCombatDisembark() && !Forged.AllowsCombatDisembark() && !Offer.Matches(Forged) &&
            !LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed, Combat).IsEmpty() &&
            LiveCoreProtocol::MakeDeploymentCommand(Forged, TEXT("cmd"), Reviewed, Combat).IsEmpty();
    };
    TestTrue(TEXT("Rapid cannot switch to Combat"), RejectCombat(
        LiveCoreDeploymentTest::DisembarkProjection(1, ELiveCoreGroundAction::RapidDisembark)));
    TestTrue(TEXT("Deep Strike cannot switch to Combat"), RejectCombat(LiveCoreDeploymentTest::DeepStrikeProjection(1)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRedeployOfferTest, "Warhammer.LiveCore.Unit.Redeploy.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRedeployOfferTest::RunTest(const FString& Parameters)
{
    const FString Original = LiveCoreDeploymentTest::RedeployProjection(5);
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    if (!TestTrue(TEXT("Placed five model unit"), Read(Original) && State.Deployment.IsSet())) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("Original tokens and exact request order"), State.Models.Num() == 5 && State.UnplacedModelCount == 0 &&
        State.Options.IsEmpty() && Offer.Action == ELiveCoreGroundAction::Redeployment &&
        Offer.HasPlacementContext() && Offer.Members.Num() == 5 &&
        Offer.Members[0].ModelId == TEXT("model-5") && Offer.Members[0].RadiusInches == 5.125);

    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Read(Changed) &&
            !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
    };
    Block(TEXT("redeploy_units"), TEXT("deploy_armies"));
    Block(TEXT("submit_redeploy_placement"), TEXT("submit_deployment_placement"));
    Block(TEXT(R"("proposal_kind":"redeploy_placement")"), TEXT(R"("proposal_kind":"scout_reserve_setup")"));
    Block(TEXT(R"("action_kind":"redeploy")"), TEXT(R"("action_kind":"scout_move")"));
    Block(TEXT(R"("placement_kind":"redeploy")"), TEXT(R"("placement_kind":"deployment")"));
    Block(TEXT("core_rules:redeploy"), TEXT("other"));
    Block(TEXT(R"("scout_distance_inches":null)"), TEXT(R"("new_field":true,"scout_distance_inches":null)"));
    Block(TEXT(R"("scout_distance_inches":null)"), TEXT(R"("scout_distance_inches":6)"));
    Block(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Block(TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"reserves")"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"placed","split_origin":{})"));
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT(R"("model_instance_ids":["model-5",)"), TEXT(R"("model_instance_ids":[)"));
    TestTrue(TEXT("No partial editor for a sixth member"),
        Read(LiveCoreDeploymentTest::RedeployProjection(6)) && !State.Deployment.IsSet());
    TestTrue(TEXT("Changing the original pose changes the offer even at the same revision"),
        Read(Original.Replace(TEXT(R"("facing_degrees":90)"), TEXT(R"("facing_degrees":91)"))) &&
        State.Deployment.IsSet() && !State.Deployment->Matches(Offer));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRedeployEnvelopeTest, "Warhammer.LiveCore.Unit.Redeploy.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRedeployEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!TestTrue(TEXT("Synthetic placed unit"), LiveCoreProtocol::ReadProjection(
        LiveCoreDeploymentTest::RedeployProjection(1), TEXT("session-test"), State, Error) && State.Deployment.IsSet())) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Poses = {{TEXT("model-1"), FVector2D(7, 51), 123.5}};
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Public parameterized proposal"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("context"));
    TestTrue(TEXT("Prebattle fields and typed context only"), Payload->Values.Num() == 12 &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("redeploy_placement") &&
        Payload->GetStringField(TEXT("action_kind")) == TEXT("redeploy") &&
        Payload->GetStringField(TEXT("placement_kind")) == TEXT("redeploy") &&
        Payload->GetStringField(TEXT("setup_step")) == TEXT("redeploy_units") &&
        Payload->GetStringField(TEXT("source_rule_id")) == TEXT("core_rules:redeploy") &&
        Payload->GetArrayField(TEXT("model_placements")).Num() == 1 &&
        Context->Values.Num() == 3 && Context->GetStringField(TEXT("action_kind")) == TEXT("redeploy") &&
        Context->GetStringField(TEXT("source_rule_id")) == TEXT("core_rules:redeploy") &&
        !Context->GetBoolField(TEXT("is_attached_rules_unit")));
    Offer.SourceRuleId = TEXT("core_rules_deploy_armies");
    TestTrue(TEXT("Ordinary rule rejected"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.Members[0].PlacedPoseDigest.Reset();
    TestTrue(TEXT("Missing original rejected"), Encode().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutReserveOfferTest,
    "Warhammer.LiveCore.Unit.ScoutReserveSetup.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreScoutReserveOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    for (int32 Count = 1; Count <= 5; ++Count)
    {
        if (!TestTrue(TEXT("Complete Scout reserve squad"), Read(LiveCoreDeploymentTest::ScoutReserveProjection(Count)) &&
            State.Deployment.IsSet() && State.Deployment->Members.Num() == Count)) { return false; }
        const auto& Current = *State.Deployment;
        TestTrue(TEXT("Prebattle ground editor without tokens, finite buttons or paths"),
            State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
            State.UnplacedModelCount == Count && State.Models.IsEmpty() && Current.HasPlacementContext() &&
            Current.IsScoutReserveSetup() && Current.IsPrebattle() && !Current.IsRedeployment() &&
            !Current.IsPathMove() && !Current.IsMovementPlacement() && Current.ScoutDistanceInches == 0);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto& Member = Current.Members[Index];
            TestTrue(TEXT("Issued order, matching footprint and no placed start"), Member.ModelId.Equals(
                FString::Printf(TEXT("model-%d"), Count - Index), ESearchCase::CaseSensitive) &&
                Member.RadiusInches == Count - Index + 0.125 && Member.PlacedPoseDigest.IsEmpty());
        }
    }
    const auto Offer = *State.Deployment;
    const FString Original = LiveCoreDeploymentTest::ScoutReserveProjection(5);
    auto Withheld = [&](const FString& Body)
    {
        return Read(Body) && !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment;
    };
    TestTrue(TEXT("Empty and oversized squads withheld"), Withheld(LiveCoreDeploymentTest::ScoutReserveProjection(0)) &&
        Withheld(LiveCoreDeploymentTest::ScoutReserveProjection(6)));
    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Withheld(Changed));
    };
    Block(TEXT("submit_scout_reserve_setup"), TEXT("submit_scout_move"));
    Block(TEXT("resolve_prebattle_actions"), TEXT("redeploy_units"));
    Block(TEXT(R"("option_id":"submit_parameterized_payload")"), TEXT(R"("option_id":"other")"));
    Block(TEXT(R"(,"payload":{"submission_kind":"parameterized"})"), TEXT(""));
    Block(TEXT(R"("payload":{"submission_kind":"parameterized"})"), TEXT(R"("payload":{"submission_kind":"finite"})"));
    Block(TEXT(R"("interaction":)"), TEXT(R"("ignored":)"));
    Block(TEXT("interaction-descriptor-v2-variants"), TEXT("interaction-descriptor-v1"));
    Block(TEXT(R"("interaction_kind":"multi_model_placement")"), TEXT(R"("interaction_kind":"path_editor")"));
    Block(TEXT(R"("proposal_kind":"scout_reserve_setup","required_inputs")"), TEXT(R"("proposal_kind":"scout_move","required_inputs")"));
    Block(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["other"])"));
    Block(TEXT(R"("candidate_option_ids":["submit_parameterized_payload"])"), TEXT(R"("candidate_option_ids":["other"])"));
    Block(TEXT(R"("exact_model_count":5)"), TEXT(R"("exact_model_count":null)"));
    Block(TEXT(R"("exact_model_count":5,)"), TEXT(R"("exact_model_count":4,)"));
    Block(TEXT(R"("minimum_selections":5)"), TEXT(R"("minimum_selections":4)"));
    Block(TEXT(R"("maximum_selections":5)"), TEXT(R"("maximum_selections":6)"));
    Block(TEXT(R"("maximum_distance_in":null)"), TEXT(R"("maximum_distance_in":6)"));
    Block(TEXT(R"("minimum_enemy_distance_in":null)"), TEXT(R"("minimum_enemy_distance_in":9)"));
    Block(TEXT(R"("may_enter_engagement_range":null)"), TEXT(R"("may_enter_engagement_range":false)"));
    Block(TEXT(R"("placement_kinds":["strategic_reserves"])"), TEXT(R"("placement_kinds":["redeploy"])"));
    Block(TEXT("parameterized-submission.schema.json"), TEXT("finite-submission.schema.json"));
    Block(TEXT(R"(#/$defs/prebattle_placement",)"), TEXT(R"(#/$defs/generic_placement",)"));
    Block(TEXT(R"("submission_variants":)"), TEXT(R"("ignored_variants":)"));
    Block(TEXT(R"("variant_id":"scout_reserve_setup")"), TEXT(R"("variant_id":"scout_move")"));
    Block(TEXT(R"("required_inputs":["model_poses"],"variant_id")"), TEXT(R"("required_inputs":["model_paths"],"variant_id")"));
    Block(TEXT(R"(#/$defs/prebattle_placement"}])"), TEXT(R"(#/$defs/generic_placement"}])"));
    Block(TEXT("choice-1"), TEXT("request-1"));
    Block(TEXT("result-1"), TEXT(" "));
    Block(TEXT("rules-1"), TEXT(" "));
    Block(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT("core_rules:scouts"), TEXT("core_rules:redeploy"));
    Block(TEXT(R"("action_kind":"scout_reserve_setup"})"), TEXT(R"("action_kind":"scout_move"})"));
    Block(TEXT(R"("proposal_kind":"scout_reserve_setup")"), TEXT(R"("proposal_kind":"strategic_reserves_placement")"));
    Block(TEXT(R"("action_kind":"scout_reserve_setup")"), TEXT(R"("action_kind":"scout_move")"));
    Block(TEXT(R"("placement_kind":"strategic_reserves")"), TEXT(R"("placement_kind":"redeploy")"));
    Block(TEXT(R"("scout_distance_inches":null)"), TEXT(R"("scout_distance_inches":6)"));
    Block(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Block(TEXT(R"("is_attached_rules_unit":false,)"), TEXT(R"("is_attached_rules_unit":false,"extra":true,)"));
    Block(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","leader"])"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","MODEL-1")"));
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":"other")"));
    Block(TEXT(R"("model_instance_id":"model-1")"), TEXT(R"("model_instance_id":"model-1","split_origin":{})"));
    Block(TEXT(R"("state":"reserves")"), TEXT(R"("state":"undeployed")"));
    Block(TEXT(R"("state":"reserves","pose":null)"), LiveCoreDeploymentTest::PlacedGroundModel);
    Block(TEXT(R"("pose":null)"), TEXT(R"("pose":{"position":{"x_inches":2,"y_inches":3,"z_inches":0},"facing_degrees":90})"));
    Block(TEXT(R"("reserve_kind":"strategic_reserves")"), TEXT(R"("reserve_kind":"deep_strike")"));
    Block(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"carrier")"));

    FString Divergent = Original;
    const int32 LastResult = Original.Find(TEXT("result-1"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (LastResult == INDEX_NONE) { return false; }
    Divergent[LastResult] = TEXT('R');
    TestTrue(TEXT("Mismatched pending proposal withheld"), Withheld(Divergent));
    TestTrue(TEXT("Identical snapshot matches"), Read(Original) && State.Deployment.IsSet() && Offer.Matches(*State.Deployment));
    TestTrue(TEXT("New request invalidates the old draft"),
        Read(Original.Replace(TEXT("request-1"), TEXT("request-2"))) && State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("New source result invalidates the old draft at the same revision"),
        Read(Original.Replace(TEXT("result-1"), TEXT("result-2"))) && State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("Reordered offer invalidates the old draft"),
        Read(Original.Replace(TEXT(R"("model-2","model-1")"), TEXT(R"("model-1","model-2")"))) &&
        State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutReserveEnvelopeTest,
    "Warhammer.LiveCore.Unit.ScoutReserveSetup.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreScoutReserveEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!TestTrue(TEXT("Synthetic reserve offer"), LiveCoreProtocol::ReadProjection(
        LiveCoreDeploymentTest::ScoutReserveProjection(5), TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")) &&
        State.Deployment.IsSet() && State.Deployment->Members.Num() == 5)) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Reviewed = {
        {TEXT("model-5"), FVector2D(6, 50), 0}, {TEXT("model-4"), FVector2D(6, 51.8), 45},
        {TEXT("model-3"), FVector2D(6, 53.6), 90}, {TEXT("model-2"), FVector2D(7.8, 50), 180},
        {TEXT("model-1"), FVector2D(7.8, 51.8), 359.875}
    };
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Reviewed); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("One public placement command"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    TestTrue(TEXT("Binds current session, command, request and revision"),
        Envelope.SessionId.Equals(TEXT("session-test"), ESearchCase::CaseSensitive) && Envelope.ExpectedSessionRevision == 29 &&
        Envelope.CommandId.Equals(TEXT("cmd"), ESearchCase::CaseSensitive) &&
        Envelope.RequestId.IsSet() && Envelope.RequestId->Equals(TEXT("request-1"), ESearchCase::CaseSensitive) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive));
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("context"));
    TestTrue(TEXT("Exact prebattle placement fields without witness, distance or battle arrival"),
        Payload->Values.Num() == 12 && !Payload->HasField(TEXT("witness")) &&
        !Payload->HasField(TEXT("scout_distance_inches")) && !Payload->HasField(TEXT("attempted_placement")) &&
        Payload->GetStringField(TEXT("proposal_request_id")).Equals(TEXT("request-1"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("proposal_kind")).Equals(TEXT("scout_reserve_setup"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("game_id")).Equals(TEXT("game-1"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("ruleset_descriptor_hash")).Equals(TEXT("rules-1"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("setup_step")).Equals(TEXT("resolve_prebattle_actions"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("player_id")).Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("unit-1"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("placement_kind")).Equals(TEXT("strategic_reserves"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("action_kind")).Equals(TEXT("scout_reserve_setup"), ESearchCase::CaseSensitive) &&
        Payload->GetStringField(TEXT("source_rule_id")).Equals(TEXT("core_rules:scouts"), ESearchCase::CaseSensitive) &&
        Context->Values.Num() == 3 && !Context->GetBoolField(TEXT("is_attached_rules_unit")) &&
        Context->GetStringField(TEXT("action_kind")).Equals(TEXT("scout_reserve_setup"), ESearchCase::CaseSensitive) &&
        Context->GetStringField(TEXT("source_rule_id")).Equals(TEXT("core_rules:scouts"), ESearchCase::CaseSensitive));
    const auto& Rows = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestEqual(TEXT("All reviewed poses"), Rows.Num(), Reviewed.Num())) { return false; }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const auto& Expected = Reviewed[Index];
        const auto Row = Rows[Index]->AsObject();
        const auto Pose = Row->GetObjectField(TEXT("pose"));
        const auto Point = Pose->GetObjectField(TEXT("position"));
        TestTrue(TEXT("One ground pose per issued model in order"), Row->Values.Num() == 5 &&
            Row->GetStringField(TEXT("army_id")).Equals(TEXT("army-1"), ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("player_id")).Equals(TEXT("player-a"), ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("unit_instance_id")).Equals(TEXT("unit-1"), ESearchCase::CaseSensitive) &&
            Row->GetStringField(TEXT("model_instance_id")).Equals(Expected.ModelId, ESearchCase::CaseSensitive) &&
            Pose->Values.Num() == 2 && Point->GetNumberField(TEXT("x")) == Expected.PositionInches.X &&
            Point->GetNumberField(TEXT("y")) == Expected.PositionInches.Y && Point->GetNumberField(TEXT("z")) == 0 &&
            Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Expected.FacingDegrees);
    }
    Offer.SourceRuleId = TEXT("core_rules:redeploy");
    TestTrue(TEXT("Other source rejected"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.ScoutDistanceInches = 6;
    TestTrue(TEXT("Scout move distance rejected"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.Members.Last().PlacedPoseDigest = TEXT("placed");
    TestTrue(TEXT("A placed member invalidates the group"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Reviewed.Last().Waypoints.Add(FLiveCoreWaypoint{FVector2D(6, 51), 0});
    TestTrue(TEXT("Waypoint rejected"), Encode().IsEmpty());
    Reviewed.Last().Waypoints.Reset();
    Reviewed.Swap(0, 4);
    TestTrue(TEXT("Reordered poses rejected"), Encode().IsEmpty());
    Reviewed.Swap(0, 4);
    Reviewed.RemoveAt(4);
    TestTrue(TEXT("Incomplete squad rejected"), Encode().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutOfferTest, "Warhammer.LiveCore.Unit.Scout.Offer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreScoutOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    const FString Original = LiveCoreDeploymentTest::ScoutProjection(5);
    if (!TestTrue(TEXT("Standard Scout offer"), Read(Original) && State.Deployment.IsSet())) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("Exact ordered members with their own starts"), State.Options.IsEmpty() && State.Models.Num() == 5 &&
        Offer.IsScoutMove() && Offer.HasPlacementContext() && Offer.ScoutDistanceInches == 6 && Offer.Members.Num() == 5 &&
        Offer.Members[0].ModelId == TEXT("model-5") && Offer.Members[0].StartInches == FVector2D(2, 3) &&
        Offer.Members.Last().ModelId == TEXT("model-1") && Offer.Members.Last().StartFacingDegrees == 21.5);

    auto Block = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Read(Changed) &&
            !State.Deployment.IsSet() && State.Options.IsEmpty() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
    };
    Block(TEXT("submit_scout_move"), TEXT("submit_redeploy_placement"));
    Block(TEXT("resolve_prebattle_actions"), TEXT("redeploy_units"));
    Block(TEXT("core_rules:scouts"), TEXT("core_rules:redeploy"));
    Block(TEXT(R"("action_kind":"scout_move")"), TEXT(R"("action_kind":"dedicated_transport_scout_move")"));
    Block(TEXT(R"("proposal_kind":"scout_move")"), TEXT(R"("proposal_kind":"scout_reserve_setup")"));
    Block(TEXT(R"("placement_kind":null)"), TEXT(R"("placement_kind":"redeploy")"));
    Block(TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":null)"));
    Block(TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":"6")"));
    Block(TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":0)"));
    Block(TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":-1)"));
    Block(TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":6,"extra":true)"));
    Block(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Block(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Block(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"placed","split_origin":{})"));
    Block(TEXT(R"("state":"placed")"), TEXT(R"("state":"reserves")"));
    Block(TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2")"));
    Block(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","model-2")"));
    TestTrue(TEXT("Oversize unit withheld"), Read(LiveCoreDeploymentTest::ScoutProjection(6)) &&
        !State.Deployment.IsSet() && State.Options.IsEmpty());
    TestTrue(TEXT("Different starting pose invalidates the same-revision offer"), Read(Original.Replace(
        TEXT(R"("facing_degrees":21.5)"), TEXT(R"("facing_degrees":22)"))) &&
        State.Deployment.IsSet() && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("Distance follows the request and invalidates the old offer"), Read(Original.Replace(
        TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":4.75)"))) &&
        State.Deployment.IsSet() && State.Deployment->ScoutDistanceInches == 4.75 && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutEnvelopeTest, "Warhammer.LiveCore.Unit.Scout.Envelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreScoutEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    const FString Projection = LiveCoreDeploymentTest::ScoutProjection(2).Replace(
        TEXT(R"("scout_distance_inches":6)"), TEXT(R"("scout_distance_inches":4.75)"));
    if (!TestTrue(TEXT("Two-model Scout offer"), LiveCoreProtocol::ReadProjection(Projection, TEXT("session-test"),
        State, Error) && State.Deployment.IsSet() && State.Deployment->Members.Num() == 2)) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Ends = {
        {TEXT("model-2"), FVector2D(2, 3), 90},
        {TEXT("model-1"), FVector2D(10.125, 8.5), 359.875}
    };
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Ends); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Public Scout command"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("context"));
    TestTrue(TEXT("Issued Scout context without placement fields"), Payload->Values.Num() == 12 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == TEXT("request-1") &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("scout_move") &&
        Payload->GetStringField(TEXT("game_id")) == TEXT("game-1") &&
        Payload->GetStringField(TEXT("ruleset_descriptor_hash")) == TEXT("rules-1") &&
        Payload->GetStringField(TEXT("setup_step")) == TEXT("resolve_prebattle_actions") &&
        Payload->GetStringField(TEXT("player_id")) == TEXT("player-a") &&
        Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") &&
        Payload->GetStringField(TEXT("action_kind")) == TEXT("scout_move") &&
        Payload->GetStringField(TEXT("source_rule_id")) == TEXT("core_rules:scouts") &&
        Payload->GetNumberField(TEXT("scout_distance_inches")) == 4.75 &&
        Context->Values.Num() == 3 && Context->GetStringField(TEXT("action_kind")) == TEXT("scout_move") &&
        Context->GetStringField(TEXT("source_rule_id")) == TEXT("core_rules:scouts") &&
        !Context->GetBoolField(TEXT("is_attached_rules_unit")));
    const auto Witness = Payload->GetObjectField(TEXT("witness"));
    const auto& Paths = Witness->GetArrayField(TEXT("model_paths"));
    if (!TestTrue(TEXT("Every model, including stationary"), Witness->Values.Num() == 1 && Paths.Num() == 2)) { return false; }
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        if (!TestTrue(TEXT("Only the start and end in issued order"), Path->Values.Num() == 2 &&
            Path->GetStringField(TEXT("model_id")) == Ends[Index].ModelId && Poses.Num() == 2)) { return false; }
        auto CheckPose = [&](int32 At, FVector2D XY, double Facing)
        {
            const auto Pose = Poses[At]->AsObject();
            const auto Point = Pose->GetObjectField(TEXT("position"));
            TestTrue(TEXT("Exact ground pose"), Point->GetNumberField(TEXT("x")) == XY.X &&
                Point->GetNumberField(TEXT("y")) == XY.Y && Point->GetNumberField(TEXT("z")) == 0 &&
                Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Facing);
        };
        CheckPose(0, Index == 0 ? FVector2D(2, 3) : FVector2D(9.123456789012345, 7.25), Index == 0 ? 90 : 21.5);
        CheckPose(1, Ends[Index].PositionInches, Ends[Index].FacingDegrees);
    }
    Ends.Swap(0, 1);
    TestTrue(TEXT("Reordered endpoints rejected"), Encode().IsEmpty());
    Ends.Swap(0, 1);
    Offer.Members[0].StartInches.X += 0.25;
    TestFalse(TEXT("Typed start drift"), Offer.Matches(*State.Deployment));
    Offer = *State.Deployment;
    Offer.Members[0].StartFacingDegrees += 1;
    TestFalse(TEXT("Typed start facing drift"), Offer.Matches(*State.Deployment));
    Offer = *State.Deployment;
    Offer.ScoutDistanceInches = 0;
    TestTrue(TEXT("Invalid distance rejected"), !Offer.Matches(*State.Deployment) && Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.Members[0].PlacedPoseDigest.Reset();
    TestTrue(TEXT("Missing original pose rejected"), Encode().IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutWaypointEnvelopeTest,
    "Warhammer.LiveCore.Unit.Scout.Waypoints", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreScoutWaypointEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    auto ReadOffer = [&](const FString& Projection)
    {
        return LiveCoreProtocol::ReadProjection(Projection, TEXT("session-test"), State, Error) &&
            State.Deployment.IsSet() && State.Deployment->Members.Num() == 2;
    };
    if (!TestTrue(TEXT("Scout offer"), ReadOffer(LiveCoreDeploymentTest::ScoutProjection(2)))) { return false; }
    TArray<FLiveCoreDeploymentPose> Ends = {
        {TEXT("model-2"), FVector2D(5, 4), 0},
        {TEXT("model-1"), FVector2D(10.125, 8.5), 359.875}
    };
    Ends[0].Waypoints = {{FVector2D(4.123456789012345, 2.5), 31.25}, {FVector2D(3, 3.75), 278.125}};
    auto& Route = Ends[1].Waypoints;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        Route.Add(FLiveCoreWaypoint{FVector2D(9.25 + Index * 0.125, 7.5 + Index * 0.125), 45.0 * Index});
    }
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(*State.Deployment, TEXT("cmd"), Ends); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Eight intermediate poses per model allowed"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Paths = Payload->GetObjectField(TEXT("witness"))->GetArrayField(TEXT("model_paths"));
    if (!TestEqual(TEXT("One path per model"), Paths.Num(), Ends.Num())) { return false; }
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        const auto& Member = State.Deployment->Members[Index];
        const auto& End = Ends[Index];
        const auto Path = Paths[Index]->AsObject();
        const auto& Poses = Path->GetArrayField(TEXT("poses"));
        if (!TestTrue(TEXT("Exact model and path size"), Path->Values.Num() == 2 &&
            Path->GetStringField(TEXT("model_id")).Equals(End.ModelId, ESearchCase::CaseSensitive) &&
            Poses.Num() == End.Waypoints.Num() + 2)) { return false; }
        auto CheckPose = [&](int32 At, const FVector2D& XY, double Facing)
        {
            const auto Pose = Poses[At]->AsObject();
            const auto Point = Pose->GetObjectField(TEXT("position"));
            TestTrue(TEXT("Unrounded ground coordinates and facing in path order"), Pose->Values.Num() == 2 &&
                Point->GetNumberField(TEXT("x")) == XY.X && Point->GetNumberField(TEXT("y")) == XY.Y &&
                Point->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Facing);
        };
        CheckPose(0, Member.StartInches, Member.StartFacingDegrees);
        for (int32 At = 0; At < End.Waypoints.Num(); ++At)
        {
            CheckPose(At + 1, End.Waypoints[At].PositionInches, End.Waypoints[At].FacingDegrees);
        }
        CheckPose(Poses.Num() - 1, End.PositionInches, End.FacingDegrees);
    }

    Route.AddDefaulted();
    TestTrue(TEXT("Ninth waypoint rejected"), Encode().IsEmpty());
    Route.Pop();
    const auto Valid = Route.Last();
    auto Block = [&](const TCHAR* Label)
    {
        TestTrue(Label, Encode().IsEmpty());
        Route.Last() = Valid;
    };
    Route.Last().PositionInches.X = std::numeric_limits<double>::quiet_NaN(); Block(TEXT("Nonfinite waypoint X"));
    Route.Last().PositionInches.Y = std::numeric_limits<double>::infinity(); Block(TEXT("Nonfinite waypoint Y"));
    Route.Last().PositionInches.X = -1000001; Block(TEXT("Waypoint X outside numeric range"));
    Route.Last().PositionInches.Y = 1000001; Block(TEXT("Waypoint Y outside numeric range"));
    Route.Last().FacingDegrees = std::numeric_limits<double>::quiet_NaN(); Block(TEXT("Nonfinite waypoint facing"));
    Route.Last().FacingDegrees = -1; Block(TEXT("Negative waypoint facing"));
    Route.Last().FacingDegrees = 360; Block(TEXT("Waypoint facing at upper bound"));
    TestTrue(TEXT("Deployment cannot discard waypoints"), ReadOffer(LiveCoreDeploymentTest::Projection(2)) && Encode().IsEmpty());
    TestTrue(TEXT("Redeployment cannot discard waypoints"), ReadOffer(LiveCoreDeploymentTest::RedeployProjection(2)) && Encode().IsEmpty());
    return true;
}

namespace LiveCoreDeploymentTest
{
FString RectangleDeployment(int32 Count = 1)
{
    FString Body = Projection(Count);
    Body.ReplaceInline(TEXT(R"("battlefield_view":{)"), TEXT(R"(
        "battlefield_state":{"battlefield_id":"field-1","battlefield_width_inches":44,"battlefield_depth_inches":60},
        "battlefield_view":{"battlefield_id":"field-1","schema_version":"battlefield-view-v5-rules-unit-membership",
        "coordinate_spec_version":"battlefield-coordinate-v1",)"));
    Body.ReplaceInline(TEXT(R"("bounds":{)"), TEXT(R"("bounds":{"min_z_inches":0,)"));
    Body.ReplaceInline(TEXT(R"("deployment_zones":)"), TEXT(R"("battlefield_width_inches":44,"battlefield_depth_inches":60,
        "deployment_zones":)"));
    Body.ReplaceInline(TEXT(R"({"x":1.0000000000000002,"y":2})"), TEXT(R"({"x":0,"y":0},{"x":8,"y":0},{"x":8,"y":60},{"x":0,"y":60})"));
    Body.ReplaceInline(TEXT(R"("authoritative":{)"), TEXT(R"("authoritative":{"deployment_zones_by_id":{
        "zone-1":{"entity_kind":"deployment_zone","deployment_zone_id":"zone-1","owner_player_id":"player-a",
        "shape":{"circle_cutouts":[],"polygon_cutouts":[],"polygons":[[{"x_inches":0,"y_inches":0},
        {"x_inches":8,"y_inches":0},{"x_inches":8,"y_inches":60},{"x_inches":0,"y_inches":60}]]}}},)"));
    Body.ReplaceInline(TEXT(R"("session_id":"session-test")"), TEXT(R"("session_id":"session-test","game_id":"game-1")"));
    Body.ReplaceInline(TEXT(R"("coordinate_space":)"), TEXT(R"("interaction":{"request_id":"request-1",
        "selected_or_acting_entity_ids":["unit-1"],"legal_candidate_refs":[]},"coordinate_space":)"));
    Body.ReplaceInline(TEXT(R"("state":"undeployed")"), TEXT(R"("state":"undeployed",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":null})"));
    Body.ReplaceInline(TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.125})"),
        RectangleSupport);
    Body.ReplaceInline(TEXT(R"("label":"Submit"}])"), TEXT(R"("label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
        "interaction":{
            "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"multi_model_placement",
            "proposal_kind":"deployment_placement","required_inputs":["model_poses"],
            "selected_entity_ids":["unit-1"],"submission_kind":"parameterized",
            "display_hints":{"confirm_label":"Submit Placement","decline_label":null},
            "constraints":{
                "candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                "exact_model_count":$count,"maximum_distance_in":null,"maximum_selections":$count,
                "minimum_enemy_distance_in":null,"minimum_selections":$count,"may_enter_engagement_range":null,
                "must_preserve_coherency":true,"placement_kinds":["deployment"],
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/deployment_placement",
                "submission_schema_ref":"parameterized-submission.schema.json"
            },
            "submission_variants":[{"display_label":"Submit Placement","interaction_kind":"multi_model_placement",
                "required_inputs":["model_poses"],"variant_id":"deployment_placement",
                "proposal_schema_ref":"proposal-payload.schema.json#/$defs/deployment_placement"}]
        })"));
    Body.ReplaceInline(TEXT("$count"), *FString::FromInt(Count));
    return Body;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreEllipticalEditorsTest,
    "Warhammer.LiveCore.Unit.Inspection.EllipticalEditors", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreEllipticalEditorsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    constexpr const TCHAR* Ellipse = TEXT(R"({"kind":"ellipse","center":{"x_inches":0,"y_inches":0},
        "length_inches":4.75,"width_inches":3.625,"rotation_degrees":0,"radius_inches":null,"vertices":[]})");
    constexpr const TCHAR* Member = TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.125})");
    constexpr const TCHAR* Carrier = TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":1.75})");
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Wire)
    { return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    auto Check = [&](const TCHAR* Label, const FString& Original, const TCHAR* Support, int32 Placed, int32 Unplaced)
    {
        const FString Changed = Original.Replace(Support, Ellipse, ESearchCase::CaseSensitive);
        TestTrue(Label, Read(Original) && State.Deployment && Changed != Original && Read(Changed) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            !State.Deployment && State.Options.IsEmpty() && State.Models.Num() == Placed &&
            State.UnplacedModelCount == Unplaced && (Placed == 0 || State.Models.ContainsByPredicate(
                [](const FLiveCoreModel& Model) { return Model.Ellipse.IsSet(); })));
    };
    Check(TEXT("No elliptical member in a group"), Projection(2), Member, 0, 2);
    Check(TEXT("No single Normal Move without board binding"), NormalProjection(1), Member, 1, 0);
    Check(TEXT("No single Advance without board binding"), AdvanceProjection(1), Member, 1, 0);
    Check(TEXT("No single Scout move"), ScoutProjection(1), Member, 1, 0);
    Check(TEXT("No partial Normal Move"), NormalProjection(5), Member, 5, 0);
    Check(TEXT("No partial redeployment"), RedeployProjection(5), Member, 5, 0);
    Check(TEXT("No Scout path"), ScoutProjection(5), Member, 5, 0);
    Check(TEXT("No Advance path"), AdvanceProjection(5), Member, 5, 0);
    Check(TEXT("No elliptical carrier"), DisembarkProjection(1, ELiveCoreGroundAction::TacticalDisembark), Carrier, 1, 1);
    return true;
}

namespace LiveCoreDeploymentTest
{
// Reuse the complete single-component setup request and board. Keep the
// support's local angle different from the editable model facing.
FString EllipticalDeployment(int32 Count = 1)
{
    return RectangleDeployment(Count).Replace(RectangleSupport,
        TEXT(R"({"kind":"ellipse","center":{"x_inches":0,"y_inches":0},
        "length_inches":4.75,"width_inches":3.625,"rotation_degrees":17.5,"radius_inches":null,"vertices":[]})"),
        ESearchCase::CaseSensitive);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalDeployOfferTest,
    "Warhammer.LiveCore.Unit.Deployment.EllipticalOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreOvalDeployOfferTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeploymentTest;
    FLiveCoreState State;
    FString Error;
    const auto Original = EllipticalDeployment();
    auto Read = [&](const FString& Wire)
    { return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    TestTrue(TEXT("Authenticated game required"), LiveCoreProtocol::ReadProjection(
        Original, TEXT("session-test"), State, Error) && !State.Deployment && State.Options.IsEmpty());
    if (!TestTrue(TEXT("Only one ordinary unplaced ellipse"), Read(Original) && State.Deployment &&
        State.Deployment->IsEllipticalDeployment() && !State.Deployment->IsRectangularDeployment() &&
        State.Deployment->HasPlacementContext() && State.Models.IsEmpty() && State.UnplacedModelCount == 1 &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty())) { return false; }
    const auto Offer = *State.Deployment;
    const auto& Member = Offer.Members[0];
    TestTrue(TEXT("No invented start, radius, rectangle or path"),
        !Offer.OrdinaryBoardDigest.IsEmpty() && !Offer.IsPathMove() && !Offer.SupportsWaypoints() &&
        Member.ModelId == TEXT("model-1") && Member.PlacedPoseDigest.IsEmpty() && Member.HasSupport() &&
        !Member.Rectangle && Member.RadiusInches == 0.0 && *Member.Ellipse == FLiveCoreEllipse{4.75, 3.625, 17.5});
    auto Reject = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, !Changed.Equals(Original, ESearchCase::CaseSensitive) && Read(Changed) &&
            !State.Deployment && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
            State.Models.IsEmpty() && State.UnplacedModelCount == 1);
    };
    Reject(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test")"));
    Reject(TEXT(R"("interaction":{"request_id":"request-1")"), TEXT(R"("interaction":{"request_id":"other")"));
    Reject(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["other"])"));
    Reject(TEXT(R"("exact_model_count":1)"), TEXT(R"("exact_model_count":2)"));
    Reject(TEXT(R"("battlefield_state":{"battlefield_id":"field-1")"), TEXT(R"("battlefield_state":{"battlefield_id":"other")"));
    Reject(TEXT(R"("x_inches":8)"), TEXT(R"("x_inches":9)"));
    Reject(TEXT(R"("circle_cutouts":[])"), TEXT(R"("circle_cutouts":[{}])"));
    Reject(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Reject(TEXT(R"("state":"undeployed")"), TEXT(R"("state":"undeployed","split_origin":{})"));
    Reject(TEXT(R"("pose":null)"), TEXT(R"("pose":{"position":{"x_inches":2,"y_inches":3,"z_inches":0},"facing_degrees":0})"));
    Reject(TEXT(R"("reserve_kind":null)"), TEXT(R"("reserve_kind":"reserves")"));
    Reject(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"other")"));
    Reject(TEXT(R"("kind":"ellipse")"), TEXT(R"("kind":"Ellipse")"));
    Reject(TEXT(R"("center":{"x_inches":0)"), TEXT(R"("center":{"x_inches":1)"));
    Reject(TEXT(R"("length_inches":4.75)"), TEXT(R"("length_inches":0)"));
    Reject(TEXT(R"("length_inches":4.75)"), TEXT(R"("length_inches":3)"));
    Reject(TEXT(R"("width_inches":3.625)"), TEXT(R"("width_inches":-2)"));
    Reject(TEXT(R"("rotation_degrees":17.5)"), TEXT(R"("rotation_degrees":360)"));
    Reject(TEXT(R"("radius_inches":null)"), TEXT(R"("radius_inches":2)"));
    Reject(TEXT(R"("vertices":[])"), TEXT(R"("vertices":[{}])"));
    const auto Mixed = EllipticalDeployment(2);
    TestTrue(TEXT("No partial editor for an ellipse and circle"), Read(Mixed) && !State.Deployment &&
        State.UnplacedModelCount == 2 && State.Options.IsEmpty());
    const auto Pair = Mixed
        .Replace(TEXT(R"("kind":"circle","length_inches":null,"width_inches":null)"),
            TEXT(R"("kind":"ellipse","length_inches":4,"width_inches":3)"))
        .Replace(TEXT(R"("radius_inches":2.125)"), TEXT(R"("radius_inches":null)"));
    TestTrue(TEXT("Two ellipses have no partial editor"), !Pair.Contains(TEXT(R"("kind":"circle")")) &&
        Read(Pair) && !State.Deployment && State.UnplacedModelCount == 2 && State.Options.IsEmpty());
    TestTrue(TEXT("A changed public board invalidates review"), Read(Original.Replace(TEXT("field-1"), TEXT("field-2"))) &&
        State.Deployment && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("Local rotation changes without a new proposal"), Read(Original.Replace(TEXT("17.5"), TEXT("30"))) &&
        State.Deployment && State.Deployment->IsEllipticalDeployment() &&
        State.Deployment->ProposalDigest == Offer.ProposalDigest &&
        State.Deployment->Members[0].Ellipse->RotationDegrees == 30 && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOvalDeployEnvelopeTest,
    "Warhammer.LiveCore.Unit.Deployment.EllipticalEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreOvalDeployEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    using namespace Warhammer::LiveCore;
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-test");
    FString Error;
    if (!TestTrue(TEXT("Elliptical offer"), LiveCoreProtocol::ReadProjection(LiveCoreDeploymentTest::EllipticalDeployment(),
        TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")) &&
        State.Deployment && State.Deployment->IsEllipticalDeployment())) { return false; }
    auto Offer = *State.Deployment;
    FDeploymentDraft Draft;
    FDeploymentAim Aim;
    TArray<FDeploymentRow> Rows = {{TEXT("model-1"), TEXT(""), TEXT(""), TEXT("180")}};
    if (!TestTrue(TEXT("Pick ground, preserve facing and review locally"),
        !Aim.Arm(State, 0, 0) && Aim.Arm(State, 0) && Aim.Apply(State, FVector2D(40, 57.4), Rows) &&
        Draft.Review(Offer, Rows) && Draft.Offer && Draft.Offer->Matches(Offer) &&
        Draft.Poses.Num() == 1 && State.Models.IsEmpty() && State.AcceptedActionCount == 0)) { return false; }
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Draft.Poses); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Ordinary placement envelope"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Placements = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestEqual(TEXT("One placement"), Placements.Num(), 1)) { return false; }
    const auto Row = Placements[0]->AsObject();
    const auto Pose = Row->GetObjectField(TEXT("pose"));
    const auto Point = Pose->GetObjectField(TEXT("position"));
    TestTrue(TEXT("Original identities, ground coordinates and model facing without local rotation or shape"),
        Envelope.ExpectedSessionRevision == Offer.Revision && Envelope.RequestId && *Envelope.RequestId == Offer.RequestId &&
        Payload->Values.Num() == 10 && !Payload->HasField(TEXT("witness")) && Row->Values.Num() == 5 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == Offer.RequestId &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("deployment_placement") &&
        Payload->GetStringField(TEXT("game_id")) == Offer.GameId &&
        Payload->GetStringField(TEXT("ruleset_descriptor_hash")) == Offer.RulesetHash &&
        Payload->GetStringField(TEXT("placement_kind")) == TEXT("deployment") &&
        Payload->GetStringField(TEXT("setup_step")) == TEXT("deploy_armies") &&
        Payload->GetObjectField(TEXT("context"))->GetStringField(TEXT("source_rule_id")) == Offer.SourceRuleId &&
        Row->GetStringField(TEXT("army_id")) == Offer.ArmyId && Row->GetStringField(TEXT("player_id")) == Offer.PlayerId &&
        Row->GetStringField(TEXT("unit_instance_id")) == Offer.UnitId && Row->GetStringField(TEXT("model_instance_id")) == TEXT("model-1") &&
        Point->GetNumberField(TEXT("x")) == 40 && Point->GetNumberField(TEXT("y")) == 57.4 &&
        Point->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == 180);
    auto Block = [&](const TCHAR* Label)
    {
        FDeploymentDraft Invalid;
        TestTrue(Label, !Offer.HasPlacementContext() && !Offer.Matches(*Draft.Offer) &&
            Encode().IsEmpty() && !Invalid.Review(Offer, Rows));
        Offer = *State.Deployment;
    };
    Offer.OrdinaryBoardDigest.Reset(); Block(TEXT("Missing board"));
    Offer.Members[0].PlacedPoseDigest = TEXT("placed"); Block(TEXT("Not a replacement"));
    Offer.Members[0].RadiusInches = 1; Block(TEXT("Contradictory circle"));
    Offer.Members[0].Rectangle = FLiveCoreRectangle{4.75, 3.625, 17.5}; Block(TEXT("Contradictory rectangle"));
    Offer.Members[0].Ellipse->LengthInches = 0; Block(TEXT("Zero length"));
    Offer.Members[0].Ellipse->LengthInches = 3; Block(TEXT("Oval length below width"));
    Offer.Members[0].Ellipse->WidthInches = std::numeric_limits<double>::infinity(); Block(TEXT("Nonfinite width"));
    Offer.Members[0].Ellipse->RotationDegrees = 360; Block(TEXT("Invalid rotation"));
    Offer.Members[0].Ellipse->WidthInches += 0.25;
    TestFalse(TEXT("Member dimensions independently bind review"), Offer.Matches(*Draft.Offer));
    Offer = *State.Deployment;
    Draft.Poses[0].Waypoints.AddDefaulted();
    TestTrue(TEXT("No waypoint on a placement"), Encode().IsEmpty());
    Draft.Poses[0].Waypoints.Reset();
    Draft.Poses[0].ModelId = TEXT("MODEL-1");
    TestTrue(TEXT("Case-sensitive identity"), Encode().IsEmpty());
    Draft.OnSessionChanged(State);
    TestTrue(TEXT("Refresh retires the preview"), !Draft.Offer && Draft.Poses.IsEmpty() && Draft.Rows.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectDeployOfferTest,
    "Warhammer.LiveCore.Unit.Deployment.RectangularOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRectDeployOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    const FString Original = LiveCoreDeploymentTest::RectangleDeployment();
    auto Read = [&](const FString& Wire)
    { return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")); };
    TestTrue(TEXT("No metadata game"), LiveCoreProtocol::ReadProjection(Original, TEXT("session-test"), State, Error) &&
        !State.Deployment && State.Options.IsEmpty());
    if (!TestTrue(TEXT("One unplaced rectangle"), Read(Original) && State.Deployment &&
        State.Deployment->IsRectangularDeployment() && State.Deployment->HasPlacementContext() &&
        State.Models.IsEmpty() && State.UnplacedModelCount == 1 && State.Options.IsEmpty())) { return false; }
    const auto Offer = *State.Deployment;
    TestTrue(TEXT("No invented start or path"), !Offer.IsPathMove() && !Offer.SupportsWaypoints() &&
        Offer.Members[0].PlacedPoseDigest.IsEmpty() && Offer.Members[0].HasSupport() &&
        *Offer.Members[0].Rectangle == FLiveCoreRectangle{7.5, 5.0, 0.0} && !Offer.OrdinaryBoardDigest.IsEmpty());
    const auto Mixed = LiveCoreDeploymentTest::RectangleDeployment(2);
    const auto Both = Mixed.Replace(
        TEXT(R"({"kind":"circle","length_inches":null,"width_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0},"radius_inches":2.125})"),
        LiveCoreDeploymentTest::RectangleSupport, ESearchCase::CaseSensitive);
    TestTrue(TEXT("No mixed group"), Read(Mixed) && State.UnplacedModelCount == 2 && !State.Deployment && State.Options.IsEmpty());
    TestTrue(TEXT("No pair of rectangular vehicles"), Both != Mixed && Read(Both) &&
        State.UnplacedModelCount == 2 && !State.Deployment && State.Options.IsEmpty());
    auto Reject = [&](const TCHAR* Before, const TCHAR* After)
    {
        const auto Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, Changed != Original && (!Read(Changed) || (!State.Deployment && State.Options.IsEmpty())));
    };
    Reject(TEXT(R"("session_id":"session-test","game_id":"game-1")"), TEXT(R"("session_id":"session-test")"));
    Reject(TEXT(R"("interaction":{"request_id":"request-1")"), TEXT(R"("interaction":{"request_id":"other")"));
    Reject(TEXT(R"("selected_or_acting_entity_ids":["unit-1"])"), TEXT(R"("selected_or_acting_entity_ids":["other"])"));
    Reject(TEXT(R"("selected_entity_ids":["unit-1"])"), TEXT(R"("selected_entity_ids":["other"])"));
    Reject(TEXT(R"("exact_model_count":1)"), TEXT(R"("exact_model_count":2)"));
    Reject(TEXT(R"("legal_deployment_zones":[{)"), TEXT(R"("legal_deployment_zones":[{"extra":1,)"));
    Reject(TEXT(R"("submission_kind":"parameterized")"), TEXT(R"("submission_kind":"finite_option")"));
    Reject(TEXT("choice-1"), TEXT("result-1"));
    Reject(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Reject(TEXT(R"("reserve_kind":null)"), TEXT(R"("reserve_kind":"reserves")"));
    Reject(TEXT(R"("transport_unit_instance_id":null)"), TEXT(R"("transport_unit_instance_id":"other")"));
    Reject(TEXT(R"("state":"undeployed")"), TEXT(R"("state":"removed")"));
    Reject(TEXT(R"("center":{"x_inches":0)"), TEXT(R"("center":{"x_inches":1)"));
    Reject(TEXT(R"("length_inches":7.5)"), TEXT(R"("length_inches":0)"));
    Reject(TEXT(R"("battlefield_view":{"battlefield_id":"field-1",)"), TEXT(R"("battlefield_view":{)"));
    Reject(TEXT(R"("battlefield_state":{"battlefield_id":"field-1")"), TEXT(R"("battlefield_state":{"battlefield_id":"other")"));
    Reject(TEXT(R"("max_x_inches":44)"), TEXT(R"("max_x_inches":45)"));
    Reject(TEXT(R"("min_z_inches":0)"), TEXT(R"("min_z_inches":1)"));
    Reject(TEXT(R"("battlefield_depth_inches":60})"), TEXT(R"("battlefield_depth_inches":59})"));
    Reject(TEXT(R"("battlefield_width_inches":44,"battlefield_depth_inches":60,)"),
        TEXT(R"("battlefield_width_inches":43,"battlefield_depth_inches":60,)"));
    Reject(TEXT(R"("x_inches":8)"), TEXT(R"("x_inches":9)"));
    Reject(TEXT(R"("zone-1":{"entity_kind")"), TEXT(R"("other":{"entity_kind")"));
    Reject(TEXT(R"("deployment_zone_id":"zone-1","owner_player_id":"player-a")"),
        TEXT(R"("deployment_zone_id":"zone-1","owner_player_id":"player-b")"));
    Reject(TEXT(R"("circle_cutouts":[])"), TEXT(R"("circle_cutouts":[{}])"));
    const auto TooWide = Original.Replace(TEXT(R"("x":8)"), TEXT(R"("x":45)"))
        .Replace(TEXT(R"("x_inches":8)"), TEXT(R"("x_inches":45)"));
    TestTrue(TEXT("Zone exceeds both copies of the board width"),
        Read(TooWide) && !State.Deployment && State.Options.IsEmpty());
    const auto TooDeep = Original.Replace(TEXT(R"("y":60)"), TEXT(R"("y":61)"))
        .Replace(TEXT(R"("y_inches":60)"), TEXT(R"("y_inches":61)"));
    TestTrue(TEXT("Matching zone exceeds mission depth"),
        Read(TooDeep) && !State.Deployment && State.Options.IsEmpty());
    const auto Extra = Original.Replace(TEXT(R"("deployment_zones":[)"), TEXT(R"("deployment_zones":[
        {"deployment_zone_id":"zone-2","player_id":"$owner",
        "shape":{"cutouts":[],"polygons":[{"vertices":[{"x":38,"y":0},{"x":44,"y":0},{"x":44,"y":60},{"x":38,"y":60}]}]}},)"))
        .Replace(TEXT(R"("deployment_zones_by_id":{)"), TEXT(R"("deployment_zones_by_id":{
        "zone-2":{"entity_kind":"deployment_zone","deployment_zone_id":"zone-2","owner_player_id":"$owner",
        "shape":{"circle_cutouts":[],"polygon_cutouts":[],"polygons":[[{"x_inches":38,"y_inches":0},
        {"x_inches":44,"y_inches":0},{"x_inches":44,"y_inches":60},{"x_inches":38,"y_inches":60}]]}},)"));
    TestTrue(TEXT("Other player zone stays outside the legal set"),
        Read(Extra.Replace(TEXT("$owner"), TEXT("player-b"))) && State.Deployment && State.DeploymentZones);
    TestTrue(TEXT("No omitted actor zone"),
        Read(Extra.Replace(TEXT("$owner"), TEXT("player-a"))) && !State.Deployment && State.Options.IsEmpty());
    const auto Clockwise = Original.Replace(
        TEXT(R"({"x":0,"y":0},{"x":8,"y":0},{"x":8,"y":60},{"x":0,"y":60})"),
        TEXT(R"({"x":0,"y":60},{"x":8,"y":60},{"x":8,"y":0},{"x":0,"y":0})"));
    TestTrue(TEXT("Core reverses clockwise mission vertices for the board"), Clockwise != Original &&
        Read(Clockwise) && State.Deployment && State.Deployment->IsRectangularDeployment());
    const auto WrongOrder = Clockwise.Replace(
        TEXT(R"([{"x_inches":0,"y_inches":0},
        {"x_inches":8,"y_inches":0},{"x_inches":8,"y_inches":60},{"x_inches":0,"y_inches":60}])"),
        TEXT(R"([{"x_inches":0,"y_inches":60},{"x_inches":8,"y_inches":60},
        {"x_inches":8,"y_inches":0},{"x_inches":0,"y_inches":0}])"));
    TestTrue(TEXT("Board must use counter-clockwise order"), Read(WrongOrder) && !State.Deployment && State.Options.IsEmpty());
    const auto FlatZone = Original.Replace(TEXT(R"("x":8)"), TEXT(R"("x":0)"))
        .Replace(TEXT(R"("x_inches":8)"), TEXT(R"("x_inches":0)"));
    TestTrue(TEXT("Zero-area polygon"), Read(FlatZone) && !State.Deployment && State.Options.IsEmpty());
    TestTrue(TEXT("A consistent new board retires the reviewed offer"),
        Read(Original.Replace(TEXT("field-1"), TEXT("field-2"))) &&
        State.Deployment && !Offer.Matches(*State.Deployment));
    TestTrue(TEXT("Local rotation belongs to the support"),
        Read(Original.Replace(TEXT("rotation_degrees\":0"), TEXT("rotation_degrees\":90"))) &&
        State.Deployment && State.Deployment->IsRectangularDeployment() &&
        State.Deployment->Members[0].Rectangle->RotationDegrees == 90 && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRectDeployEnvelopeTest,
    "Warhammer.LiveCore.Unit.Deployment.RectangularEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreRectDeployEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!TestTrue(TEXT("Rectangular offer"), LiveCoreProtocol::ReadProjection(LiveCoreDeploymentTest::RectangleDeployment(),
        TEXT("session-test"), State, Error, TEXT("player-a"), TEXT("game-1")) && State.Deployment)) { return false; }
    auto Offer = *State.Deployment;
    TArray<FLiveCoreDeploymentPose> Poses = {{TEXT("model-1"), FVector2D(40, 57.4), 180}};
    auto Encode = [&]() { return LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("One placement envelope"), Boundary::ReadCommandEnvelope(
        Encode(), Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Placements = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestEqual(TEXT("Only the selected model"), Placements.Num(), 1)) { return false; }
    const auto Row = Placements[0]->AsObject();
    const auto Pose = Row->GetObjectField(TEXT("pose"));
    const auto Point = Pose->GetObjectField(TEXT("position"));
    TestTrue(TEXT("Reviewed ground pose, original identities and no witness"), Payload->Values.Num() == 10 &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("deployment_placement") && !Payload->HasField(TEXT("witness")) &&
        Payload->GetStringField(TEXT("proposal_request_id")) == Offer.RequestId && Envelope.ExpectedSessionRevision == 29 &&
        Payload->GetObjectField(TEXT("context"))->GetStringField(TEXT("source_rule_id")) == Offer.SourceRuleId &&
        Row->GetStringField(TEXT("army_id")) == Offer.ArmyId && Row->GetStringField(TEXT("player_id")) == Offer.PlayerId &&
        Row->GetStringField(TEXT("unit_instance_id")) == Offer.UnitId && Row->GetStringField(TEXT("model_instance_id")) == TEXT("model-1") &&
        Point->GetNumberField(TEXT("x")) == 40 && Point->GetNumberField(TEXT("y")) == 57.4 &&
        Point->GetNumberField(TEXT("z")) == 0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == 180);
    Poses[0].Waypoints.AddDefaulted();
    TestTrue(TEXT("No placement path"), Encode().IsEmpty());
    Poses[0].Waypoints.Reset();
    Offer.Members[0].PlacedPoseDigest = TEXT("already-placed");
    TestTrue(TEXT("No redeployment"), Encode().IsEmpty());
    Offer = *State.Deployment;
    Offer.OrdinaryBoardDigest.Reset();
    TestTrue(TEXT("No unbound placement"), Encode().IsEmpty() && !Offer.Matches(*State.Deployment));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentOfferTest, "Warhammer.LiveCore.Unit.DeploymentOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeploymentOfferTest::RunTest(const FString& Parameters)
{
    const FString Original = LiveCoreDeploymentTest::Projection(1);
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    if (!TestTrue(TEXT("Synthetic deployment request"), Read(Original) && State.Deployment.IsSet())) { return false; }
    const auto Offer = State.Deployment.GetValue();
    TestTrue(TEXT("Single deployment, no finite action or phantom pose"),
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Deployment && State.Options.IsEmpty() &&
        State.UnplacedModelCount == 1 && State.Models.IsEmpty() && Offer.Members.Num() == 1 && Offer.Members[0].RadiusInches == 1.125);
    auto Unsupported = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, Read(Changed) && State.Options.IsEmpty() && !State.Deployment.IsSet() &&
            State.DecisionPresentation != ELiveCoreDecisionPresentation::Deployment);
    };
    Unsupported(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
    Unsupported(TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Unsupported(TEXT(R"("army_id":"army-1","player_id":"player-a")"), TEXT(R"("army_id":"army-1","player_id":"player-b")"));
    Unsupported(TEXT(R"("rules_unit_instance_id":"unit-1")"), TEXT(R"("rules_unit_instance_id":"UNIT-1")"));
    Unsupported(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["other"])"));
    Unsupported(TEXT(R"("model_instance_ids":["model-1"])"), TEXT(R"("model_instance_ids":["model-1","model-2"])"));
    Unsupported(TEXT(R"("models_by_id":{)"), TEXT(R"("models_by_id":{
        "model-2":{"entity_kind":"model","model_instance_id":"model-2","owner_player_id":"player-a",
            "unit_instance_id":"unit-1","rules_unit_instance_id":"unit-1","state":"undeployed","pose":null},)"));
    Unsupported(TEXT(R"("state":"undeployed")"), TEXT(R"("state":"reserves")"));
    Unsupported(TEXT(R"("pose":null)"), TEXT(R"("pose":null,"split_origin":{})"));
    Unsupported(TEXT(R"("is_attached_rules_unit":false)"), TEXT(R"("is_attached_rules_unit":true)"));
    Unsupported(TEXT(R"("is_parameterized":true)"), TEXT(R"("is_parameterized":false)"));
    Unsupported(TEXT(R"("source_rule_id":)"), TEXT(R"("unexpected":true,"source_rule_id":)"));
    Unsupported(TEXT("submit_parameterized_payload"), TEXT("other"));
    Unsupported(TEXT("deployment_placement"), TEXT("movement"));
    Unsupported(TEXT("circle"), TEXT("ellipse"));
    Unsupported(TEXT(R"("x_inches":0)"), TEXT(R"("x_inches":1)"));

    FString Divergent = Original;
    const int32 LastRuleset = Divergent.Find(TEXT("rules-1"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
    if (!TestTrue(TEXT("Synthetic proposal has ruleset"), LastRuleset != INDEX_NONE)) { return false; }
    Divergent[LastRuleset] = TEXT('R');
    TestTrue(TEXT("Pending copies must agree exactly"), Read(Divergent) && !State.Deployment.IsSet());
    TestTrue(TEXT("Reordering object keys preserves identity"), Read(Original.Replace(
        TEXT(R"("mission_pack_id":"pack","source_id":"source")"), TEXT(R"("source_id":"source","mission_pack_id":"pack")"))) &&
        State.Deployment.IsSet() && Offer.Matches(State.Deployment.GetValue()));
    TestTrue(TEXT("Zone drift at full precision changes offer"), Read(Original.Replace(TEXT("1.0000000000000002"), TEXT("1.0000000000000004"))) &&
        State.Deployment.IsSet() && !Offer.Matches(State.Deployment.GetValue()));
    TestTrue(TEXT("Revision drift changes offer"), Read(Original.Replace(TEXT(R"("session_revision":29)"), TEXT(R"("session_revision":30)"))) &&
        State.Deployment.IsSet() && !Offer.Matches(State.Deployment.GetValue()));
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestFalse(TEXT("Invalidation clears offer"), State.Deployment.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentEnvelopeTest, "Warhammer.LiveCore.Unit.DeploymentEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeploymentEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    if (!TestTrue(TEXT("Synthetic offer"), LiveCoreProtocol::ReadProjection(
        LiveCoreDeploymentTest::Projection(1), TEXT("session-test"), State, Error) && State.Deployment.IsSet())) { return false; }
    auto Offer = State.Deployment.GetValue();
    const FVector2D Position(7.123456789012345, 57.25);
    TArray<FLiveCoreDeploymentPose> Poses = {{TEXT("model-1"), Position, 359.125}};
    const FString Body = LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses);
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Public v3 parameterized envelope"), Boundary::ReadCommandEnvelope(
        Body, Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    TestTrue(TEXT("Viewer request and revision"), Envelope.CommandId == TEXT("cmd") && Envelope.SessionId == TEXT("session-test") &&
        Envelope.ExpectedSessionRevision == 29 && Envelope.RequestId.IsSet() && Envelope.RequestId.GetValue() == TEXT("request-1") &&
        Envelope.ResultId.IsSet() && Envelope.ResultId.GetValue() == TEXT("cmd-result") && Envelope.SubmissionKind == TEXT("parameterized_payload"));
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("context"));
    TestTrue(TEXT("Only the typed proposal and replay context"), Payload->Values.Num() == 10 &&
        Payload->GetStringField(TEXT("proposal_request_id")) == TEXT("request-1") &&
        Payload->GetStringField(TEXT("proposal_kind")) == TEXT("deployment_placement") &&
        Payload->GetStringField(TEXT("game_id")) == TEXT("game-1") &&
        Payload->GetStringField(TEXT("ruleset_descriptor_hash")) == TEXT("rules-1") &&
        Payload->GetStringField(TEXT("setup_step")) == TEXT("deploy_armies") &&
        Payload->GetStringField(TEXT("player_id")) == TEXT("player-a") && Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") &&
        Payload->GetStringField(TEXT("placement_kind")) == TEXT("deployment") &&
        Context->Values.Num() == 2 && Context->GetStringField(TEXT("source_rule_id")) == TEXT("core_rules_deploy_armies") &&
        !Context->GetBoolField(TEXT("is_attached_rules_unit")));
    const auto& Placements = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestEqual(TEXT("One placement"), Placements.Num(), 1)) { return false; }
    const auto Placement = Placements[0]->AsObject();
    const auto Pose = Placement->GetObjectField(TEXT("pose"));
    const auto Point = Pose->GetObjectField(TEXT("position"));
    TestTrue(TEXT("Original IDs, ground pose and unrounded coordinates"), Placement->Values.Num() == 5 &&
        Placement->GetStringField(TEXT("army_id")) == TEXT("army-1") && Placement->GetStringField(TEXT("player_id")) == TEXT("player-a") &&
        Placement->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") && Placement->GetStringField(TEXT("model_instance_id")) == TEXT("model-1") &&
        Point->GetNumberField(TEXT("x")) == Position.X && Point->GetNumberField(TEXT("y")) == Position.Y && Point->GetNumberField(TEXT("z")) == 0.0 &&
        Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == 359.125);
    Poses[0].FacingDegrees = 360;
    TestTrue(TEXT("Invalid facing blocked"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses).IsEmpty());
    Poses[0].FacingDegrees = std::numeric_limits<double>::quiet_NaN();
    TestTrue(TEXT("Nonfinite facing blocked"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses).IsEmpty());
    Poses[0].FacingDegrees = 0;
    Offer.Revision = -1;
    TestTrue(TEXT("Missing revision blocked"), LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentGroupOfferTest,
    "Warhammer.LiveCore.Unit.Deployment.GroupOffer", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeploymentGroupOfferTest::RunTest(const FString& Parameters)
{
    FLiveCoreState State;
    FString Error;
    auto Read = [&](const FString& Body)
    { return LiveCoreProtocol::ReadProjection(Body, TEXT("session-test"), State, Error); };
    for (int32 Count = 0; Count <= 6; ++Count)
    {
        if (!TestTrue(TEXT("Valid viewer projection"), Read(LiveCoreDeploymentTest::Projection(Count)))) { return false; }
        TestTrue(TEXT("No finite action or committed token"), State.Options.IsEmpty() && State.Models.IsEmpty() &&
            State.UnplacedModelCount == Count);
        if (Count == 0 || Count == 6)
        {
            TestFalse(TEXT("Outside preview capacity"), State.Deployment.IsSet());
            continue;
        }
        if (!TestTrue(TEXT("Every requested row is editable"), State.Deployment.IsSet() &&
            State.Deployment->Members.Num() == Count)) { return false; }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto& Member = State.Deployment->Members[Index];
            TestTrue(TEXT("Proposal order and individual footprint"), Member.ModelId.Equals(
                FString::Printf(TEXT("model-%d"), Count - Index), ESearchCase::CaseSensitive) &&
                Member.RadiusInches == Count - Index + 0.125);
        }
    }

    const FString Original = LiveCoreDeploymentTest::Projection(5);
    auto Unsupported = [&](const TCHAR* Before, const TCHAR* After)
    {
        const FString Changed = Original.Replace(Before, After, ESearchCase::CaseSensitive);
        TestTrue(Before, Read(Changed) && State.Options.IsEmpty() && !State.Deployment.IsSet());
    };
    Unsupported(TEXT(R"("component_unit_instance_ids":["unit-1"])"), TEXT(R"("component_unit_instance_ids":["unit-1","unit-2"])"));
    Unsupported(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","model-2")"));
    Unsupported(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2")"));
    Unsupported(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","unknown")"));
    Unsupported(TEXT(R"("model-2","model-1")"), TEXT(R"("model-2","MODEL-1")"));
    Unsupported(TEXT(R"("model_instance_id":"model-1","owner_player_id":"player-a")"),
        TEXT(R"("model_instance_id":"model-1","owner_player_id":"player-b")"));
    Unsupported(TEXT(R"("radius_inches":1.125)"), TEXT(R"("radius_inches":0)"));
    Unsupported(TEXT(R"("model_instance_id":"model-1")"), TEXT(R"("model_instance_id":"model-1","split_origin":{})"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeploymentGroupEnvelopeTest,
    "Warhammer.LiveCore.Unit.Deployment.GroupEnvelope", LiveCoreDeploymentTest::ProtocolFlags)
bool FLiveCoreDeploymentGroupEnvelopeTest::RunTest(const FString& Parameters)
{
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    FString Error;
    const FString ProjectionB = LiveCoreDeploymentTest::Projection(5).Replace(TEXT("player-a"), TEXT("player-b"));
    if (!TestTrue(TEXT("Player B group"), LiveCoreProtocol::ReadProjection(ProjectionB, TEXT("session-test"),
        State, Error, TEXT("player-b")) && State.Deployment.IsSet() && State.Deployment->Members.Num() == 5)) { return false; }
    const auto& Offer = State.Deployment.GetValue();
    TArray<FLiveCoreDeploymentPose> Poses;
    for (int32 Index = 0; Index < 5; ++Index)
    {
        Poses.Add(FLiveCoreDeploymentPose{Offer.Members[Index].ModelId,
            FVector2D(3.123456789012345 + Index, 9.25 - Index), 45.125 * Index});
    }
    const FString Body = LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Poses);
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("One public command"), Boundary::ReadCommandEnvelope(
        Body, Envelope, ReadError, Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Placements = Payload->GetArrayField(TEXT("model_placements"));
    if (!TestEqual(TEXT("Complete unit"), Placements.Num(), Poses.Num())) { return false; }
    for (int32 Index = 0; Index < Poses.Num(); ++Index)
    {
        const auto& Expected = Poses[Index];
        const auto Placement = Placements[Index]->AsObject();
        const auto Pose = Placement->GetObjectField(TEXT("pose"));
        const auto Point = Pose->GetObjectField(TEXT("position"));
        TestTrue(TEXT("Each model retains its identity, position and facing"), Placement->Values.Num() == 5 &&
            Placement->GetStringField(TEXT("army_id")) == TEXT("army-1") && Placement->GetStringField(TEXT("player_id")) == TEXT("player-b") &&
            Placement->GetStringField(TEXT("unit_instance_id")) == TEXT("unit-1") &&
            Placement->GetStringField(TEXT("model_instance_id")).Equals(Expected.ModelId, ESearchCase::CaseSensitive) &&
            Point->GetNumberField(TEXT("x")) == Expected.PositionInches.X && Point->GetNumberField(TEXT("y")) == Expected.PositionInches.Y &&
            Point->GetNumberField(TEXT("z")) == 0.0 && Pose->GetObjectField(TEXT("facing"))->GetNumberField(TEXT("degrees")) == Expected.FacingDegrees);
    }
    auto Blocked = [&](const TCHAR* Label, const TArray<FLiveCoreDeploymentPose>& Invalid)
    { TestTrue(Label, LiveCoreProtocol::MakeDeploymentCommand(Offer, TEXT("cmd"), Invalid).IsEmpty()); };
    auto Changed = Poses;
    Changed.RemoveAt(4); Blocked(TEXT("Missing pose"), Changed);
    Changed = Poses; Changed.Add(FLiveCoreDeploymentPose{TEXT("extra"), FVector2D(9, 2), 0}); Blocked(TEXT("Extra pose"), Changed);
    Changed = Poses; Changed.Swap(0, 4); Blocked(TEXT("Reordered poses"), Changed);
    Changed = Poses; Changed.Last() = Poses[0]; Blocked(TEXT("Duplicate pose"), Changed);
    Changed = Poses; Changed.Last().ModelId = Poses.Last().ModelId.ToUpper(); Blocked(TEXT("Case drift"), Changed);
    Changed = Poses; Changed.Last().PositionInches.X = std::numeric_limits<double>::infinity(); Blocked(TEXT("Invalid coordinate"), Changed);
    Changed = Poses; Changed.Last().FacingDegrees = -1; Blocked(TEXT("Invalid last facing"), Changed);
    return true;
}

#endif
