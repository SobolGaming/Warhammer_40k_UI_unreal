#include "LiveCore/LiveCoreAttached495.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreSession.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreAttached495Test
{
using namespace LiveCoreAttached495;
namespace Wire = Warhammer::Migration::E01;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic player documents for the narrow reader. Each viewer has independent aliases,
// revision, cursor and projection hash. Only the catalog and setup constants are shared.
FString BindViewer(FString Body, bool bViewerB, bool bPlaced)
{
    Body.ReplaceInline(TEXT("@catalog"), TEXT(R"("catalog_id":"core-v2:chaos-daemons-monster-mash:2026-11-v995",
        "source_package_id":"data-package:core-v2-reviewed-app-mirror:reviewed-december-v1008-closed-faction-observations:app-data-1008-observed-2026-12-13")"));
    Body.ReplaceInline(TEXT("@identity"), TEXT(R"("session_id":"session-test","game_id":"game-test",
        "session_revision":@revision,"projection_state_hash":"@hash","event_cursor":"@cursor")"));
    Body.ReplaceInline(TEXT("@viewer"), bViewerB ? TEXT("player-b") : TEXT("player-a"));
    Body.ReplaceInline(TEXT("@revision"), bPlaced ? (bViewerB ? TEXT("81") : TEXT("93")) : (bViewerB ? TEXT("61") : TEXT("73")));
    Body.ReplaceInline(TEXT("@hash"), *FString::ChrN(64, bViewerB ? 'b' : 'a'));
    Body.ReplaceInline(TEXT("@cursor"), *FString::ChrN(64, bPlaced ? (bViewerB ? 'f' : 'e') : (bViewerB ? 'd' : 'c')));
    Body.ReplaceInline(TEXT("@request"), *FString::ChrN(64, bPlaced ? (bViewerB ? '8' : '7') : (bViewerB ? '2' : '1')));
    Body.ReplaceInline(TEXT("@window"), *FString::ChrN(64, bViewerB ? 'a' : 'b'));
    Body.ReplaceInline(TEXT("@selection"), *FString::ChrN(64, bViewerB ? '4' : '3'));
    Body.ReplaceInline(TEXT("@result"), *FString::ChrN(64, bViewerB ? '6' : '5'));
    Body.ReplaceInline(TEXT("@rules"), TEXT("da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"));
    Body.ReplaceInline(TEXT("@source"), TEXT("7026d2ec7a1b88fc4ddd6a7d0d3c1a272ab690d5574a580df347f5fa20842570"));
    return Body;
}

FString Metadata(bool bViewerB, bool bPlaced = false)
{
    FString Body = TEXT(R"({@identity,@catalog,"schema_version":"session-metadata-v47-contract",
        "server_contract_version":"49.5.0","engine_version":"0.1.0","session_state":"active",
        "engine_build_id":"warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326",
        "ruleset_id":{"game":"warhammer_40000","edition":"11e","version":"core-v2-phase14a-ca2026-27"},
        "ruleset_descriptor_hash":"@rules","source_hash":"@source","rules_overlay_ids":[],
        "last_activity_at":null,"terminal_reason":null,"created_at":"2026-12-01T00:00:00.000000Z",
        "visibility":{"role":"player","player_id":"@viewer","delay_revisions":0,
            "may_mutate_lifecycle":false,"may_submit_decision":true,"omniscient":false},
        "lifecycle_status":{"stage":"setup","status_kind":"waiting_for_decision","actor_id":"player-a",
            "pending_request_id":"view-request-@request","decision_type":"submit_deployment_placement","message":null,"payload":null}})");
    if (bPlaced)
    {
        Body.ReplaceInline(TEXT(R"("stage":"setup")"), TEXT(R"("stage":"battle")"));
        Body.ReplaceInline(TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"));
        Body.ReplaceInline(TEXT("submit_deployment_placement"), TEXT("resolve_sequencing_order"));
    }
    return BindViewer(MoveTemp(Body), bViewerB, bPlaced);
}

TArray<FLiveCoreDeploymentPose> ReviewedPoses(const FLiveCoreDeploymentRequest& Offer)
{
    TArray<FLiveCoreDeploymentPose> Poses;
    for (const auto& Member : Offer.Members)
    {
        const int32 Slot = Poses.Num();
        const double X = Slot == 10 ? 25.25 : 27.25 + Slot % 5;
        const double Y = Slot >= 5 && Slot < 10 ? 56.5 : 55.5;
        Poses.Add(FLiveCoreDeploymentPose{Member.ModelId, FVector2D(X, Y), Slot + 13.5});
    }
    return Poses;
}

void AddModels(FString& Body, bool bPlaced)
{
    TArray<FString> Members, Board, Display, PlacedGuards;
    // Reverse the map insertion order relative to the request and physical unit displays.
    for (int32 Index = 12; Index > 0; --Index)
    {
        const bool bDefender = Index == 12;
        const bool bLeader = Index == 11;
        const FString Id = bDefender ? TEXT("defender-1") : bLeader ? TEXT("leader-1") :
            FString::Printf(TEXT("circle-%d"), Index);
        if (Index <= 10) { Members.Insert(FString::Printf(TEXT(R"("%s")"), *Id), 0); }
        const TCHAR* Unit = bDefender ? TEXT("army-beta:defender") : bLeader ? TEXT("army-alpha:leader") : TEXT("army-alpha:guard");
        const TCHAR* RadiusX = bDefender ? TEXT("1.968503937007874") : bLeader ? TEXT("1.1811023622047245") : TEXT("0.4921259842519685");
        const TCHAR* RadiusY = bLeader ? TEXT("0.6988188976377954") : RadiusX;
        const TCHAR* Kind = bLeader ? TEXT("oval") : TEXT("circular");
        FString Shape = TEXT(R"({"center":{"x_inches":0,"y_inches":0},"rotation_degrees":0,"vertices":[],@dimensions})");
        Shape.ReplaceInline(TEXT("@dimensions"), bLeader ?
            TEXT(R"("kind":"ellipse","length_inches":2.362204724409449,"width_inches":1.3976377952755907,"radius_inches":null)") :
            TEXT(R"("kind":"circle","length_inches":null,"width_inches":null,"radius_inches":@radius)"));
        Shape.ReplaceInline(TEXT("@radius"), RadiusX);
        FString Pose = bDefender ? TEXT("@pose") : TEXT("null");
        if (bPlaced && !bDefender)
        {
            const int32 X = bLeader ? 25 : 27 + (Index - 1) % 5;
            const int32 Y = Index > 5 && !bLeader ? 56 : 55;
            Pose = FString::Printf(TEXT(R"({"position":{"x_inches":%d.25,"y_inches":%d.5,"z_inches":0},"facing_degrees":%d.5})"),
                X, Y, Index + 12);
            const FString Row = FString::Printf(TEXT(R"({@attack,"unit_instance_id":"%s","model_instance_id":"%s",
                "pose":{"position":{"x":%d.25,"y":%d.5,"z":0},"facing":{"degrees":%d.5}}})"), Unit, *Id, X, Y, Index + 12);
            if (bLeader) { Body.ReplaceInline(TEXT("@leadRow"), *Row); }
            else { PlacedGuards.Insert(Row, 0); }
        }
        Board.Add(FString::Printf(TEXT(R"("%s":{"entity_kind":"model","model_instance_id":"%s","unit_instance_id":"%s",
            "rules_unit_instance_id":"%s","owner_player_id":"%s","state":"%s","pose":%s,
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "geometry":{"measurement_basis":"base","measurement_shapes":[%s],"support_shape":%s}})"),
            *Id, *Id, Unit, bDefender ? Unit : TEXT("@group"), bDefender ? TEXT("player-b") : TEXT("player-a"),
            bDefender || bPlaced ? TEXT("placed") : TEXT("undeployed"), *Pose, *Shape, *Shape));
        const TCHAR* Sheet = bDefender ? TEXT("000001148") : bLeader ? TEXT("000001589") : TEXT("000001142");
        const TCHAR* Profile = bDefender ? TEXT("belakor-epic-hero") : bLeader ? TEXT("infernal-enrapturess") :
            Index == 1 ? TEXT("alluress") : TEXT("daemonettes");
        const int32 Wounds = bDefender ? 20 : bLeader ? 3 : 1;
        const TCHAR* Base = bLeader ? TEXT(R"("diameter_mm":null,"length_mm":60,"width_mm":35.5)") :
            bDefender ? TEXT(R"("diameter_mm":100,"length_mm":null,"width_mm":null)") :
            TEXT(R"("diameter_mm":25,"length_mm":null,"width_mm":null)");
        Display.Add(FString::Printf(TEXT(R"("%s":{@visible,"model_instance_id":"%s","unit_instance_id":"%s",
            "datasheet_id":"%s","model_profile_id":"%s:%s","starting_wounds":%d,"wounds_remaining":%d,
            "base_size":{"kind":"%s",%s},"geometry":{"footprint_kind":"%s","parts":[{"part_id":"base",
                "footprint_kind":"%s","offset_x_inches":0,"offset_y_inches":0,"radius_x_inches":%s,"radius_y_inches":%s}]}})"),
            *Id, *Id, Unit, Sheet, Sheet, Profile, Wounds, Wounds, Kind, Base, Kind, Kind, RadiusX, RadiusY));
    }
    Body.ReplaceInline(TEXT("@models"), *FString::Join(Board, TEXT(",")));
    Body.ReplaceInline(TEXT("@display"), *FString::Join(Display, TEXT(",")));
    Body.ReplaceInline(TEXT("@guards"), *FString::Join(Members, TEXT(",")));
    Body.ReplaceInline(TEXT("@guardRows"), *FString::Join(PlacedGuards, TEXT(",")));
    Body.ReplaceInline(TEXT("@attack"), TEXT(R"("army_id":"army-alpha","player_id":"player-a")"));
    Body.ReplaceInline(TEXT("@visible"), TEXT(R"("visible_status":"visible","redaction":{"hidden":false,"reason":null},
        "source_metadata":{@catalog})"));
    Body.ReplaceInline(TEXT("@pose"), TEXT(R"({"position":{"x_inches":40.8,"y_inches":2.4,"z_inches":0},"facing_degrees":0})"));
}

void AddRosters(FString& Body)
{
    Body.ReplaceInline(TEXT("@rosters"), TEXT(R"([
        {@roster,"army_id":"army-alpha","player_id":"player-a","force_disposition_id":"take-and-hold",
            "detachment_selection":{@faction,"detachment_ids":["daemonic-incursion"]},
            "unit_selections":[{"unit_selection_id":"leader","datasheet_id":"000001589",@equipment,
                "model_profile_selections":[{"model_profile_id":"000001589:infernal-enrapturess","model_count":1}]},
                {"unit_selection_id":"guard","datasheet_id":"000001142",@equipment,"model_profile_selections":[
                    {"model_profile_id":"000001142:alluress","model_count":1},{"model_profile_id":"000001142:daemonettes","model_count":9}]}],
            "unit_points":[{"unit_selection_id":"guard","points":90},{"unit_selection_id":"leader","points":60}],
            "warlord_selection":{"unit_selection_id":"leader","model_profile_id":"000001589:infernal-enrapturess","model_index":1,"source_id":"fixture"},
            "attachment_declarations":[{"source_unit_selection_id":"leader","bodyguard_unit_selection_id":"guard"}]},
        {@roster,"army_id":"army-beta","player_id":"player-b","force_disposition_id":"purge-the-foe",
            "detachment_selection":{@faction,"detachment_ids":["cavalcade-of-chaos","shadow-legion"]},
            "unit_selections":[{"unit_selection_id":"defender","datasheet_id":"000001148",@equipment,
                "model_profile_selections":[{"model_profile_id":"000001148:belakor-epic-hero","model_count":1}]}],
            "unit_points":[{"unit_selection_id":"defender","points":390}],
            "warlord_selection":{"unit_selection_id":"defender","model_profile_id":"000001148:belakor-epic-hero","model_index":1,"source_id":"fixture"},
            "attachment_declarations":[]}])"));
    Body.ReplaceInline(TEXT("@roster"), TEXT(R"(@book,"battle_size":"strike_force","points_source_package_id":"gw-11e-mfm-2026-12",
        "enhancement_assignments":[],"enhancement_point_values":[],"dedicated_transport_manifests":[])"));
    Body.ReplaceInline(TEXT("@faction"), TEXT(R"("faction_id":"chaos-daemons","enhancement_ids":[],"stratagem_ids":[])"));
    Body.ReplaceInline(TEXT("@equipment"), TEXT(R"("mustering_option_selections":[],"wargear_selections":[])"));
    Body.ReplaceInline(TEXT("@book"), TEXT(R"(@catalog,"ruleset_id":{"game":"warhammer_40000","edition":"11e",
        "version":"warhammer-40000-11th-chaos-daemons-roster-2026-07"})"));
}

FString SequencingDecision()
{
    FString Body = TEXT(R"("pending_proposal":null,
        "pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
        "request_id":"view-request-@request","actor_id":"player-b","decision_type":"resolve_sequencing_order",
        "is_parameterized":false,"payload":{"eligible_tier":2,"previously_selected_participant_ids":[],"secret":false,
            "sequencing_model":"select_next_participant","sequencing_source_rule_id":"gw-11e-core-sequencing:rules-sequencing",
            "participants":[{@mandatory,"participant_id":"effect1","source_rule_id":"source1",
                "payload":{"battle_round":1,"source_model_id":"defender-1"}},
                {@mandatory,"participant_id":"effect2","source_rule_id":"source2","payload":null}],
            "sequencing_conflict":{"active_player_id":"player-a","player_ids":["player-a","player-b"],
                "game_id":"game-test","conflict_id":"conflict","sequence_exception_source_id":null,"timing_window":@timing}},
        "options":[{"option_id":"next:effect1","label":"effect1","payload":{@choice,"selected_participant_id":"effect1"}},
            {"option_id":"next:effect2","label":"effect2","payload":{@choice,"selected_participant_id":"effect2"}}],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"finite",
            "interaction_kind":"ordered_sequencing","proposal_kind":null,"required_inputs":["ordered_options"],
            "selected_entity_ids":[],"display_hints":{"confirm_label":"Confirm Order","decline_label":null},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"ordered_sequencing",
                "required_inputs":["ordered_options"],"proposal_schema_ref":null,"display_label":"Confirm Order"}],
            "constraints":{"candidate_option_ids":["next:effect1","next:effect2"],"entity_kinds":[],
                "placement_kinds":[],"submission_schema_ref":"finite-submission.schema.json",
                "proposal_schema_ref":null,"minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                "must_preserve_coherency":null}}}}})");
    Body.ReplaceInline(TEXT("@mandatory"), TEXT(R"("player_id":"player-b","origin":"player","requirement":"mandatory","label":null,"secret":false)"));
    Body.ReplaceInline(TEXT("@choice"), TEXT(R"("deciding_player_id":"player-b","previously_selected_participant_ids":[],
        "remaining_participant_ids":["effect1","effect2"],"sequencing_conflict_id":"conflict","timing_window":@timing)"));
    Body.ReplaceInline(TEXT("@timing"), TEXT(R"({"game_id":"game-test","battle_round":1,"phase":null,
        "active_player_id":"player-a","trigger_event_id":null,"window_id":"view-window-@window",
        "descriptor":{"descriptor_id":"start","phase":null,"trigger_kind":"start_battle_round","source_step":"battle_round",
        "source_rule_id":"core-rules-lifecycle-timing","metadata":null}})"));
    return Body;
}

FString Projection(bool bViewerB, bool bPlaced = false)
{
    FString Body = TEXT(R"({@identity,"schema_version":"session-projection-v10-viewer-identities","visibility_role":"player",
        "retention_limit":4096,"revision_retention_limit":4096,
        "projection":{"game_id":"game-test","projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"@hash",
            "viewer_role":"player","viewer_player_id":"@viewer","player_ids":["player-a","player-b"],
            @phase,
            "rules_catalog":{@book,"projection_schema":"rules-catalog-view-v2","source_hash":"@source"},
            "mission_setup":@mission,"public_army_rosters":@rosters,"nested_interaction_requests":[],
            "public_secondary_mission_choices":[{"player_id":"player-a",@fixed},{"player_id":"player-b",@fixed}],
            "public_secondary_mission_card_states":[{"player_id":"player-a","secondary_mission_id":"assassination",@card},
                {"player_id":"player-a","secondary_mission_id":"bring-it-down",@card},
                {"player_id":"player-b","secondary_mission_id":"assassination",@card},
                {"player_id":"player-b","secondary_mission_id":"bring-it-down",@card}],
            "public_command_point_ledgers":[{"player_id":"player-a","command_points":0,"transactions":[]},
                {"player_id":"player-b","command_points":0,"transactions":[]}],
            "public_victory_point_ledgers":[{"player_id":"player-a","victory_points":0,"transactions":[]},
                {"player_id":"player-b","victory_points":0,"transactions":[]}],
            "unit_display_by_id":{
                "army-alpha:guard":{@visible,"unit_display_name":"Guards","unit_instance_id":"army-alpha:guard","owner_player_id":"player-a",
                    "datasheet_id":"000001142","model_instance_ids":[@guards]},
                "army-alpha:leader":{@visible,"unit_display_name":"Leader","unit_instance_id":"army-alpha:leader","owner_player_id":"player-a",
                    "datasheet_id":"000001589","model_instance_ids":["leader-1"]},
                "army-beta:defender":{@visible,"unit_display_name":"Defender","unit_instance_id":"army-beta:defender","owner_player_id":"player-b",
                    "datasheet_id":"000001148","model_instance_ids":["defender-1"]}},
            "model_display_by_id":{@display},
            "battlefield_state":{"battlefield_id":"field","battlefield_width_inches":44,"battlefield_depth_inches":60,
                "removed_model_ids":[],"placed_armies":[@alpha{@army,"unit_placements":[{@placed,
                    "model_placements":[{@placed,"model_instance_id":"defender-1",
                        "pose":{"facing":{"degrees":0},"position":{"x":40.8,"y":2.4,"z":0}}}]}]}]},
            "battlefield_view":{"battlefield_id":"field","coordinate_space":"battlefield_inches_right_handed_z_up",
                "schema_version":"battlefield-view-v5-rules-unit-membership","coordinate_spec_version":"battlefield-coordinate-v1",
                "bounds":{"min_x_inches":0,"max_x_inches":44,"min_y_inches":0,"max_y_inches":60,"min_z_inches":0},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{@models},"deployment_zones_by_id":{
                    "@layout-attacker":{"entity_kind":"deployment_zone","deployment_zone_id":"@layout-attacker","owner_player_id":"player-a",
                        "shape":{"polygons":[[{"x_inches":0,"y_inches":42},{"x_inches":44,"y_inches":42},
                            {"x_inches":44,"y_inches":60},{"x_inches":0,"y_inches":60}]],"circle_cutouts":[],"polygon_cutouts":[]}},
                    "@layout-defender":{"entity_kind":"deployment_zone","deployment_zone_id":"@layout-defender","owner_player_id":"player-b",
                        "shape":{"polygons":[[{"x_inches":0,"y_inches":0},{"x_inches":44,"y_inches":0},
                            {"x_inches":44,"y_inches":18},{"x_inches":0,"y_inches":18}]],"circle_cutouts":[],"polygon_cutouts":[]}}}},
                "interaction":{"request_id":"view-request-@request","selected_or_acting_entity_ids":[@selected],
                    "legal_candidate_refs":[],"measurement_overlays":[],"path_overlays":[]}},
            "primary_rules_unit_turn_start_snapshots":[@turn],)");
    Body += bPlaced ? SequencingDecision() : TEXT(R"("pending_proposal":@proposal,"pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities",
                "request_id":"view-request-@request","actor_id":"player-a","decision_type":"submit_deployment_placement",
                "is_parameterized":true,"payload":{"proposal_request":@proposal},"options":[{"option_id":"submit_parameterized_payload",
                    "label":"Submit Parameterized Payload","payload":{"submission_kind":"parameterized"}}],
                "interaction":{"schema_version":"interaction-descriptor-v2-variants","submission_kind":"parameterized",
                    "interaction_kind":"multi_model_placement","proposal_kind":"deployment_placement","required_inputs":["model_poses"],
                    "selected_entity_ids":["@group"],"display_hints":{"confirm_label":"Submit Placement","decline_label":null},
                    "submission_variants":[{"variant_id":"deployment_placement","interaction_kind":"multi_model_placement",
                        "required_inputs":["model_poses"],"proposal_schema_ref":"@schema","display_label":"Submit Placement"}],
                    "constraints":{"candidate_option_ids":["submit_parameterized_payload"],"entity_kinds":["unit","model"],
                        "placement_kinds":["deployment"],"submission_schema_ref":"parameterized-submission.schema.json",
                        "proposal_schema_ref":"@schema","minimum_selections":11,"maximum_selections":11,"exact_model_count":11,
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                        "must_preserve_coherency":true}}}}})");
    Body.ReplaceInline(TEXT("@selected"), bPlaced ? TEXT("") : TEXT(R"("@group")"));
    Body.ReplaceInline(TEXT("@phase"), bPlaced ?
        TEXT(R"("stage":"battle","current_setup_step":null,"battle_round":1,"active_player_id":"player-a","current_battle_phase":"command")") :
        TEXT(R"("stage":"setup","current_setup_step":"deploy_armies","battle_round":0,"active_player_id":null,"current_battle_phase":null)"));
    Body.ReplaceInline(TEXT("@alpha"), bPlaced ? TEXT(R"({@attack,"unit_placements":[
        {@attack,"unit_instance_id":"army-alpha:guard","model_placements":[@guardRows]},
        {@attack,"unit_instance_id":"army-alpha:leader","model_placements":[@leadRow]}]},)") : TEXT(""));
    Body.ReplaceInline(TEXT("@turn"), bPlaced ? TEXT(R"({"active_player_id":"player-a","game_id":"game-test","battle_round":1,
        "rules_unit_memberships":[{"rules_unit_instance_id":"army-beta:defender","component_memberships":[
            {"unit_instance_id":"army-beta:defender","evaluated_model_instance_ids":["defender-1"]}]},
            {"rules_unit_instance_id":"@group","component_memberships":[
                {"unit_instance_id":"army-alpha:guard","evaluated_model_instance_ids":[@guards]},
                {"unit_instance_id":"army-alpha:leader","evaluated_model_instance_ids":["leader-1"]}]}]})") : TEXT(""));
    Body.ReplaceInline(TEXT("@proposal"), TEXT(R"({"request_id":"view-request-@request","decision_type":"submit_deployment_placement",
        "actor_id":"player-a","player_id":"player-a","game_id":"game-test","setup_step":"deploy_armies",
        "proposal_kind":"deployment_placement","placement_kind":"deployment","ruleset_descriptor_hash":"@rules",
        "source_decision_request_id":"view-request-@selection","source_decision_result_id":"view-result-@result",
        "context":{"is_attached_rules_unit":true,"source_rule_id":"core_rules_deploy_armies"},
        "unit_instance_id":"@group","component_unit_instance_ids":["army-alpha:guard","army-alpha:leader"],
        "model_instance_ids":[@guards,"leader-1"],"deployment_zone_ids":["@layout-attacker"],"legal_deployment_zones":[@upper],
        "mission_setup":@mission,@map})"));
    Body.ReplaceInline(TEXT("@schema"), TEXT("proposal-payload.schema.json#/$defs/deployment_placement"));
    Body.ReplaceInline(TEXT("@mission"), TEXT(R"({@map,"source_version":"1.4","battlefield_layout_id":"@layout",
        "attacker_player_id":"player-a","attacker_battlefield_edge":"north","defender_player_id":"player-b","defender_battlefield_edge":"south",
        "mission_pool_entry_id":"mission-@layout","battlefield_width_inches":44,"battlefield_depth_inches":60,
        "primary_mission_assignments":[{"player_id":"player-a","force_disposition_id":"take-and-hold","primary_mission_id":"primary-immovable-object"},
            {"player_id":"player-b","force_disposition_id":"purge-the-foe","primary_mission_id":"primary-unstoppable-force"}],
        "deployment_zones":[@upper,{"player_id":"player-b","deployment_zone_id":"@layout-defender",
            "shape":{"polygons":[{"vertices":[{"x":0,"y":0},{"x":44,"y":0},{"x":44,"y":18},{"x":0,"y":18}]}],"cutouts":[]}}]})"));
    Body.ReplaceInline(TEXT("@upper"), TEXT(R"({"player_id":"player-a","deployment_zone_id":"@layout-attacker",
        "shape":{"polygons":[{"vertices":[{"x":0,"y":42},{"x":44,"y":42},{"x":44,"y":60},{"x":0,"y":60}]}],"cutouts":[]}})"));
    Body.ReplaceInline(TEXT("@map"), TEXT(R"("mission_pack_id":"11e-warhammer-event-companion-2026-12",
        "source_id":"gw-11e-warhammer-event-companion-v1-4-2026-12","terrain_layout_id":"@layout","deployment_map_id":"@layout-deployment")"));
    Body.ReplaceInline(TEXT("@layout"), TEXT("take-and-hold-vs-purge-the-foe-layout-1"));
    Body.ReplaceInline(TEXT("@fixed"), TEXT(R"("mode":"fixed","hidden":false,"selected":true,"fixed_mission_ids":["assassination","bring_it_down"])"));
    Body.ReplaceInline(TEXT("@card"), TEXT(R"("status":"active","mode":"fixed","hidden":false,"battle_round":1,
        "source_result_id":null,"discarded_result_id":null,"scored_transaction_id":null,"selection_payload":null)"));
    Body.ReplaceInline(TEXT("@placed"), TEXT(R"(@army,"unit_instance_id":"army-beta:defender")"));
    Body.ReplaceInline(TEXT("@army"), TEXT(R"("army_id":"army-beta","player_id":"player-b")"));
    AddModels(Body, bPlaced);
    AddRosters(Body);
    Body.ReplaceInline(TEXT("@group"), TEXT("attached-unit:army-alpha:guard"));
    return BindViewer(MoveTemp(Body), bViewerB, bPlaced);
}

bool Documents(bool bViewerB, bool bPlaced, FString& OutMetadata, FString& OutProjection)
{
    OutMetadata = Metadata(bViewerB, bPlaced);
    OutProjection = Projection(bViewerB, bPlaced);
    TSharedPtr<FJsonObject> Full;
    Wire::FReadError Error;
    if (!Wire::ParseObject(OutProjection, Full, Error)) { return false; }
    const auto Hash = ProjectionHash(Full->GetObjectField(TEXT("projection")));
    const auto Placeholder = FString::ChrN(64, bViewerB ? 'b' : 'a');
    return Hash.Len() == 64 &&
        OutMetadata.ReplaceInline(*Placeholder, *Hash, ESearchCase::CaseSensitive) == 1 &&
        OutProjection.ReplaceInline(*Placeholder, *Hash, ESearchCase::CaseSensitive) == 2;
}

struct FExample
{
    FCheckpoint Checkpoint;
    FString Meta, View;
    TSharedPtr<FJsonObject> Header, Envelope;
    FLiveCoreState Candidate;

    bool Load(bool bViewerB = false, TSharedPtr<const FReviewedPlacement> Reviewed = nullptr)
    {
        Wire::FReadError Error;
        Meta = Metadata(bViewerB, Reviewed.IsValid());
        View = Projection(bViewerB, Reviewed.IsValid());
        Candidate.ViewerPlayerId = bViewerB ? TEXT("player-b") : TEXT("player-a");
        if (!Wire::ParseObject(Meta, Header, Error) || !ReadMetadata(Header, Candidate.ViewerPlayerId, Checkpoint) ||
            !Wire::ParseObject(View, Envelope, Error)) { return false; }
        Checkpoint.Expected = MoveTemp(Reviewed);
        Candidate.SessionId = Checkpoint.SessionId;
        Candidate.SessionRevision = Candidate.ProjectionRevision = Checkpoint.Revision;
        ++Candidate.ProjectionVersion;
        return ReadProjection(Envelope, Checkpoint, Candidate);
    }

    // Always start with a successful read. A malformed test edit must never count as a rejected document.
    void Reject(FAutomationTestBase& Test, const TCHAR* Label, const FString& From, const FString& To, bool bMetadata = false) const
    {
        FString Changed = bMetadata ? Meta : View;
        Wire::FReadError Error;
        TSharedPtr<FJsonObject> Object;
        if (!Test.TestTrue(Label, Changed.ReplaceInline(*From, *To, ESearchCase::CaseSensitive) > 0 &&
            Wire::ParseObject(Changed, Object, Error))) { return; }
        if (bMetadata)
        {
            FCheckpoint Other;
            Test.TestFalse(Label, ReadMetadata(Object, Candidate.ViewerPlayerId, Other));
            return;
        }
        FLiveCoreState State = Candidate;
        Test.TestFalse(Label, ReadProjection(Object, Checkpoint, State));
        Test.TestTrue(TEXT("Failed reads retain no editor or request"), !State.AttachedDeployment &&
            !State.Deployment && State.RequestId.IsEmpty() && State.RequestType.IsEmpty() && State.Options.IsEmpty());
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495ViewersTest,
    "Warhammer.LiveCore.Unit.Attached495.Viewers", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495ViewersTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!TestTrue(TEXT("Synthetic A checkpoint and projection"), A.Load()) ||
        !TestTrue(TEXT("Synthetic B checkpoint and projection"), B.Load(true))) { return false; }
    TestTrue(TEXT("A sees the two components"), A.Candidate.AttachedDeployment &&
        A.Candidate.AttachedDeployment->LeaderCount == 1 && A.Candidate.AttachedDeployment->BodyguardCount == 10);
    TestFalse(TEXT("B has no inspection details"), B.Candidate.AttachedDeployment.IsValid());
    if (!TestTrue(TEXT("Only A can edit"), A.Candidate.Deployment && A.Candidate.Deployment->IsAttachedDeployment() &&
        !B.Candidate.Deployment && B.Candidate.RequestId.IsEmpty() && B.Candidate.RequestType.IsEmpty() &&
        B.Candidate.Options.IsEmpty() && A.Candidate.Options.IsEmpty())) { return false; }
    const auto& Offer = A.Candidate.Deployment.GetValue();
    TestTrue(TEXT("Bind this exact issued proposal and delivery"),
        A.Candidate.RequestId == A.Checkpoint.RequestId && A.Candidate.RequestType == TEXT("submit_deployment_placement") &&
        Offer.RequestId == A.Checkpoint.RequestId && Offer.SessionId == A.Checkpoint.SessionId &&
        Offer.PlayerId == A.Checkpoint.Viewer && Offer.Revision == A.Checkpoint.Revision &&
        Offer.ArmyId == TEXT("army-alpha") && Offer.UnitId == TEXT("attached-unit:army-alpha:guard") &&
        Offer.AttachedDelivery->ProjectionHash == A.Checkpoint.ProjectionHash &&
        Offer.AttachedDelivery->ProjectionVersion == A.Candidate.ProjectionVersion &&
        Offer.ProposalDigest == Digest(A.Envelope->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"))));
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const auto& GuardMember = Offer.Members[Index];
        TestTrue(TEXT("Ten circular models in proposal order"), GuardMember.ModelId == FString::Printf(TEXT("circle-%d"), Index + 1) &&
            GuardMember.PhysicalUnitId == TEXT("army-alpha:guard") && GuardMember.RadiusInches > 0.0 && !GuardMember.Ellipse);
    }
    const auto& LeaderMember = Offer.Members.Last();
    TestTrue(TEXT("Oval belongs to the second physical unit"), LeaderMember.ModelId == TEXT("leader-1") &&
        LeaderMember.PhysicalUnitId == TEXT("army-alpha:leader") && LeaderMember.Ellipse && LeaderMember.RadiusInches == 0.0);
    FCheckpoint Crossed;
    TestFalse(TEXT("A cannot open B's metadata"), ReadMetadata(B.Header, TEXT("player-a"), Crossed));
    B.Candidate.AttachedDeployment = A.Candidate.AttachedDeployment;
    B.Candidate.Deployment = A.Candidate.Deployment;
    B.Candidate.RequestId = A.Candidate.RequestId;
    B.Candidate.RequestType = A.Candidate.RequestType;
    TestTrue(TEXT("Reading B drops any old actor data"), ReadProjection(B.Envelope, B.Checkpoint, B.Candidate) &&
        !B.Candidate.AttachedDeployment && !B.Candidate.Deployment && B.Candidate.RequestId.IsEmpty() && B.Candidate.RequestType.IsEmpty());
    TestFalse(TEXT("A's document and checkpoint cannot be published to B"), ReadProjection(A.Envelope, A.Checkpoint, B.Candidate));
    TestFalse(TEXT("A's view under B's checkpoint"), ReadProjection(A.Envelope, B.Checkpoint, B.Candidate));
    TestFalse(TEXT("B's view under A's checkpoint"), ReadProjection(B.Envelope, A.Checkpoint, A.Candidate));
    TestFalse(TEXT("A's earlier offer is gone"), A.Candidate.AttachedDeployment || A.Candidate.Deployment);
    B.Reject(*this, TEXT("B cannot consume A's request alias"), B.Checkpoint.RequestId, A.Checkpoint.RequestId);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495CheckpointTest,
    "Warhammer.LiveCore.Unit.Attached495.Checkpoint", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495CheckpointTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A;
    if (!TestTrue(TEXT("Valid synthetic control"), A.Load())) { return false; }
    A.Reject(*this, TEXT("Wrong contract"), TEXT("49.5.0"), TEXT("49.4.0"), true);
    A.Reject(*this, TEXT("Wrong engine"), TEXT("e649f342"), TEXT("0649f342"), true);
    A.Reject(*this, TEXT("Wrong catalog"), TEXT("monster-mash"), TEXT("other-muster"), true);
    A.Reject(*this, TEXT("Wrong package"), TEXT("reviewed-december"), TEXT("reviewed-october"), true);
    A.Reject(*this, TEXT("Wrong actor"), TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")"), true);
    A.Reject(*this, TEXT("Wrong role"), TEXT(R"("role":"player")"), TEXT(R"("role":"administrator")"), true);
    A.Reject(*this, TEXT("Malformed metadata request"), TEXT("view-request-"), TEXT("not-request-"), true);
    A.Reject(*this, TEXT("Catalog hash drift at admission"), A.Checkpoint.SourceHash, FString::ChrN(64, '9'), true);
    A.Reject(*this, TEXT("Rules hash drift at admission"), A.Checkpoint.Ruleset, FString::ChrN(64, '9'), true);
    A.Reject(*this, TEXT("Stale revision"), TEXT(R"("session_revision":73)"), TEXT(R"("session_revision":72)"));
    A.Reject(*this, TEXT("Another session"), TEXT("session-test"), TEXT("session-other"));
    A.Reject(*this, TEXT("Another game"), TEXT("game-test"), TEXT("game-other"));
    A.Reject(*this, TEXT("Crossed player"), TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    A.Reject(*this, TEXT("Stale cursor"), A.Checkpoint.Cursor, FString::ChrN(64, 'd'));
    A.Reject(*this, TEXT("Stale hash in both copies"), A.Checkpoint.ProjectionHash, FString::ChrN(64, 'b'));
    A.Reject(*this, TEXT("Different rules"), A.Checkpoint.Ruleset, FString::ChrN(64, '9'));
    A.Reject(*this, TEXT("Different catalog contents"), A.Checkpoint.SourceHash, FString::ChrN(64, '9'));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495DeploymentTest,
    "Warhammer.LiveCore.Unit.Attached495.Deployment", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495DeploymentTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A;
    if (!TestTrue(TEXT("Valid synthetic control"), A.Load())) { return false; }
    A.Reject(*this, TEXT("Wrong setup"), TEXT("deploy_armies"), TEXT("redeploy_units"));
    A.Reject(*this, TEXT("Wrong layout throughout"), TEXT("layout-1"), TEXT("layout-3"));
    A.Reject(*this, TEXT("Wrong fixed card"), TEXT("bring_it_down"), TEXT("cleanse"));
    A.Reject(*this, TEXT("Wrong deployment zone"), TEXT(R"("x":44,"y":42)"), TEXT(R"("x":44,"y":43)"));
    A.Reject(*this, TEXT("Wrong decision"), TEXT("submit_deployment_placement"), TEXT("submit_redeploy_placement"));
    A.Reject(*this, TEXT("Wrong selection result kind"), TEXT("view-result-"), TEXT("view-event-"));
    A.Reject(*this, TEXT("Selection alias reused for placement"), FString::ChrN(64, '3'), FString::ChrN(64, '1'));
    A.Reject(*this, TEXT("Wrong count"), TEXT(R"("exact_model_count":11)"), TEXT(R"("exact_model_count":10)"));
    A.Reject(*this, TEXT("Different nested proposal"), TEXT(R"("proposal_request":{)"), TEXT(R"("proposal_request":{"extra":true,)"));
    A.Reject(*this, TEXT("Detached context"), TEXT(R"("is_attached_rules_unit":true)"), TEXT(R"("is_attached_rules_unit":false)"));
    A.Reject(*this, TEXT("Wrong parent"), TEXT(R"("bodyguard_unit_selection_id":"guard")"), TEXT(R"("bodyguard_unit_selection_id":"leader")"));
    A.Reject(*this, TEXT("Duplicate component"), TEXT(R"("army-alpha:guard","army-alpha:leader")"), TEXT(R"("army-alpha:guard","army-alpha:guard")"));
    A.Reject(*this, TEXT("Missing member"), TEXT(R"("circle-10","leader-1")"), TEXT(R"("leader-1")"));
    A.Reject(*this, TEXT("Repeated member"), TEXT(R"("circle-10","leader-1")"), TEXT(R"("circle-10","circle-10")"));
    A.Reject(*this, TEXT("Enemy member"), TEXT(R"("circle-10","leader-1")"), TEXT(R"("circle-10","defender-1")"));
    A.Reject(*this, TEXT("Wrong physical join"), TEXT(R"("model_instance_id":"circle-7","unit_instance_id":"army-alpha:guard")"),
        TEXT(R"("model_instance_id":"circle-7","unit_instance_id":"army-alpha:leader")"));
    A.Reject(*this, TEXT("Another rules unit"), TEXT(R"("rules_unit_instance_id":"attached-unit:army-alpha:guard")"),
        TEXT(R"("rules_unit_instance_id":"army-alpha:guard")"));
    A.Reject(*this, TEXT("Incorrect deployment state"), TEXT(R"("state":"undeployed")"), TEXT(R"("state":"reserves")"));
    A.Reject(*this, TEXT("B off the board"), TEXT(R"("state":"placed")"), TEXT(R"("state":"undeployed")"));
    A.Reject(*this, TEXT("B moved"), TEXT("40.8"), TEXT("39.8"));
    A.Reject(*this, TEXT("Unsupported Leader base"), TEXT(R"("kind":"ellipse")"), TEXT(R"("kind":"rectangle")"));
    A.Reject(*this, TEXT("Oval width drift"), TEXT("1.3976377952755907"), TEXT("1.3"));
    A.Reject(*this, TEXT("Bodyguard radius drift"), TEXT(R"("radius_inches":0.4921259842519685)"), TEXT(R"("radius_inches":0.5)"));
    A.Reject(*this, TEXT("Display disagrees with support"), TEXT(R"("diameter_mm":25)"), TEXT(R"("diameter_mm":32)"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495PlacedTest,
    "Warhammer.LiveCore.Unit.Attached495.Placed", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495PlacedTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!A.Load() || !A.Candidate.Deployment || !B.Load(true)) { AddError(TEXT("Missing setup views.")); return false; }
    auto Reviewed = MakeShared<FReviewedPlacement>();
    Reviewed->Offer = A.Candidate.Deployment.GetValue();
    Reviewed->Poses = ReviewedPoses(Reviewed->Offer);
    if (!TestTrue(TEXT("A receives all reviewed poses"), A.Load(false, Reviewed)) ||
        !TestTrue(TEXT("B receives the same public placement with B's own checkpoint"), B.Load(true, Reviewed))) { return false; }
    for (FExample* Example : {&A, &B})
    {
        const auto& State = Example->Candidate;
        TestTrue(TEXT("No sequencing or placement controls"), Example->Checkpoint.bPlaced && !State.Deployment &&
            !State.AttachedDeployment && State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.RequestType.IsEmpty());
        auto Orphan = Example->Checkpoint;
        Orphan.Expected.Reset();
        TestFalse(TEXT("A post view alone cannot certify a review"),
            ReadProjection(Example->Envelope, Orphan, Example->Candidate));
        Example->Reject(*this, TEXT("A cannot own B's sequencing"), TEXT(R"("actor_id":"player-b")"), TEXT(R"("actor_id":"player-a")"), true);
        Example->Reject(*this, TEXT("Setup cannot report a battle result"), TEXT(R"("stage":"battle")"), TEXT(R"("stage":"setup")"), true);
        Example->Reject(*this, TEXT("Wrong sequencing decision"), TEXT("resolve_sequencing_order"), TEXT("select_unit"));
        Example->Reject(*this, TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"command")"), TEXT(R"("current_battle_phase":"movement")"));
        Example->Reject(*this, TEXT("Later round"), TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"));
        Example->Reject(*this, TEXT("A second placement proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
        Example->Reject(*this, TEXT("Already selected participant"), TEXT(R"("previously_selected_participant_ids":[])"),
            TEXT(R"("previously_selected_participant_ids":["effect1"])"));
        Example->Reject(*this, TEXT("Wrong source model"), TEXT(R"("source_model_id":"defender-1")"),
            TEXT(R"("source_model_id":"leader-1")"));
        Example->Reject(*this, TEXT("Changed defender throughout"), TEXT("defender-1"), TEXT("defender-2"));
        Example->Reject(*this, TEXT("Shifted defender"), TEXT("40.8"), TEXT("40.7"));
        Example->Reject(*this, TEXT("Changed unit display"), TEXT(R"("unit_display_name":"Leader")"), TEXT(R"("unit_display_name":"Guard")"));
        Example->Reject(*this, TEXT("Crossed army"), TEXT(R"("army_id":"army-alpha","player_id":"player-a","unit_placements")"),
            TEXT(R"("army_id":"army-beta","player_id":"player-a","unit_placements")"));
        Example->Reject(*this, TEXT("Wrong physical unit"), TEXT(R"("unit_instance_id":"army-alpha:leader","model_instance_id":"leader-1")"),
            TEXT(R"("unit_instance_id":"army-alpha:guard","model_instance_id":"leader-1")"));
        Example->Reject(*this, TEXT("Wrong opening snapshot"), TEXT(R"("evaluated_model_instance_ids":["leader-1"])"),
            TEXT(R"("evaluated_model_instance_ids":["circle-1"])"));
        Example->Reject(*this, TEXT("Leader facing in state"), TEXT(R"("degrees":23.5)"), TEXT(R"("degrees":23.6)"));
        Example->Reject(*this, TEXT("Leader on board"), TEXT(R"("x_inches":25.25)"), TEXT(R"("x_inches":25.2500000000001)"));
        Example->Reject(*this, TEXT("Guard in state"), TEXT(R"("x":31.25)"), TEXT(R"("x":31.5)"));
        Example->Reject(*this, TEXT("Guard on board"), TEXT(R"("facing_degrees":16.5)"), TEXT(R"("facing_degrees":17.5)"));
        Example->Reject(*this, TEXT("Changed in both representations"), TEXT("27.25"), TEXT("27.5"));
        Example->Reject(*this, TEXT("Unsupported height"), TEXT(R"("z_inches":0)"), TEXT(R"("z_inches":1)"));
    }
    Reviewed->Poses.Swap(0, 1);
    TestFalse(TEXT("Review cannot change member order"), ReadProjection(A.Envelope, A.Checkpoint, A.Candidate));
    Reviewed->Poses.Pop();
    TestFalse(TEXT("All eleven reviewed poses required"), ReadProjection(B.Envelope, B.Checkpoint, B.Candidate));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495PromptTest,
    "Warhammer.LiveCore.Unit.Attached495.Prompt", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495PromptTest::RunTest(const FString&)
{
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionRevision = State.ProjectionRevision = 1;
    State.ViewerPlayerId = TEXT("player-a");
    State.DecisionPresentation = ELiveCoreDecisionPresentation::AttachedDeployment;
    State.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(FLiveCoreAttachedDeployment{1, 10});
    const auto Actor = State.SetupPrompt(true, false);
    TestTrue(TEXT("A sees both base counts"), Actor && FString(Actor->Detail).Contains(TEXT("1 oval")) &&
        FString(Actor->Detail).Contains(TEXT("10 circular")));
    State.SessionRevision = 2;
    TestFalse(TEXT("Stale inspection"), State.SetupPrompt(true, false).IsSet());
    State.SessionRevision = 1;
    State.bHandoffPending = true;
    TestFalse(TEXT("Handoff conceals the inspection"), State.SetupPrompt(true, false).IsSet());
    State.bHandoffPending = false;
    State.ViewerPlayerId = TEXT("spectator");
    TestFalse(TEXT("No observer prompt"), State.SetupPrompt(true, false).IsSet());
    State.ViewerPlayerId = TEXT("player-b");
    TestFalse(TEXT("B cannot use A's summary"), State.SetupPrompt(true, false).IsSet());
    State.AttachedDeployment.Reset();
    const auto Waiting = State.SetupPrompt(true, false);
    TestTrue(TEXT("B waits without proposal detail"), Waiting && FString(Waiting->Title).Contains(TEXT("Waiting")) &&
        !FString(Waiting->Detail).Contains(TEXT("oval")) && !FString(Waiting->Detail).Contains(TEXT("circular")));
    State.ViewerPlayerId = TEXT("player-a");
    TestFalse(TEXT("Missing actor summary"), State.SetupPrompt(true, false).IsSet());
    State.AttachedDeployment = MakeShared<FLiveCoreAttachedDeployment>(FLiveCoreAttachedDeployment{1, 10});
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Invalidation erases the inspection"), State.AttachedDeployment.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttached495RetryTest,
    "Warhammer.LiveCore.Unit.Attached495.FailedHandoffRetry", LiveCoreAttached495Test::Flags)
bool FLiveCoreAttached495RetryTest::RunTest(const FString&)
{
    using namespace LiveCoreAttached495Test;
    FExample A, B;
    if (!A.Load() || !B.Load(true)) { AddError(TEXT("Cannot construct the two player views.")); return false; }
    // Fixed vector from Core's canonical JSON encoding. Exercise key ordering,
    // exact floating tokens, embedded slashes and exclusion of the hash field.
    TSharedPtr<FJsonObject> Vector;
    Wire::FReadError Error;
    if (!Wire::ParseObject(TEXT(R"({"b":22.625,"projection_state_hash":"ignore","a":[true,null,3.0,{"s":"a/b"}]})"), Vector, Error) ||
        !TestEqual(TEXT("Canonical projection hash"), ProjectionHash(Vector),
            FString(TEXT("c2651c4f11d7c482ec6200c55740aa71edce03cb765caafafefbfde2b0372698")))) { return false; }
    if (!Documents(false, false, A.Meta, A.View) || !Documents(true, false, B.Meta, B.View))
    { AddError(TEXT("Could not bind the synthetic boards.")); return false; }
    auto Client = MakeShared<FLiveCoreSession>(TEXT("-WarhammerCoreVersion=49.5.0"));
    int32 Reads = 0;
    Client->RequestAttemptForTests = [this, &Reads](const FString& Verb, const FString& Path, bool bMutation, bool bAdmin)
    {
        TestTrue(TEXT("Projection GET only"), Verb == TEXT("GET") && !bMutation && !bAdmin &&
            Path == TEXT("/sessions/session-test/projection"));
        ++Reads;
    };
    const auto Read = [&](const FString& Meta, const FString& View)
    {
        const int32 Before = Reads;
        Client->HandleExistingReply(200, Meta, TEXT("session-test"));
        if (Reads != Before + 1) { AddError(TEXT("Expected the projection request.")); return false; }
        Client->HandleProjectionReply(200, View);
        return true;
    };
    Client->State.Endpoint = TEXT("http://127.0.0.1:19159");
    const auto& State = Client->GetState();
    if (!Read(A.Meta, A.View) || !TestTrue(TEXT("Open the verified actor"), State.AttachedDeployment.IsValid()) ||
        !TestTrue(TEXT("Begin handoff"), Client->BeginPlayerHandoff())) { return false; }

    FString Wrong = B.Meta;
    Wrong.ReplaceInline(*FString::ChrN(64, '2'), *FString::ChrN(64, '9'));
    if (!Read(Wrong, B.View)) { return false; }
    TestTrue(TEXT("Reject mismatched metadata without displaying B or pinning the bad alias"),
        State.bHandoffPending && !State.Error.IsEmpty() && State.Models.IsEmpty() && !State.AttachedDeployment &&
        !Client->PendingAttached && Client->AttachedViews.Num() == 1);
    for (TCHAR Alias : {TEXT('4'), TEXT('6')})
    {
        FString Crossed = B.View;
        const auto Before = FString::ChrN(64, Alias);
        const auto Other = FString::ChrN(64, Alias == TEXT('4') ? TEXT('3') : TEXT('5'));
        if (!TestEqual(TEXT("Replace both copies of B's source alias"),
            Crossed.ReplaceInline(*Before, *Other, ESearchCase::CaseSensitive), 2) || !Read(B.Meta, Crossed)) { return false; }
        TestTrue(TEXT("A's source aliases cannot seed B's first view"),
            State.bHandoffPending && !State.Error.IsEmpty() && State.Models.IsEmpty() &&
            !Client->PendingAttached && Client->AttachedViews.Num() == 1);
    }
    if (!Read(B.Meta, B.View)) { return false; }
    TestTrue(TEXT("Correct metadata and projection now complete the same handoff"),
        State.Error.IsEmpty() && !State.bHandoffPending && !State.AttachedDeployment &&
        State.ViewerPlayerId == TEXT("player-b") && State.SetupPrompt(true, false).IsSet() &&
        Client->AttachedViews.Num() == 2 && !Client->PendingAttached);
    if (!Client->BeginPlayerHandoff() || !Read(A.Meta, A.View)) { AddError(TEXT("Could not return to A.")); return false; }
    TestTrue(TEXT("A gets the matching original summary"), State.AttachedDeployment && State.Error.IsEmpty());
    Client->Shutdown();
    return true;
}

#endif
