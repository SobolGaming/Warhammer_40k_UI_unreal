#include "LiveCore/LiveCoreShootingReview.h"
#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "LiveCore/LiveCoreInspection.h"
#include "LiveCore/LiveCoreTestJson.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"

namespace LiveCoreDeclarationTest
{
namespace Boundary = Warhammer::Migration::E01;
constexpr EAutomationTestFlags DeclarationFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Parse constant synthetic input once. Every caller gets its own mutable tree.
static TSharedPtr<const FJsonObject> ParseTemplate(const FString& Json)
{
    TSharedPtr<FJsonObject> Object;
    Boundary::FReadError Error;
    if (!Boundary::ParseObject(Json, Object, Error)) { return {}; }
    return Object;
}

// Synthetic 49.3 reader control. The two inventories deliberately have opposite orders.
static TSharedPtr<const FJsonObject> ParseDeclarationTemplate()
{
    FString Json = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"session-Test",
        "visibility_role":"player","session_revision":87,"projection_state_hash":"synthetic",
        "projection":{
            "projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"synthetic",
            "viewer_role":"player","viewer_player_id":"player-a","game_id":"game-Test",
            "stage":"battle","current_setup_step":null,"current_battle_phase":"shooting",
            "active_player_id":"player-a","battle_round":2,"public_secondary_mission_choices":[],
            "nested_interaction_requests":[],
            "battlefield_view":{
                "coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"min_y_inches":0,"max_x_inches":44,"max_y_inches":60},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{
                    "Model-A":{"model_instance_id":"Model-A","owner_player_id":"player-a",
                        "unit_instance_id":"Unit-A","rules_unit_instance_id":"Unit-A",$placed,
                        "pose":{"position":{"x_inches":20,"y_inches":6,"z_inches":0},"facing_degrees":90}},
                    "Model-B":{"model_instance_id":"Model-B","owner_player_id":"player-b",
                        "unit_instance_id":"Unit-B","rules_unit_instance_id":"Unit-B",$placed,
                        "pose":{"position":{"x_inches":20,"y_inches":40,"z_inches":0},"facing_degrees":270}}
                }}
            },
            "pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
                "request_id":"viewer-A:Declare.7","decision_type":"submit_shooting_declaration","is_parameterized":true,
                "options":[{"option_id":"submit_parameterized_payload","label":"Submit Parameterized Payload",
                    "payload":{"submission_kind":"parameterized"}}],
                "interaction":{
                    "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"weapon_allocation_matrix",
                    "proposal_kind":"shooting_declaration","submission_kind":"parameterized",
                    "required_inputs":["weapon_allocations","target_allocations"],"selected_entity_ids":["Unit-A"],
                    "display_hints":{"confirm_label":"Submit Allocations","decline_label":null},
                    "constraints":{
                        "candidate_option_ids":["submit_parameterized_payload"],
                        "entity_kinds":["attacking_model","weapon_instance","target_unit"],"placement_kinds":[],
                        "minimum_selections":null,"maximum_selections":null,"maximum_distance_in":null,
                        "minimum_enemy_distance_in":null,"exact_model_count":null,"must_preserve_coherency":null,
                        "may_enter_engagement_range":null,"submission_schema_ref":"parameterized-submission.schema.json",
                        "proposal_schema_ref":"proposal-payload.schema.json#/$defs/shooting_declaration"
                    },
                    "submission_variants":[{"variant_id":"shooting_declaration","interaction_kind":"weapon_allocation_matrix",
                        "required_inputs":["weapon_allocations","target_allocations"],"display_label":"Submit Allocations",
                        "proposal_schema_ref":"proposal-payload.schema.json#/$defs/shooting_declaration"}]
                },
                "payload":{"request_context":null,"nested_interaction_requests":[],"proposal_request":{
                    "request_id":"viewer-A:Declare.7","decision_type":"submit_shooting_declaration","actor_id":"player-a",
                    "proposal_kind":"shooting_declaration","game_id":"game-Test","battle_round":2,"phase":"shooting",
                    "active_player_id":"player-a","unit_instance_id":"Unit-A","selected_shooting_type":"normal",
                    "ruleset_descriptor_hash":"rules-Test","visibility_cache_key":"Visible.42",
                    "source_decision_request_id":"viewer-A:Select.4","source_decision_result_id":"Result.4",
                    "firing_deck_value":null,"shooting_weapon_selection_limits":[],
                    "available_weapons":[
                        {"model_instance_id":"Model-A","weapon_instance_id":"Copy.12","wargear_id":"Gear-S",
                            "weapon_profile_id":"Profile-S","weapon_profile":$short},
                        {"model_instance_id":"Model-A","weapon_instance_id":"Copy.23","wargear_id":"Gear-L",
                            "weapon_profile_id":"Profile-L","weapon_profile":$long}
                    ],
                    "target_candidates":[
                        {$candidate,"weapon_instance_id":"Copy.23","weapon_profile_id":"Profile-L",
                            "weapon_ability_selection_context":{"source_request_id":"viewer-A:Declare.7","weapon_instance_id":"Copy.23",
                                "target_profiles":[{"target_unit_instance_id":"Unit-B","weapon_profile":$long}]},
                            "is_legal":true,"shooting_types":["normal"],"violation_code":null,"message":null,
                            "observer_model_id":"Model-A","target_visible_model_ids":["Model-B"],"target_in_range_model_ids":["Model-B"],
                            "line_of_sight_witness":{"observer_model_id":"Model-A","target_model_ids":["Model-B"],
                                "visible_model_ids":["Model-B"],"fully_visible_model_ids":["Model-B"],"unit_visible":true,
                                "unit_fully_visible":true,"ruleset_descriptor_hash":"rules-Test","los_cache_key":"Visible.42",
                                "context_fingerprint":"context-Test","model_records":[{"target_model_id":"Model-B",
                                    "model_visible":true,"model_fully_visible":true,"blocker_records":[],"evidence":{
                                        "algorithm_id":"continuous-analytic-prism-visibility:2","input_fingerprint":"input-Test",
                                        "model_visible":true,"model_fully_visible":true,"visibility_proof":"clear_enclosure",
                                        "full_visibility_proof":"clear_enclosure","checked_witness_count":0,
                                        "clear_corridor":null,"hidden_target_part":null}}]}},
                        {$candidate,"weapon_instance_id":"Copy.12","weapon_profile_id":"Profile-S",
                            "weapon_ability_selection_context":{"source_request_id":"viewer-A:Declare.7","weapon_instance_id":"Copy.12",
                                "target_profiles":[{"target_unit_instance_id":"Unit-B","weapon_profile":$short}]},
                            "is_legal":false,"shooting_types":[],"violation_code":"out_of_range",
                            "message":"No target model is within the weapon's range profile.",
                            "observer_model_id":null,"target_visible_model_ids":[],"target_in_range_model_ids":[],"line_of_sight_witness":null}
                    ]
                }}
            }
        }
    })");
    Json.ReplaceInline(TEXT("$placed"), TEXT(R"("entity_kind":"model","state":"placed",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
        "geometry":{"support_shape":{"kind":"rectangle","length_inches":7,"width_inches":5,
            "radius_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}})"));
    Json.ReplaceInline(TEXT("$candidate"), TEXT(R"("attacker_unit_instance_id":"Unit-A","target_unit_instance_id":"Unit-B",
        "hit_roll_modifier":0,"targeting_rule_ids":[],"required_weapon_ability_selections":[],"visibility_cache_key":"Visible.42")"));
    Json.ReplaceInline(TEXT("$short"), TEXT(R"({"name":"Short cannon","profile_id":"Profile-S",
        "range_profile":{"kind":"distance","distance_inches":12},$stats})"));
    Json.ReplaceInline(TEXT("$long"), TEXT(R"({"name":"Long cannon","profile_id":"Profile-L",
        "range_profile":{"kind":"distance","distance_inches":48},$stats})"));
    Json.ReplaceInline(TEXT("$stats"), TEXT(R"("abilities":[],"keywords":[],"source_ids":["source-1"],
        "attack_profile":{"fixed_attacks":1,"dice_expression":null},"damage_profile":{"fixed_damage":2,"dice_expression":null},
        "skill":{"characteristic":"ballistic_skill","value_kind":"numeric","raw":3,"base":3,"final":3,"applied_modifier_ids":[]},
        "strength":{"characteristic":"strength","value_kind":"numeric","raw":6,"base":6,"final":6,"applied_modifier_ids":[]},
        "armor_penetration":{"characteristic":"armor_penetration","value_kind":"numeric","raw":-1,"base":-1,"final":-1,"applied_modifier_ids":[]})"));
    return ParseTemplate(Json);
}

static const TSharedPtr<const FJsonObject>& DeclarationTemplate()
{
    static const auto Source = ParseDeclarationTemplate();
    return Source;
}

bool LoadDeclaration(TSharedPtr<FJsonObject>& Root)
{
    const auto& Source = DeclarationTemplate();
    if (!Source) { return false; }
    Root = LiveCoreTestJson::CopyObject(Source);
    // Mutations reach both proposal copies unless a test explicitly replaces one.
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Payload = View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("payload"));
    View->SetObjectField(TEXT("pending_proposal"), Payload->GetObjectField(TEXT("proposal_request")));
    return true;
}

// Both profiles have the same visible target. Keep the per-copy identity and
// selection context, and preserve the opposite candidate and inventory orders.
void OfferBothWeapons(const TSharedPtr<FJsonObject>& Proposal)
{
    const auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Other = Candidates[1]->AsObject();
    const auto Second = MakeShared<FJsonObject>(*Candidates[0]->AsObject());
    for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_profile_id"), TEXT("weapon_ability_selection_context")})
    { Second->SetField(Key, Other->TryGetField(Key)); }
    const auto Weapon = Proposal->GetArrayField(TEXT("available_weapons"))[0]->AsObject();
    const auto Profile = Weapon->GetObjectField(TEXT("weapon_profile"));
    Profile->GetObjectField(TEXT("range_profile"))->SetNumberField(TEXT("distance_inches"), 36);
    const auto Context = Second->GetObjectField(TEXT("weapon_ability_selection_context"));
    Context->GetArrayField(TEXT("target_profiles"))[0]->AsObject()->SetObjectField(TEXT("weapon_profile"), Profile);
    Proposal->SetArrayField(TEXT("target_candidates"), TArray<TSharedPtr<FJsonValue>>{
        Candidates[0], MakeShared<FJsonValueObject>(Second)});
}

// The last inventory row and first candidate describe the same long cannon.
// Give each additional copy its own binding and keep the two orders reversed.
void AppendLongCannon(const TSharedPtr<FJsonObject>& Proposal, const TCHAR* WeaponId)
{
    auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Weapon = MakeShared<FJsonObject>(*Weapons.Last()->AsObject());
    const auto Candidate = MakeShared<FJsonObject>(*Candidates[0]->AsObject());
    const auto Context = MakeShared<FJsonObject>(*Candidate->GetObjectField(TEXT("weapon_ability_selection_context")));
    for (const auto& Part : {Weapon, Candidate, Context})
    { Part->SetStringField(TEXT("weapon_instance_id"), WeaponId); }
    Candidate->SetObjectField(TEXT("weapon_ability_selection_context"), Context);
    Weapons.Add(MakeShared<FJsonValueObject>(Weapon));
    Candidates.Insert(MakeShared<FJsonValueObject>(Candidate), 0);
    Proposal->SetArrayField(TEXT("available_weapons"), MoveTemp(Weapons));
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Candidates));
}

FString DeclarationWire(const TSharedPtr<FJsonObject>& Root)
{
    FString Wire;
    FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Wire));
    return Wire;
}
}

namespace LiveCoreDeclarationTest
{
// Synthetic six-model projection. Keep the shooter fourth in the inventory,
// with the per-copy candidates in reverse order. Only copy 8 is eligible.
bool LoadRangerRifle(TSharedPtr<FJsonObject>& Root)
{
    if (!LoadDeclaration(Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Ranger = Models->GetObjectField(TEXT("Model-A"));
    Models->RemoveField(TEXT("Model-A"));
    const auto Circle = Ranger->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"));
    Circle->SetStringField(TEXT("kind"), TEXT("circle"));
    Circle->SetNumberField(TEXT("radius_inches"), 0.56);
    Circle->SetField(TEXT("length_inches"), MakeShared<FJsonValueNull>());
    Circle->SetField(TEXT("width_inches"), MakeShared<FJsonValueNull>());
    const auto Target = Models->GetObjectField(TEXT("Model-B"));
    Target->GetObjectField(TEXT("geometry"))->GetObjectField(TEXT("support_shape"))->SetStringField(TEXT("kind"), TEXT("ellipse"));

    const auto Cards = MakeShared<FJsonObject>();
    const auto Units = MakeShared<FJsonObject>();
    View->SetObjectField(TEXT("unit_display_by_id"), Units);
    View->SetObjectField(TEXT("model_display_by_id"), Cards);
    auto Visible = [](const TCHAR* Unit)
    {
        auto Card = MakeShared<FJsonObject>();
        const auto Redaction = MakeShared<FJsonObject>();
        Redaction->SetBoolField(TEXT("hidden"), false);
        Redaction->SetField(TEXT("reason"), MakeShared<FJsonValueNull>());
        Card->SetObjectField(TEXT("redaction"), Redaction);
        Card->SetStringField(TEXT("unit_instance_id"), Unit);
        Card->SetStringField(TEXT("visible_status"), TEXT("visible"));
        return Card;
    };
    auto Squad = Visible(TEXT("Unit-A"));
    Squad->SetStringField(TEXT("owner_player_id"), TEXT("player-a"));
    Squad->SetStringField(TEXT("datasheet_id"), TEXT("000000592"));
    Units->SetObjectField(TEXT("Unit-A"), Squad);
    auto Enemy = Visible(TEXT("Unit-B"));
    Enemy->SetStringField(TEXT("owner_player_id"), TEXT("player-b"));
    Enemy->SetStringField(TEXT("datasheet_id"), TEXT("000002638"));
    Enemy->SetArrayField(TEXT("model_instance_ids"), TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueString>(TEXT("Model-B"))});
    Units->SetObjectField(TEXT("Unit-B"), Enemy);
    auto Defender = Visible(TEXT("Unit-B"));
    Defender->SetStringField(TEXT("model_instance_id"), TEXT("Model-B"));
    Cards->SetObjectField(TEXT("Model-B"), Defender);

    const auto Originals = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Examples = Proposal->GetArrayField(TEXT("target_candidates"));
    TArray<TSharedPtr<FJsonValue>> Members, Weapons, Candidates;
    for (int32 Member = 1; Member <= 5; ++Member)
    {
        const FString Id = FString::Printf(TEXT("Ranger.%d"), Member);
        const auto Model = MakeShared<FJsonObject>(*Ranger);
        Model->SetStringField(TEXT("model_instance_id"), Id);
        const auto Pose = MakeShared<FJsonObject>(*Ranger->GetObjectField(TEXT("pose")));
        const auto Point = MakeShared<FJsonObject>(*Pose->GetObjectField(TEXT("position")));
        Point->SetNumberField(TEXT("x_inches"), 14 + Member * 2);
        Pose->SetObjectField(TEXT("position"), Point);
        Model->SetObjectField(TEXT("pose"), Pose);
        Models->SetObjectField(Id, Model);
        Members.Add(MakeShared<FJsonValueString>(Id));
        auto Card = Visible(TEXT("Unit-A"));
        Card->SetStringField(TEXT("model_instance_id"), Id);
        Cards->SetObjectField(Id, Card);
        for (const bool bRifle : {false, true})
        {
            const bool bLegal = Member == 4 && bRifle;
            const FString Copy = FString::Printf(TEXT("Physical.%d"), Weapons.Num() + 1);
            const FString Gear = bRifle ? TEXT("000000592:long-rifle") : TEXT("000000592:shuriken-pistol");
            const auto Weapon = MakeShared<FJsonObject>(*Originals[bRifle ? 1 : 0]->AsObject());
            const auto Candidate = MakeShared<FJsonObject>(*Examples[bLegal ? 0 : 1]->AsObject());
            const auto Context = MakeShared<FJsonObject>(*Candidate->GetObjectField(TEXT("weapon_ability_selection_context")));
            const auto Profile = MakeShared<FJsonObject>(*Weapon->GetObjectField(TEXT("weapon_profile")));
            Profile->SetStringField(TEXT("profile_id"), Gear + TEXT(":standard"));
            Profile->SetStringField(TEXT("name"), bRifle ? TEXT("Long rifle") : TEXT("Shuriken pistol"));
            Weapon->SetObjectField(TEXT("weapon_profile"), Profile);
            Weapon->SetStringField(TEXT("wargear_id"), Gear);
            Weapon->SetStringField(TEXT("model_instance_id"), Id);
            const auto Binding = MakeShared<FJsonObject>();
            Binding->SetStringField(TEXT("target_unit_instance_id"), TEXT("Unit-B"));
            Binding->SetObjectField(TEXT("weapon_profile"), Profile);
            Context->SetArrayField(TEXT("target_profiles"), TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(Binding)});
            Context->SetStringField(TEXT("weapon_instance_id"), Copy);
            Candidate->SetObjectField(TEXT("weapon_ability_selection_context"), Context);
            for (const auto& Part : {Weapon, Candidate})
            {
                Part->SetStringField(TEXT("weapon_instance_id"), Copy);
                Part->SetStringField(TEXT("weapon_profile_id"), Gear + TEXT(":standard"));
            }
            if (bLegal)
            {
                Candidate->SetStringField(TEXT("observer_model_id"), Id);
                Candidate->GetObjectField(TEXT("line_of_sight_witness"))->SetStringField(TEXT("observer_model_id"), Id);
            }
            Weapons.Add(MakeShared<FJsonValueObject>(Weapon));
            Candidates.Insert(MakeShared<FJsonValueObject>(Candidate), 0);
        }
    }
    Squad->SetArrayField(TEXT("model_instance_ids"), MoveTemp(Members));
    Proposal->SetArrayField(TEXT("available_weapons"), MoveTemp(Weapons));
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Candidates));
    return true;
}
}

namespace LiveCoreOverwatchTest
{
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& GameId);
}

namespace LiveCoreDeclarationTest
{
bool ScoutRifles(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Proposal,
    const FString& Enemy, const TCHAR* Type, bool bAllEligible = false);

// Synthetic 49.4 controls. Use the same public board as the paid activation test.
// Reverse candidate order and keep one unavailable bearer between eligible rows.
bool LoadSnap(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game)
{
    TSharedPtr<FJsonObject> Fixture, Context, Debit;
    Boundary::FReadError Error;
    const FString Shooter = TEXT("army-beta:scout-redeploy-unit");
    const FString Enemy = TEXT("army-alpha:scout-redeploy-unit");
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    const FString Origin = TEXT("view-request-") + FString::ChrN(64, TEXT('b'));
    const FString Result = TEXT("view-result-") + FString::ChrN(64, TEXT('c'));
    const FString Window = TEXT("view-window-") + FString::ChrN(64, TEXT('d'));
    const FString Source = TEXT(R"({
        "request_kind":"out_of_phase_shooting","source_rule_id":"core:fire-overwatch",
        "source_context":{"source_kind":"fire_overwatch","trigger_kind":"end_phase",
            "trigger_payload":{"timing_window_id":"$window","trigger_window":"end_opponent_movement_phase"},
            "stratagem_use":{"use_id":"Use.1","player_id":"player-b","active_player_id":"player-a",
                "request_id":"$origin","result_id":"$result","timing_window_id":"$window",
                "battle_round":1,"phase":"movement","selected_option_id":"submit_parameterized_payload",
                "stratagem_id":"fire-overwatch","source_id":"gw-11e-core-stratagems:core:fire-overwatch",
                "handler_id":"core:fire-overwatch","effects_resolved":true,"unresolved_reason":null,
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-b","target_unit_instance_id":"$unit"},
                "targeted_unit_instance_ids":["$unit"],"affected_unit_instance_ids":["$unit"],
                "command_point_transaction_id":"Debit.1","command_point_cost":1,"command_point_modifier_ids":[],
                "command_point_modifier_source_ids":[],"effect_selection":null,"effect_payload":null}}
    })");
    const FString Tx = TEXT(R"({"transaction_id":"Debit.1","player_id":"player-b","battle_round":1,"amount":-1,
        "source_kind":"stratagem_spend","source_id":"Use.1","cap_exempt":false})");
    if (!LiveCoreOverwatchTest::Build(Test, Root, Game) || !LoadDeclaration(Fixture) ||
        !Boundary::ParseObject(Source.Replace(TEXT("$unit"), *Shooter).Replace(TEXT("$origin"), *Origin)
            .Replace(TEXT("$result"), *Result).Replace(TEXT("$window"), *Window), Context, Error) ||
        !Boundary::ParseObject(Tx, Debit, Error)) { return false; }

    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Use = Context->GetObjectField(TEXT("source_context"))->GetObjectField(TEXT("stratagem_use"));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Use)});
    for (const auto& Value : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Value->AsObject();
        if (Ledger->GetStringField(TEXT("player_id")) != TEXT("player-b")) { continue; }
        Ledger->SetNumberField(TEXT("command_points"), 0);
        Ledger->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(Debit)});
    }
    const auto Pending = Fixture->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Proposal = Payload->GetObjectField(TEXT("proposal_request"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    Pending->GetObjectField(TEXT("interaction"))->SetArrayField(TEXT("selected_entity_ids"), {MakeShared<FJsonValueString>(Shooter)});
    Payload->SetObjectField(TEXT("request_context"), Context);
    for (const auto& Part : {Pending, Proposal})
    {
        Part->SetStringField(TEXT("request_id"), Request);
        Part->SetStringField(TEXT("actor_id"), TEXT("player-b"));
    }
    Proposal->SetStringField(TEXT("phase"), TEXT("movement"));
    Proposal->SetNumberField(TEXT("battle_round"), 1);
    Proposal->SetStringField(TEXT("game_id"), Game);
    Proposal->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    Proposal->SetStringField(TEXT("unit_instance_id"), Shooter);
    Proposal->SetField(TEXT("selected_shooting_type"), MakeShared<FJsonValueNull>());
    Proposal->SetStringField(TEXT("source_decision_request_id"), Origin);
    Proposal->SetStringField(TEXT("source_decision_result_id"), Result);
    return ScoutRifles(View, Proposal, Enemy, TEXT("snap"));
}

static void SetCommandGrants(const TSharedPtr<FJsonObject>& Ledger, const TCHAR* First, const TCHAR* Second,
    bool bAfterArrivals = false, bool bReply = false)
{
    const auto Player = Ledger->GetStringField(TEXT("player_id"));
    const auto Grant = [&](const TCHAR* Active, int32 Round)
    {
        const auto Tx = MakeShared<FJsonObject>();
        Tx->SetStringField(TEXT("transaction_id"), Player + (Round == 1 ? TEXT(":grant:") : TEXT(":grant2:")) + Active);
        Tx->SetStringField(TEXT("source_id"), FString::Printf(
            TEXT("gw-11e-core-rules:command-phase:gain-core-cp:round-%02d:active-%s"), Round, Active));
        Tx->SetStringField(TEXT("source_kind"), TEXT("command_phase_start"));
        Tx->SetStringField(TEXT("player_id"), Player);
        Tx->SetNumberField(TEXT("battle_round"), Round);
        Tx->SetNumberField(TEXT("amount"), 1);
        Tx->SetBoolField(TEXT("cap_exempt"), true);
        return MakeShared<FJsonValueObject>(Tx);
    };
    TArray<TSharedPtr<FJsonValue>> Grants{Grant(First, 1), Grant(Second, 1)};
    if (bAfterArrivals) { Grants.Add(Grant(First, 2)); }
    if (bReply) { Grants.Add(Grant(Second, 2)); }
    Ledger->SetArrayField(TEXT("transactions"), MoveTemp(Grants));
}

static void SetShootingTurn(const TSharedPtr<FJsonObject>& View, bool bSecondTurn)
{
    const TCHAR* Actor = bSecondTurn ? TEXT("player-b") : TEXT("player-a");
    View->SetStringField(TEXT("viewer_player_id"), Actor);
    View->SetStringField(TEXT("active_player_id"), Actor);
    if (bSecondTurn)
    {
        for (const auto& Entry : View->GetArrayField(TEXT("public_command_point_ledgers")))
        {
            Entry->AsObject()->SetNumberField(TEXT("command_points"), 2);
            SetCommandGrants(Entry->AsObject(), TEXT("player-a"), TEXT("player-b"));
        }
    }
    View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
}

// Request-only builders let the 49.5 tests supply their own board and viewer.
static bool BuildInPhaseRequest(const TSharedPtr<FJsonObject>& View, TSharedPtr<FJsonObject>& Pending,
    const FString& Game, bool bAssault, bool bAllEligible, bool bSecondTurn)
{
    const auto& Source = DeclarationTemplate();
    if (!Source) { return false; }
    Pending = LiveCoreTestJson::CopyObject(Source->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision")));
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const TCHAR* Actor = bSecondTurn ? TEXT("player-b") : TEXT("player-a");
    const FString Shooter = bSecondTurn ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit");
    const FString Enemy = bSecondTurn ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit");
    const FString Request = TEXT("view-request-") + FString::ChrN(64, TEXT('a'));
    Pending->SetStringField(TEXT("actor_id"), Actor);
    Proposal->SetStringField(TEXT("actor_id"), Actor);
    Proposal->SetStringField(TEXT("active_player_id"), Actor);
    Pending->GetObjectField(TEXT("interaction"))->SetArrayField(TEXT("selected_entity_ids"), {MakeShared<FJsonValueString>(Shooter)});
    Pending->SetStringField(TEXT("request_id"), Request);
    Proposal->SetStringField(TEXT("request_id"), Request);
    Proposal->SetStringField(TEXT("game_id"), Game);
    Proposal->SetNumberField(TEXT("battle_round"), 1);
    Proposal->SetStringField(TEXT("unit_instance_id"), Shooter);
    Proposal->SetStringField(TEXT("source_decision_request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('b')));
    Proposal->SetStringField(TEXT("source_decision_result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('c')));
    const TCHAR* Type = bAssault ? TEXT("assault") : TEXT("normal");
    Proposal->SetStringField(TEXT("selected_shooting_type"), Type);
    const auto Profile = Proposal->GetArrayField(TEXT("available_weapons"))[0]->AsObject()->GetObjectField(TEXT("weapon_profile"));
    Profile->SetArrayField(TEXT("keywords"), {MakeShared<FJsonValueString>(TEXT("Assault")),
        MakeShared<FJsonValueString>(TEXT("Rapid Fire"))});
    if (!ScoutRifles(View, Proposal, Enemy, Type, bAllEligible)) { return false; }
    const auto& Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    for (int32 I : {0, 1})
    {
        Candidates[I]->AsObject()->SetArrayField(TEXT("targeting_rule_ids"),
            {MakeShared<FJsonValueString>(TEXT("core-rules:benefit-of-cover"))});
    }
    return true;
}

bool BuildScoutDeclaration(const TSharedPtr<FJsonObject>& View, TSharedPtr<FJsonObject>& Pending, const FString& Game)
{
    return BuildInPhaseRequest(View, Pending, Game, false, false, false);
}

// Synthetic in-phase declaration after the other player declines Overwatch.
static bool BuildInPhaseSquad(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game,
    bool bAssault, bool bAllEligible, bool bSecondTurn = false)
{
    if (!LiveCoreOverwatchTest::Build(Test, Root, Game)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    SetShootingTurn(View, bSecondTurn);
    TSharedPtr<FJsonObject> Pending;
    if (!BuildInPhaseRequest(View, Pending, Game, bAssault, bAllEligible, bSecondTurn)) { return false; }
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Board->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {Proposal->TryGetField(TEXT("unit_instance_id"))});
    return true;
}

// Shared fixture entry point for the creation and receipt tests.
bool LoadInPhaseSquad(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game,
    bool bAssault, bool bSecondTurn = false)
{
    return BuildInPhaseSquad(Test, Root, Game, bAssault, false, bSecondTurn);
}

// Build the round-two variant from the same public model and card fixture.
// The placed models retain their original reserve kinds.
bool PlaceScoutReserves(const TSharedPtr<FJsonObject>& Root)
{
    const auto View = Root->GetObjectField(TEXT("projection"));
    View->SetNumberField(TEXT("battle_round"), 2);
    View->GetObjectField(TEXT("pending_proposal"))->SetNumberField(TEXT("battle_round"), 2);
    for (const auto& Entry : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        Entry->AsObject()->SetNumberField(TEXT("command_points"), 3);
        SetCommandGrants(Entry->AsObject(), TEXT("player-a"), TEXT("player-b"), true);
    }
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Place = [&](const TCHAR* Unit, const TArray<FVector2D>& Points)
    {
        const auto& Members = Units->GetObjectField(Unit)->GetArrayField(TEXT("model_instance_ids"));
        if (Members.Num() != Points.Num()) { return false; }
        for (int32 I = 0; I < Members.Num(); ++I)
        {
            const auto Model = Models->GetObjectField(Members[I]->AsString());
            const auto Position = MakeShared<FJsonObject>();
            Position->SetNumberField(TEXT("x_inches"), Points[I].X);
            Position->SetNumberField(TEXT("y_inches"), Points[I].Y);
            Position->SetNumberField(TEXT("z_inches"), 0);
            const auto Pose = MakeShared<FJsonObject>();
            Pose->SetObjectField(TEXT("position"), Position);
            Pose->SetNumberField(TEXT("facing_degrees"), 0);
            Model->SetObjectField(TEXT("pose"), Pose);
            Model->SetStringField(TEXT("state"), TEXT("placed"));
        }
        return true;
    };
    return Place(TEXT("army-alpha:strategic-reserve-unit"), {FVector2D(7, 57)}) &&
        Place(TEXT("army-alpha:deep-strike-unit"), {FVector2D(2, 56), FVector2D(2, 58), FVector2D(4, 58)});
}

bool ScoutRifles(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Proposal,
    const FString& Enemy, const TCHAR* Type, bool bAllEligible)
{
    const FString Shooter = Proposal->GetStringField(TEXT("unit_instance_id"));
    const FString Request = Proposal->GetStringField(TEXT("request_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto& Members = Units->GetObjectField(Shooter)->GetArrayField(TEXT("model_instance_ids"));
    const auto& Targets = Units->GetObjectField(Enemy)->GetArrayField(TEXT("model_instance_ids"));
    if (Members.Num() != 5 || Targets.Num() != 5) { return false; }
    const auto Weapon = Proposal->GetArrayField(TEXT("available_weapons"))[0]->AsObject();
    const auto Profile = Weapon->GetObjectField(TEXT("weapon_profile"));
    Profile->SetStringField(TEXT("name"), TEXT("Core bolt rifle"));
    Profile->SetStringField(TEXT("profile_id"), TEXT("core-bolt-rifle:standard"));
    Profile->GetObjectField(TEXT("attack_profile"))->SetNumberField(TEXT("fixed_attacks"), 2);
    Profile->GetObjectField(TEXT("range_profile"))->SetNumberField(TEXT("distance_inches"), 24);
    Weapon->SetStringField(TEXT("wargear_id"), TEXT("core-bolt-rifle"));
    Weapon->SetStringField(TEXT("weapon_profile_id"), TEXT("core-bolt-rifle:standard"));
    const auto Examples = Proposal->GetArrayField(TEXT("target_candidates"));
    TArray<TSharedPtr<FJsonValue>> Weapons, Candidates;
    for (int32 I = 0; I < 5; ++I)
    {
        const bool bLegal = bAllEligible || I != 2;
        const FString Id = Members[I]->AsString();
        const FString Copy = TEXT("weapon-instance:") + FString::ChrN(64, static_cast<TCHAR>(TEXT('a') + I));
        const auto Rifle = MakeShared<FJsonObject>(*Weapon);
        Rifle->SetStringField(TEXT("model_instance_id"), Id);
        Rifle->SetStringField(TEXT("weapon_instance_id"), Copy);
        const auto Shot = MakeShared<FJsonObject>(*Examples[bLegal ? 0 : 1]->AsObject());
        Shot->SetStringField(TEXT("attacker_unit_instance_id"), Shooter);
        Shot->SetStringField(TEXT("target_unit_instance_id"), Enemy);
        Shot->SetStringField(TEXT("weapon_profile_id"), TEXT("core-bolt-rifle:standard"));
        Shot->SetStringField(TEXT("weapon_instance_id"), Copy);
        const auto Ability = MakeShared<FJsonObject>();
        const auto Target = MakeShared<FJsonObject>();
        Target->SetStringField(TEXT("target_unit_instance_id"), Enemy);
        Target->SetObjectField(TEXT("weapon_profile"), Profile);
        Ability->SetArrayField(TEXT("target_profiles"), {MakeShared<FJsonValueObject>(Target)});
        Ability->SetStringField(TEXT("source_request_id"), Request);
        Ability->SetStringField(TEXT("weapon_instance_id"), Copy);
        Shot->SetObjectField(TEXT("weapon_ability_selection_context"), Ability);
        if (bLegal)
        {
            Shot->SetStringField(TEXT("observer_model_id"), Id);
            Shot->SetArrayField(TEXT("shooting_types"), {MakeShared<FJsonValueString>(FString(Type))});
            Shot->SetArrayField(TEXT("target_in_range_model_ids"), {Targets[0], Targets[4]});
            Shot->SetArrayField(TEXT("target_visible_model_ids"), {Targets[0], Targets[1]});
            const auto Witness = MakeShared<FJsonObject>(*Shot->GetObjectField(TEXT("line_of_sight_witness")));
            Witness->SetStringField(TEXT("observer_model_id"), Id);
            Witness->SetArrayField(TEXT("target_model_ids"), Targets);
            Witness->SetArrayField(TEXT("visible_model_ids"), {Targets[0], Targets[1]});
            Witness->SetArrayField(TEXT("fully_visible_model_ids"), {Targets[0]});
            Witness->SetBoolField(TEXT("unit_fully_visible"), false);
            TArray<TSharedPtr<FJsonValue>> Records;
            for (int32 J = 0; J < 5; ++J)
            {
                auto Evidence = MakeShared<FJsonObject>();
                Evidence->SetBoolField(TEXT("model_visible"), J < 2);
                Evidence->SetBoolField(TEXT("model_fully_visible"), J == 0);
                auto Row = MakeShared<FJsonObject>(*Evidence);
                Row->SetObjectField(TEXT("evidence"), Evidence);
                Row->SetField(TEXT("target_model_id"), Targets[J]);
                Records.Add(MakeShared<FJsonValueObject>(Row));
            }
            Witness->SetArrayField(TEXT("model_records"), MoveTemp(Records));
            Shot->SetObjectField(TEXT("line_of_sight_witness"), Witness);
        }
        Weapons.Add(MakeShared<FJsonValueObject>(Rifle));
        Candidates.Insert(MakeShared<FJsonValueObject>(Shot), 0);
    }
    Proposal->SetArrayField(TEXT("available_weapons"), MoveTemp(Weapons));
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Candidates));
    return true;
}
}

// Synthetic B2 reply after both arrivals. Keep the reversed candidate order,
// lead with an unavailable target and vary the order of the profile lists.
static void AddScoutReplyTargets(const TSharedPtr<FJsonObject>& Root)
{
    using namespace LiveCoreDeclarationTest;
    const auto View = Root->GetObjectField(TEXT("projection"));
    for (const auto& Entry : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        Entry->AsObject()->SetNumberField(TEXT("command_points"), 4);
        SetCommandGrants(Entry->AsObject(), TEXT("player-a"), TEXT("player-b"), true, true);
    }
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    TArray<TSharedPtr<FJsonValue>> Matrix;
    for (const auto& Value : Proposal->GetArrayField(TEXT("target_candidates")))
    {
        const auto Scout = Value->AsObject();
        const auto Context = Scout->GetObjectField(TEXT("weapon_ability_selection_context"));
        auto Profiles = Context->GetArrayField(TEXT("target_profiles"));
        for (const TCHAR* Target : {TEXT("army-alpha:deep-strike-unit"), TEXT("army-alpha:strategic-reserve-unit")})
        {
            const auto Binding = MakeShared<FJsonObject>(*Profiles[0]->AsObject());
            Binding->SetStringField(TEXT("target_unit_instance_id"), Target);
            Profiles.Add(MakeShared<FJsonValueObject>(Binding));
            const auto Unavailable = MakeShared<FJsonObject>(*Scout);
            Unavailable->SetStringField(TEXT("target_unit_instance_id"), Target);
            Unavailable->SetBoolField(TEXT("is_legal"), false);
            Unavailable->SetStringField(TEXT("violation_code"), TEXT("out_of_range"));
            Unavailable->SetStringField(TEXT("message"), TEXT("No target model is within the weapon's range profile."));
            for (const TCHAR* Key : {TEXT("observer_model_id"), TEXT("line_of_sight_witness")})
            { Unavailable->SetField(Key, MakeShared<FJsonValueNull>()); }
            for (const TCHAR* Key : {TEXT("shooting_types"), TEXT("targeting_rule_ids"),
                TEXT("target_visible_model_ids"), TEXT("target_in_range_model_ids")})
            { Unavailable->SetArrayField(Key, {}); }
            Matrix.Add(MakeShared<FJsonValueObject>(Unavailable));
        }
        Profiles.Swap(0, 2);
        Context->SetArrayField(TEXT("target_profiles"), MoveTemp(Profiles));
        Matrix.Add(Value);
    }
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Matrix));
}

static bool CheckInPhaseSquadDeclaration(FAutomationTestBase& Test, bool bAssault, int32 EligibleCount = 4,
    bool bSecondTurn = false, bool bAfterArrivals = false, bool bReplyMatrix = false)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    const TCHAR* Viewer = bSecondTurn ? TEXT("player-b") : TEXT("player-a");
    const int32 Balance = bReplyMatrix ? 4 : bAfterArrivals ? 3 : bSecondTurn ? 2 : 1;
    if (!Test.TestTrue(TEXT("Synthetic Scout offer"),
        BuildInPhaseSquad(Test, Root, TEXT("game-Test"), bAssault, EligibleCount == 5, bSecondTurn) &&
        (!bAfterArrivals || PlaceScoutReserves(Root)))) { return false; }
    // Candidates are reversed relative to the inventory in this fixture.
    const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
    auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    TArray<int32> Eligible = {0, 1, 3, 4};
    if (EligibleCount == 5) { Eligible.Insert(2, 2); }
    while (Eligible.Num() > EligibleCount)
    {
        const int32 Index = 4 - Eligible.Pop();
        const auto Unavailable = MakeShared<FJsonObject>(*Candidates[2]->AsObject());
        for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_ability_selection_context")})
        { Unavailable->SetField(Key, Candidates[Index]->AsObject()->TryGetField(Key)); }
        Candidates[Index] = MakeShared<FJsonValueObject>(Unavailable);
    }
    Proposal->SetArrayField(TEXT("target_candidates"), Candidates);
    if (bReplyMatrix) { AddScoutReplyTargets(Root); }
    const FString InitialWire = DeclarationWire(Root);
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const FString& Body) { return ReadProjection(Body, State.SessionId, State, Error,
        Viewer, TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!bAssault && EligibleCount > 0)
    {
        FLiveCoreState Legacy;
        Test.TestTrue(TEXT("No Normal Scout squad editor on 49.3 at any eligible count"),
            ReadProjection(InitialWire, State.SessionId, Legacy, Error, Viewer,
                TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core493) && !Legacy.Shooting &&
            Legacy.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    }
    if (EligibleCount == 0 || (bAssault && (bAfterArrivals || EligibleCount != 4)) ||
        (bSecondTurn && !bReplyMatrix && (bAssault || bAfterArrivals || EligibleCount != 4)))
    {
        return Test.TestTrue(TEXT("Unsupported combinations of shooter, type and count stay unavailable"), Read(InitialWire) && !State.Shooting &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    }
    if (!Test.TestTrue(TEXT("The active player may choose the eligible bearers"), Read(InitialWire) && State.Shooting &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Shooting && State.Options.IsEmpty() &&
        !State.Overwatch && State.PublicPoints && State.PublicPoints->CommandA == Balance && State.PublicPoints->CommandB == Balance &&
        State.Shooting->IsInPhaseSquad() && State.Shooting->IsAssault() == bAssault && !State.Shooting->bOverwatchSnap && !State.Shooting->bRangerRifle &&
        State.Shooting->SquadGameId.Equals(TEXT("game-Test"), ESearchCase::CaseSensitive) && State.Shooting->SnapGameId.IsEmpty() &&
        State.Shooting->Weapons.Num() == 5 && State.Shooting->EligibleCount == EligibleCount && State.Shooting->EligibleIndex == INDEX_NONE))
    { return false; }
    const auto Offer = State.Shooting;
    const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    Test.TestEqualSensitive(TEXT("Shooter"), Offer->UnitId,
        FString(bSecondTurn ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit")));
    Test.TestEqualSensitive(TEXT("Opposing squad"), Offer->TargetUnitId,
        FString(bSecondTurn ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit")));
    Test.TestTrue(TEXT("Only completely unavailable enemy units receive a range summary"),
        bReplyMatrix ? Offer->OutOfRangeTargetIds.Num() == 2 &&
            Offer->OutOfRangeTargetIds.Contains(TEXT("army-alpha:deep-strike-unit")) &&
            Offer->OutOfRangeTargetIds.Contains(TEXT("army-alpha:strategic-reserve-unit")) :
            Offer->OutOfRangeTargetIds.IsEmpty());
    Test.TestEqualSensitive(TEXT("Third copy follows the issued availability"), Offer->Weapons[2].UnavailableReason,
        EligibleCount == 5 ? FString() : FString(TEXT("out_of_range")));
    for (int32 I = 0; I < Weapons.Num(); ++I)
    {
        const FString Id = Weapons[I]->AsObject()->GetStringField(TEXT("model_instance_id"));
        const Warhammer::LiveCore::FScoutRifleRow Row{Offer, I};
        const int32 Model = Row.BearerIndex(State);
        Test.TestTrue(TEXT("Only Normal squad rows inspect their exact bearer, regardless of availability"),
            bAssault ? Model == INDEX_NONE : State.Models.IsValidIndex(Model) &&
                State.Models[Model].Id.Equals(Id, ESearchCase::CaseSensitive) && Row.Highlights(State, Model));
        Test.TestEqualSensitive(TEXT("Number and bearer follow inventory order"), Offer->WeaponLabel(I),
            FString::Printf(TEXT("%s\n%d. Core bolt rifle"), *Id, I + 1));
    }
    const FString Command = TEXT("scout-squad-test");
    constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
    FLiveCoreShootingReview Review;
    Test.TestTrue(TEXT("No default selection or combined Hold Fire"), MakeShootingCommand(State, *Offer, Command).IsEmpty() &&
        !Review.Begin(Offer, {0}, Hold) && MakeShootingCommand(State, *Offer, Command, {0}, Hold).IsEmpty());
    TArray<TArray<int32>> InvalidSelections = {{}, {0, 0}, {-1}, {5}, {0, 1, 2, 3, 4, 4}};
    if (EligibleCount < 5)
    {
        InvalidSelections.Add(TArray<int32>{2});
        InvalidSelections.Add(TArray<int32>{1, 2});
        InvalidSelections.Add(TArray<int32>{0, 1, 2, 3, 4});
    }
    for (const TArray<int32>& Invalid : InvalidSelections)
    {
        Test.TestTrue(TEXT("Invalid or empty Fire selection cannot be reviewed or serialized"),
            !Review.Begin(Offer, Invalid) && MakeShootingCommand(State, *Offer, Command, Invalid).IsEmpty());
    }

    if (EligibleCount != 4)
    {
        TArray<int32> Toggled;
        Test.TestTrue(TEXT("One or more eligible Scouts always require a toggle"),
            Offer->UsesExplicitSelection() && !Offer->ToggleSelection(Toggled, INDEX_NONE) &&
            !Offer->ToggleSelection(Toggled, 5) && Toggled.IsEmpty() &&
            Offer->ToggleSelection(Toggled, 0) && Toggled.Num() == 1 && Toggled[0] == 0 &&
            Offer->ToggleSelection(Toggled, 0) && Toggled.IsEmpty());
        for (int32 Index = 0; Index < Weapons.Num(); ++Index)
        {
            if (Eligible.Contains(Index)) { continue; }
            Test.TestTrue(TEXT("No review or command for any range exclusion"),
                !Offer->ToggleSelection(Toggled, Index) && Toggled.IsEmpty() &&
                !Review.Begin(Offer, {Index}) && MakeShootingCommand(State, *Offer, Command, {Index}).IsEmpty());
        }
        auto Inconsistent = MakeShared<FLiveCoreShootingOffer>(*Offer);
        ++Inconsistent->EligibleCount;
        Test.TestTrue(TEXT("A count cannot enable a missing rifle or Hold Fire"),
            !Review.Begin(Inconsistent, {0}) && !Review.Begin(Inconsistent, {}, Hold));
    }
    // Explicit Hold Fire and every nonempty subset, selected in reverse order.
    for (int32 Mask = 0; Mask < (1 << Eligible.Num()); ++Mask)
    {
        TArray<int32> Selected;
        for (int32 Bit = Eligible.Num() - 1; Bit >= 0; --Bit)
        {
            if (Mask & (1 << Bit)) { Selected.Add(Eligible[Bit]); }
        }
        const auto Choice = Mask == 0 ? Hold : ELiveCoreShootingChoice::Fire;
        Boundary::FCommandEnvelope Wire;
        Boundary::FReadError ReadError;
        if (!Test.TestTrue(TEXT("Review one explicit choice against the issued request"),
            Review.Begin(Offer, Selected, Choice) && Review.Matches(Offer) && Review.Holding() == (Mask == 0) &&
            !Review.Begin(Offer, {0}) && Boundary::ReadCommandEnvelope(
                MakeShootingCommand(State, *Offer, Command, Selected, Choice), Wire, ReadError, Boundary::EWireProfile::Contract49) &&
            Wire.RequestId && Wire.RequestId->Equals(Proposal->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
            Wire.ExpectedSessionRevision == Offer->Revision && Wire.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
        const auto Body = Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Rows = Body->GetArrayField(TEXT("declarations"));
        if (!Test.TestTrue(TEXT("Only the reviewed rifles, no payment or deck selection"),
            Body->Values.Num() == 10 && Body->GetStringField(TEXT("proposal_kind")) == TEXT("shooting_declaration") &&
            Body->GetStringField(TEXT("proposal_request_id")).Equals(*Wire.RequestId, ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("player_id")).Equals(Viewer, ESearchCase::CaseSensitive) &&
            Body->GetNumberField(TEXT("battle_round")) == (bAfterArrivals ? 2 : 1) &&
            Body->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")) && Rows.Num() == Selected.Num())) { return false; }
        for (const TCHAR* Key : {TEXT("unit_instance_id"), TEXT("source_decision_request_id"),
            TEXT("source_decision_result_id"), TEXT("visibility_cache_key")})
        { Test.TestEqualSensitive(TEXT("Exact issued context"), Body->GetStringField(Key), Proposal->GetStringField(Key)); }
        int32 Next = 0;
        for (int32 I = 0; I < Weapons.Num(); ++I)
        {
            Test.TestEqual(TEXT("Review reflects each chosen bearer"), Review.Includes(I), Selected.Contains(I));
            if (!Selected.Contains(I)) { continue; }
            const auto Rifle = Weapons[I]->AsObject();
            const auto Row = Rows[Next++]->AsObject();
            Test.TestEqualSensitive(TEXT("Bearer in issued order"), Row->GetStringField(TEXT("attacker_model_instance_id")),
                Rifle->GetStringField(TEXT("model_instance_id")));
            for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("wargear_id"), TEXT("weapon_profile_id")})
            { Test.TestEqualSensitive(TEXT("Exact rifle and profile"), Row->GetStringField(Key), Rifle->GetStringField(Key)); }
            Test.TestEqualSensitive(TEXT("One opposing squad"), Row->GetStringField(TEXT("target_unit_instance_id")), Offer->TargetUnitId);
            Test.TestTrue(TEXT("Only the issued shooting type"), Row->Values.Num() == 9 &&
                Row->GetStringField(TEXT("shooting_type")).Equals(bAssault ? TEXT("assault") : TEXT("normal"), ESearchCase::CaseSensitive) &&
                Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")));
        }
        Review.Cancel();
        Test.TestTrue(TEXT("Cancel clears the review"), !Review.Matches(Offer) && !Review.Holding());
    }
    Test.TestTrue(TEXT("Same-revision refresh invalidates both choices"), Review.Begin(Offer, {}, Hold) && Read(InitialWire) &&
        State.Shooting && State.Shooting->Revision == Offer->Revision && !Review.Matches(State.Shooting) &&
        MakeShootingCommand(State, *Offer, Command, {}, Hold).IsEmpty() && MakeShootingCommand(State, *Offer, Command, {0}).IsEmpty());
    Review.Cancel();
    if (EligibleCount == 1)
    {
        // Only the inventory order changes. The last row is now the only available copy.
        auto Reordered = Weapons;
        Reordered.Swap(0, 4);
        Proposal->SetArrayField(TEXT("available_weapons"), Reordered);
        TArray<int32> Chosen;
        const FString Copy = Reordered[4]->AsObject()->GetStringField(TEXT("weapon_instance_id"));
        Test.TestTrue(TEXT("An available last rifle still requires its own explicit toggle"),
            Read(DeclarationWire(Root)) && State.Shooting && State.Shooting->EligibleIndex == INDEX_NONE &&
            !State.Shooting->ToggleSelection(Chosen, 0) && Chosen.IsEmpty() &&
            State.Shooting->ToggleSelection(Chosen, 4) && Chosen.Num() == 1 && Chosen[0] == 4 &&
            Review.Begin(State.Shooting, Chosen) && Review.Includes(4) &&
            MakeShootingCommand(State, *State.Shooting, Command).IsEmpty() &&
            MakeShootingCommand(State, *State.Shooting, Command, Chosen).Contains(Copy, ESearchCase::CaseSensitive));
        Review.Cancel();
    }
    if (bAssault)
    {
        FLiveCoreState Legacy;
        Test.TestTrue(TEXT("No Assault editor on 49.3"), ReadProjection(InitialWire, State.SessionId, Legacy,
            Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core493) && !Legacy.Shooting);
        const auto RifleProfile = Weapons[0]->AsObject()->GetObjectField(TEXT("weapon_profile"));
        const auto Keywords = RifleProfile->TryGetField(TEXT("keywords"));
        RifleProfile->SetArrayField(TEXT("keywords"), {MakeShared<FJsonValueString>(TEXT("Rapid Fire"))});
        Test.TestTrue(TEXT("No Assault type without matching rifle keywords"), Read(DeclarationWire(Root)) && !State.Shooting);
        RifleProfile->SetField(TEXT("keywords"), Keywords);
        Proposal->SetStringField(TEXT("selected_shooting_type"), TEXT("normal"));
        Test.TestTrue(TEXT("Assault candidates under a Normal proposal"), Read(DeclarationWire(Root)) && !State.Shooting);
    }
    else
    {
        Proposal->SetStringField(TEXT("selected_shooting_type"), TEXT("assault"));
        Test.TestTrue(TEXT("Normal candidates under an Assault proposal"), Read(DeclarationWire(Root)) && !State.Shooting);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShortSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.ShortSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShortSquadTest::RunTest(const FString&)
{
    return CheckInPhaseSquadDeclaration(*this, false, 2) && CheckInPhaseSquadDeclaration(*this, false, 3) &&
        CheckInPhaseSquadDeclaration(*this, true, 3);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFullSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.FullSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreFullSquadTest::RunTest(const FString&)
{
    return CheckInPhaseSquadDeclaration(*this, false, 5) && CheckInPhaseSquadDeclaration(*this, true, 5);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSoloScoutTest,
    "Warhammer.LiveCore.Unit.Shooting.SoloScout494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSoloScoutTest::RunTest(const FString&)
{
    return CheckInPhaseSquadDeclaration(*this, false, 1) && CheckInPhaseSquadDeclaration(*this, false, 0) &&
        CheckInPhaseSquadDeclaration(*this, true, 1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalSquadTest::RunTest(const FString& Parameters)
{
    return CheckInPhaseSquadDeclaration(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAssaultSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.AssaultSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreAssaultSquadTest::RunTest(const FString&)
{
    return CheckInPhaseSquadDeclaration(*this, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSecondTurnSquadTest::RunTest(const FString&)
{
    // Every nonempty subset and Hold fire, including reversed input order.
    return CheckInPhaseSquadDeclaration(*this, false, 4, true) &&
        CheckInPhaseSquadDeclaration(*this, false, 3, true) &&
        CheckInPhaseSquadDeclaration(*this, false, 5, true) &&
        CheckInPhaseSquadDeclaration(*this, true, 4, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnSquadScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnSquadScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSecondTurnSquadScopeTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Warhammer::LiveCore::FScoutRifleRow;
    TSharedPtr<FJsonObject> Root;
    if (!LoadInPhaseSquad(*this, Root, TEXT("game-Test"), false, true)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]() { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("B shoots on B's turn"), Read() && State.Shooting &&
        State.PlayerHeader() == TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B"))) { return false; }
    const auto First = State.Shooting;
    const FScoutRifleRow Row{First, 0};
    FLiveCoreShootingReview Review;
    FLiveCoreState Waiting;
    Waiting.bHasSession = true;
    Waiting.SessionId = State.SessionId;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits without inheriting B's controls or review"),
        Row.BearerIndex(State) != INDEX_NONE && Review.Begin(First, {0, 1}) &&
        ReadProjection(DeclarationWire(Root), Waiting.SessionId, Waiting, Error, TEXT("player-a"),
            TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.Options.IsEmpty() &&
        Waiting.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B") &&
        !Waiting.Shooting && !Waiting.Overwatch && Row.BearerIndex(Waiting) == INDEX_NONE &&
        !Review.Matches(Waiting.Shooting) && MakeShootingCommand(Waiting, *First, TEXT("wait"), {0, 1}).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.Shooting && !State.Overwatch && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Object->SetField(Key, Saved);
    };
    const auto A = MakeShared<FJsonValueString>(TEXT("player-a"));
    Block(TEXT("Wrong turn"), View, TEXT("active_player_id"), A);
    Block(TEXT("Wrong proposal turn"), Proposal, TEXT("active_player_id"), A);
    Block(TEXT("Wrong proposal actor"), Proposal, TEXT("actor_id"), A);
    Block(TEXT("No reaction context"), Pending->GetObjectField(TEXT("payload")), TEXT("request_context"),
        MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Movement needs paid Snap"), View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("movement")));
    Block(TEXT("No Snap declaration in Shooting"), Proposal, TEXT("selected_shooting_type"), MakeShared<FJsonValueString>(TEXT("snap")));
    const auto Shot = Proposal->GetArrayField(TEXT("target_candidates"))[0]->AsObject();
    Block(TEXT("No friendly fire"), Shot, TEXT("target_unit_instance_id"), Proposal->TryGetField(TEXT("unit_instance_id")));
    Block(TEXT("No stale visibility"), Shot, TEXT("visibility_cache_key"), MakeShared<FJsonValueString>(TEXT("other")));
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Rows) { return MakeShared<FJsonValueArray>(MoveTemp(Rows)); };
    Block(TEXT("No earlier stratagem use"), View, TEXT("public_stratagem_use_records"),
        List({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    const auto Ledgers = View->GetArrayField(TEXT("public_command_point_ledgers"));
    for (const auto& Entry : Ledgers)
    {
        const auto Ledger = Entry->AsObject();
        const auto Grants = Ledger->GetArrayField(TEXT("transactions"));
        Block(TEXT("Both balances required"), Ledger, TEXT("command_points"), MakeShared<FJsonValueNumber>(1));
        Block(TEXT("Balances without grants"), Ledger, TEXT("transactions"), List({}));
        Block(TEXT("B did not go first"), Ledger, TEXT("transactions"),
            List({Grants[1], Grants[0]}));
        Block(TEXT("Unique transactions"), Grants[1]->AsObject(), TEXT("transaction_id"),
            Grants[0]->AsObject()->TryGetField(TEXT("transaction_id")));
        Block(TEXT("Only the Command grant"), Grants[1]->AsObject(), TEXT("source_kind"), MakeShared<FJsonValueString>(TEXT("other")));
    }
    for (const auto& Entry : View->GetArrayField(TEXT("public_victory_point_ledgers")))
    { Block(TEXT("No prior scoring"), Entry->AsObject(), TEXT("victory_points"), MakeShared<FJsonValueNumber>(1)); }
    if (!TestTrue(TEXT("Fresh B offer"), Read() && State.Shooting && State.PublicPoints &&
        !Review.Matches(State.Shooting) && Row.BearerIndex(State) == INDEX_NONE)) { return false; }
    const auto Offer = State.Shooting;
    const auto Stale = [&]()
    {
        return MakeShootingCommand(State, *Offer, TEXT("declare"), {0, 1}).IsEmpty() &&
            MakeShootingCommand(State, *Offer, TEXT("hold"), {}, ELiveCoreShootingChoice::HoldFire).IsEmpty();
    };
    State.PublicPoints->CommandB = 1;
    TestTrue(TEXT("Changed CP blocks Fire and Hold fire"), Stale());
    State.PublicPoints->CommandB = 2;
    State.PublicPoints->VictoryA = 1;
    TestTrue(TEXT("Changed VP blocks both choices"), Stale());
    State.PublicPoints->VictoryA = 0;
    State.Models.RemoveAt(0);
    TestTrue(TEXT("A missing Scout blocks both choices"), Stale());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivedSquadTest,
    "Warhammer.LiveCore.Unit.Shooting.ArrivedSquad494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreArrivedSquadTest::RunTest(const FString&)
{
    // The real position offers four rifles. Exercise the Normal editor's full range,
    // including the separate empty Hold fire intent and reversed inventory order.
    for (int32 Count = 0; Count <= 5; ++Count)
    {
        if (!CheckInPhaseSquadDeclaration(*this, false, Count, false, true)) { return false; }
    }
    return CheckInPhaseSquadDeclaration(*this, true, 4, false, true) &&
        CheckInPhaseSquadDeclaration(*this, false, 4, true, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreArrivedSquadScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.ArrivedSquadScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreArrivedSquadScopeTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LoadInPhaseSquad(*this, Root, TEXT("game-Test"), false) || !PlaceScoutReserves(Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&]()
    {
        return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
            TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494);
    };
    if (!TestTrue(TEXT("Normal Scouts after both arrivals"), Read() && State.Shooting &&
        State.Models.Num() == 14 && State.UnplacedModelCount == 0 && State.Shooting->Round == 2 &&
        State.PlayerHeader() == TEXT("PLAYER A   /   R2   /   TURN A   /   ACT A"))) { return false; }
    const auto First = State.Shooting;
    const Warhammer::LiveCore::FScoutRifleRow Row{First, 0};
    FLiveCoreShootingReview Review;
    constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
    FLiveCoreState Waiting;
    Waiting.bHasSession = true;
    Waiting.SessionId = State.SessionId;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without A's Hold fire review or bearer controls"),
        Review.Begin(First, {}, Hold) && ReadProjection(DeclarationWire(Root), Waiting.SessionId, Waiting, Error,
            TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        Waiting.PlayerHeader() == TEXT("PLAYER B   /   R2   /   TURN A   /   ACT A") && Waiting.Options.IsEmpty() &&
        !Waiting.Shooting && Row.BearerIndex(Waiting) == INDEX_NONE && !Review.Matches(Waiting.Shooting) &&
        MakeShootingCommand(Waiting, *First, TEXT("hold"), {}, Hold).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.Shooting && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Object->SetField(Key, Saved);
    };
    const auto StringValue = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), StringValue(TEXT("player-b")));
    Block(TEXT("Wrong proposal round"), Proposal, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    for (const auto& Entry : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Entry->AsObject();
        const auto Grants = Ledger->GetArrayField(TEXT("transactions"));
        Block(TEXT("Both balances required"), Ledger, TEXT("command_points"), MakeShared<FJsonValueNumber>(2));
        Block(TEXT("Two grants cannot explain three CP"), Ledger, TEXT("transactions"),
            MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Grants[0], Grants[1]}));
        const auto Last = Grants[2]->AsObject();
        Block(TEXT("Third grant must be round two"), Last, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
        Block(TEXT("Only A's Command grant"), Last, TEXT("source_id"), Grants[1]->AsObject()->TryGetField(TEXT("source_id")));
        Block(TEXT("No repeated grants"), Last, TEXT("transaction_id"), Grants[0]->AsObject()->TryGetField(TEXT("transaction_id")));
    }
    for (const auto& Entry : View->GetArrayField(TEXT("public_victory_point_ledgers")))
    { Block(TEXT("No prior scoring"), Entry->AsObject(), TEXT("victory_points"), MakeShared<FJsonValueNumber>(1)); }
    for (const TCHAR* Id : {TEXT("army-alpha:deep-strike-unit"), TEXT("army-alpha:strategic-reserve-unit")})
    {
        const auto Unit = Units->GetObjectField(Id);
        const FString Member = Unit->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
        const auto Model = Models->GetObjectField(Member);
        Block(TEXT("Both arrivals must still be placed"), Model, TEXT("state"), StringValue(TEXT("removed")));
        Block(TEXT("No deployed substitute"), Model->GetObjectField(TEXT("state_context")),
            TEXT("reserve_kind"), MakeShared<FJsonValueNull>());
        Block(TEXT("Wrong unit card"), Unit, TEXT("datasheet_id"), StringValue(TEXT("other")));
        Block(TEXT("Wrong bearer card"), View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Member),
            TEXT("datasheet_id"), StringValue(TEXT("other")));
        Block(TEXT("An arrival cannot fire a Scout rifle"), Proposal->GetArrayField(TEXT("available_weapons"))[0]->AsObject(),
            TEXT("model_instance_id"), StringValue(*Member));
    }
    if (!TestTrue(TEXT("Fresh A offer"), Read() && State.Shooting && State.PublicPoints &&
        !Review.Matches(State.Shooting) && Row.BearerIndex(State) == INDEX_NONE)) { return false; }
    const auto Offer = State.Shooting;
    const auto Stale = [&]()
    {
        return MakeShootingCommand(State, *Offer, TEXT("fire"), {0}).IsEmpty() &&
            MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold).IsEmpty();
    };
    State.PublicPoints->CommandA = 2;
    TestTrue(TEXT("Changed ledger blocks both commands"), Stale());
    State.PublicPoints->CommandA = 3;
    State.Models.Swap(0, 13);
    TestFalse(TEXT("Board order is immaterial"), MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold).IsEmpty());
    auto* Bearer = State.Models.FindByPredicate([&](const FLiveCoreModel& Model)
    { return Model.Id.Equals(Offer->Weapons[0].AttackerModelId, ESearchCase::CaseSensitive); });
    if (!TestTrue(TEXT("The rifle belongs to a placed Scout"), Bearer != nullptr)) { return false; }
    Bearer->Id = TEXT("other-bearer");
    TestTrue(TEXT("A changed bearer blocks Hold fire and Fire"), Stale());
    Bearer->Id = Offer->Weapons[0].AttackerModelId;
    State.Models[0].PlacedUnitId.Reset();
    TestTrue(TEXT("A lost membership also blocks Hold fire"), Stale());
    return true;
}

namespace LiveCoreReserveShootingTest
{
namespace Boundary = Warhammer::Migration::E01;
using FValues = TArray<TSharedPtr<FJsonValue>>;
constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;

// The two ordinary profiles from the standard fixture. Keep the actual Heavy
// descriptor even though this synthetic request issues no hit modifier.
static bool LoadProfile(bool bCannon, TSharedPtr<FJsonObject>& Profile)
{
    const FString Carbine = TEXT(R"({
        "name":"Core drop carbine","profile_id":"core-drop-carbine:standard","source_ids":[],"keywords":[],"abilities":[],
        "range_profile":{"kind":"distance","distance_inches":18},
        "attack_profile":{"fixed_attacks":3,"dice_expression":null},"damage_profile":{"fixed_damage":1,"dice_expression":null},
        "skill":{"characteristic":"ballistic_skill","value_kind":"numeric","raw":3,"base":3,"final":3,"applied_modifier_ids":[]},
        "strength":{"characteristic":"strength","value_kind":"numeric","raw":4,"base":4,"final":4,"applied_modifier_ids":[]},
        "armor_penetration":{"characteristic":"armor_penetration","value_kind":"numeric","raw":0,"base":0,"final":0,"applied_modifier_ids":[]}
    })");
    const FString Cannon = TEXT(R"({
        "name":"Core heavy cannon","profile_id":"core-heavy-cannon:standard","source_ids":[],"keywords":["Heavy"],
        "abilities":[{"ability_id":"heavy:stationary-or-policy-defined","name":"Heavy","ability_kind":"heavy",
            "timing":"movement_conditioned","condition":"stationary_or_policy_defined","parameters":[],"target_keywords":[]}],
        "range_profile":{"kind":"distance","distance_inches":48},
        "attack_profile":{"fixed_attacks":2,"dice_expression":null},"damage_profile":{"fixed_damage":3,"dice_expression":null},
        "skill":{"characteristic":"ballistic_skill","value_kind":"numeric","raw":4,"base":4,"final":4,"applied_modifier_ids":[]},
        "strength":{"characteristic":"strength","value_kind":"numeric","raw":10,"base":10,"final":10,"applied_modifier_ids":[]},
        "armor_penetration":{"characteristic":"armor_penetration","value_kind":"numeric","raw":-2,"base":-2,"final":-2,"applied_modifier_ids":[]}
    })");
    Boundary::FReadError Error;
    return Boundary::ParseObject(bCannon ? Cannon : Carbine, Profile, Error);
}

static FString Fingerprint(int32 Index)
{
    return FString::ChrN(62, TEXT('e')) + FString::Printf(TEXT("%02d"), Index);
}

// The third carbine has disjoint visible and in-range sets. A blocked
// copy still has range and witness records. A distant copy has neither.
static void SetSight(const TSharedPtr<FJsonObject>& Row, const TSharedPtr<FJsonValue>& Bearer,
    const FValues& Targets, int32 Index, const FString& Reason, const TSharedPtr<FJsonObject>& Proposal)
{
    const bool bLegal = Reason.IsEmpty();
    Row->SetBoolField(TEXT("is_legal"), bLegal);
    Row->SetArrayField(TEXT("targeting_rule_ids"), {});
    if (bLegal && Index == 2)
    { Row->SetArrayField(TEXT("targeting_rule_ids"), {MakeShared<FJsonValueString>(TEXT("core-rules:benefit-of-cover"))}); }
    if (!bLegal)
    {
        Row->SetStringField(TEXT("violation_code"), Reason);
        Row->SetStringField(TEXT("message"), Reason == TEXT("out_of_range") ?
            TEXT("No target model is within the weapon's range profile.") : TEXT("No target model is visible."));
        Row->SetArrayField(TEXT("shooting_types"), {});
    }
    if (Reason == TEXT("out_of_range"))
    {
        Row->SetField(TEXT("observer_model_id"), MakeShared<FJsonValueNull>());
        Row->SetField(TEXT("line_of_sight_witness"), MakeShared<FJsonValueNull>());
        Row->SetArrayField(TEXT("target_visible_model_ids"), {});
        Row->SetArrayField(TEXT("target_in_range_model_ids"), {});
        return;
    }
    FValues Seen, Range, Records, Pairs;
    for (int32 J = 0; J < Targets.Num(); ++J)
    {
        if (J < (Index == 2 ? 2 : Index == 1 ? 4 : 5)) { Range.Add(Targets[J]); }
        const bool bVisible = bLegal && (Index != 2 || J >= 2);
        if (bVisible) { Seen.Add(Targets[J]); }
        const auto Record = MakeShared<FJsonObject>();
        Record->SetBoolField(TEXT("model_visible"), bVisible);
        Record->SetBoolField(TEXT("model_fully_visible"), bVisible);
        const auto Evidence = MakeShared<FJsonObject>(*Record);
        Evidence->SetStringField(TEXT("algorithm_id"), TEXT("continuous-analytic-prism-visibility:2"));
        Evidence->SetStringField(TEXT("input_fingerprint"), Fingerprint(10 + Index * 5 + J));
        Evidence->SetStringField(TEXT("visibility_proof"), bVisible ? TEXT("clear_enclosure") : TEXT("blocked_cross_section"));
        Evidence->SetStringField(TEXT("full_visibility_proof"), bVisible ? TEXT("clear_enclosure") : TEXT("not_visible"));
        Evidence->SetField(TEXT("clear_corridor"), MakeShared<FJsonValueNull>());
        Evidence->SetField(TEXT("hidden_target_part"), MakeShared<FJsonValueNull>());
        Evidence->SetNumberField(TEXT("checked_witness_count"), 0);
        Record->SetObjectField(TEXT("evidence"), Evidence);
        Record->SetField(TEXT("target_model_id"), Targets[J]);
        Record->SetArrayField(TEXT("blocker_records"), {});
        Records.Add(MakeShared<FJsonValueObject>(Record));
        const auto Pair = MakeShared<FJsonObject>();
        Pair->SetField(TEXT("target_model_id"), Targets[J]);
        Pair->SetStringField(TEXT("input_fingerprint"), Fingerprint(30 + J));
        Pairs.Add(MakeShared<FJsonValueObject>(Pair));
    }
    const auto Witness = Row->GetObjectField(TEXT("line_of_sight_witness"));
    Witness->SetField(TEXT("observer_model_id"), Bearer);
    Witness->SetField(TEXT("ruleset_descriptor_hash"), Proposal->TryGetField(TEXT("ruleset_descriptor_hash")));
    Witness->SetField(TEXT("los_cache_key"), Proposal->TryGetField(TEXT("visibility_cache_key")));
    Witness->SetStringField(TEXT("context_fingerprint"), Fingerprint(1 + Index));
    Witness->SetBoolField(TEXT("unit_visible"), bLegal);
    Witness->SetBoolField(TEXT("unit_fully_visible"), Seen.Num() == Targets.Num());
    Witness->SetArrayField(TEXT("model_records"), MoveTemp(Records));
    Witness->SetArrayField(TEXT("visible_model_ids"), Seen);
    Witness->SetArrayField(TEXT("fully_visible_model_ids"), Seen);
    if (Index == 0)
    {
        const auto Rng = MakeShared<FJsonObject>();
        Rng->SetStringField(TEXT("version"), TEXT("unchanged-scalar-los-rng:1"));
        Rng->SetStringField(TEXT("context_fingerprint"), Fingerprint(35));
        Rng->SetArrayField(TEXT("pairs"), MoveTemp(Pairs));
        Witness->SetObjectField(TEXT("rng_compatibility_projection"), Rng);
    }
    Row->SetField(TEXT("observer_model_id"), Bearer);
    Row->SetArrayField(TEXT("target_visible_model_ids"), MoveTemp(Seen));
    Row->SetArrayField(TEXT("target_in_range_model_ids"), MoveTemp(Range));
}

// Reuse A's round-two board and request envelope, including the two
// unrelated friendly units. Reasons are in weapon order, candidates reversed.
bool Build(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, const FString& Game,
    const TArray<FString>& Reasons)
{
    const bool bCannon = Reasons.Num() == 1;
    if ((!bCannon && Reasons.Num() != 3) ||
        !LiveCoreDeclarationTest::BuildInPhaseSquad(Test, Root, Game, false, true) ||
        !LiveCoreDeclarationTest::PlaceScoutReserves(Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Interaction = View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("interaction"));
    const FString Shooter = bCannon ? TEXT("army-alpha:strategic-reserve-unit") : TEXT("army-alpha:deep-strike-unit");
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto& Bearers = Units->GetObjectField(Shooter)->GetArrayField(TEXT("model_instance_ids"));
    const auto& Targets = Units->GetObjectField(TEXT("army-beta:scout-redeploy-unit"))->GetArrayField(TEXT("model_instance_ids"));
    const auto& SourceWeapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto& SourceRows = Proposal->GetArrayField(TEXT("target_candidates"));
    if (Bearers.Num() != Reasons.Num() || Targets.Num() != 5 || SourceWeapons.Num() != 5 || SourceRows.Num() != 5)
    { return false; }
    // Use the closer split-fire landing and opposing Scout positions. Keep
    // the issued range and visibility facts independent of these coordinates.
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Place = [&](const TSharedPtr<FJsonValue>& Member, double X, double Y)
    {
        const auto Position = Models->GetObjectField(Member->AsString())->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        Position->SetNumberField(TEXT("x_inches"), X);
        Position->SetNumberField(TEXT("y_inches"), Y);
    };
    const auto& Arrivals = Units->GetObjectField(TEXT("army-alpha:deep-strike-unit"))->GetArrayField(TEXT("model_instance_ids"));
    for (int32 I = 0; I < Arrivals.Num(); ++I) { Place(Arrivals[I], 1, 32 + 2 * I); }
    Place(Targets[0], 1, 17);
    Place(Targets[1], 2.8, 17);
    Place(Targets[2], 1, 15.2);
    Place(Targets[3], 2.8, 15.2);
    Place(Targets[4], 1, 13.4);
    Board->GetObjectField(TEXT("interaction"))->SetArrayField(TEXT("selected_or_acting_entity_ids"),
        {MakeShared<FJsonValueString>(Shooter)});
    Interaction->SetArrayField(TEXT("selected_entity_ids"), {MakeShared<FJsonValueString>(Shooter)});
    Proposal->SetStringField(TEXT("unit_instance_id"), Shooter);
    Proposal->SetStringField(TEXT("visibility_cache_key"), TEXT("los:0123456789abcdef"));
    Proposal->SetStringField(TEXT("ruleset_descriptor_hash"), Fingerprint(99));
    FValues Weapons, Candidates;
    for (int32 I = 0; I < Bearers.Num(); ++I)
    {
        TSharedPtr<FJsonObject> Profile;
        if (!LoadProfile(bCannon, Profile)) { return false; }
        const auto Weapon = SourceWeapons[I]->AsObject();
        const auto Row = SourceRows[SourceRows.Num() - 1 - I]->AsObject();
        const auto Context = Row->GetObjectField(TEXT("weapon_ability_selection_context"));
        Weapon->SetField(TEXT("model_instance_id"), Bearers[I]);
        Weapon->SetStringField(TEXT("wargear_id"), bCannon ? TEXT("core-heavy-cannon") : TEXT("core-drop-carbine"));
        Weapon->SetObjectField(TEXT("weapon_profile"), Profile);
        Weapon->SetField(TEXT("weapon_profile_id"), Profile->TryGetField(TEXT("profile_id")));
        Row->SetField(TEXT("weapon_profile_id"), Profile->TryGetField(TEXT("profile_id")));
        Context->GetArrayField(TEXT("target_profiles"))[0]->AsObject()->SetObjectField(TEXT("weapon_profile"), Profile);
        Row->SetStringField(TEXT("attacker_unit_instance_id"), Shooter);
        Row->SetField(TEXT("visibility_cache_key"), Proposal->TryGetField(TEXT("visibility_cache_key")));
        SetSight(Row, Bearers[I], Targets, I, Reasons[I], Proposal);
        Weapons.Add(MakeShared<FJsonValueObject>(Weapon));
        Candidates.Insert(MakeShared<FJsonValueObject>(Row), 0);
    }
    Proposal->SetArrayField(TEXT("available_weapons"), MoveTemp(Weapons));
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Candidates));
    return true;
}

static bool Read(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State,
    const TCHAR* Viewer = TEXT("player-a"), LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494)
{
    FString Error;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    return LiveCoreProtocol::ReadProjection(LiveCoreDeclarationTest::DeclarationWire(Root), State.SessionId,
        State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile);
}

static bool BothBlocked(const FLiveCoreState& State, const FLiveCoreShootingOffer& Offer, int32 Index)
{
    using LiveCoreProtocol::MakeShootingCommand;
    return MakeShootingCommand(State, Offer, TEXT("reserve-test"), {Index}).IsEmpty() &&
        MakeShootingCommand(State, Offer, TEXT("reserve-test"), {}, Hold).IsEmpty();
}

static bool CheckInventory(FAutomationTestBase& Test, const TArray<FString>& Reasons)
{
    using LiveCoreProtocol::MakeShootingCommand;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    if (!Test.TestTrue(TEXT("Synthetic reserve declaration"),
        Build(Test, Root, TEXT("game-Test"), Reasons) && Read(Root, State))) { return false; }
    const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
    const auto& Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    TArray<int32> Eligible;
    for (int32 I = 0; I < Reasons.Num(); ++I) { if (Reasons[I].IsEmpty()) { Eligible.Add(I); } }
    const auto Offer = State.Shooting;
    if (Eligible.IsEmpty())
    {
        return Test.TestTrue(TEXT("No legal pair cannot become an empty declaration"), !Offer && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
    }
    if (!Test.TestTrue(TEXT("A alone has a Normal per-bearer declaration with one target"),
        Offer && Offer->bReserveShooter && Offer->UsesBearerRows() && !Offer->UsesScoutRifles() &&
        !Offer->UsesSplitFire() && Offer->UsesExplicitSelection() && Offer->EligibleIndex == INDEX_NONE &&
        Offer->InPhaseSquad == ELiveCoreInPhaseSquad::Normal && Offer->SquadGameId == TEXT("game-Test") &&
        Offer->Round == 2 && Offer->Weapons.Num() == Reasons.Num() && Offer->EligibleCount == Eligible.Num() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Shooting && State.Options.IsEmpty() &&
        State.Models.Num() == 14 && Offer->SightBoard.Num() == State.Models.Num())) { return false; }
    Test.TestEqualSensitive(TEXT("Issued reserve unit"), Offer->UnitId, Proposal->GetStringField(TEXT("unit_instance_id")));
    Test.TestEqualSensitive(TEXT("Opposing Scouts"), Offer->TargetUnitId, FString(TEXT("army-beta:scout-redeploy-unit")));
    const FString Id = TEXT("reserve-test");
    FLiveCoreShootingReview Review;
    const int32 First = Eligible[0];
    TArray<int32> Selected;
    Test.TestTrue(TEXT("Neither automatic fire nor a mixed or split declaration"),
        MakeShootingCommand(State, *Offer, Id).IsEmpty() && !Review.Begin(Offer, {First}, Hold) &&
        MakeShootingCommand(State, *Offer, Id, {First}, Hold).IsEmpty() &&
        !Review.BeginTargets(Offer, {{First, Offer->TargetUnitId}}) &&
        MakeShootingCommand(State, *Offer, Id, {}, ELiveCoreShootingChoice::Fire, {{First, Offer->TargetUnitId}}).IsEmpty());
    Test.TestTrue(TEXT("Explicit selection and deselection even for the cannon"),
        !Offer->ToggleSelection(Selected, INDEX_NONE) && !Offer->ToggleSelection(Selected, Weapons.Num()) &&
        Offer->ToggleSelection(Selected, First) && Selected.Num() == 1 && Selected[0] == First &&
        Offer->ToggleSelection(Selected, First) && Selected.IsEmpty());
    TArray<TArray<int32>> Invalid = {{}, {First, First}, {-1}, {Weapons.Num()}, {First, Weapons.Num()}};
    for (int32 I = 0; I < Weapons.Num(); ++I)
    {
        const auto Weapon = Weapons[I]->AsObject();
        const FString Bearer = Weapon->GetStringField(TEXT("model_instance_id"));
        const Warhammer::LiveCore::FScoutRifleRow Row{Offer, I};
        const int32 Model = Row.BearerIndex(State);
        Test.TestTrue(TEXT("Inspect the exact bearer even when unavailable"), State.Models.IsValidIndex(Model) &&
            State.Models[Model].Id.Equals(Bearer, ESearchCase::CaseSensitive) && Row.Highlights(State, Model));
        Test.TestEqualSensitive(TEXT("Label follows issued copy and name"), Offer->WeaponLabel(I),
            FString::Printf(TEXT("%s\n%d. %s"), *Bearer, I + 1, *Weapon->GetObjectField(TEXT("weapon_profile"))->GetStringField(TEXT("name"))));
        Test.TestEqualSensitive(TEXT("Issued reason on the correct row"), Offer->Weapons[I].UnavailableReason, Reasons[I]);
        if (Eligible.Contains(I)) { continue; }
        Test.TestTrue(TEXT("Blocked and distant copies stay deselected"), !Offer->ToggleSelection(Selected, I) && Selected.IsEmpty());
        Invalid.Add(TArray<int32>{I});
        Invalid.Add(TArray<int32>{First, I});
    }
    for (const auto& Indices : Invalid)
    {
        Test.TestTrue(TEXT("Invalid selections never become partial fire or Hold fire"),
            !Review.Begin(Offer, Indices) && MakeShootingCommand(State, *Offer, Id, Indices).IsEmpty());
    }
    for (int32 Mask = 0; Mask < (1 << Eligible.Num()); ++Mask)
    {
        Selected.Reset();
        TArray<int32> Expected;
        for (int32 Bit = Eligible.Num() - 1; Bit >= 0; --Bit)
        {
            if (!(Mask & (1 << Bit))) { continue; }
            Expected.Add(Eligible[Bit]);
            if (!Test.TestTrue(TEXT("Toggle the requested copy"), Offer->ToggleSelection(Selected, Eligible[Bit]) &&
                Selected == Expected)) { return false; }
        }
        const auto Choice = Mask == 0 ? Hold : ELiveCoreShootingChoice::Fire;
        Boundary::FCommandEnvelope Command;
        Boundary::FReadError Error;
        if (!Test.TestTrue(TEXT("One review of the issued decision"), Review.Begin(Offer, Selected, Choice) &&
            Review.Matches(Offer) && Review.Holding() == (Mask == 0) && !Review.Begin(Offer, {First}) &&
            Boundary::ReadCommandEnvelope(MakeShootingCommand(State, *Offer, Id, Selected, Choice), Command,
                Error, Boundary::EWireProfile::Contract49) && Command.RequestId &&
            Command.RequestId->Equals(Proposal->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
            Command.CommandId == Id && Command.ExpectedSessionRevision == State.SessionRevision &&
            Command.SessionId == State.SessionId && Command.SubmissionKind == TEXT("parameterized_payload"))) { return false; }
        const auto Body = Command.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Rows = Body->GetArrayField(TEXT("declarations"));
        if (!Test.TestTrue(TEXT("Empty rows only for explicit Hold fire"), Rows.Num() == Selected.Num() &&
            Rows.IsEmpty() == (Mask == 0) && Body->Values.Num() == 10 &&
            Body->GetStringField(TEXT("proposal_kind")) == TEXT("shooting_declaration") &&
            Body->GetStringField(TEXT("proposal_request_id")).Equals(*Command.RequestId, ESearchCase::CaseSensitive) &&
            Body->GetStringField(TEXT("player_id")) == TEXT("player-a") && Body->GetNumberField(TEXT("battle_round")) == 2 &&
            Body->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")))) { return false; }
        for (const TCHAR* Key : {TEXT("unit_instance_id"), TEXT("source_decision_request_id"),
            TEXT("source_decision_result_id"), TEXT("visibility_cache_key")})
        { Test.TestEqualSensitive(TEXT("Exact issued authority"), Body->GetStringField(Key), Proposal->GetStringField(Key)); }
        int32 Next = 0;
        for (int32 I = 0; I < Weapons.Num(); ++I)
        {
            Test.TestEqual(TEXT("Review follows the selected subset"), Review.Includes(I), Selected.Contains(I));
            if (!Selected.Contains(I)) { continue; }
            const auto Weapon = Weapons[I]->AsObject();
            const auto Row = Rows[Next++]->AsObject();
            Test.TestEqualSensitive(TEXT("Bearer in weapon order"), Row->GetStringField(TEXT("attacker_model_instance_id")),
                Weapon->GetStringField(TEXT("model_instance_id")));
            for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_profile_id"), TEXT("wargear_id")})
            { Test.TestEqualSensitive(TEXT("Issued physical copy"), Row->GetStringField(Key), Weapon->GetStringField(Key)); }
            Test.TestEqualSensitive(TEXT("One target"), Row->GetStringField(TEXT("target_unit_instance_id")), Offer->TargetUnitId);
            Test.TestTrue(TEXT("Normal only, without abilities or deck sources"), Row->Values.Num() == 9 &&
                Row->GetStringField(TEXT("shooting_type")) == TEXT("normal") &&
                Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")));
        }
        const auto BeforeCancel = Selected;
        Review.Cancel();
        Test.TestTrue(TEXT("Cancel returns to local selection"), !Review.Matches(Offer) && !Review.Holding() &&
            Selected == BeforeCancel && State.AcceptedActionCount == 0);
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveShooter494Test,
    "Warhammer.LiveCore.Unit.Shooting.ReserveShooter494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreReserveShooter494Test::RunTest(const FString&)
{
    using LiveCoreReserveShootingTest::CheckInventory;
    const FString Legal = TEXT(""), Distant = TEXT("out_of_range"), Blocked = TEXT("not_visible");
    return CheckInventory(*this, {Legal}) && CheckInventory(*this, {Distant}) &&
        CheckInventory(*this, {Legal, Legal, Legal}) && CheckInventory(*this, {Legal, Distant, Legal}) &&
        CheckInventory(*this, {Legal, Blocked, Legal}) && CheckInventory(*this, {Blocked, Distant, Legal}) &&
        CheckInventory(*this, {Distant, Blocked, Distant});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveShooterScope494Test,
    "Warhammer.LiveCore.Unit.Shooting.ReserveShooterScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreReserveShooterScope494Test::RunTest(const FString&)
{
    using namespace LiveCoreReserveShootingTest;
    // Both pre-existing Normal editors must survive arrival with a reserve
    // kind on the placed shooter. Exercise the 49.4 routing with visible cards.
    for (const bool bRangers : {false, true})
    {
        TSharedPtr<FJsonObject> Root;
        if (!(bRangers ? LiveCoreDeclarationTest::LoadRangerRifle(Root) :
            LiveCoreDeclarationTest::LoadDeclaration(Root))) { return false; }
        Root->SetStringField(TEXT("game_id"), TEXT("game-Test"));
        const auto View = Root->GetObjectField(TEXT("projection"));
        if (!bRangers)
        {
            const auto Units = MakeShared<FJsonObject>();
            const auto Members = MakeShared<FJsonObject>();
            for (const bool bEnemy : {false, true})
            {
                const FString Unit = bEnemy ? TEXT("Unit-B") : TEXT("Unit-A");
                const FString Id = bEnemy ? TEXT("Model-B") : TEXT("Model-A");
                const auto Visible = MakeShared<FJsonObject>();
                const auto Redaction = MakeShared<FJsonObject>();
                Redaction->SetBoolField(TEXT("hidden"), false);
                Redaction->SetField(TEXT("reason"), MakeShared<FJsonValueNull>());
                Visible->SetObjectField(TEXT("redaction"), Redaction);
                Visible->SetStringField(TEXT("unit_instance_id"), Unit);
                Visible->SetStringField(TEXT("visible_status"), TEXT("visible"));
                const auto Member = MakeShared<FJsonObject>(*Visible);
                Member->SetStringField(TEXT("model_instance_id"), Id);
                Members->SetObjectField(Id, Member);
                Visible->SetStringField(TEXT("owner_player_id"), bEnemy ? TEXT("player-b") : TEXT("player-a"));
                Visible->SetArrayField(TEXT("model_instance_ids"), FValues{MakeShared<FJsonValueString>(Id)});
                Units->SetObjectField(Unit, Visible);
            }
            View->SetObjectField(TEXT("unit_display_by_id"), Units);
            View->SetObjectField(TEXT("model_display_by_id"), Members);
        }
        const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        for (const auto& Pair : Models->Values)
        {
            const auto Model = Pair.Value->AsObject();
            if (Model->GetStringField(TEXT("unit_instance_id")) == TEXT("Unit-A"))
            {
                Model->GetObjectField(TEXT("state_context"))->SetStringField(TEXT("reserve_kind"), TEXT("strategic_reserves"));
            }
        }
        FLiveCoreState State;
        const int32 Index = bRangers ? 7 : 1;
        if (!TestTrue(bRangers ? TEXT("Arriving Rangers retain their rifle") : TEXT("Arriving vehicle retains its cannon"),
            Read(Root, State) && State.Shooting && !State.Shooting->UsesBearerRows() &&
            State.Shooting->bRangerRifle == bRangers && State.Shooting->EligibleIndex == Index &&
            State.Shooting->TargetModelId == TEXT("Model-B") &&
            !LiveCoreProtocol::MakeShootingCommand(State, *State.Shooting, TEXT("arrival"), {Index}).IsEmpty()))
        { return false; }
    }
    for (const bool bCannon : {false, true})
    {
        const TArray<FString> Reasons = bCannon ? TArray<FString>{TEXT("")} :
            TArray<FString>{TEXT(""), TEXT("not_visible"), TEXT("out_of_range")};
        TSharedPtr<FJsonObject> Root;
        FLiveCoreState State;
        if (!TestTrue(TEXT("One usable reserve weapon"), Build(*this, Root, TEXT("game-Test"), Reasons) &&
            Read(Root, State) && State.Shooting && State.Shooting->EligibleCount == 1)) { return false; }
        const auto Original = State.Shooting;
        const auto View = Root->GetObjectField(TEXT("projection"));
        const auto Board = View->GetObjectField(TEXT("battlefield_view"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
        const auto Rows = Proposal->GetArrayField(TEXT("target_candidates"));
        const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
        const auto Weapon = Weapons[0]->AsObject();
        const auto Profile = Weapon->GetObjectField(TEXT("weapon_profile"));
        const FString Bearer = Weapon->GetStringField(TEXT("model_instance_id"));
        const auto Model = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"))->GetObjectField(Bearer);
        const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Bearer);
        const auto Row = Rows.Last()->AsObject();
        const auto Context = Row->GetObjectField(TEXT("weapon_ability_selection_context"));
        const auto Binding = Context->GetArrayField(TEXT("target_profiles"))[0]->AsObject();
        const auto Witness = Row->GetObjectField(TEXT("line_of_sight_witness"));
        const auto Record = Witness->GetArrayField(TEXT("model_records"))[0]->AsObject();
        const auto Evidence = Record->GetObjectField(TEXT("evidence"));
        const auto Rng = Witness->GetObjectField(TEXT("rng_compatibility_projection"));
        const auto Pair = Rng->GetArrayField(TEXT("pairs"))[0]->AsObject();
        const auto Targets = Witness->GetArrayField(TEXT("target_model_ids"));
        const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
            const TSharedPtr<FJsonValue>& Bad)
        {
            const auto Saved = Object->TryGetField(Key);
            Object->SetField(Key, Bad);
            TestTrue(Label, Read(Root, State) && !State.Shooting && State.Options.IsEmpty() &&
                State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported &&
                BothBlocked(State, *Original, 0));
            Object->SetField(Key, Saved);
        };
        const auto Wrong = MakeShared<FJsonValueString>(TEXT("other"));
        const auto Empty = MakeShared<FJsonValueArray>(FValues{});
        const auto Extra = MakeShared<FJsonValueArray>(FValues{Wrong});
        const auto Null = MakeShared<FJsonValueNull>();
        const auto Mismatch = MakeShared<FJsonObject>(*Proposal);
        Mismatch->SetStringField(TEXT("unit_instance_id"), TEXT("other"));
        Block(TEXT("Conflicting proposal copies"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Mismatch));
        Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
        Block(TEXT("Different proposal actor"), Proposal, TEXT("actor_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
        Block(TEXT("Wrong proposal game"), Proposal, TEXT("game_id"), Wrong);
        Block(TEXT("Wrong proposal phase"), Proposal, TEXT("phase"), Wrong);
        Block(TEXT("Stale board request"), Board->GetObjectField(TEXT("interaction")), TEXT("request_id"), Wrong);
        Block(TEXT("Another board selection"), Board->GetObjectField(TEXT("interaction")), TEXT("selected_or_acting_entity_ids"), Extra);
        Block(TEXT("Another selected unit"), Pending->GetObjectField(TEXT("interaction")), TEXT("selected_entity_ids"), Extra);
        Block(TEXT("Same source and current request"), Proposal, TEXT("source_decision_request_id"), Proposal->TryGetField(TEXT("request_id")));
        Block(TEXT("Invalid result alias"), Proposal, TEXT("source_decision_result_id"), Wrong);
        Block(TEXT("Different source on candidate"), Context, TEXT("source_request_id"), Proposal->TryGetField(TEXT("source_decision_request_id")));
        Block(TEXT("Nested input"), Pending->GetObjectField(TEXT("payload")), TEXT("nested_interaction_requests"), Extra);
        Block(TEXT("Selection limit"), Proposal, TEXT("shooting_weapon_selection_limits"), Extra);
        Block(TEXT("Firing Deck"), Proposal, TEXT("firing_deck_value"), MakeShared<FJsonValueNumber>(1));
        Block(TEXT("Conflicting reserve kind"), Model->GetObjectField(TEXT("state_context")), TEXT("reserve_kind"),
            MakeShared<FJsonValueString>(bCannon ? TEXT("deep_strike") : TEXT("strategic_reserves")));
        Block(TEXT("No reserve kind"), Model->GetObjectField(TEXT("state_context")), TEXT("reserve_kind"), Null);
        Block(TEXT("Card lacks equipment"), Card, TEXT("wargear_ids"), Empty);
        Block(TEXT("Conflicting datasheets"), Card, TEXT("datasheet_id"), Wrong);
        Block(TEXT("No current wounds"), Card, TEXT("wounds_remaining"), MakeShared<FJsonValueNumber>(0));
        Block(TEXT("Unrecognized variant"), Profile, TEXT("profile_id"), Wrong);
        Block(TEXT("Incorrect range"), Profile->GetObjectField(TEXT("range_profile")), TEXT("distance_inches"), MakeShared<FJsonValueNumber>(24));
        Block(TEXT("Unsupported weapon sources"), Profile, TEXT("source_ids"), Extra);
        Block(TEXT("Missing candidate"), Proposal, TEXT("target_candidates"), Empty);
        auto More = Rows;
        More.Add(Rows.Last());
        Block(TEXT("Duplicate candidate"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(More));
        Block(TEXT("Different physical copy"), Context, TEXT("weapon_instance_id"), Wrong);
        Block(TEXT("Mismatched target profile"), Binding, TEXT("weapon_profile"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
        Block(TEXT("Unexpected target"), Binding, TEXT("target_unit_instance_id"), Wrong);
        Block(TEXT("Required ability"), Row, TEXT("required_weapon_ability_selections"), Extra);
        Block(TEXT("Unexpected hit modifier"), Row, TEXT("hit_roll_modifier"), MakeShared<FJsonValueNumber>(1));
        Block(TEXT("Missing type"), Row, TEXT("shooting_types"), Empty);
        Block(TEXT("Wrong observer"), Row, TEXT("observer_model_id"), Targets[0]);
        Block(TEXT("Different witness observer"), Witness, TEXT("observer_model_id"), Targets[0]);
        Block(TEXT("Stale candidate key"), Row, TEXT("visibility_cache_key"), Wrong);
        Block(TEXT("Stale witness key"), Witness, TEXT("los_cache_key"), Wrong);
        Block(TEXT("Wrong witness ruleset"), Witness, TEXT("ruleset_descriptor_hash"), Wrong);
        Block(TEXT("Malformed context"), Witness, TEXT("context_fingerprint"), Wrong);
        Block(TEXT("Filtered visibility"), Row, TEXT("target_visible_model_ids"), MakeShared<FJsonValueArray>(FValues{Targets[0]}));
        Block(TEXT("Repeated range member"), Row, TEXT("target_in_range_model_ids"), MakeShared<FJsonValueArray>(FValues{Targets[0], Targets[0]}));
        Block(TEXT("Foreign range member"), Row, TEXT("target_in_range_model_ids"), Extra);
        Block(TEXT("Missing member"), Witness, TEXT("target_model_ids"), Empty);
        auto TooMany = Targets;
        TooMany.Add(Weapon->TryGetField(TEXT("model_instance_id")));
        Block(TEXT("Extra member"), Witness, TEXT("target_model_ids"), MakeShared<FJsonValueArray>(TooMany));
        Block(TEXT("Wrong record order"), Record, TEXT("target_model_id"), Targets[1]);
        Block(TEXT("Non-object blocker"), Record, TEXT("blocker_records"), Extra);
        Block(TEXT("Conflicting evidence"), Evidence, TEXT("model_visible"), MakeShared<FJsonValueBoolean>(false));
        Block(TEXT("Inconsistent proof"), Evidence, TEXT("visibility_proof"), MakeShared<FJsonValueString>(TEXT("blocked_cross_section")));
        Block(TEXT("Invalid fingerprint"), Evidence, TEXT("input_fingerprint"), Wrong);
        Block(TEXT("Missing compatibility pairs"), Rng, TEXT("pairs"), Empty);
        Block(TEXT("Pair order"), Pair, TEXT("target_model_id"), Targets[1]);
        Block(TEXT("Pair fingerprint"), Pair, TEXT("input_fingerprint"), Wrong);
        if (bCannon)
        {
            Block(TEXT("Missing Heavy"), Profile, TEXT("abilities"), Empty);
            Block(TEXT("Wrong Heavy timing"), Profile->GetArrayField(TEXT("abilities"))[0]->AsObject(), TEXT("timing"), Wrong);
        }
        else
        {
            const auto Other = Weapons[1]->AsObject();
            const auto Blocked = Rows[1]->AsObject();
            const auto Distant = Rows[0]->AsObject();
            Block(TEXT("Repeated bearer"), Other, TEXT("model_instance_id"), Weapon->TryGetField(TEXT("model_instance_id")));
            Block(TEXT("Repeated physical ID"), Other, TEXT("weapon_instance_id"), Weapon->TryGetField(TEXT("weapon_instance_id")));
            Block(TEXT("Missing excluded candidate"), Proposal, TEXT("target_candidates"),
                MakeShared<FJsonValueArray>(FValues{Rows[0], Rows[2]}));
            Block(TEXT("Repeated excluded candidate"), Proposal, TEXT("target_candidates"),
                MakeShared<FJsonValueArray>(FValues{Rows[0], Rows[0], Rows[2]}));
            Block(TEXT("Second target"), Distant, TEXT("target_unit_instance_id"), Wrong);
            Block(TEXT("Unsupported exclusion"), Distant, TEXT("violation_code"), Wrong);
            Block(TEXT("Distant observer"), Distant, TEXT("observer_model_id"), Weapons[2]->AsObject()->TryGetField(TEXT("model_instance_id")));
            Block(TEXT("Blocked without range"), Blocked, TEXT("target_in_range_model_ids"), Empty);
            Block(TEXT("Blocked without witness"), Blocked, TEXT("line_of_sight_witness"), Null);
            Block(TEXT("Shared observer context"), Blocked->GetObjectField(TEXT("line_of_sight_witness")),
                TEXT("context_fingerprint"), Witness->TryGetField(TEXT("context_fingerprint")));
        }
        TestTrue(TEXT("Restoring all fields restores the offer"), Read(Root, State) && State.Shooting && State.Shooting->bReserveShooter);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReserveShooterSafety494Test,
    "Warhammer.LiveCore.Unit.Shooting.ReserveShooterSafety494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreReserveShooterSafety494Test::RunTest(const FString&)
{
    using namespace LiveCoreReserveShootingTest;
    using LiveCoreProtocol::MakeShootingCommand;
    for (const bool bCannon : {false, true})
    {
        const TArray<FString> Reasons = bCannon ? TArray<FString>{TEXT("")} :
            TArray<FString>{TEXT(""), TEXT("out_of_range"), TEXT("")};
        TSharedPtr<FJsonObject> Root;
        FLiveCoreState State;
        if (!TestTrue(TEXT("A can fire or hold"), Build(*this, Root, TEXT("game-Test"), Reasons) && Read(Root, State) &&
            State.Shooting && State.Shooting->bReserveShooter &&
            !MakeShootingCommand(State, *State.Shooting, TEXT("fire"), {0}).IsEmpty() &&
            !MakeShootingCommand(State, *State.Shooting, TEXT("hold"), {}, Hold).IsEmpty())) { return false; }
        const auto Offer = State.Shooting;
        const Warhammer::LiveCore::FScoutRifleRow Row{Offer, 0};
        const int32 Index = Row.BearerIndex(State);
        const int32 Friendly = State.Models.IndexOfByPredicate([&](const auto& Model)
        { return Model.OwnerPlayerId == TEXT("player-a") && Model.PlacedUnitId != Offer->UnitId; });
        const int32 Enemy = State.Models.IndexOfByPredicate([&](const auto& Model)
        { return Model.PlacedUnitId == Offer->TargetUnitId; });
        if (!TestTrue(TEXT("Shooter, bystander and target placed"), Index != INDEX_NONE && Friendly != INDEX_NONE &&
            Enemy != INDEX_NONE)) { return false; }
        const auto Block = [&](const TCHAR* Label, auto Change)
        {
            auto Changed = State;
            Change(Changed);
            TestTrue(Label, BothBlocked(Changed, *Offer, 0));
        };
        Block(TEXT("Changed bearer"), [Index](auto& S) { S.Models[Index].Id += TEXT("-other"); });
        Block(TEXT("Changed friendly pose"), [Friendly](auto& S) { S.Models[Friendly].PositionInches.X += 1; });
        Block(TEXT("Changed target facing"), [Enemy](auto& S) { S.Models[Enemy].FacingDegrees += 1; });
        Block(TEXT("Missing enemy wounds"), [Enemy](auto& S) { S.Models[Enemy].Wounds.Reset(); });
        Block(TEXT("Missing friendly member"), [Friendly](auto& S) { S.Models.RemoveAt(Friendly); });
        Block(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
        Block(TEXT("Wrong session"), [](auto& S) { S.SessionId += TEXT("-other"); });
        Block(TEXT("Wrong phase"), [](auto& S) { S.Phase = TEXT("battle / movement"); });
        Block(TEXT("Wrong request"), [](auto& S) { S.RequestId += TEXT("-other"); });
        Block(TEXT("New authority"), [](auto& S) { ++S.SessionRevision; });
        Block(TEXT("New delivery"), [](auto& S) { ++S.ProjectionVersion; });
        Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
        Block(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
        Block(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
        Block(TEXT("Reconciliation pending"), [](auto& S) { S.bCanReconcile = true; });
        const auto Copy = MakeShared<FLiveCoreShootingOffer>(*Offer);
        TestTrue(TEXT("An identical copy has no authority"), BothBlocked(State, *Copy, 0));
        ++Copy->EligibleCount;
        FLiveCoreShootingReview Fire, Empty;
        TestTrue(TEXT("Inconsistent counts block either review"), !Fire.Begin(Copy, {0}) && !Empty.Begin(Copy, {}, Hold));
        FLiveCoreState Legacy;
        TestTrue(TEXT("No reserve editor on the default profile"),
            Read(Root, Legacy, TEXT("player-a"), LiveCoreProtocol::ECoreProfile::Core493) && !Legacy.Shooting &&
            Legacy.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        const auto View = Root->GetObjectField(TEXT("projection"));
        FLiveCoreState Waiting;
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
        TestTrue(TEXT("Waiting viewer cannot reuse inspection, reviews or commands"),
            Fire.Begin(Offer, {0}) && Empty.Begin(Offer, {}, Hold) && Read(Root, Waiting, TEXT("player-b")) &&
            Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.Options.IsEmpty() &&
            !Waiting.Shooting && Row.BearerIndex(Waiting) == INDEX_NONE && !Fire.Matches(Waiting.Shooting) &&
            !Empty.Matches(Waiting.Shooting) && BothBlocked(Waiting, *Offer, 0));
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
        TestTrue(TEXT("Same revision, new delivery retires both reviews and old bearer callbacks"),
            Read(Root, State) && State.Shooting && State.Shooting->Revision == Offer->Revision &&
            !Fire.Matches(State.Shooting) && !Empty.Matches(State.Shooting) && Row.BearerIndex(State) == INDEX_NONE &&
            BothBlocked(State, *Offer, 0));
        // Replace the entire unit ID including its member prefixes on a fresh
        // delivery. The displayed name and pose supply no shooting authority.
        View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Offer->UnitId)
            ->SetStringField(TEXT("unit_display_name"), TEXT("Second wave"));
        const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        Models->GetObjectField(Offer->Weapons[0].AttackerModelId)->GetObjectField(TEXT("pose"))
            ->GetObjectField(TEXT("position"))->SetNumberField(TEXT("x_inches"), 9);
        const FString Alias = bCannon ? TEXT("reserve:vehicle") : TEXT("reserve:squad");
        const auto Changed = LiveCoreDeclarationTest::DeclarationWire(Root).Replace(*Offer->UnitId, *Alias, ESearchCase::CaseSensitive);
        TSharedPtr<FJsonObject> Fresh;
        Boundary::FReadError Error;
        TestTrue(TEXT("Fresh aliases and poses use the new issued identities"), Boundary::ParseObject(Changed, Fresh, Error) &&
            Read(Fresh, State) && State.Shooting && State.Shooting->UnitId.Equals(Alias, ESearchCase::CaseSensitive) &&
            State.Shooting->Weapons[0].AttackerModelId.StartsWith(Alias, ESearchCase::CaseSensitive) &&
            MakeShootingCommand(State, *State.Shooting, TEXT("fire"), {0}).Contains(Alias, ESearchCase::CaseSensitive));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutReplyMatrixTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutReplyMatrix494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutReplyMatrixTest::RunTest(const FString&)
{
    // The witnessed position has four eligible copies. Exercise all subsets,
    // including Hold fire, without allowing an empty legal inventory.
    for (int32 Count = 0; Count <= 5; ++Count)
    {
        if (!CheckInPhaseSquadDeclaration(*this, false, Count, true, true, true)) { return false; }
    }
    return CheckInPhaseSquadDeclaration(*this, true, 4, true, true, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutReplyMatrixScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutReplyMatrixScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutReplyMatrixScopeTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!LoadInPhaseSquad(*this, Root, TEXT("game-Test"), false, true) || !PlaceScoutReserves(Root)) { return false; }
    AddScoutReplyTargets(Root);
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Rows = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Unavailable = Rows[0]->AsObject();
    const auto Scout = Rows[2]->AsObject();
    const auto Context = Unavailable->GetObjectField(TEXT("weapon_ability_selection_context"));
    const auto Profiles = Context->GetArrayField(TEXT("target_profiles"));
    const auto Ledger = View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject();
    const auto Grants = Ledger->GetArrayField(TEXT("transactions"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]() { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("B has four eligible rifles from fifteen candidates"),
        Rows.Num() == 15 && Read() && State.Shooting && State.Shooting->Weapons.Num() == 5 &&
        State.Shooting->EligibleCount == 4 && State.PublicPoints && State.Models.Num() == 14)) { return false; }

    const auto First = State.Shooting;
    FLiveCoreShootingReview Review;
    constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
    FLiveCoreState Waiting;
    Waiting.SessionId = State.SessionId;
    Waiting.bHasSession = true;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A cannot inspect, review or submit B's offer"), Review.Begin(First, {0}) &&
        ReadProjection(DeclarationWire(Root), State.SessionId, Waiting, Error, TEXT("player-a"),
            TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
        !Waiting.Shooting && Waiting.Options.IsEmpty() && !Review.Matches(Waiting.Shooting) &&
        MakeShootingCommand(Waiting, *First, TEXT("shot"), {0}).IsEmpty() &&
        MakeShootingCommand(Waiting, *First, TEXT("hold"), {}, Hold).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.Shooting && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* Text) { return MakeShared<FJsonValueString>(Text); };
    auto Malformed = Rows;
    Malformed.Pop();
    Block(TEXT("Missing pair"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(Malformed));
    Malformed = Rows;
    Malformed[1] = Rows[0];
    Block(TEXT("Repeated pair at the correct total"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(Malformed));
    Malformed = Rows;
    const auto Split = MakeShared<FJsonObject>(*Scout);
    Split->SetField(TEXT("target_unit_instance_id"), Unavailable->TryGetField(TEXT("target_unit_instance_id")));
    Malformed[0] = MakeShared<FJsonValueObject>(Split);
    Block(TEXT("Deep Strike cannot reuse a Scout witness"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(Malformed));
    Block(TEXT("Friendly target"), Unavailable, TEXT("target_unit_instance_id"), Proposal->TryGetField(TEXT("unit_instance_id")));
    Block(TEXT("Unissued target"), Unavailable, TEXT("target_unit_instance_id"), Str(TEXT("unknown")));
    Block(TEXT("Wrong visibility key"), Unavailable, TEXT("visibility_cache_key"), Str(TEXT("other")));
    Block(TEXT("Out of range cannot have an observer"), Unavailable, TEXT("observer_model_id"), Scout->TryGetField(TEXT("observer_model_id")));
    Block(TEXT("Out of range cannot allow Normal"), Unavailable, TEXT("shooting_types"), Scout->TryGetField(TEXT("shooting_types")));
    Block(TEXT("Unsupported reason"), Unavailable, TEXT("violation_code"), Str(TEXT("other")));
    Block(TEXT("Wrong copy in profile context"), Context, TEXT("weapon_instance_id"), Rows[3]->AsObject()->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("Wrong source request"), Context, TEXT("source_request_id"), Proposal->TryGetField(TEXT("source_decision_request_id")));
    auto Missing = Profiles;
    Missing.Pop();
    Block(TEXT("Missing target profile"), Context, TEXT("target_profiles"), MakeShared<FJsonValueArray>(Missing));
    Block(TEXT("Repeated target profile"), Profiles[0]->AsObject(), TEXT("target_unit_instance_id"),
        Profiles[1]->AsObject()->TryGetField(TEXT("target_unit_instance_id")));
    const auto Variant = MakeShared<FJsonObject>(*Profiles[0]->AsObject()->GetObjectField(TEXT("weapon_profile")));
    Variant->SetStringField(TEXT("name"), TEXT("Different"));
    Block(TEXT("Target-specific profile"), Profiles[0]->AsObject(), TEXT("weapon_profile"), MakeShared<FJsonValueObject>(Variant));
    auto Copies = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Alternate = MakeShared<FJsonObject>(*Copies[0]->AsObject());
    Alternate->SetStringField(TEXT("weapon_profile_id"), TEXT("alternate"));
    Variant->SetStringField(TEXT("profile_id"), TEXT("alternate"));
    Alternate->SetObjectField(TEXT("weapon_profile"), Variant);
    Copies.Add(MakeShared<FJsonValueObject>(Alternate));
    Block(TEXT("A second profile for one copy stays unsupported"), Proposal, TEXT("available_weapons"),
        MakeShared<FJsonValueArray>(Copies));
    Block(TEXT("Profile drift on a fully unavailable unit"), Unavailable, TEXT("weapon_profile_id"), Str(TEXT("alternate")));
    Block(TEXT("No borrowed weapons"), Proposal, TEXT("firing_deck_value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Weapon selection needs its own editor"), Unavailable, TEXT("required_weapon_ability_selections"),
        MakeShared<FJsonValueArray>(Profiles));
    Block(TEXT("Fourth grant belongs to B's turn"), Grants[3]->AsObject(), TEXT("source_id"),
        Grants[2]->AsObject()->TryGetField(TEXT("source_id")));
    Block(TEXT("Wrong CP"), Ledger, TEXT("command_points"), MakeShared<FJsonValueNumber>(3));

    auto Reordered = Rows;
    Reordered.Swap(0, 14);
    Proposal->SetArrayField(TEXT("target_candidates"), Reordered);
    if (!TestTrue(TEXT("A reordered delivery expires the prior review"), Read() && State.Shooting && State.PublicPoints &&
        State.Shooting->EligibleCount == 4 && State.Shooting->OutOfRangeTargetIds.Num() == 2 &&
        !Review.Matches(State.Shooting) && MakeShootingCommand(State, *First, TEXT("shot"), {0}).IsEmpty())) { return false; }
    const auto Offer = State.Shooting;
    const auto Stale = [&]()
    {
        return MakeShootingCommand(State, *Offer, TEXT("shot"), {0}).IsEmpty() &&
            MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold).IsEmpty();
    };
    State.PublicPoints->CommandB = 3;
    TestTrue(TEXT("Changed CP invalidates both commands"), Stale());
    State.PublicPoints->CommandB = 4;
    auto* Arrival = State.Models.FindByPredicate([](const FLiveCoreModel& M)
    { return M.PlacedUnitId.Equals(TEXT("army-alpha:deep-strike-unit"), ESearchCase::CaseSensitive); });
    if (!TestTrue(TEXT("Deep Strike is still on the board"), Arrival != nullptr)) { return false; }
    Arrival->PlacedUnitId.Reset();
    TestTrue(TEXT("Lost unavailable enemy invalidates both commands"), Stale());
    return true;
}

// Synthetic witnesses for the two declarations around the same Deep Strike
// placement. Keep Core's independent visible and in-range inventories.
static bool BuildSplitRifles(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, bool bReply)
{
    using namespace LiveCoreDeclarationTest;
    if (!LoadInPhaseSquad(Test, Root, TEXT("game-Test"), false, bReply) || !PlaceScoutReserves(Root)) { return false; }
    if (bReply) { AddScoutReplyTargets(Root); }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto& Arrivals = Units->GetObjectField(TEXT("army-alpha:deep-strike-unit"))->GetArrayField(TEXT("model_instance_ids"));
    if (Arrivals.Num() != 3) { return false; }
    for (int32 I = 0; I < Arrivals.Num(); ++I)
    {
        const auto Point = Models->GetObjectField(Arrivals[I]->AsString())->GetObjectField(TEXT("pose"))
            ->GetObjectField(TEXT("position"));
        Point->SetNumberField(TEXT("x_inches"), 1);
        Point->SetNumberField(TEXT("y_inches"), 32 + 2 * I);
    }
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto& Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto& Rows = Proposal->GetArrayField(TEXT("target_candidates"));
    if (Weapons.Num() != 5 || Rows.Num() != (bReply ? 15 : 5)) { return false; }
    const auto Sample = Rows.Last()->AsObject()->GetObjectField(TEXT("line_of_sight_witness"));
    for (int32 I = 0; I < 5; ++I)
    {
        const auto Bearer = Weapons[I]->AsObject()->TryGetField(TEXT("model_instance_id"));
        const auto EvidenceFor = [&](const TSharedPtr<FJsonObject>& Row, bool bArrival)
        {
            const auto& Members = Units->GetObjectField(Row->GetStringField(TEXT("target_unit_instance_id")))
                ->GetArrayField(TEXT("model_instance_ids"));
            const bool bVisible = bArrival || (bReply ? I < 2 : I > 2);
            const bool bFull = bArrival && I < 3;
            const int32 Seen = bVisible ? (bArrival || !bReply ? 3 : 2) : 0;
            const int32 InRange = bArrival ? 3 : (I == 0 || I == 3 ? 4 : 2);
            const auto Witness = MakeShared<FJsonObject>(*Sample);
            Witness->SetField(TEXT("observer_model_id"), Bearer);
            Witness->SetArrayField(TEXT("target_model_ids"), Members);
            Witness->SetBoolField(TEXT("unit_visible"), bVisible);
            Witness->SetBoolField(TEXT("unit_fully_visible"), bFull);
            TArray<TSharedPtr<FJsonValue>> Visible, Full, Range, Records, Rules;
            for (int32 J = 0; J < Members.Num(); ++J)
            {
                if (J < Seen) { Visible.Add(Members[J]); }
                if (J < InRange) { Range.Add(Members[J]); }
                if (bFull) { Full.Add(Members[J]); }
                const auto Evidence = MakeShared<FJsonObject>();
                Evidence->SetBoolField(TEXT("model_visible"), J < Seen);
                Evidence->SetBoolField(TEXT("model_fully_visible"), bFull);
                const auto Record = MakeShared<FJsonObject>(*Evidence);
                Record->SetObjectField(TEXT("evidence"), Evidence);
                Record->SetField(TEXT("target_model_id"), Members[J]);
                Records.Add(MakeShared<FJsonValueObject>(Record));
            }
            Witness->SetArrayField(TEXT("visible_model_ids"), Visible);
            Witness->SetArrayField(TEXT("fully_visible_model_ids"), MoveTemp(Full));
            Witness->SetArrayField(TEXT("model_records"), MoveTemp(Records));
            Row->SetField(TEXT("observer_model_id"), Bearer);
            Row->SetObjectField(TEXT("line_of_sight_witness"), Witness);
            Row->SetArrayField(TEXT("target_visible_model_ids"), MoveTemp(Visible));
            Row->SetArrayField(TEXT("target_in_range_model_ids"), MoveTemp(Range));
            Row->SetBoolField(TEXT("is_legal"), bVisible);
            if (bVisible)
            {
                Row->SetField(TEXT("violation_code"), MakeShared<FJsonValueNull>());
                Row->SetField(TEXT("message"), MakeShared<FJsonValueNull>());
                Row->SetArrayField(TEXT("shooting_types"), {MakeShared<FJsonValueString>(TEXT("normal"))});
                if (I > 2) { Rules.Add(MakeShared<FJsonValueString>(TEXT("core-rules:benefit-of-cover"))); }
            }
            else
            {
                Row->SetStringField(TEXT("violation_code"), TEXT("not_visible"));
                Row->SetStringField(TEXT("message"), TEXT("No target model is visible."));
                Row->SetArrayField(TEXT("shooting_types"), {});
            }
            Row->SetArrayField(TEXT("targeting_rule_ids"), MoveTemp(Rules));
        };
        // Candidates run in the reverse order to the physical copies.
        const int32 Offset = (4 - I) * (bReply ? 3 : 1);
        if (bReply) { EvidenceFor(Rows[Offset]->AsObject(), true); }
        if (I != 2) { EvidenceFor(Rows[Offset + (bReply ? 2 : 0)]->AsObject(), false); }
    }
    return true;
}

namespace LiveCoreDeclarationTest
{
// Synthetic decision after the split. The target request has no weapon data.
bool LoadResolveTargets(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    if (!BuildSplitRifles(Test, Root, true)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const FString Kind = TEXT("select_resolve_target_unit");
    const FString Sequence = TEXT("attack-sequence:synthetic-declaration.7");
    const auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("submission_kind"), Kind);
    Payload->SetStringField(TEXT("game_id"), TEXT("game-Test"));
    Payload->SetNumberField(TEXT("battle_round"), 2);
    Payload->SetStringField(TEXT("phase"), TEXT("shooting"));
    Payload->SetStringField(TEXT("attacker_player_id"), TEXT("player-b"));
    Payload->SetStringField(TEXT("attacking_unit_instance_id"), TEXT("army-beta:scout-redeploy-unit"));
    Payload->SetStringField(TEXT("sequence_id"), Sequence);
    TArray<TSharedPtr<FJsonValue>> Targets, Options, Ids, Refs;
    for (const TCHAR* Unit : {TEXT("army-alpha:deep-strike-unit"), TEXT("army-alpha:scout-redeploy-unit")})
    {
        const FString Id = FString(TEXT("resolve-target:")) + Unit;
        const auto Choice = MakeShared<FJsonObject>();
        Choice->SetStringField(TEXT("submission_kind"), Kind);
        Choice->SetStringField(TEXT("sequence_id"), Sequence);
        Choice->SetStringField(TEXT("target_unit_instance_id"), Unit);
        const auto Row = MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("option_id"), Id);
        Row->SetStringField(TEXT("label"), Unit);
        Row->SetObjectField(TEXT("payload"), Choice);
        const auto Ref = MakeShared<FJsonObject>();
        Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
        Ref->SetStringField(TEXT("reference_id"), Id);
        Targets.Add(MakeShared<FJsonValueString>(Unit));
        Options.Add(MakeShared<FJsonValueObject>(Row));
        Ids.Add(MakeShared<FJsonValueString>(Id));
        Refs.Add(MakeShared<FJsonValueObject>(Ref));
    }
    Payload->SetArrayField(TEXT("target_unit_instance_ids"), Targets);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    Pending->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('7')));
    Pending->SetStringField(TEXT("decision_type"), Kind);
    Pending->SetBoolField(TEXT("is_parameterized"), false);
    Pending->SetObjectField(TEXT("payload"), Payload);
    Pending->SetArrayField(TEXT("options"), Options);
    Board->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    Board->SetArrayField(TEXT("legal_candidate_refs"), Refs);
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    UI->SetStringField(TEXT("submission_kind"), TEXT("finite"));
    UI->SetField(TEXT("proposal_kind"), MakeShared<FJsonValueNull>());
    UI->SetArrayField(TEXT("selected_entity_ids"), {});
    UI->GetObjectField(TEXT("display_hints"))->SetStringField(TEXT("confirm_label"), TEXT("Confirm Selection"));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Limits->SetArrayField(TEXT("entity_kinds"), {MakeShared<FJsonValueString>(TEXT("target_unit"))});
    Limits->SetNumberField(TEXT("minimum_selections"), 1);
    Limits->SetNumberField(TEXT("maximum_selections"), 1);
    Limits->SetStringField(TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json"));
    Limits->SetField(TEXT("proposal_schema_ref"), MakeShared<FJsonValueNull>());
    Variant->SetStringField(TEXT("variant_id"), TEXT("finite_option"));
    Variant->SetStringField(TEXT("display_label"), TEXT("Confirm Selection"));
    Variant->SetField(TEXT("proposal_schema_ref"), MakeShared<FJsonValueNull>());
    for (const auto& Shape : {UI, Variant})
    {
        Shape->SetStringField(TEXT("interaction_kind"), TEXT("entity_selection"));
        Shape->SetArrayField(TEXT("required_inputs"), {MakeShared<FJsonValueString>(TEXT("selected_entities"))});
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreResolveTargets494Test,
    "Warhammer.LiveCore.Unit.Shooting.ResolveTargets494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreResolveTargets494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!LoadResolveTargets(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Request->GetObjectField(TEXT("payload"));
    const auto Options = Request->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Viewer = TEXT("player-b"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto Generic = [&]()
    {
        return !State.ResolveTargets && State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.HasAvailableOption(State.Options[0].Id) && !State.Options[0].OfferedUnit && !State.Options[1].OfferedUnit &&
            State.FiniteOptionLabel(0).Equals(Options[0]->AsObject()->GetStringField(TEXT("label")), ESearchCase::CaseSensitive) &&
            FocusMembers(State, 0).IsEmpty() && FocusMembers(State, 1).IsEmpty();
    };
    TestTrue(TEXT("Default profile keeps the issued choices"), Read(TEXT("player-b"), ECoreProfile::Core493) && Generic());
    if (!TestTrue(TEXT("B can choose the first target of the split"), Read() && State.CurrentResolveTargets() &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
        State.PlayerHeader() == TEXT("PLAYER B   /   R2   /   TURN B   /   ACT B") && State.Models.Num() == 14 &&
        !State.Shooting && !State.WeaponGroups && !State.ScoutAttackRoll)) { return false; }
    const auto Offer = State.ResolveTargets;
    TestEqualSensitive(TEXT("Sequence as issued"), Offer->SequenceId, Context->GetStringField(TEXT("sequence_id")));
    TestEqualSensitive(TEXT("First target"), State.FiniteOptionLabel(0), FString(TEXT("CORE Deep Strike Unit")));
    TestEqualSensitive(TEXT("Second target"), State.FiniteOptionLabel(1), FString(TEXT("CORE Intercessor-like Infantry (Scouts)")));
    for (int32 I = 0; I < 2; ++I)
    {
        const auto Members = FocusMembers(State, I);
        const auto Id = Options[I]->AsObject()->GetStringField(TEXT("option_id"));
        TestTrue(TEXT("Show on board covers exactly the issued enemy card"), Members.Num() == (I == 0 ? 3 : 5) &&
            State.Options[I].bRequiresResolveTarget && State.HasAvailableOption(Id) &&
            State.Options[I].Id.Equals(Id, ESearchCase::CaseSensitive));
        for (const int32 Member : Members)
        {
            TestTrue(TEXT("Inspect a token to focus the same row"), State.Models.IsValidIndex(Member) &&
                State.Models[Member].OwnerPlayerId == TEXT("player-a") &&
                State.Models[Member].PlacedUnitId == Options[I]->AsObject()->GetStringField(TEXT("label")) &&
                FocusForModel(State, Member) == I);
        }
    }
    int32 Outside = 0;
    for (int32 I = 0; I < State.Models.Num(); ++I)
    {
        if (FocusForModel(State, I) == INDEX_NONE)
        {
            ++Outside;
            TestTrue(TEXT("Shooter and vehicle stay ordinary inspection"), State.Models[I].PlacedUnitId == Offer->ShooterId ||
                State.Models[I].PlacedUnitId == TEXT("army-alpha:strategic-reserve-unit"));
        }
    }
    TestTrue(TEXT("Inspection sends nothing"), Outside == 6 && State.AcceptedActionCount == 0 &&
        State.CurrentResolveTargets() == Offer.Get() && State.SessionRevision == Offer->Revision);
    State.Models.Swap(0, 13);
    TestTrue(TEXT("Board storage order has no significance"), FocusMembers(State, 0).Num() == 3);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits without B's controls or highlights"), Read(TEXT("player-a")) && State.Options.IsEmpty() &&
        !State.ResolveTargets && State.DecisionPresentation == Presentation::OtherActor && FocusMembers(State, 0).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Fresh B delivery replaces the old one"), Read() && State.CurrentResolveTargets() &&
        State.ResolveTargets != Offer && State.ResolveTargets->Revision == Offer->Revision);
    View->SetNumberField(TEXT("battle_round"), 3);
    Context->SetNumberField(TEXT("battle_round"), 3);
    TestTrue(TEXT("A later round stays generic"), Read() && Generic());
    View->SetNumberField(TEXT("battle_round"), 2);
    Context->SetNumberField(TEXT("battle_round"), 2);
    View->SetStringField(TEXT("current_battle_phase"), TEXT("fight"));
    Context->SetStringField(TEXT("phase"), TEXT("fight"));
    TestTrue(TEXT("Fight uses the ordinary choices"), Read() && Generic());
    View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
    Context->SetStringField(TEXT("phase"), TEXT("shooting"));
    const FString Vehicle = TEXT("army-alpha:strategic-reserve-unit");
    const auto VehicleId = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Vehicle)
        ->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
    const auto Model = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(VehicleId);
    const auto Pose = Model->TryGetField(TEXT("pose"));
    Model->SetField(TEXT("pose"), MakeShared<FJsonValueNull>());
    Model->SetStringField(TEXT("state"), TEXT("reserves"));
    TestTrue(TEXT("A vehicle still in reserve is a different board"), Read() && State.Models.Num() == 13 && Generic());
    Model->SetField(TEXT("pose"), Pose);
    const auto Card = View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(VehicleId);
    const auto Wounds = Card->TryGetField(TEXT("wounds_remaining"));
    Card->SetNumberField(TEXT("wounds_remaining"), 0);
    Model->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("An independently disclosed casualty stays generic"), Read() && State.Models.Num() == 13 && Generic());
    Model->SetStringField(TEXT("state"), TEXT("placed"));
    Card->SetField(TEXT("wounds_remaining"), Wounds);
    TestTrue(TEXT("The original pair is still recognized"), Read() && State.CurrentResolveTargets());
    const FString OtherId = TEXT("resolve-target:") + Vehicle;
    const auto Other = Options[1]->AsObject();
    Other->SetStringField(TEXT("option_id"), OtherId);
    Other->SetStringField(TEXT("label"), Vehicle);
    Other->GetObjectField(TEXT("payload"))->SetStringField(TEXT("target_unit_instance_id"), Vehicle);
    Context->SetArrayField(TEXT("target_unit_instance_ids"), {Options[0]->AsObject()->TryGetField(TEXT("label")),
        Other->TryGetField(TEXT("label"))});
    Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"))->SetArrayField(
        TEXT("candidate_option_ids"), {Options[0]->AsObject()->TryGetField(TEXT("option_id")), Other->TryGetField(TEXT("option_id"))});
    View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->GetArrayField(
        TEXT("legal_candidate_refs"))[1]->AsObject()->SetStringField(TEXT("reference_id"), OtherId);
    TestTrue(TEXT("Another issued pair remains generic"), Read() && Generic());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreResolveTargetsScope494Test,
    "Warhammer.LiveCore.Unit.Shooting.ResolveTargetsScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreResolveTargetsScope494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using namespace Warhammer::LiveCore;
    TSharedPtr<FJsonObject> Root;
    if (!LoadResolveTargets(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Request->GetObjectField(TEXT("payload"));
    const auto UI = Request->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Targets = Context->GetArrayField(TEXT("target_unit_instance_ids"));
    const auto Options = Request->GetArrayField(TEXT("options"));
    const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
    const auto Refs = Board->GetArrayField(TEXT("legal_candidate_refs"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]()
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-b"), TEXT("game-Test"),
        nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("Synthetic split control"), Read() && State.CurrentResolveTargets())) { return false; }
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Field, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Row->TryGetField(Field);
        Row->SetField(Field, Bad);
        TestTrue(Label, Read() && State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedResolveTargets &&
            !State.ResolveTargets && State.Options.IsEmpty() && FocusMembers(State, 0).IsEmpty() &&
            !State.HasAvailableOption(Ids[0]->AsString()) && State.FiniteOptionLabel(1).IsEmpty());
        if (Saved) { Row->SetField(Field, Saved); }
        else { Row->RemoveField(Field); }
    };
    const auto Invalid = MakeShared<FJsonValueString>(TEXT("other"));
    const auto WrongPlayer = MakeShared<FJsonValueString>(TEXT("player-a"));
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Rows) { return MakeShared<FJsonValueArray>(MoveTemp(Rows)); };
    Block(TEXT("Wrong game"), Root, TEXT("game_id"), Invalid);
    Block(TEXT("Wrong nested game"), Context, TEXT("game_id"), Invalid);
    Block(TEXT("Turn owner disagrees"), View, TEXT("active_player_id"), WrongPlayer);
    Block(TEXT("Shooting only"), View, TEXT("current_battle_phase"), MakeShared<FJsonValueString>(TEXT("fight")));
    Block(TEXT("Wrong round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Wrong attacking player"), Context, TEXT("attacker_player_id"), WrongPlayer);
    Block(TEXT("Wrong shooter"), Context, TEXT("attacking_unit_instance_id"), Targets[1]);
    Block(TEXT("Missing sequence"), Context, TEXT("sequence_id"), MakeShared<FJsonValueNull>());
    Block(TEXT("Wrong outer type"), Request, TEXT("decision_type"), Invalid);
    Block(TEXT("Wrong submission"), Context, TEXT("submission_kind"), Invalid);
    Block(TEXT("Wrong target order"), Context, TEXT("target_unit_instance_ids"), List({Targets[1], Targets[0]}));
    Block(TEXT("One target missing"), Context, TEXT("target_unit_instance_ids"), List({Targets[0]}));
    Block(TEXT("Repeated target"), Context, TEXT("target_unit_instance_ids"), List({Targets[1], Targets[1]}));
    Block(TEXT("Option order"), Request, TEXT("options"), List({Options[1], Options[0]}));
    Block(TEXT("Missing option"), Request, TEXT("options"), List({Options[0]}));
    Context->SetArrayField(TEXT("target_unit_instance_ids"), {Targets[1], Targets[0]});
    Request->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    Block(TEXT("All copies reordered together"), Board, TEXT("legal_candidate_refs"), List({Refs[1], Refs[0]}));
    Request->SetArrayField(TEXT("options"), Options);
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Context->SetArrayField(TEXT("target_unit_instance_ids"), {Targets[0]});
    Block(TEXT("Paired truncation cannot leave a generic submit button"), Request, TEXT("options"), List({Options[0]}));
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[0]});
    Board->SetArrayField(TEXT("legal_candidate_refs"), {Refs[0]});
    Block(TEXT("One target is automatic even if all lists agree"), Request, TEXT("options"), List({Options[0]}));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Board->SetArrayField(TEXT("legal_candidate_refs"), Refs);
    Block(TEXT("Damaged option and list do not undo payload binding"), Options[1]->AsObject(), TEXT("option_id"), Invalid);
    Context->SetArrayField(TEXT("target_unit_instance_ids"), Targets);
    Block(TEXT("Wrong entity"), Limits, TEXT("entity_kinds"), List({Invalid}));
    Block(TEXT("Wrong maximum"), Limits, TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("No preselection"), UI, TEXT("selected_entity_ids"), List({Targets[0]}));
    Block(TEXT("Candidate order"), Limits, TEXT("candidate_option_ids"), List({Ids[1], Ids[0]}));
    Block(TEXT("No stale board"), Board, TEXT("request_id"), Invalid);
    Block(TEXT("No board preselection"), Board, TEXT("selected_or_acting_entity_ids"), List({Targets[0]}));
    Block(TEXT("Board reference order"), Board, TEXT("legal_candidate_refs"), List({Refs[1], Refs[0]}));
    Block(TEXT("No overlays"), Board, TEXT("measurement_overlays"), List({Invalid}));
    Block(TEXT("No nested interactions"), View, TEXT("nested_interaction_requests"), List({Invalid}));
    Block(TEXT("No proposal"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Context));
    Block(TEXT("No paid use"), View, TEXT("public_stratagem_use_records"), List({Invalid}));
    Block(TEXT("Grant history"), View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject(), TEXT("transactions"), List({}));
    for (int32 I = 0; I < 2; ++I)
    {
        const auto Row = Options[I]->AsObject();
        const auto Data = Row->GetObjectField(TEXT("payload"));
        const auto Unit = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Targets[I]->AsString());
        const auto Model = Models->GetObjectField(Unit->GetArrayField(TEXT("model_instance_ids"))[0]->AsString());
        Block(TEXT("Mismatched reference kind"), Refs[I]->AsObject(), TEXT("reference_kind"), Invalid);
        Block(TEXT("Mismatched reference ID"), Refs[I]->AsObject(), TEXT("reference_id"), Ids[1 - I]);
        Block(TEXT("Mismatched label"), Row, TEXT("label"), Targets[1 - I]);
        Block(TEXT("Changed ID"), Row, TEXT("option_id"), Invalid);
        Block(TEXT("Changed sequence"), Data, TEXT("sequence_id"), MakeShared<FJsonValueString>(TEXT("attack-sequence:other")));
        Block(TEXT("Wrong option binding"), Data, TEXT("target_unit_instance_id"), Targets[1 - I]);
        Block(TEXT("Wrong option type"), Data, TEXT("submission_kind"), Invalid);
        Block(TEXT("Additional payload"), Data, TEXT("weapon_instance_id"), Invalid);
        Block(TEXT("Redacted card"), Unit->GetObjectField(TEXT("redaction")), TEXT("hidden"), MakeShared<FJsonValueBoolean>(true));
        Block(TEXT("Wrong card"), Unit, TEXT("unit_display_name"), Invalid);
        Block(TEXT("Missing members"), Unit, TEXT("model_instance_ids"), List({}));
        Block(TEXT("Changed rules unit"), Model, TEXT("rules_unit_instance_id"), Targets[1 - I]);
        Block(TEXT("Changed owner"), Model, TEXT("owner_player_id"), MakeShared<FJsonValueString>(TEXT("player-b")));
        Block(TEXT("Missing placed member"), Model, TEXT("state"), MakeShared<FJsonValueString>(TEXT("removed")));
        const FString MemberId = Unit->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
        const auto Display = View->GetObjectField(TEXT("model_display_by_id"));
        const auto SavedModel = Models->TryGetField(MemberId);
        const auto SavedDetail = Display->TryGetField(MemberId);
        Models->RemoveField(MemberId);
        Display->RemoveField(MemberId);
        TestTrue(TEXT("Removing one member from both maps cannot expose a generic action"),
            !Read() || (State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedResolveTargets &&
                !State.ResolveTargets && State.Options.IsEmpty() && FocusMembers(State, I).IsEmpty()));
        Models->SetField(MemberId, SavedModel);
        Display->SetField(MemberId, SavedDetail);
    }
    TestTrue(TEXT("Restored delivery"), Read() && State.CurrentResolveTargets());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSplitHoldTest,
    "Warhammer.LiveCore.Unit.Shooting.SplitHold494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSplitHoldTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!BuildSplitRifles(*this, Root, false)) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]() { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("A can still hold after two sight exclusions"), Read() && State.Shooting &&
        !State.Shooting->UsesSplitFire() && State.Shooting->EligibleCount == 2)) { return false; }
    const auto Offer = State.Shooting;
    FLiveCoreShootingReview Review;
    constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
    Boundary::FCommandEnvelope Wire;
    Boundary::FReadError ReadError;
    TestTrue(TEXT("Only A's issued eligible pairs can be chosen"),
        !Review.Begin(Offer, {0}) && !Review.Begin(Offer, {1}) && !Review.Begin(Offer, {2}) &&
        !Review.BeginTargets(Offer, {{3, Offer->TargetUnitId}}) && Review.Begin(Offer, {3, 4}));
    Review.Cancel();
    TestTrue(TEXT("A must explicitly hold to send no attacks"), !Review.Begin(Offer, {}) &&
        Review.Begin(Offer, {}, Hold) && Review.Holding() && Boundary::ReadCommandEnvelope(
            MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold), Wire, ReadError, Boundary::EWireProfile::Contract49) &&
        Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"))->GetArrayField(TEXT("declarations")).IsEmpty());
    const auto Blocked = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"))
        ->GetArrayField(TEXT("target_candidates")).Last()->AsObject();
    Blocked->SetField(TEXT("line_of_sight_witness"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A missing witness also blocks Hold fire"), Read() && !State.Shooting &&
        MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSplitRiflesTest,
    "Warhammer.LiveCore.Unit.Shooting.SplitRifles494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSplitRiflesTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!BuildSplitRifles(*this, Root, true)) { return false; }
    const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
    const auto& Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    if (!TestTrue(TEXT("B has seven legal pairs across five rifles"), ReadProjection(DeclarationWire(Root),
        State.SessionId, State, Error, TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        State.Shooting && State.Shooting->UsesSplitFire() && State.Shooting->EligibleCount == 5 &&
        State.Shooting->Weapons.Num() == 5 && State.Shooting->OutOfRangeTargetIds.Num() == 1)) { return false; }
    const auto Offer = State.Shooting;
    const FString Scouts = TEXT("army-alpha:scout-redeploy-unit");
    const FString Deep = TEXT("army-alpha:deep-strike-unit");
    const FString Vehicle = TEXT("army-alpha:strategic-reserve-unit");
    TestEqualSensitive(TEXT("First eligible unit"), Offer->TargetUnitId, Scouts);
    TestEqualSensitive(TEXT("Second eligible unit"), Offer->SecondTargetUnitId, Deep);
    TestEqualSensitive(TEXT("Only the vehicle is excluded for all copies"), Offer->OutOfRangeTargetIds[0], Vehicle);
    for (int32 I = 0; I < 5; ++I)
    {
        const Warhammer::LiveCore::FScoutRifleRow Row{Offer, I};
        const int32 Model = Row.BearerIndex(State);
        TestTrue(TEXT("Both target controls share one issued bearer"), State.Models.IsValidIndex(Model) &&
            Row.Highlights(State, Model) && Offer->CanTarget(I, Scouts) == (I < 2) && Offer->CanTarget(I, Deep) &&
            !Offer->CanTarget(I, Vehicle));
        TestEqualSensitive(TEXT("Separate Scout exclusion"), Offer->Weapons[I].UnavailableReason,
            FString(I < 2 ? TEXT("") : I == 2 ? TEXT("out_of_range") : TEXT("not_visible")));
    }

    FLiveCoreShootingReview Review;
    TArray<int32> Indices;
    TArray<FLiveCoreRifleTarget> Draft;
    constexpr auto Fire = ELiveCoreShootingChoice::Fire;
    constexpr auto Hold = ELiveCoreShootingChoice::HoldFire;
    TestTrue(TEXT("No automatic target or mixed selection"), !Offer->ToggleSelection(Indices, 0) &&
        !Review.Begin(Offer, {0}) && !Review.Begin(Offer, {2}) &&
        MakeShootingCommand(State, *Offer, TEXT("fire"), {0}).IsEmpty() &&
        MakeShootingCommand(State, *Offer, TEXT("fire"), {0}, Fire, {{1, Deep}}).IsEmpty());
    const TArray<TArray<FLiveCoreRifleTarget>> Invalid = {
        {}, {{0, Scouts}, {0, Deep}}, {{1, Deep}, {1, Deep}}, {{-1, Deep}}, {{5, Scouts}},
        {{0, Vehicle}}, {{0, Scouts.ToUpper()}}, {{2, Scouts}}, {{4, Scouts}}, {{0, Scouts}, {3, Scouts}}};
    for (const auto& Bad : Invalid)
    {
        TestTrue(TEXT("Reject the entire selection before review or dispatch"), !Review.BeginTargets(Offer, Bad) &&
            MakeShootingCommand(State, *Offer, TEXT("fire"), {}, Fire, Bad).IsEmpty());
    }
    TestTrue(TEXT("A second click removes a target, changing one rifle keeps its neighbours"),
        Offer->ToggleTarget(Draft, 2, Deep) && !Offer->ToggleTarget(Draft, 2, Scouts) &&
        Offer->ToggleTarget(Draft, 0, Deep) && Offer->ToggleTarget(Draft, 0, Scouts) &&
        Draft.Num() == 2 && Draft[0].Matches(2, Deep) && Draft[1].Matches(0, Scouts) &&
        Review.BeginTargets(Offer, Draft) && Offer->ToggleTarget(Draft, 0, Scouts) && Draft.Num() == 1 &&
        Review.IncludesTarget(0, Scouts) && !Review.IncludesTarget(0, Deep) && Review.IncludesTarget(2, Deep) &&
        !Review.Begin(Offer, {}, Hold) && MakeShootingCommand(State, *Offer, TEXT("hold"), {}, Hold, Draft).IsEmpty());
    Review.Cancel();

    // Two rifles have three choices, the remaining three have two. Exhaust
    // all 72 declarations in reverse click order, including explicit Hold.
    for (int32 Scenario = 0; Scenario < 72; ++Scenario)
    {
        Draft.Reset();
        int32 Code = Scenario;
        for (int32 I = 4; I >= 0; --I)
        {
            const int32 Choices = I < 2 ? 3 : 2;
            const int32 Pick = Code % Choices;
            Code /= Choices;
            if (Pick) { Draft.Add(FLiveCoreRifleTarget{I, Pick == 1 ? Deep : Scouts}); }
        }
        const auto Intent = Scenario ? Fire : Hold;
        Boundary::FCommandEnvelope Wire;
        Boundary::FReadError ReadError;
        if (!TestTrue(TEXT("Review and submit one exact decision"),
            (Scenario ? Review.BeginTargets(Offer, Draft) : Review.Begin(Offer, {}, Hold)) && Review.Matches(Offer) &&
            Review.Holding() == (Scenario == 0) && Boundary::ReadCommandEnvelope(
                MakeShootingCommand(State, *Offer, TEXT("declare"), {}, Intent, Draft), Wire, ReadError, Boundary::EWireProfile::Contract49) &&
            Wire.RequestId && Wire.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
            Wire.ExpectedSessionRevision == Offer->Revision)) { return false; }
        const auto Body = Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Rows = Body->GetArrayField(TEXT("declarations"));
        if (!TestEqual(TEXT("No omitted or added copies"), Rows.Num(), Draft.Num())) { return false; }
        for (int32 I = 0; I < Rows.Num(); ++I)
        {
            const auto& Pick = Draft[Draft.Num() - I - 1];
            const auto Weapon = Weapons[Pick.WeaponIndex]->AsObject();
            const auto Row = Rows[I]->AsObject();
            TestTrue(TEXT("One reviewed target per copy"), Review.IncludesTarget(Pick.WeaponIndex, Pick.TargetId) &&
                !Review.IncludesTarget(Pick.WeaponIndex, Pick.TargetId == Deep ? Scouts : Deep));
            TestEqualSensitive(TEXT("Reviewed enemy"), Row->GetStringField(TEXT("target_unit_instance_id")), Pick.TargetId);
            TestEqualSensitive(TEXT("Bearer in issued order"), Row->GetStringField(TEXT("attacker_model_instance_id")),
                Weapon->GetStringField(TEXT("model_instance_id")));
            for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_profile_id"), TEXT("wargear_id")})
            { TestEqualSensitive(TEXT("Exact issued profile and physical copy"), Row->GetStringField(Key), Weapon->GetStringField(Key)); }
            TestTrue(TEXT("Normal without added selections"), Row->Values.Num() == 9 &&
                Row->GetStringField(TEXT("shooting_type")).Equals(TEXT("normal"), ESearchCase::CaseSensitive) &&
                Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")));
        }
        Review.Cancel();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSplitRiflesScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.SplitRiflesScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSplitRiflesScopeTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!BuildSplitRifles(*this, Root, true)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Rows = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Deep = Rows[0]->AsObject();
    const auto Blocked = Rows[2]->AsObject();
    const auto Witness = Blocked->GetObjectField(TEXT("line_of_sight_witness"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    {
        return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
            TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, Profile);
    };
    TestTrue(TEXT("49.3 stays unsupported"), Read(ECoreProfile::Core493) && !State.Shooting);
    if (!TestTrue(TEXT("Valid 49.4 split control"), Read() && State.Shooting && State.PublicPoints)) { return false; }
    const auto Offer = State.Shooting;
    FLiveCoreShootingReview Review;
    const TArray<FLiveCoreRifleTarget> Selected{{1, Offer->SecondTargetUnitId}, {0, Offer->TargetUnitId}};
    const auto Stale = [&](const FLiveCoreState& Other)
    {
        return MakeShootingCommand(Other, *Offer, TEXT("fire"), {}, ELiveCoreShootingChoice::Fire, Selected).IsEmpty() &&
            MakeShootingCommand(Other, *Offer, TEXT("hold"), {}, ELiveCoreShootingChoice::HoldFire).IsEmpty();
    };
    if (!TestTrue(TEXT("B reviews two pairs"), Review.BeginTargets(Offer, Selected) && !Stale(State))) { return false; }
    FLiveCoreState Waiting;
    Waiting.SessionId = State.SessionId;
    Waiting.bHasSession = true;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A receives no split controls"), ReadProjection(DeclarationWire(Root), State.SessionId, Waiting, Error,
        TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && !Waiting.Shooting &&
        Waiting.Options.IsEmpty() && !Review.Matches(Waiting.Shooting) && Stale(Waiting));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    State.PublicPoints->CommandB = 3;
    TestTrue(TEXT("Changed ledger blocks both intents"), Stale(State));
    State.PublicPoints->CommandB = 4;
    auto* Model = State.Models.FindByPredicate([&](const auto& Row)
        { return Row.PlacedUnitId.Equals(Offer->SecondTargetUnitId, ESearchCase::CaseSensitive); });
    if (!TestTrue(TEXT("Arrival is present"), Model != nullptr)) { return false; }
    const auto Position = Model->PositionInches;
    Model->PositionInches.X += 1;
    TestTrue(TEXT("Moved target invalidates the proof for both intents"), Stale(State));
    Model->PositionInches = Position;
    Model->Id += TEXT("-replaced");
    TestTrue(TEXT("Replacing a model at the same position invalidates both intents"), Stale(State));

    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.Shooting && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Object->SetField(Key, Saved);
    };
    const auto Empty = MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{});
    const auto Wrong = MakeShared<FJsonValueString>(TEXT("other"));
    Block(TEXT("Wrong observer"), Blocked, TEXT("observer_model_id"), Wrong);
    Block(TEXT("Missing blocked observer"), Witness, TEXT("observer_model_id"), MakeShared<FJsonValueNull>());
    Block(TEXT("Stale blocked witness"), Witness, TEXT("los_cache_key"), Wrong);
    Block(TEXT("Missing witness context"), Witness, TEXT("context_fingerprint"), MakeShared<FJsonValueNull>());
    Block(TEXT("Missing range"), Blocked, TEXT("target_in_range_model_ids"), Empty);
    Block(TEXT("Contradictory visible list"), Blocked, TEXT("target_visible_model_ids"), Rows.Last()->AsObject()->TryGetField(TEXT("target_visible_model_ids")));
    Block(TEXT("Contradictory sight status"), Witness, TEXT("unit_visible"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Contradictory model evidence"), Witness->GetArrayField(TEXT("model_records"))[0]->AsObject()
        ->GetObjectField(TEXT("evidence")), TEXT("model_visible"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Incomplete blocked record"), Witness, TEXT("model_records"), Empty);
    Block(TEXT("Blocked profile mismatch"), Blocked, TEXT("weapon_profile_id"), Wrong);
    Block(TEXT("Blocked candidate cannot supply a type"), Blocked, TEXT("shooting_types"), Deep->TryGetField(TEXT("shooting_types")));
    Block(TEXT("Cover on excluded pair"), Blocked, TEXT("targeting_rule_ids"), Deep->TryGetField(TEXT("targeting_rule_ids")));
    Block(TEXT("Deep Strike cannot use Scout range IDs"), Deep, TEXT("target_in_range_model_ids"), Blocked->TryGetField(TEXT("target_in_range_model_ids")));
    Block(TEXT("Wrong target observer"), Deep->GetObjectField(TEXT("line_of_sight_witness")), TEXT("observer_model_id"), Wrong);
    Block(TEXT("Missing Deep Strike profiles"), Deep->GetObjectField(TEXT("weapon_ability_selection_context")), TEXT("target_profiles"), Empty);
    Block(TEXT("Mixed target profiles"), Rows[1]->AsObject(), TEXT("weapon_profile_id"), Wrong);
    auto Reordered = Rows;
    Reordered[1] = Rows[0];
    Block(TEXT("Fifteen rows with a repeated pair"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(Reordered));
    // A valid second-target exclusion applies only to its own copy. Swap an
    // issued out-of-range example onto the last rifle's Deep Strike row.
    const auto Far = MakeShared<FJsonObject>(*Rows[1]->AsObject());
    Far->SetField(TEXT("target_unit_instance_id"), Deep->TryGetField(TEXT("target_unit_instance_id")));
    Reordered = Rows;
    Reordered[0] = MakeShared<FJsonValueObject>(Far);
    Proposal->SetArrayField(TEXT("target_candidates"), Reordered);
    TestTrue(TEXT("Rifle without either target is unavailable"), Read() && State.Shooting &&
        State.Shooting->EligibleCount == 4 && !State.Shooting->CanTarget(4, Offer->SecondTargetUnitId) &&
        State.Shooting->CanTarget(3, Offer->SecondTargetUnitId) &&
        State.Shooting->Weapons[4].SecondUnavailableReason == TEXT("out_of_range"));
    Reordered = Rows;
    Reordered.Swap(0, 14);
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(Reordered));
    TestTrue(TEXT("Scouts listed first, same revision, new review required"), Read() && State.Shooting &&
        State.Shooting->Revision == Offer->Revision && State.Shooting->TargetUnitId == Offer->TargetUnitId &&
        State.Shooting->SecondTargetUnitId == Offer->SecondTargetUnitId && !Review.Matches(State.Shooting) && Stale(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutBearerInspectionTest,
    "Warhammer.LiveCore.Unit.Inspection.ScoutBearer494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutBearerInspectionTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Warhammer::LiveCore::FScoutRifleRow;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal squad"), LoadInPhaseSquad(*this, Root, TEXT("game-Test"), false))) { return false; }
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&]() { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("Published offer"), Read() && State.Shooting)) { return false; }
    const auto Offer = State.Shooting;
    const FScoutRifleRow First{Offer, 0}, Excluded{Offer, 2};
    const int32 A = First.BearerIndex(State), B = Excluded.BearerIndex(State);
    if (!TestTrue(TEXT("Two distinct physical bearers"), A != INDEX_NONE && B != INDEX_NONE && A != B)) { return false; }

    State.Models.Swap(A, B);
    TArray<int32> Draft;
    TestTrue(TEXT("Fire remains explicit"), Offer->ToggleSelection(Draft, 0));
    TestTrue(TEXT("Lookup follows IDs across board order, independently of the firing draft"),
        First.BearerIndex(State) == B && Excluded.BearerIndex(State) == A && Excluded.Highlights(State, A) &&
        !First.Highlights(State, A) && !Excluded.Highlights(State, INDEX_NONE) &&
        !Offer->ToggleSelection(Draft, 2) && Draft.Num() == 1 && Draft[0] == 0 && State.AcceptedActionCount == 0);
    TestTrue(TEXT("No bearer for invalid inventory positions"),
        FScoutRifleRow{Offer, INDEX_NONE}.BearerIndex(State) == INDEX_NONE &&
        FScoutRifleRow{Offer, 5}.BearerIndex(State) == INDEX_NONE);

    const auto Reject = [&](const TCHAR* Label, auto Change)
    {
        FLiveCoreState Other = State;
        Change(Other);
        TestTrue(Label, First.BearerIndex(Other) == INDEX_NONE && !First.Highlights(Other, B));
    };
    Reject(TEXT("Ambiguous token"), [A, B](auto& S) { S.Models[A].Id = S.Models[B].Id; });
    Reject(TEXT("Different model"), [B](auto& S) { S.Models[B].Id += TEXT("-other"); });
    Reject(TEXT("Different owner"), [B](auto& S) { S.Models[B].OwnerPlayerId = TEXT("player-b"); });
    Reject(TEXT("Different unit"), [B](auto& S) { S.Models[B].PlacedUnitId = S.Models[B].PlacedUnitId.ToUpper(); });
    Reject(TEXT("Different session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Reject(TEXT("Different viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Reject(TEXT("Different request"), [](auto& S) { S.RequestId = S.RequestId.ToUpper(); });
    Reject(TEXT("Different delivery"), [](auto& S) { ++S.ProjectionVersion; });
    Reject(TEXT("Different revision"), [](auto& S) { ++S.SessionRevision; ++S.ProjectionRevision; });
    Reject(TEXT("Replaced offer"), [](auto& S) { S.Shooting = MakeShared<FLiveCoreShootingOffer>(*S.Shooting); });
    Reject(TEXT("Hidden action"), [](auto& S) { S.DecisionPresentation = ELiveCoreDecisionPresentation::Hidden; });
    Reject(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
    Reject(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Reject(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Reject(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    TestTrue(TEXT("Same-revision refresh retires both rows and publishes a fresh binding"),
        Read() && State.Shooting && State.ProjectionRevision == Offer->Revision &&
        First.BearerIndex(State) == INDEX_NONE && Excluded.BearerIndex(State) == INDEX_NONE &&
        FScoutRifleRow{State.Shooting, 0}.BearerIndex(State) != INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalSquadScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalSquadScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalSquadScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal scope"), LoadInPhaseSquad(*this, Root, TEXT("game-Test"), false))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto& Rifles = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Shot = Candidates[0]->AsObject();
    const auto Witness = Shot->GetObjectField(TEXT("line_of_sight_witness"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494, const TCHAR* Viewer = TEXT("player-a"))
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto Unsupported = [&]()
    {
        return !State.Shooting && !State.Overwatch && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported;
    };
    TestTrue(TEXT("49.3 cannot use the five-rifle editor"), Read(ECoreProfile::Core493) && Unsupported());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B cannot answer for A"), Read(ECoreProfile::Core494, TEXT("player-b")) && !State.Shooting &&
        State.Options.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    if (!TestTrue(TEXT("Valid 49.4 offer"), Read() && State.Shooting)) { return false; }
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && Unsupported());
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Rows) { return MakeShared<FJsonValueArray>(MoveTemp(Rows)); };
    Block(TEXT("Outer game mismatch"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Only A's turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("No Movement context"), View, TEXT("current_battle_phase"), Str(TEXT("movement")));
    Block(TEXT("No earlier use"), View, TEXT("public_stratagem_use_records"), List({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Block(TEXT("Both players retain one CP"), Ledger->AsObject(), TEXT("command_points"), MakeShared<FJsonValueNumber>(0)); }
    Block(TEXT("Snap is not an in-phase type"), Proposal, TEXT("selected_shooting_type"), Str(TEXT("snap")));
    Block(TEXT("Earlier request is distinct"), Proposal, TEXT("source_decision_request_id"), Proposal->TryGetField(TEXT("request_id")));
    Block(TEXT("One rifle per bearer"), Rifles[0]->AsObject(), TEXT("model_instance_id"), Rifles[1]->AsObject()->TryGetField(TEXT("model_instance_id")));
    Block(TEXT("Distinct copies"), Rifles[0]->AsObject(), TEXT("weapon_instance_id"), Rifles[1]->AsObject()->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("No friendly target"), Shot, TEXT("target_unit_instance_id"), Proposal->TryGetField(TEXT("unit_instance_id")));
    Block(TEXT("No Snap row"), Shot, TEXT("shooting_types"), List({Str(TEXT("snap"))}));
    Block(TEXT("No unknown targeting rule"), Shot, TEXT("targeting_rule_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Unsupported reason"), Candidates[2]->AsObject(), TEXT("violation_code"), Str(TEXT("other")));
    Block(TEXT("Observer follows its rifle"), Witness, TEXT("observer_model_id"), Candidates[1]->AsObject()->TryGetField(TEXT("observer_model_id")));
    Block(TEXT("Stale visibility key"), Witness, TEXT("los_cache_key"), Str(TEXT("other")));
    Block(TEXT("Unseen member"), Shot, TEXT("target_visible_model_ids"), Witness->TryGetField(TEXT("target_model_ids")));
    Block(TEXT("Friendly model in range"), Shot, TEXT("target_in_range_model_ids"), List({Shot->TryGetField(TEXT("observer_model_id"))}));
    Block(TEXT("Conflicting evidence"), Witness->GetArrayField(TEXT("model_records"))[0]->AsObject()->GetObjectField(TEXT("evidence")),
        TEXT("model_visible"), MakeShared<FJsonValueBoolean>(false));
    auto Fewer = Candidates;
    const auto Unavailable = MakeShared<FJsonObject>(*Candidates[2]->AsObject());
    for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_ability_selection_context")})
    { Unavailable->SetField(Key, Shot->TryGetField(Key)); }
    Fewer[0] = MakeShared<FJsonValueObject>(Unavailable);
    Proposal->SetArrayField(TEXT("target_candidates"), Fewer);
    TestTrue(TEXT("Three eligible rifles remain on the 49.4 Normal route"), Read() && State.Shooting &&
        State.Shooting->EligibleCount == 3 && State.Shooting->EligibleIndex == INDEX_NONE);
    TestTrue(TEXT("No short list on 49.3"), Read(ECoreProfile::Core493) && Unsupported());
    Block(TEXT("Excluded rows cannot claim a visible target"), Unavailable, TEXT("target_visible_model_ids"),
        Shot->TryGetField(TEXT("target_visible_model_ids")));
    Proposal->SetArrayField(TEXT("target_candidates"), Candidates);

    if (!TestTrue(TEXT("Restored Normal offer"), Read() && State.Shooting && State.PublicPoints)) { return false; }
    const auto Offer = State.Shooting;
    const auto Stale = [&]()
    {
        return MakeShootingCommand(State, *Offer, TEXT("normal"), {0, 4}).IsEmpty() &&
            MakeShootingCommand(State, *Offer, TEXT("normal"), {}, ELiveCoreShootingChoice::HoldFire).IsEmpty();
    };
    State.PublicPoints->CommandB = 0;
    TestTrue(TEXT("Stale payment blocks Fire and Hold Fire"), Stale());
    State.PublicPoints->CommandB = 1;
    State.bHandoffPending = true;
    TestTrue(TEXT("Handoff blocks both choices"), Stale());
    State.bHandoffPending = false;
    State.Models.RemoveAt(0);
    TestTrue(TEXT("Stale squad blocks both choices"), Stale());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchSnapTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchSnap494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreOverwatchSnapTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Snap offer"), LoadSnap(*this, Root, TEXT("game-Test")))) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]() { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    const auto SnapView = Root->GetObjectField(TEXT("projection"));
    const auto SnapRequest = SnapView->GetObjectField(TEXT("pending_decision"));
    SnapView->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"))->SetStringField(
        TEXT("request_id"), SnapRequest->GetStringField(TEXT("request_id")));
    SnapView->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    FLiveCoreState Waiting;
    Waiting.SessionId = State.SessionId;
    Waiting.bHasSession = true;
    const auto Wait = [&]() { return ReadProjection(DeclarationWire(Root), Waiting.SessionId, Waiting, Error,
        TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    TestTrue(TEXT("A waits on A's turn while B shoots"), Wait() && !Waiting.Shooting &&
        Waiting.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN A   /   ACT B"));
    const auto Paid = SnapRequest->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("request_context"))
        ->GetObjectField(TEXT("source_context"))->GetObjectField(TEXT("stratagem_use"));
    Paid->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Original use contradicts the projection"), Wait() && !Waiting.BattleTurn);
    Paid->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    SnapView->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    if (!TestTrue(TEXT("Only B sees four eligible copies, none preselected"), Read() && State.Shooting &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Shooting && State.Options.IsEmpty() &&
        State.Shooting->bOverwatchSnap && !State.Shooting->bRangerRifle && State.Shooting->Weapons.Num() == 5 &&
        State.Shooting->EligibleCount == 4 && State.Shooting->EligibleIndex == INDEX_NONE)) { return false; }
    const auto Offer = State.Shooting;
    TestEqual(TEXT("Snap shooter does not own the turn"), State.PlayerHeader(),
        FString(TEXT("PLAYER B   /   R1   /   TURN A   /   ACT B")));
    TestEqual(TEXT("Snap has no Normal bearer control"),
        Warhammer::LiveCore::FScoutRifleRow{Offer, 0}.BearerIndex(State), int32(INDEX_NONE));
    const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
    const auto& Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const FString Command = TEXT("snap-test");
    FLiveCoreShootingReview Review;
    TestTrue(TEXT("No default or Hold fire for Snap"),
        MakeShootingCommand(State, *Offer, Command).IsEmpty() && !Review.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) &&
        MakeShootingCommand(State, *Offer, Command, {}, ELiveCoreShootingChoice::HoldFire).IsEmpty());
    for (const TArray<int32>& Invalid : TArray<TArray<int32>>{{}, {1, 1}, {0, 2}, {0, 1, 3, 4, 0}, {2}, {-1}, {5}})
    {
        TestTrue(TEXT("Review and builder agree"), !Review.Begin(Offer, Invalid) &&
            MakeShootingCommand(State, *Offer, Command, Invalid).IsEmpty());
    }
    for (int32 I : {0, 1, 3, 4})
    {
        const auto Rifle = Weapons[I]->AsObject();
        const FString Id = Rifle->GetStringField(TEXT("model_instance_id"));
        Boundary::FCommandEnvelope Wire;
        Boundary::FReadError ReadError;
        if (!TestTrue(TEXT("Review one numbered copy with its own bearer"),
            Offer->WeaponLabel(I).Equals(FString::Printf(TEXT("%s\n%d. Core bolt rifle"), *Id, I + 1), ESearchCase::CaseSensitive) &&
            Review.Begin(Offer, {I}) && Review.Includes(I) && !Review.Holding() && !Review.Begin(Offer, {0}) &&
            Boundary::ReadCommandEnvelope(MakeShootingCommand(State, *Offer, Command, {I}), Wire, ReadError,
                Boundary::EWireProfile::Contract49) && Wire.RequestId && Wire.RequestId->Equals(Offer->RequestId, ESearchCase::CaseSensitive) &&
            Wire.ExpectedSessionRevision == Offer->Revision)) { return false; }
        const auto Body = Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Rows = Body->GetArrayField(TEXT("declarations"));
        if (!TestTrue(TEXT("One direct shot without a second use or CP instruction"),
            Body->Values.Num() == 10 && Rows.Num() == 1 && Body->GetStringField(TEXT("player_id")) == TEXT("player-b") &&
            Body->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")))) { return false; }
        for (const TCHAR* Key : {TEXT("unit_instance_id"), TEXT("source_decision_request_id"),
            TEXT("source_decision_result_id"), TEXT("visibility_cache_key")})
        { TestEqualSensitive(TEXT("Exact issued scope"), Body->GetStringField(Key), Proposal->GetStringField(Key)); }
        const auto Shot = Rows[0]->AsObject();
        TestEqualSensitive(TEXT("Attacker"), Shot->GetStringField(TEXT("attacker_model_instance_id")), Id);
        TestEqualSensitive(TEXT("Physical copy"), Shot->GetStringField(TEXT("weapon_instance_id")), Rifle->GetStringField(TEXT("weapon_instance_id")));
        TestEqualSensitive(TEXT("One opposing squad"), Shot->GetStringField(TEXT("target_unit_instance_id")),
            FString(TEXT("army-alpha:scout-redeploy-unit")));
        TestTrue(TEXT("Only the offered Snap row"), Shot->Values.Num() == 9 &&
            Shot->GetStringField(TEXT("shooting_type")).Equals(TEXT("snap"), ESearchCase::CaseSensitive) &&
            Shot->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty());
        Review.Cancel();
    }
    // Click in reverse. Declaration rows must follow Core's inventory even for sparse subsets.
    const TArray<int32> Eligible = {0, 1, 3, 4};
    for (int32 Mask = 1; Mask < (1 << Eligible.Num()); ++Mask)
    {
        TArray<int32> Selected;
        for (int32 Bit = Eligible.Num() - 1; Bit >= 0; --Bit)
        {
            if (Mask & (1 << Bit)) { Selected.Add(Eligible[Bit]); }
        }
        Boundary::FCommandEnvelope Wire;
        Boundary::FReadError ReadError;
        if (!TestTrue(TEXT("Every eligible subset can be reviewed and submitted once"),
            Review.Begin(Offer, Selected) && !Review.Begin(Offer, Selected) &&
            Boundary::ReadCommandEnvelope(MakeShootingCommand(State, *Offer, Command, Selected), Wire, ReadError,
                Boundary::EWireProfile::Contract49))) { return false; }
        const auto& Rows = Wire.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"))->GetArrayField(TEXT("declarations"));
        if (!TestEqual(TEXT("One declaration row per rifle"), Rows.Num(), Selected.Num())) { return false; }
        int32 RowIndex = 0;
        for (int32 Index : Eligible)
        {
            TestEqual(TEXT("Review exactly the selected copies"), Review.Includes(Index), Selected.Contains(Index));
            if (!Selected.Contains(Index)) { continue; }
            const auto Row = Rows[RowIndex++]->AsObject();
            const auto Rifle = Weapons[Index]->AsObject();
            TestEqualSensitive(TEXT("Physical rifle in offer order"), Row->GetStringField(TEXT("weapon_instance_id")),
                Rifle->GetStringField(TEXT("weapon_instance_id")));
            TestEqualSensitive(TEXT("Bearer in offer order"), Row->GetStringField(TEXT("attacker_model_instance_id")),
                Rifle->GetStringField(TEXT("model_instance_id")));
            TestEqualSensitive(TEXT("Snap on every row"), Row->GetStringField(TEXT("shooting_type")), FString(TEXT("snap")));
            TestEqualSensitive(TEXT("Same target"), Row->GetStringField(TEXT("target_unit_instance_id")), Offer->TargetUnitId);
        }
        Review.Cancel();
    }
    TestTrue(TEXT("Same-revision refresh discards the old offer and review"), Review.Begin(Offer, {0, 4}) &&
        Read() && State.Shooting && !Review.Matches(State.Shooting) && MakeShootingCommand(State, *Offer, Command, {0, 4}).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchSnapScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchSnapScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreOverwatchSnapScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Snap scope"), LoadSnap(*this, Root, TEXT("game-Test")))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto& Rifles = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto& Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Shot = Candidates[0]->AsObject();
    const auto Witness = Shot->GetObjectField(TEXT("line_of_sight_witness"));
    const auto Context = View->GetObjectField(TEXT("pending_decision"))->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("request_context"));
    const auto Source = Context->GetObjectField(TEXT("source_context"));
    const auto Use = Source->GetObjectField(TEXT("stratagem_use"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    auto Read = [&](ECoreProfile Version = ECoreProfile::Core494, const TCHAR* Viewer = TEXT("player-b"))
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Version); };
    TestTrue(TEXT("49.3 remains read-only"), Read(ECoreProfile::Core493) && !State.Shooting);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A cannot answer for B"), Read(ECoreProfile::Core494, TEXT("player-a")) && !State.Shooting &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.Shooting && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::ParameterizedUnsupported);
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    Block(TEXT("Different outer game"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other reaction"), Context, TEXT("source_rule_id"), Str(TEXT("other")));
    Block(TEXT("Wrong trigger"), Source, TEXT("trigger_kind"), Str(TEXT("after_move")));
    Block(TEXT("Unresolved use"), Use, TEXT("effects_resolved"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Activation reused as declaration"), Proposal, TEXT("source_decision_request_id"), Proposal->TryGetField(TEXT("request_id")));
    Block(TEXT("Other result"), Use, TEXT("result_id"), Str(TEXT("other")));
    Block(TEXT("Missing public use"), View, TEXT("public_stratagem_use_records"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Wrong debit"), Use, TEXT("command_point_transaction_id"), Str(TEXT("other")));
    Block(TEXT("Other shooter"), Use->GetObjectField(TEXT("target_binding")), TEXT("target_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("No prior type selection"), Proposal, TEXT("selected_shooting_type"), Str(TEXT("snap")));
    Block(TEXT("One rifle per member"), Rifles[0]->AsObject(), TEXT("model_instance_id"), Rifles[1]->AsObject()->TryGetField(TEXT("model_instance_id")));
    Block(TEXT("Duplicate weapon"), Rifles[0]->AsObject(), TEXT("weapon_instance_id"), Rifles[1]->AsObject()->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("No foreign target"), Shot, TEXT("target_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Only Snap"), Shot, TEXT("shooting_types"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("normal"))}));
    Block(TEXT("Unsupported reason"), Candidates[2]->AsObject(), TEXT("violation_code"), Str(TEXT("other")));
    Block(TEXT("Other observer"), Witness, TEXT("observer_model_id"), Candidates[1]->AsObject()->TryGetField(TEXT("observer_model_id")));
    Block(TEXT("Other cache key"), Witness, TEXT("los_cache_key"), Str(TEXT("other")));
    Block(TEXT("Missing target model"), Witness, TEXT("target_model_ids"), Witness->TryGetField(TEXT("visible_model_ids")));
    Block(TEXT("Conflicting evidence"), Witness->GetArrayField(TEXT("model_records"))[0]->AsObject()->GetObjectField(TEXT("evidence")),
        TEXT("model_visible"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("An unseen member"), Shot, TEXT("target_visible_model_ids"), Witness->TryGetField(TEXT("target_model_ids")));
    Block(TEXT("Off-board range"), Shot, TEXT("target_in_range_model_ids"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(TEXT("other"))}));
    auto ShortSnap = Candidates;
    const auto OutOfRange = MakeShared<FJsonObject>(*Candidates[2]->AsObject());
    for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_ability_selection_context")})
    { OutOfRange->SetField(Key, Shot->TryGetField(Key)); }
    ShortSnap[0] = MakeShared<FJsonValueObject>(OutOfRange);
    Block(TEXT("Three eligible Snap rifles cannot use the shorter Normal route"), Proposal,
        TEXT("target_candidates"), MakeShared<FJsonValueArray>(MoveTemp(ShortSnap)));
    if (!TestTrue(TEXT("Restored offer"), Read() && State.Shooting)) { return false; }
    const auto Offer = State.Shooting;
    State.PublicPoints->CommandB = 1;
    TestTrue(TEXT("Stale points"), MakeShootingCommand(State, *Offer, TEXT("snap"), {0}).IsEmpty());
    State.PublicPoints->CommandB = 0;
    State.Models.RemoveAt(0);
    TestTrue(TEXT("Stale board"), MakeShootingCommand(State, *Offer, TEXT("snap"), {0}).IsEmpty());
    return true;
}

namespace LiveCoreDeclarationTest
{
static FString ScoutSequence(bool bInPhase)
{
    return FString(bInPhase ? TEXT("attack-sequence:view-result-") :
        TEXT("out-of-phase-attack-sequence:view-result-")) + FString::ChrN(64, TEXT('e'));
}

// Both firing orders and dice use the same layout, regardless of the shooter.
static bool PositionScoutSquads(const TSharedPtr<FJsonObject>& View, bool bFull)
{
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    for (bool bA : {true, false})
    {
        const auto Unit = Units->GetObjectField(bA ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit"));
        const auto& Squad = Unit->GetArrayField(TEXT("model_instance_ids"));
        if (Squad.Num() != 5) { return false; }
        for (int32 I = 0; I < 5; ++I)
        {
            const auto Pose = Models->GetObjectField(Squad[I]->AsString())->GetObjectField(TEXT("pose"));
            const auto Position = Pose->GetObjectField(TEXT("position"));
            Position->SetNumberField(TEXT("x_inches"), I < 3 ? 1.0 : 2.8);
            Position->SetNumberField(TEXT("y_inches"), bA ? (bFull && I == 2 ? 37.2 : 39.0 + 1.8 * (I % 3)) : 17.0 - 1.8 * (I % 3));
            Pose->SetNumberField(TEXT("facing_degrees"), bA ? 0 : 180);
        }
    }
    return true;
}

// Pool order follows the eligible inventory. The reversed declaration
// candidates and the issued group options have independent orders.
static bool SetScoutGroups(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Pending,
    ELiveCoreInPhaseSquad Mode, int32 Count, bool bSecondTurn)
{
    const bool bInPhase = Mode != ELiveCoreInPhaseSquad::None;
    const bool bAssault = Mode == ELiveCoreInPhaseSquad::Assault;
    const bool bFull = Count == 5;
    if (Count < 1 || Count > (bInPhase ? 5 : 4)) { return false; }
    const auto Proposal = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("proposal_request"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    TSet<FString> Legal;
    for (const auto& Candidate : Proposal->GetArrayField(TEXT("target_candidates")))
    {
        const auto Shot = Candidate->AsObject();
        if (Shot->GetBoolField(TEXT("is_legal"))) { Legal.Add(Shot->GetStringField(TEXT("weapon_instance_id"))); }
    }
    TArray<TSharedPtr<FJsonObject>> Rifles;
    for (const auto& Value : Proposal->GetArrayField(TEXT("available_weapons")))
    {
        const auto Rifle = Value->AsObject();
        if (Legal.Contains(Rifle->GetStringField(TEXT("weapon_instance_id")))) { Rifles.Add(Rifle); }
    }
    const FString Target = bInPhase && !bSecondTurn ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit");
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto& Members = Units->GetObjectField(Target)->GetArrayField(TEXT("model_instance_ids"));
    if (Rifles.Num() != (bFull ? 5 : 4) || Members.Num() != 5) { return false; }
    if (bFull)
    {
        // The extra bearer is third on the board and last in the issued pool.
        const auto Extra = Rifles[2];
        Rifles.RemoveAt(2);
        Rifles.Add(Extra);
    }
    const FString Sequence = ScoutSequence(bInPhase);
    const FString Kind = TEXT("select_attack_weapon_group");
    const auto Context = MakeShared<FJsonObject>();
    Context->SetStringField(TEXT("submission_kind"), Kind);
    Context->SetStringField(TEXT("game_id"), TEXT("game-Test"));
    Context->SetNumberField(TEXT("battle_round"), 1);
    Context->SetStringField(TEXT("phase"), TEXT("shooting"));
    Context->SetStringField(TEXT("sequence_id"), Sequence);
    Context->SetField(TEXT("attacker_player_id"), Pending->TryGetField(TEXT("actor_id")));
    Context->SetField(TEXT("attacking_unit_instance_id"), Proposal->TryGetField(TEXT("unit_instance_id")));
    Context->SetStringField(TEXT("target_unit_instance_id"), Target);

    static const auto GroupTemplate = ParseTemplate(TEXT(R"({
        "target_has_character":false,"total_attacks":2,
        "signature":{"shooting_type":"snap","hit_basis":"hit_target:3","hit_roll_modifier":0,
            "wound_roll_modifiers":[],
            "strength":"{\"applied_modifier_ids\":[],\"base\":4,\"characteristic\":\"strength\",\"final\":4,\"raw\":4,\"value_kind\":\"numeric\"}",
            "armor_penetration":"{\"applied_modifier_ids\":[],\"base\":-1,\"characteristic\":\"armor_penetration\",\"final\":-1,\"raw\":-1,\"value_kind\":\"numeric\"}",
            "damage":"{\"dice_expression\":null,\"fixed_damage\":1}",
            "weapon_rule_tokens":[
                "ability:{\"ability_id\":\"rapid-fire:1\",\"ability_kind\":\"rapid_fire\",\"condition\":null,\"name\":\"Rapid Fire 1\",\"parameters\":[{\"name\":\"value\",\"value\":1}],\"target_keywords\":[],\"timing\":\"attack_sequence\"}",
                "keyword:Assault","keyword:Rapid Fire"],
            "targeting_rule_ids":["core:fire-overwatch","core:snap-shooting"],
            "firing_deck_source_unit_instance_id":null,"firing_deck_source_model_instance_id":null},
        "contributions":[{"attacks":2,"firing_deck_source_unit_instance_id":null,"firing_deck_source_model_instance_id":null}]
    })"));
    if (!GroupTemplate) { return false; }
    const int32 Visible[] = {5, 5, bInPhase ? 3 : 2, 3, 5};
    const int32 InRange[] = {4, 2, 4, 2, 5};
    TArray<TSharedPtr<FJsonValue>> Options, Ids;
    for (int32 Pool : {1, 3, 0, 2, 4})
    {
        if (Pool >= Count) { continue; }
        const auto Group = LiveCoreTestJson::CopyObject(GroupTemplate);
        const auto Rifle = Rifles[Pool];
        const auto Signature = Group->GetObjectField(TEXT("signature"));
        if (bInPhase)
        {
            Signature->SetStringField(TEXT("shooting_type"), bAssault ? TEXT("assault") : TEXT("normal"));
            TArray<TSharedPtr<FJsonValue>> Rules;
            if (Pool == 2 || Pool == 3) { Rules.Add(MakeShared<FJsonValueString>(TEXT("core-rules:benefit-of-cover"))); }
            if (bAssault) { Rules.Add(MakeShared<FJsonValueString>(TEXT("weapon-ability:assault"))); }
            Signature->SetArrayField(TEXT("targeting_rule_ids"), MoveTemp(Rules));
        }
        const auto Row = Group->GetArrayField(TEXT("contributions"))[0]->AsObject();
        const FString Id = TEXT("attack-group:") + FString::ChrN(16, static_cast<TCHAR>(TEXT('a') + Pool));
        Group->SetStringField(TEXT("group_id"), Id);
        Group->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(Pool)});
        Row->SetNumberField(TEXT("pool_index"), Pool);
        for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("wargear_id"), TEXT("weapon_profile_id")})
        { Row->SetField(Key, Rifle->TryGetField(Key)); }
        for (const auto& Part : {Row, Signature})
        { Part->SetField(TEXT("attacker_model_instance_id"), Rifle->TryGetField(TEXT("model_instance_id"))); }
        // Different, independently reported inventories. Some in-range models are not visible.
        using FValues = TArray<TSharedPtr<FJsonValue>>;
        Signature->SetArrayField(TEXT("target_visible_model_ids"), FValues(Members.GetData(), Visible[Pool]));
        Signature->SetArrayField(TEXT("target_in_range_model_ids"), FValues(Members.GetData() + Members.Num() - InRange[Pool], InRange[Pool]));
        const TSharedPtr<FJsonObject> Selection = MakeShared<FJsonObject>();
        Selection->SetStringField(TEXT("submission_kind"), Kind);
        Selection->SetStringField(TEXT("sequence_id"), Sequence);
        Selection->SetObjectField(TEXT("gathered_group"), Group);
        for (const auto& Part : {Selection, Group, Row}) { Part->SetStringField(TEXT("target_unit_instance_id"), Target); }
        const auto Option = MakeShared<FJsonObject>();
        Option->SetStringField(TEXT("option_id"), Id);
        Option->SetStringField(TEXT("label"), Id);
        Option->SetObjectField(TEXT("payload"), Selection);
        Options.Add(MakeShared<FJsonValueObject>(Option));
        Ids.Add(MakeShared<FJsonValueString>(Id));
    }
    Context->SetArrayField(TEXT("group_ids"), Ids);
    Pending->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('f')));
    Pending->SetStringField(TEXT("decision_type"), Kind);
    Pending->SetBoolField(TEXT("is_parameterized"), false);
    Pending->SetObjectField(TEXT("payload"), Context);
    Pending->SetArrayField(TEXT("options"), MoveTemp(Options));
    UI->SetStringField(TEXT("submission_kind"), TEXT("finite"));
    UI->SetField(TEXT("proposal_kind"), MakeShared<FJsonValueNull>());
    UI->SetArrayField(TEXT("selected_entity_ids"), {MakeShared<FJsonValueString>(Target)});
    Limits->SetArrayField(TEXT("candidate_option_ids"), MoveTemp(Ids));
    Limits->SetArrayField(TEXT("entity_kinds"), {MakeShared<FJsonValueString>(FString(TEXT("weapon_group")))});
    Limits->SetStringField(TEXT("submission_schema_ref"), TEXT("finite-submission.schema.json"));
    Variant->SetStringField(TEXT("variant_id"), TEXT("finite_option"));
    for (const auto& Part : {Limits, Variant}) { Part->SetField(TEXT("proposal_schema_ref"), MakeShared<FJsonValueNull>()); }
    return true;
}

bool BuildScoutGroups(const TSharedPtr<FJsonObject>& View, TSharedPtr<FJsonObject>& Pending, int32 Count)
{
    return BuildInPhaseRequest(View, Pending, TEXT("game-Test"), false, Count == 5, false) &&
        SetScoutGroups(View, Pending, ELiveCoreInPhaseSquad::Normal, Count, false);
}

static bool LoadScoutOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, ELiveCoreInPhaseSquad Mode,
    int32 Count, bool bSecondTurn = false)
{
    const bool bInPhase = Mode != ELiveCoreInPhaseSquad::None;
    if (!(bInPhase ? BuildInPhaseSquad(Test, Root, TEXT("game-Test"), Mode == ELiveCoreInPhaseSquad::Assault,
            Count == 5, bSecondTurn) : LoadSnap(Test, Root, TEXT("game-Test")))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    if ((bInPhase && !PositionScoutSquads(View, Count == 5)) ||
        !SetScoutGroups(View, Pending, Mode, Count, bSecondTurn)) { return false; }
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    const auto BoardUI = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    BoardUI->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    BoardUI->SetArrayField(TEXT("selected_or_acting_entity_ids"),
        {Pending->GetObjectField(TEXT("payload"))->TryGetField(TEXT("target_unit_instance_id"))});
    BoardUI->SetArrayField(TEXT("legal_candidate_refs"), {});
    return true;
}

bool LoadSnapOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    return LoadScoutOrder(Test, Root, ELiveCoreInPhaseSquad::None, 4);
}

bool LoadInPhaseOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Count, bool bAssault)
{
    return LoadScoutOrder(Test, Root, bAssault ? ELiveCoreInPhaseSquad::Assault : ELiveCoreInPhaseSquad::Normal, Count);
}

bool LoadNormalOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Count)
{
    return LoadInPhaseOrder(Test, Root, Count, false);
}

bool LoadSecondTurnOrder(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root)
{
    return LoadScoutOrder(Test, Root, ELiveCoreInPhaseSquad::Normal, 2, true);
}
}

static bool CheckInPhaseOrder(FAutomationTestBase& Test, bool bAssault, bool bFull = false)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    for (int32 Count = bFull ? 5 : 2; Count <= (bFull ? 5 : 4); ++Count)
    {
        TSharedPtr<FJsonObject> Root;
        if (!Test.TestTrue(TEXT("Synthetic shooting groups"), LoadInPhaseOrder(Test, Root, Count, bAssault))) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        const auto Context = Pending->GetObjectField(TEXT("payload"));
        const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
        auto Options = Pending->GetArrayField(TEXT("options"));
        auto Ids = Context->GetArrayField(TEXT("group_ids"));
        FLiveCoreState State;
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        State.bHasSession = true;
        FString Error;
        const auto Read = [&](const TCHAR* Viewer = TEXT("player-a"), ECoreProfile Profile = ECoreProfile::Core494)
        { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
        Test.TestTrue(TEXT("49.3 preserves its earlier presentation"), Read(TEXT("player-a"), ECoreProfile::Core493) &&
            !State.WeaponGroups && !State.Shooting);
        if (bFull && bAssault)
        {
            if (!Test.TestTrue(TEXT("Five Assault groups keep the original finite choices"), Read() &&
                State.DecisionPresentation == Presentation::FiniteOptions && !State.WeaponGroups && !State.Shooting &&
                Options.Num() == Count && State.Options.Num() == Count)) { return false; }
            for (int32 I = 0; I < Count; ++I)
            {
                const auto Issued = Options[I]->AsObject();
                Test.TestTrue(TEXT("Each Assault choice stays available"), State.Options[I].bAvailable);
                Test.TestEqualSensitive(TEXT("Issued Assault option"), State.Options[I].Id, Issued->GetStringField(TEXT("option_id")));
                Test.TestEqualSensitive(TEXT("Issued Assault label"), State.FiniteOptionLabel(I), Issued->GetStringField(TEXT("label")));
            }
            continue;
        }
        const auto Check = [&]()
        {
            if (!Test.TestTrue(TEXT("A can choose a Scout with one CP each"), Read() && State.WeaponGroups &&
                State.WeaponGroups->IsInPhaseSquad() && State.WeaponGroups->IsAssault() == bAssault && !State.WeaponGroups->bOverwatchSnap && State.WeaponGroups->SnapGameId.IsEmpty() &&
                State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == Count &&
                State.Models.Num() == 10 && State.UnplacedModelCount == 4 && !State.Shooting && !State.Overwatch &&
                State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1)) { return false; }
            const auto& Groups = State.WeaponGroups.GetValue();
            Test.TestEqualSensitive(TEXT("Authenticated game"), Groups.SquadGameId, FString(TEXT("game-Test")));
            Test.TestEqualSensitive(TEXT("Shooter"), Groups.ShooterId, FString(TEXT("army-alpha:scout-redeploy-unit")));
            Test.TestEqualSensitive(TEXT("Target"), Groups.TargetId, FString(TEXT("army-beta:scout-redeploy-unit")));
            Test.TestEqualSensitive(TEXT("Current request"), Groups.RequestId, Pending->GetStringField(TEXT("request_id")));
            Test.TestEqual(TEXT("Current revision"), Groups.Revision, State.ProjectionRevision);
            // The issued pools refer to fixed physical positions.
            const TCHAR* Labels[] = {
                TEXT("X 1.00   Y 39.00\n2 attacks   /   5 visible   /   4 in range"),
                TEXT("X 1.00   Y 40.80\n2 attacks   /   5 visible   /   2 in range"),
                TEXT("X 2.80   Y 39.00\n2 attacks   /   3 visible   /   4 in range"),
                TEXT("X 2.80   Y 40.80\n2 attacks   /   3 visible   /   2 in range"),
                TEXT("X 1.00   Y 37.20\n2 attacks   /   5 visible   /   5 in range")
            };
            TSet<int32> Pools;
            for (int32 I = 0; I < Count; ++I)
            {
                const auto Issued = Options[I]->AsObject();
                const auto Group = Issued->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
                const int32 Pool = static_cast<int32>(Group->GetArrayField(TEXT("pool_indices"))[0]->AsNumber());
                if (!Test.TestTrue(TEXT("One action per physical pool"), State.Options[I].bAvailable &&
                    Pool >= 0 && Pool < Count && !Pools.Contains(Pool))) { return false; }
                Pools.Add(Pool);
                Test.TestEqualSensitive(TEXT("Issued option"), State.Options[I].Id, Issued->GetStringField(TEXT("option_id")));
                Test.TestEqualSensitive(TEXT("Independent visibility and range"), State.Options[I].Label, FString(Labels[Pool]));
                Test.TestEqualSensitive(TEXT("Button identifies this bearer"), State.FiniteOptionLabel(I), FString(Labels[Pool]));
            }
            return true;
        };
        if (!Check()) { return false; }
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
        Test.TestTrue(TEXT("B waits without group details or controls"), Read(TEXT("player-b")) &&
            State.DecisionPresentation == Presentation::OtherActor && !State.WeaponGroups && State.Options.IsEmpty());
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
        Options.Swap(0, 1);
        Ids.Swap(0, 1);
        Pending->SetArrayField(TEXT("options"), Options);
        Context->SetArrayField(TEXT("group_ids"), Ids);
        Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
        if (!Check()) { return false; }
        if (bFull)
        {
            const auto Fifth = Options.Last()->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
            const auto Signature = Fifth->GetObjectField(TEXT("signature"));
            const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
                ->GetObjectField(TEXT("models_by_id"));
            const auto Position = Models->GetObjectField(Signature->GetStringField(TEXT("attacker_model_instance_id")))
                ->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
            const auto Range = Signature->GetArrayField(TEXT("target_in_range_model_ids"));
            if (!Test.TestEqual(TEXT("The fifth pool has five targets in range"), Range.Num(), 5)) { return false; }
            Position->SetNumberField(TEXT("y_inches"), 39.001);
            Test.TestTrue(TEXT("Different ranges do not disambiguate positions rounded to the same X/Y"),
                Read() && !State.WeaponGroups && State.Options.IsEmpty() &&
                State.DecisionPresentation == Presentation::UnsupportedNormalGroups);
            Position->SetNumberField(TEXT("y_inches"), 39.0);
            Signature->SetArrayField(TEXT("target_in_range_model_ids"), TArray<TSharedPtr<FJsonValue>>(Range.GetData() + 1, 4));
            Test.TestTrue(TEXT("Two identical position and count labels withhold all five buttons"),
                Read() && !State.WeaponGroups && State.Options.IsEmpty() &&
                State.DecisionPresentation == Presentation::UnsupportedNormalGroups);
            Position->SetNumberField(TEXT("y_inches"), 37.2);
            Signature->SetArrayField(TEXT("target_in_range_model_ids"), Range);
            if (!Check()) { return false; }
            Fifth->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(0)});
            Fifth->GetArrayField(TEXT("contributions"))[0]->AsObject()->SetNumberField(TEXT("pool_index"), 0);
            Test.TestTrue(TEXT("A duplicated last pool withholds all five buttons"),
                Read() && !State.WeaponGroups && State.Options.IsEmpty() &&
                State.DecisionPresentation == Presentation::UnsupportedNormalGroups);
        }
        if (Count == 4)
        {
            // After the original pool zero resolved, Core retains pools 1–4.
            for (const auto& Option : Options)
            {
                const auto Group = Option->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
                const auto Shot = Group->GetArrayField(TEXT("contributions"))[0]->AsObject();
                if (Shot->GetNumberField(TEXT("pool_index")) != 0) { continue; }
                Shot->SetNumberField(TEXT("pool_index"), 4);
                Group->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(4)});
            }
            Test.TestTrue(TEXT("All four remaining buttons survive resolving the first of five rifles"),
                Read() && State.WeaponGroups && State.WeaponGroups->IsInPhaseSquad() && State.WeaponGroups->IsAssault() == bAssault && State.Options.Num() == 4 &&
                !State.Options.ContainsByPredicate([](const FLiveCoreOption& Option) { return !Option.bAvailable; }));
        }
        InvalidateDecisionPresentation(State);
        Test.TestTrue(TEXT("Invalidation removes all groups"), !State.WeaponGroups && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFullOrderUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.FullOrder494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreFullOrderUnitTest::RunTest(const FString&)
{
    return CheckInPhaseOrder(*this, false, true) && CheckInPhaseOrder(*this, true, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalOrderUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalOrder494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalOrderUnitTest::RunTest(const FString& Parameters)
{
    return CheckInPhaseOrder(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAssaultOrderUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.AssaultOrder494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreAssaultOrderUnitTest::RunTest(const FString&)
{
    return CheckInPhaseOrder(*this, true);
}

static void PlaceUnrelatedScoutVehicle(const TSharedPtr<FJsonObject>& View)
{
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto FirstModel = [&](const TCHAR* Unit)
    {
        return Models->GetObjectField(Units->GetObjectField(Unit)->GetArrayField(TEXT("model_instance_ids"))[0]->AsString());
    };
    const auto Scout = FirstModel(TEXT("army-alpha:scout-redeploy-unit"));
    const auto Vehicle = FirstModel(TEXT("army-alpha:strategic-reserve-unit"));
    const auto Pose = MakeShared<FJsonObject>(*Scout->GetObjectField(TEXT("pose")));
    const auto Position = MakeShared<FJsonObject>(*Pose->GetObjectField(TEXT("position")));
    Position->SetNumberField(TEXT("x_inches"), 7);
    Position->SetNumberField(TEXT("y_inches"), 57);
    Pose->SetObjectField(TEXT("position"), Position);
    Vehicle->SetObjectField(TEXT("pose"), Pose);
    Vehicle->SetStringField(TEXT("state"), TEXT("placed"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnOrderUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnOrder494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSecondTurnOrderUnitTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!LoadSecondTurnOrder(*this, Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    auto Options = Pending->GetArrayField(TEXT("options"));
    auto Ids = Context->GetArrayField(TEXT("group_ids"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Viewer = TEXT("player-b"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
    TestTrue(TEXT("Default Core keeps its original choices"), Read(TEXT("player-b"), ECoreProfile::Core493) &&
        !State.WeaponGroups && State.Options.Num() == 2 && State.FiniteOptionLabel(0) == Ids[0]->AsString());
    const auto Check = [&]()
    {
        if (!TestTrue(TEXT("B chooses one of two rifles during B's turn"), Read() && State.WeaponGroups &&
            State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.PlayerHeader() == TEXT("PLAYER B   /   R1   /   TURN B   /   ACT B") && !State.Shooting && !State.Overwatch &&
            State.Models.Num() == 10 && State.UnplacedModelCount == 4 && State.PublicPoints &&
            State.PublicPoints->CommandA == 2 && State.PublicPoints->CommandB == 2 &&
            State.PublicPoints->VictoryA == 0 && State.PublicPoints->VictoryB == 0)) { return false; }
        const auto& Groups = State.WeaponGroups.GetValue();
        if (!TestTrue(TEXT("Normal fire at A with the issued request"), Groups.InPhaseSquad == ELiveCoreInPhaseSquad::Normal &&
            !Groups.bOverwatchSnap && Groups.SnapGameId.IsEmpty() && Groups.SquadGameId == TEXT("game-Test") &&
            Groups.ViewerId == TEXT("player-b") && Groups.ShooterId == TEXT("army-beta:scout-redeploy-unit") &&
            Groups.TargetId == TEXT("army-alpha:scout-redeploy-unit") && Groups.SessionId == State.SessionId &&
            Groups.RequestId == Pending->GetStringField(TEXT("request_id")) && Groups.Revision == State.ProjectionRevision &&
            Groups.ProjectionVersion == State.ProjectionVersion && Groups.OptionIds.Num() == 2)) { return false; }
        for (int32 I = 0; I < 2; ++I)
        {
            const auto Group = Options[I]->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
            const bool bFirst = Group->GetArrayField(TEXT("pool_indices"))[0]->AsNumber() == 0;
            const FString Label = bFirst ? TEXT("X 1.00   Y 17.00\n2 attacks   /   5 visible   /   4 in range") :
                TEXT("X 1.00   Y 15.20\n2 attacks   /   5 visible   /   2 in range");
            TestTrue(TEXT("Issued ID available"), State.HasAvailableOption(Ids[I]->AsString()));
            TestEqualSensitive(TEXT("Group order"), Groups.OptionIds[I], Ids[I]->AsString());
            TestEqualSensitive(TEXT("Button order"), State.Options[I].Id, Ids[I]->AsString());
            TestEqualSensitive(TEXT("The label follows its physical copy"), State.FiniteOptionLabel(I), Label);
        }
        return true;
    };
    if (!Check()) { return false; }
    const auto Held = State.WeaponGroups;
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits with no B controls"), Read(TEXT("player-a")) && State.Options.IsEmpty() && !State.WeaponGroups &&
        State.DecisionPresentation == Presentation::OtherActor && State.PlayerHeader() == TEXT("PLAYER A   /   R1   /   TURN B   /   ACT B"));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    if (!Check()) { return false; }
    State.WeaponGroups = Held;
    TestTrue(TEXT("An equal request and revision do not restore a stale binding"),
        !State.HasAvailableOption(Ids[0]->AsString()) && State.FiniteOptionLabel(1).IsEmpty());
    Options.Swap(0, 1);
    Ids.Swap(0, 1);
    Pending->SetArrayField(TEXT("options"), Options);
    Context->SetArrayField(TEXT("group_ids"), Ids);
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    if (!Check()) { return false; }
    PlaceUnrelatedScoutVehicle(View);
    TestTrue(TEXT("A's deployed vehicle leaves B's groups available"), Read() && State.Models.Num() == 11 &&
        State.UnplacedModelCount == 3 && State.WeaponGroups && State.Options.Num() == 2 &&
        State.HasAvailableOption(Ids[0]->AsString()) && State.HasAvailableOption(Ids[1]->AsString()));
    InvalidateDecisionPresentation(State);
    return TestTrue(TEXT("Refresh retires both controls"), !State.WeaponGroups && State.Options.IsEmpty() && State.RequestId.IsEmpty());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnOrderScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnOrderScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSecondTurnOrderScopeTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!LoadSecondTurnOrder(*this, Root)) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]()
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-b"),
        TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("B's original pair"), Read() && State.WeaponGroups && State.Options.Num() == 2)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Board->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Ids = Context->GetArrayField(TEXT("group_ids"));
    const auto Data = Options[0]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Group = Data->GetObjectField(TEXT("gathered_group"));
    const auto Signature = Group->GetObjectField(TEXT("signature"));
    const auto Row = Group->GetArrayField(TEXT("contributions"))[0]->AsObject();
    const auto Other = Options[1]->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
    const auto Peer = Other->GetArrayField(TEXT("contributions"))[0]->AsObject();
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad, Presentation Expected = Presentation::UnsupportedNormalGroups)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && State.DecisionPresentation == Expected && State.Options.IsEmpty() && !State.WeaponGroups);
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    Block(TEXT("Outer game"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Wrong turn"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong attacking player"), Context, TEXT("attacker_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Wrong attack phase"), Context, TEXT("phase"), Str(TEXT("movement")));
    Block(TEXT("No Movement without paid Snap"), View, TEXT("current_battle_phase"), Str(TEXT("movement")), Presentation::UnsupportedSnapGroups);
    Block(TEXT("No out-of-phase sequence"), Context, TEXT("sequence_id"), Str(TEXT("out-of-phase-attack-sequence:old")), Presentation::UnsupportedSnapGroups);
    Block(TEXT("Wrong shooter"), Context, TEXT("attacking_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Wrong target"), Context, TEXT("target_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("No prior use"), View, TEXT("public_stratagem_use_records"), List({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    Block(TEXT("Stale board"), Board->GetObjectField(TEXT("interaction")), TEXT("request_id"), Str(TEXT("old")));
    Block(TEXT("Wrong option order"), Context, TEXT("group_ids"), List({Ids[1], Ids[0]}));
    const auto Type = Pending->TryGetField(TEXT("decision_type"));
    Pending->SetStringField(TEXT("decision_type"), TEXT("select_resolve_target_unit"));
    Block(TEXT("Individual payloads still identify the damaged order"), Context, TEXT("submission_kind"), Str(TEXT("other")));
    Pending->SetField(TEXT("decision_type"), Type);
    const auto Extra = MakeShared<FJsonObject>(*Options[0]->AsObject());
    Extra->SetStringField(TEXT("option_id"), TEXT("attack-group:cccccccccccccccc"));
    Block(TEXT("Adding one option cannot bypass a two-group descriptor"), Pending, TEXT("options"),
        List({Options[0], Options[1], MakeShared<FJsonValueObject>(Extra)}));
    Block(TEXT("No repeated bearer"), Row, TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Block(TEXT("No repeated copy"), Row, TEXT("weapon_instance_id"), Peer->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("No stale pool"), Group, TEXT("pool_indices"), Other->TryGetField(TEXT("pool_indices")));
    Block(TEXT("Wrong attack sequence"), Data, TEXT("sequence_id"), Str(TEXT("old")));
    Block(TEXT("Mixed types"), Signature, TEXT("shooting_type"), Str(TEXT("assault")));
    Block(TEXT("No friendly targets"), Signature, TEXT("target_visible_model_ids"), List({Row->TryGetField(TEXT("attacker_model_instance_id"))}));
    Block(TEXT("No empty in-range list"), Signature, TEXT("target_in_range_model_ids"), List({}));
    const auto Position = Models->GetObjectField(Row->GetStringField(TEXT("attacker_model_instance_id")))
        ->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
    Block(TEXT("Positions must remain distinct at button precision"), Position, TEXT("y_inches"), MakeShared<FJsonValueNumber>(17.001));
    const auto OriginalPools = Group->TryGetField(TEXT("pool_indices"));
    const auto OriginalIndex = Row->TryGetField(TEXT("pool_index"));
    Group->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(3)});
    Row->SetNumberField(TEXT("pool_index"), 3);
    TestTrue(TEXT("Two remaining groups from a larger B volley keep their issued pool numbers and choices"),
        Read() && !State.WeaponGroups && State.Options.Num() == 2 && State.HasAvailableOption(Ids[0]->AsString()) &&
        State.HasAvailableOption(Ids[1]->AsString()));
    Group->SetField(TEXT("pool_indices"), OriginalPools);
    Row->SetField(TEXT("pool_index"), OriginalIndex);
    for (const auto& Entry : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Entry->AsObject();
        Block(TEXT("Both balances required"), Ledger, TEXT("command_points"), MakeShared<FJsonValueNumber>(1));
        Block(TEXT("Balances alone cannot establish the turn"), Ledger, TEXT("transactions"), List({}));
    }
    for (const auto& Entry : View->GetArrayField(TEXT("public_victory_point_ledgers")))
    { Block(TEXT("No scoring yet"), Entry->AsObject(), TEXT("victory_points"), MakeShared<FJsonValueNumber>(1)); }
    const auto Ledgers = View->GetArrayField(TEXT("public_command_point_ledgers"));
    for (const auto& Entry : Ledgers) { SetCommandGrants(Entry->AsObject(), TEXT("player-b"), TEXT("player-a")); }
    TestTrue(TEXT("Corroborated B then A grants cannot authorize B's second turn"), Read() &&
        State.DecisionPresentation == Presentation::UnsupportedNormalGroups && State.Options.IsEmpty() && !State.WeaponGroups);
    for (const auto& Entry : Ledgers)
    {
        const auto Ledger = Entry->AsObject();
        const auto Grants = Ledger->GetArrayField(TEXT("transactions"));
        Ledger->SetArrayField(TEXT("transactions"), {Grants[0]});
        Ledger->SetNumberField(TEXT("command_points"), 1);
    }
    TestTrue(TEXT("B going first keeps the original finite choices"), Read() && !State.WeaponGroups &&
        State.Options.Num() == 2 && State.HasAvailableOption(Ids[0]->AsString()) && State.HasAvailableOption(Ids[1]->AsString()));
    for (bool bAssault : {true, false})
    {
        if (!LoadScoutOrder(*this, Root, bAssault ? ELiveCoreInPhaseSquad::Assault : ELiveCoreInPhaseSquad::Normal,
            bAssault ? 2 : 3, true)) { return false; }
        TestTrue(TEXT("Other B volleys retain generic finite choices"), Read() && State.DecisionPresentation == Presentation::FiniteOptions &&
            !State.WeaponGroups && State.Options.Num() == (bAssault ? 2 : 3) && State.HasAvailableOption(State.Options[0].Id));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalOrderScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalOrderScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalOrderScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal pair"), LoadNormalOrder(*this, Root, 2))) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]()
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-a"),
        TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("Prepared pair"), Read() && State.WeaponGroups && State.Options.Num() == 2)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    const auto Ids = Context->GetArrayField(TEXT("group_ids"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Selection = Options.Last()->AsObject()->GetObjectField(TEXT("payload"));
    const auto Group = Selection->GetObjectField(TEXT("gathered_group"));
    const auto Other = Options[0]->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
    const auto Signature = Group->GetObjectField(TEXT("signature"));
    const auto Row = Group->GetArrayField(TEXT("contributions"))[0]->AsObject();
    const auto Peer = Other->GetArrayField(TEXT("contributions"))[0]->AsObject();
    const auto Visible = Signature->GetArrayField(TEXT("target_visible_model_ids"));
    const auto Blocked = [&](Presentation Kind)
    { return Read() && State.DecisionPresentation == Kind && State.Options.IsEmpty() && !State.WeaponGroups && !State.Shooting; };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad, Presentation Kind = Presentation::UnsupportedNormalGroups)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Blocked(Kind));
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    Block(TEXT("Outer game"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Context game"), Context, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Wrong turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong round"), Context, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("No paid reaction"), View, TEXT("public_stratagem_use_records"), List({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Block(TEXT("One CP each"), Ledger->AsObject(), TEXT("command_points"), MakeShared<FJsonValueNumber>(0)); }
    Block(TEXT("Wrong attack phase"), Context, TEXT("phase"), Str(TEXT("movement")));
    Block(TEXT("Movement requires Snap evidence"), View, TEXT("current_battle_phase"), Str(TEXT("movement")), Presentation::UnsupportedSnapGroups);
    Block(TEXT("Out-of-phase sequence"), Context, TEXT("sequence_id"), Str(TEXT("out-of-phase-attack-sequence:old")), Presentation::UnsupportedSnapGroups);
    Block(TEXT("Wrong attacker"), Context, TEXT("attacker_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong shooter"), Context, TEXT("attacking_unit_instance_id"), Context->TryGetField(TEXT("target_unit_instance_id")));
    Block(TEXT("Wrong target"), Context, TEXT("target_unit_instance_id"), Context->TryGetField(TEXT("attacking_unit_instance_id")));
    Block(TEXT("Stale board"), Board, TEXT("request_id"), Str(TEXT("old")));
    Block(TEXT("Wrong board target"), Board, TEXT("selected_or_acting_entity_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Wrong squad profile"), View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(
        Context->GetStringField(TEXT("attacking_unit_instance_id"))), TEXT("datasheet_id"), Str(TEXT("other")));
    Block(TEXT("Nested decision"), View, TEXT("nested_interaction_requests"), List({Str(TEXT("other"))}));
    Block(TEXT("Wrong outer decision"), Pending, TEXT("decision_type"), Str(TEXT("select_resolve_target_unit")));
    Block(TEXT("Wrong submission"), Context, TEXT("submission_kind"), Str(TEXT("select_resolve_target_unit")));
    Block(TEXT("Permuted context only"), Context, TEXT("group_ids"), List({Ids[1], Ids[0]}));
    Block(TEXT("Stale descriptor"), Limits, TEXT("candidate_option_ids"), List({Ids[0]}));
    Block(TEXT("Wrong target selection"), UI, TEXT("selected_entity_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Wrong sequence"), Selection, TEXT("sequence_id"), Str(TEXT("other")));
    Block(TEXT("Wrong group ID"), Group, TEXT("group_id"), Ids[0]);
    Block(TEXT("Wrong attack total"), Group, TEXT("total_attacks"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Missing contribution"), Group, TEXT("contributions"), List({}));
    Block(TEXT("Wrong contribution count"), Row, TEXT("attacks"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Repeated rifle"), Row, TEXT("weapon_instance_id"), Peer->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("Wrong physical profile"), Row, TEXT("weapon_profile_id"), Str(TEXT("other")));
    Block(TEXT("Bearer mismatch"), Row, TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Block(TEXT("No Snap shot"), Signature, TEXT("shooting_type"), Str(TEXT("snap")));
    Block(TEXT("No Snap rule"), Signature, TEXT("targeting_rule_ids"), List({Str(TEXT("core:fire-overwatch")), Str(TEXT("core:snap-shooting"))}));
    Block(TEXT("No unrelated targeting rule"), Signature, TEXT("targeting_rule_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Invalid damage"), Signature, TEXT("damage"), Str(TEXT("bad")));
    Block(TEXT("No hit modifier"), Signature, TEXT("hit_roll_modifier"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Missing hit basis"), Signature, TEXT("hit_basis"), MakeShared<FJsonValueNull>());
    Block(TEXT("Repeated visible model"), Signature, TEXT("target_visible_model_ids"), List({Visible[0], Visible[0]}));
    Block(TEXT("Friendly target"), Signature, TEXT("target_in_range_model_ids"), List({Row->TryGetField(TEXT("attacker_model_instance_id"))}));
    Block(TEXT("No visible targets"), Signature, TEXT("target_visible_model_ids"), List({}));
    Block(TEXT("No in-range targets"), Signature, TEXT("target_in_range_model_ids"), List({}));
    Block(TEXT("Mismatched pool"), Row, TEXT("pool_index"), Peer->TryGetField(TEXT("pool_index")));
    const auto Index = Row->TryGetField(TEXT("pool_index"));
    Row->SetField(TEXT("pool_index"), Peer->TryGetField(TEXT("pool_index")));
    Block(TEXT("Repeated pool"), Group, TEXT("pool_indices"), Other->TryGetField(TEXT("pool_indices")));
    const auto InitialPools = Group->TryGetField(TEXT("pool_indices"));
    Row->SetNumberField(TEXT("pool_index"), 4);
    Group->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(4)});
    TestTrue(TEXT("Pool four retains the same bearer when only two of five groups remain"),
        Read() && State.WeaponGroups && State.WeaponGroups->InPhaseSquad == ELiveCoreInPhaseSquad::Normal && State.Options.Num() == 2 &&
        State.Options.Last().bAvailable && State.Options.Last().Id == Ids.Last()->AsString() &&
        State.Options.Last().Label.StartsWith(TEXT("X 1.00   Y 39.00")));
    Row->SetNumberField(TEXT("pool_index"), 5);
    Group->SetArrayField(TEXT("pool_indices"), {MakeShared<FJsonValueNumber>(5)});
    TestTrue(TEXT("An index beyond the five original rifles is unsupported"), Blocked(Presentation::UnsupportedNormalGroups));
    Group->SetField(TEXT("pool_indices"), InitialPools);
    Row->SetField(TEXT("pool_index"), Index);
    const auto Bearer = Row->TryGetField(TEXT("attacker_model_instance_id"));
    Row->SetField(TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Block(TEXT("Repeated bearer"), Signature, TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Row->SetField(TEXT("attacker_model_instance_id"), Bearer);
    if (!TestTrue(TEXT("Restored pair"), Read() && State.WeaponGroups && State.Options.Num() == 2)) { return false; }
    const auto Generic = [&]()
    {
        return Read() && !State.WeaponGroups && State.DecisionPresentation == Presentation::FiniteOptions &&
            State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
            State.Options[0].Id == Ids[0]->AsString() && State.Options[1].Id == Ids[1]->AsString();
    };
    const auto SetTarget = [&](const FString& Id)
    {
        Context->SetStringField(TEXT("target_unit_instance_id"), Id);
        for (const auto& Option : Options)
        {
            const auto Body = Option->AsObject()->GetObjectField(TEXT("payload"));
            const auto Attack = Body->GetObjectField(TEXT("gathered_group"));
            const auto Contribution = Attack->GetArrayField(TEXT("contributions"))[0]->AsObject();
            for (const auto& Part : {Body, Attack, Contribution}) { Part->SetStringField(TEXT("target_unit_instance_id"), Id); }
        }
    };
    // Half-range evidence can differ between rifles in the same volley.
    Row->SetNumberField(TEXT("attacks"), 3);
    Group->SetNumberField(TEXT("total_attacks"), 3);
    TestTrue(TEXT("Three attacks require the issued Rapid Fire rule"), Blocked(Presentation::UnsupportedNormalGroups));
    const auto Rapid = Str(TEXT("weapon-ability:rapid-fire:1"));
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {Rapid});
    const auto MixedCounts = [&]()
    {
        return Read() && State.WeaponGroups && State.WeaponGroups->InPhaseSquad == ELiveCoreInPhaseSquad::Normal && State.Options.Num() == 2 &&
            State.Options[0].Label.Contains(TEXT("2 attacks")) && State.Options[1].Label.Contains(TEXT("3 attacks"));
    };
    TestTrue(TEXT("Normal and Rapid Fire counts are per rifle"), MixedCounts());
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {Str(TEXT("core-rules:benefit-of-cover")), Rapid});
    TestTrue(TEXT("Cover preserves the issued Rapid Fire count"), MixedCounts());
    Row->SetNumberField(TEXT("attacks"), 2);
    Group->SetNumberField(TEXT("total_attacks"), 2);
    TestTrue(TEXT("Contradictory Rapid Fire count"), Blocked(Presentation::UnsupportedNormalGroups));
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {});
    // An equivalent third rifle can join a group. Keep the original options
    // rather than naming a single position for a combined four-attack choice.
    const auto FirstShot = Group->GetArrayField(TEXT("contributions"))[0];
    const auto Extra = MakeShared<FJsonObject>(*Row);
    const auto& Members = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(
        Context->GetStringField(TEXT("attacking_unit_instance_id")))->GetArrayField(TEXT("model_instance_ids"));
    Extra->SetField(TEXT("attacker_model_instance_id"), Members[3]);
    Extra->SetStringField(TEXT("weapon_instance_id"), TEXT("weapon-instance:") + FString::ChrN(64, TEXT('d')));
    Extra->SetNumberField(TEXT("pool_index"), 2);
    Group->SetArrayField(TEXT("contributions"), {FirstShot, MakeShared<FJsonValueObject>(Extra)});
    Group->SetArrayField(TEXT("pool_indices"), {Index, MakeShared<FJsonValueNumber>(2)});
    TestTrue(TEXT("The extra row must match the total"), Blocked(Presentation::UnsupportedNormalGroups));
    Group->SetNumberField(TEXT("total_attacks"), 4);
    TestTrue(TEXT("An intact combined group retains its original finite option"), Generic());
    Block(TEXT("A duplicate weapon cannot join the group"), Extra, TEXT("weapon_instance_id"), Row->TryGetField(TEXT("weapon_instance_id")));
    Group->SetArrayField(TEXT("contributions"), {FirstShot});
    Group->SetField(TEXT("pool_indices"), InitialPools);
    Group->SetNumberField(TEXT("total_attacks"), 2);
    // The whole volley must agree on shooting type. A single incorrect
    // field cannot route either type to unverified finite submission.
    const auto PeerSignature = Other->GetObjectField(TEXT("signature"));
    for (const auto& Part : {Signature, PeerSignature}) { Part->SetStringField(TEXT("shooting_type"), TEXT("assault")); }
    TestTrue(TEXT("Assault without rule is incomplete"), Blocked(Presentation::UnsupportedNormalGroups));
    for (const auto& Part : {Signature, PeerSignature})
    { Part->SetArrayField(TEXT("targeting_rule_ids"), {Str(TEXT("weapon-ability:assault"))}); }
    const auto AssaultPair = [&]()
    {
        return Read() && State.WeaponGroups && State.WeaponGroups->IsAssault() &&
            State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable;
    };
    TestTrue(TEXT("Assault after Advance shows both positions"), AssaultPair());
    const auto Assault = Str(TEXT("weapon-ability:assault"));
    const auto OriginalTokens = Signature->TryGetField(TEXT("weapon_rule_tokens"));
    Signature->SetArrayField(TEXT("weapon_rule_tokens"), {Str(TEXT("keyword:Rapid Fire"))});
    TestTrue(TEXT("No Assault keyword"), Blocked(Presentation::UnsupportedNormalGroups));
    Signature->SetField(TEXT("weapon_rule_tokens"), OriginalTokens);
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {Assault, Rapid});
    TestTrue(TEXT("Assault Rapid Fire needs the issued count"), Blocked(Presentation::UnsupportedNormalGroups));
    Row->SetNumberField(TEXT("attacks"), 3);
    Group->SetNumberField(TEXT("total_attacks"), 3);
    TestTrue(TEXT("Assault and Rapid Fire"), AssaultPair() && State.Options[1].Label.Contains(TEXT("3 attacks")));
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {Str(TEXT("core-rules:benefit-of-cover")), Assault, Rapid});
    TestTrue(TEXT("Core sorts Assault group rules even with cover"), AssaultPair());
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {Rapid, Assault});
    TestTrue(TEXT("Unsorted Assault rules"), Blocked(Presentation::UnsupportedNormalGroups));
    Row->SetNumberField(TEXT("attacks"), 2);
    Group->SetNumberField(TEXT("total_attacks"), 2);
    Signature->SetStringField(TEXT("shooting_type"), TEXT("normal"));
    Signature->SetArrayField(TEXT("targeting_rule_ids"), {});
    TestTrue(TEXT("Mixed Assault and Normal cannot bypass checks"), Blocked(Presentation::UnsupportedNormalGroups));
    PeerSignature->SetStringField(TEXT("shooting_type"), TEXT("normal"));
    PeerSignature->SetArrayField(TEXT("targeting_rule_ids"), {});
    SetTarget(TEXT("other-unit"));
    TestTrue(TEXT("Unrelated target keeps the original finite choices"), Generic());
    SetTarget(TEXT("army-beta:scout-redeploy-unit"));
    for (const auto& Part : {View, Context}) { Part->SetNumberField(TEXT("battle_round"), 2); }
    TestTrue(TEXT("Later round keeps the original finite choices"), Generic());
    for (const auto& Part : {View, Context}) { Part->SetNumberField(TEXT("battle_round"), 1); }

    // When B goes first, round one includes a second Command phase
    // before A shoots. Two balances alone cannot establish that turn order.
    const auto Ledgers = View->GetArrayField(TEXT("public_command_point_ledgers"));
    const auto Left = Ledgers[0]->AsObject();
    const auto Right = Ledgers[1]->AsObject();
    const auto OldLeft = Left->TryGetField(TEXT("transactions"));
    const auto OldRight = Right->TryGetField(TEXT("transactions"));
    for (const auto& Ledger : {Left, Right}) { Ledger->SetNumberField(TEXT("command_points"), 2); }
    TestTrue(TEXT("Unexplained two CP each"), Blocked(Presentation::UnsupportedNormalGroups));
    for (const auto& Ledger : {Left, Right})
    {
        SetCommandGrants(Ledger, TEXT("player-b"), TEXT("player-a"));
        if (Ledger == Left) { TestTrue(TEXT("One ledger is insufficient"), Blocked(Presentation::UnsupportedNormalGroups)); }
    }
    TestTrue(TEXT("B took the first turn and A retains both original rifle choices"), Generic());
    Block(TEXT("Incomplete second balance"), Right, TEXT("command_points"), MakeShared<FJsonValueNumber>(1));
    Left->SetField(TEXT("transactions"), OldLeft);
    Right->SetField(TEXT("transactions"), OldRight);
    for (const auto& Ledger : {Left, Right}) { Ledger->SetNumberField(TEXT("command_points"), 1); }

    // A can deploy its vehicle during setup. Only the two squads
    // participate in this volley. A casualty can retain its last pose.
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Vehicle = Models->GetObjectField(Units->GetObjectField(TEXT("army-alpha:strategic-reserve-unit"))
        ->GetArrayField(TEXT("model_instance_ids"))[0]->AsString());
    const auto Scout = Models->GetObjectField(Visible.Last()->AsString());
    const auto OldPose = Vehicle->TryGetField(TEXT("pose"));
    const auto Pose = MakeShared<FJsonObject>(*Scout->GetObjectField(TEXT("pose")));
    const auto Position = MakeShared<FJsonObject>(*Pose->GetObjectField(TEXT("position")));
    Position->SetNumberField(TEXT("x_inches"), 7);
    Position->SetNumberField(TEXT("y_inches"), 57);
    Pose->SetObjectField(TEXT("position"), Position);
    Vehicle->SetObjectField(TEXT("pose"), Pose);
    Vehicle->SetStringField(TEXT("state"), TEXT("placed"));
    TestTrue(TEXT("An unrelated deployed vehicle leaves both rifles usable"),
        Read() && State.Models.Num() == 11 && State.UnplacedModelCount == 3 &&
        State.WeaponGroups && State.WeaponGroups->InPhaseSquad == ELiveCoreInPhaseSquad::Normal && State.Options.Num() == 2 &&
        State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[0].Id == Ids[0]->AsString() && State.Options[1].Id == Ids[1]->AsString());
    Scout->SetStringField(TEXT("state"), TEXT("destroyed"));
    TestTrue(TEXT("A casualty with a pose keeps later finite actions despite the extra vehicle"), Generic());
    Vehicle->SetField(TEXT("pose"), OldPose);
    Vehicle->SetStringField(TEXT("state"), TEXT("reserves"));
    const auto ScoutPose = Scout->TryGetField(TEXT("pose"));
    Scout->SetField(TEXT("pose"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("A casualty without a pose also keeps later finite actions"), Generic());
    Scout->SetField(TEXT("pose"), ScoutPose);
    Scout->SetStringField(TEXT("state"), TEXT("placed"));

    // A paid Command Re-roll while resolving a third rifle. Two groups remain.
    const auto Use = MakeShared<FJsonObject>();
    Use->SetStringField(TEXT("use_id"), TEXT("Use.2"));
    Use->SetStringField(TEXT("command_point_transaction_id"), TEXT("Debit.2"));
    Use->SetStringField(TEXT("stratagem_id"), TEXT("command-reroll"));
    Use->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Use->SetStringField(TEXT("phase"), TEXT("shooting"));
    Use->SetNumberField(TEXT("battle_round"), 1);
    Use->SetNumberField(TEXT("command_point_cost"), 1);
    View->SetArrayField(TEXT("public_stratagem_use_records"), {MakeShared<FJsonValueObject>(Use)});
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Player = Ledger->AsObject();
        if (Player->GetStringField(TEXT("player_id")) != TEXT("player-a")) { continue; }
        const auto Transactions = Player->GetArrayField(TEXT("transactions"));
        Player->SetNumberField(TEXT("command_points"), 0);
        TestTrue(TEXT("Missing debit cannot bypass the group checks"), Blocked(Presentation::UnsupportedNormalGroups));
        const auto Debit = MakeShared<FJsonObject>();
        Debit->SetStringField(TEXT("transaction_id"), TEXT("Debit.2"));
        Debit->SetStringField(TEXT("source_id"), TEXT("Use.2"));
        Debit->SetStringField(TEXT("source_kind"), TEXT("stratagem_spend"));
        Debit->SetStringField(TEXT("player_id"), TEXT("player-a"));
        Debit->SetNumberField(TEXT("battle_round"), 1);
        Debit->SetNumberField(TEXT("amount"), -1);
        Debit->SetBoolField(TEXT("cap_exempt"), false);
        Player->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(Debit)});
        TestTrue(TEXT("After spending a CP A can still select either remaining group"), Generic());
        Player->SetNumberField(TEXT("command_points"), 1);
        Player->SetArrayField(TEXT("transactions"), Transactions);
    }
    View->SetArrayField(TEXT("public_stratagem_use_records"), {});
    Pending->SetArrayField(TEXT("options"), {Options[0]});
    Context->SetArrayField(TEXT("group_ids"), {Ids[0]});
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[0]});
    return TestTrue(TEXT("Core handles the final group automatically"), Blocked(Presentation::UnsupportedNormalGroups));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchOrderUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchOrder494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreOverwatchOrderUnitTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic paid Snap groups"), LoadSnapOrder(*this, Root))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto& Options = Pending->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Viewer = TEXT("player-b"))
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("B can submit any one of four groups"), Read() && State.WeaponGroups.IsSet() &&
        State.WeaponGroups->bOverwatchSnap && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 4 && !State.Shooting && !State.Overwatch)) { return false; }
    TestEqualSensitive(TEXT("Shooter"), State.WeaponGroups->ShooterId, FString(TEXT("army-beta:scout-redeploy-unit")));
    TestEqualSensitive(TEXT("Target"), State.WeaponGroups->TargetId, FString(TEXT("army-alpha:scout-redeploy-unit")));
    TestEqualSensitive(TEXT("Current request"), State.RequestId, Pending->GetStringField(TEXT("request_id")));
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto Issued = Options[I]->AsObject();
        const auto Group = Issued->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
        const auto Signature = Group->GetObjectField(TEXT("signature"));
        const auto Bearer = Group->GetArrayField(TEXT("contributions"))[0]->AsObject()->GetStringField(TEXT("attacker_model_instance_id"));
        const auto Position = Models->GetObjectField(Bearer)->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
        const auto& Option = State.Options[I];
        TestTrue(TEXT("Immediate finite choice"), Option.bAvailable);
        TestEqualSensitive(TEXT("Keep the issued option ID"), Option.Id, Issued->GetStringField(TEXT("option_id")));
        TestEqualSensitive(TEXT("Use this bearer's position and both independent counts"), Option.Label, FString::Printf(
            TEXT("X %.2f   Y %.2f\n2 attacks   /   %d visible   /   %d in range"),
            Position->GetNumberField(TEXT("x_inches")), Position->GetNumberField(TEXT("y_inches")),
            Signature->GetArrayField(TEXT("target_visible_model_ids")).Num(), Signature->GetArrayField(TEXT("target_in_range_model_ids")).Num()));
    }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits without B's controls"), Read(TEXT("player-a")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty() && !State.WeaponGroups);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    if (!TestTrue(TEXT("Return to B"), Read() && State.WeaponGroups && State.Options.Num() == 4)) { return false; }

    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Read() && State.Options.IsEmpty() && !State.WeaponGroups);
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Use = View->GetArrayField(TEXT("public_stratagem_use_records"))[0]->AsObject();
    const auto Selection = Options.Last()->AsObject()->GetObjectField(TEXT("payload"));
    const auto Group = Selection->GetObjectField(TEXT("gathered_group"));
    const auto Other = Options[0]->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("gathered_group"));
    const auto Signature = Group->GetObjectField(TEXT("signature"));
    const auto& Contributions = Group->GetArrayField(TEXT("contributions"));
    const auto Row = Contributions[0]->AsObject();
    const auto Peer = Other->GetArrayField(TEXT("contributions"))[0]->AsObject();
    const auto& Visible = Signature->GetArrayField(TEXT("target_visible_model_ids"));
    const auto& Ids = Context->GetArrayField(TEXT("group_ids"));
    Block(TEXT("Wrong debit"), Use, TEXT("command_point_transaction_id"), Str(TEXT("Debit.2")));
    Block(TEXT("Wrong stratagem"), Use, TEXT("handler_id"), Str(TEXT("other")));
    const auto BoardUI = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Block(TEXT("Stale board request"), BoardUI, TEXT("request_id"),
        MakeShared<FJsonValueString>(TEXT("view-request-") + FString::ChrN(64, TEXT('a'))));
    Block(TEXT("Stale board target"), BoardUI, TEXT("selected_or_acting_entity_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("Nested choice"), View, TEXT("nested_interaction_requests"), List({Str(TEXT("other"))}));
    for (const auto& Part : {Pending, Options[0]->AsObject(), UI, UI->GetObjectField(TEXT("display_hints")),
        UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject()})
    {
        const TCHAR* Key = Part == UI ? TEXT("additional") : TEXT("submission_kind");
        Part->SetStringField(Key, TEXT("parameterized"));
        TestTrue(TEXT("Conflicting finite descriptor"), Read() && State.Options.IsEmpty() && !State.WeaponGroups);
        Part->RemoveField(Key);
    }
    Block(TEXT("Outer decision contradicts weapon groups"), Pending, TEXT("decision_type"), Str(TEXT("select_resolve_target_unit")));
    Block(TEXT("Wrong group submission"), Context, TEXT("submission_kind"), Str(TEXT("select_resolve_target_unit")));
    for (const TCHAR* Key : {TEXT("hit_basis"), TEXT("strength"), TEXT("armor_penetration"), TEXT("damage"),
        TEXT("weapon_rule_tokens"), TEXT("wound_roll_modifiers")})
    {
        Block(TEXT("Invalid Snap profile field"), Signature, Key, MakeShared<FJsonValueNull>());
    }
    Block(TEXT("Malformed encoded damage"), Signature, TEXT("damage"), Str(TEXT("bad")));
    Block(TEXT("Invalid rule token"), Signature, TEXT("weapon_rule_tokens"), List({MakeShared<FJsonValueNull>()}));
    Block(TEXT("Wrong Movement turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Shooting context required"), Context, TEXT("phase"), Str(TEXT("movement")));
    Block(TEXT("Wrong target"), Context, TEXT("target_unit_instance_id"), Context->TryGetField(TEXT("attacking_unit_instance_id")));
    Block(TEXT("Wrong group inventory"), Context, TEXT("group_ids"), List({Ids[0], Ids[1], Ids[2], Ids[0]}));
    Block(TEXT("Wrong descriptor"), UI->GetObjectField(TEXT("constraints")), TEXT("candidate_option_ids"), List({Ids[0]}));
    Block(TEXT("Wrong display hint"), UI->GetObjectField(TEXT("display_hints")), TEXT("confirm_label"), Str(TEXT("Other")));
    Block(TEXT("Wrong variant label"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(), TEXT("display_label"), Str(TEXT("Other")));
    Block(TEXT("Wrong sequence"), Selection, TEXT("sequence_id"), Str(TEXT("other")));
    Block(TEXT("Wrong group identity"), Group, TEXT("group_id"), Ids[0]);
    Block(TEXT("Wrong attack total"), Group, TEXT("total_attacks"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Duplicate contribution"), Group, TEXT("contributions"), List({Contributions[0], Contributions[0]}));
    Block(TEXT("Wrong contribution count"), Row, TEXT("attacks"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Wrong contribution target"), Row, TEXT("target_unit_instance_id"), Context->TryGetField(TEXT("attacking_unit_instance_id")));
    Block(TEXT("Duplicate physical rifle"), Row, TEXT("weapon_instance_id"), Peer->TryGetField(TEXT("weapon_instance_id")));
    Block(TEXT("Different weapon profile"), Row, TEXT("weapon_profile_id"), Str(TEXT("other:standard")));
    Block(TEXT("Wrong bearer"), Row, TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Block(TEXT("Normal shot"), Signature, TEXT("shooting_type"), Str(TEXT("normal")));
    Signature->SetField(TEXT("targeting_rule_ids"), List({Str(TEXT("core-rules:benefit-of-cover")),
        Str(TEXT("core:fire-overwatch")), Str(TEXT("core:snap-shooting"))}));
    TestTrue(TEXT("Core can apply cover to some rifles"), Read() && State.WeaponGroups && State.Options.Num() == 4);
    Block(TEXT("Unrelated targeting rule"), Signature, TEXT("targeting_rule_ids"),
        List({Str(TEXT("other")), Str(TEXT("core:fire-overwatch")), Str(TEXT("core:snap-shooting"))}));
    Block(TEXT("Missing Snap source"), Signature, TEXT("targeting_rule_ids"), List({Str(TEXT("core:fire-overwatch"))}));
    Block(TEXT("Repeated visible model"), Signature, TEXT("target_visible_model_ids"), List({Visible[0], Visible[0]}));
    Block(TEXT("Unplaced target"), Signature, TEXT("target_in_range_model_ids"), List({Str(TEXT("other"))}));
    Block(TEXT("No visible models"), Signature, TEXT("target_visible_model_ids"), List({}));
    Block(TEXT("No models in range"), Signature, TEXT("target_in_range_model_ids"), List({}));
    Block(TEXT("Pool and contribution disagree"), Row, TEXT("pool_index"), Peer->TryGetField(TEXT("pool_index")));
    // Agree within the group, but repeat an identity already used by another group.
    const auto Index = Row->TryGetField(TEXT("pool_index"));
    Row->SetField(TEXT("pool_index"), Peer->TryGetField(TEXT("pool_index")));
    Block(TEXT("Duplicate pool"), Group, TEXT("pool_indices"), Other->TryGetField(TEXT("pool_indices")));
    Row->SetField(TEXT("pool_index"), Index);
    const auto Bearer = Row->TryGetField(TEXT("attacker_model_instance_id"));
    Row->SetField(TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Block(TEXT("Duplicate bearer"), Signature, TEXT("attacker_model_instance_id"), Peer->TryGetField(TEXT("attacker_model_instance_id")));
    Row->SetField(TEXT("attacker_model_instance_id"), Bearer);
    return TestTrue(TEXT("Only a complete offer restores the four controls"), Read() && State.WeaponGroups && State.Options.Num() == 4);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSnapRemainingUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchRemaining494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSnapRemainingUnitTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Paid Scout groups"), LoadSnapOrder(*this, Root))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Context = Pending->GetObjectField(TEXT("payload"));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    // The first two options in this offer retain pools 1 and 3.
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Ids = Context->GetArrayField(TEXT("group_ids"));
    using FValues = TArray<TSharedPtr<FJsonValue>>;
    const auto SetCount = [&](int32 Count)
    {
        Pending->SetArrayField(TEXT("options"), FValues(Options.GetData(), Count));
        Context->SetArrayField(TEXT("group_ids"), FValues(Ids.GetData(), Count));
        Limits->SetArrayField(TEXT("candidate_option_ids"), FValues(Ids.GetData(), Count));
    };
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&]()
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-b"),
        TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    if (!TestTrue(TEXT("Initial groups"), Read() && State.WeaponGroups && State.Options.Num() == 4)) { return false; }
    const auto Before = State.Options;
    for (int32 Count : {3, 2})
    {
        SetCount(Count);
        if (!TestTrue(TEXT("Bind remaining paid groups"), Read() && State.WeaponGroups &&
            State.WeaponGroups->bOverwatchSnap && State.Options.Num() == Count)) { return false; }
        for (int32 I = 0; I < Count; ++I)
        {
            TestEqualSensitive(TEXT("Same option"), State.Options[I].Id, Before[I].Id);
            TestEqualSensitive(TEXT("Same physical rifle"), State.Options[I].Label, Before[I].Label);
        }
        Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
        TestTrue(TEXT("Reject stale inventory"), Read() && State.Options.IsEmpty() && !State.WeaponGroups);
        SetCount(Count);
        View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        TestTrue(TEXT("Reject wrong Movement turn"), Read() && State.Options.IsEmpty() && !State.WeaponGroups);
        View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    }
    SetCount(1);
    return TestTrue(TEXT("Never offer the automatic last group"), Read() && State.Options.IsEmpty() && !State.WeaponGroups);
}

namespace LiveCoreDeclarationTest
{
static FString ScoutRollTemplate(bool bSecond)
{
    FString Json = TEXT(R"({
        "schema_version":"decision-request-view-v6-viewer-identities","request_id":"view-request-$request",
        "decision_type":"use_stratagem","actor_id":"$actor","is_parameterized":false,
        "options":[
            {"option_id":"$decline","label":"Decline Stratagem Window","payload":{
                "submission_kind":"$decline","opportunity_submission":{$submission,"action":$pass}}},
            {"option_id":"$use","label":"Command Re-roll","payload":{
                "submission_kind":"use_stratagem","context":$context,"effect_selection":null,
                "target_binding":{"target_kind":"friendly_unit","target_player_id":"$actor","target_unit_instance_id":"$unit"},
                "catalog_record":{"record_id":"view-record-$record","availability_kind":"core","disabled":false,
                    "detachment_id":null,"definition":{
                        "stratagem_id":"command-reroll","name":"Command Re-roll","handler_id":"core:command-reroll",
                        "source_id":"gw-11e-core-stratagems:core:command-reroll","category":"battle_tactic","command_point_cost":1,
                        "when_descriptor":"after dice roll","target_descriptor":"That unit or model.",
                        "effect_descriptor":"reroll that dice roll","restrictions_descriptor":"same stratagem and same targeted unit per phase",
                        "timing":{"trigger_kind":"after_dice_roll","phase":null,"timing_window_id":null},
                        "target_spec":{"target_kind":"friendly_unit","enumerable":true,"target_policy_id":"command_reroll_unit",
                            "required_keywords":[],"required_keywords_any":[],"required_faction_keywords":[],
                            "excluded_keywords":[],"excluded_faction_keywords":[]},
                        "restriction_policy":{"same_stratagem_per_phase":true,"same_unit_target_per_phase":true,
                            "once_per_turn":false,"once_per_battle":false,"once_per_target_per_phase":false,
                            "allow_battle_shocked_targets":false},
                        "eligible_roll_types":["advance_roll","charge_roll","damage_roll","hazardous_test","hit_roll",
                            "number_of_attacks_roll","save_roll","wound_roll"],"effect_payload":null}},
                "opportunity_submission":{$submission,"action":$reroll}}}
        ],
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "constraints":{"candidate_option_ids":["$decline","$use"],"entity_kinds":[],"placement_kinds":[],
                "exact_model_count":null,"minimum_selections":1,"maximum_selections":1,"maximum_distance_in":null,
                "minimum_enemy_distance_in":null,"may_enter_engagement_range":null,"must_preserve_coherency":null,
                "proposal_schema_ref":null,"submission_schema_ref":"finite-submission.schema.json"},
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"display_label":"Resolve Opportunity","proposal_schema_ref":null}]},
        "payload":{"finite":true,"stratagem_context":$context,"submission_family":"opportunity_window",
            "opportunity_window_id":"view-window-$window","legal_action_fingerprint":"$fingerprint",
            "opportunity_window":{"window_id":"view-window-$window","state_hash":"$state","sequence_number":$number,"revision":1,
                "anchor_event_ids":["view-event-$event"],"acting_player_id":"$active","priority_order":["$actor"],
                "eligible_player_ids":["$actor"],"default_action_id":"$decline","legal_actions":[$pass,$reroll],
                "closes_on":"all_players_pass_current_revision",
                "metadata":{"roll_id":"view-roll-$die","roll_type":"$kind","phase":"shooting"},
                "timing_window":{"window_id":"view-window-$window","game_id":"game-Test","battle_round":1,
                    "phase":"shooting","active_player_id":"$active","trigger_event_id":"view-event-$event",
                    "descriptor":{"descriptor_id":"view-derived-$descriptor","trigger_kind":"after_dice_roll","phase":"shooting",
                        "source_rule_id":"core:command-reroll","source_step":"$kind","metadata":{$target}}}
            }
        }
    })");
    Json.ReplaceInline(TEXT("$submission"), TEXT(R"("submission_kind":"opportunity_action","window_id":"view-window-$window",
        "legal_action_fingerprint":"$fingerprint","sequence_number":$number,"revision":1,"state_hash":"$state")"));
    Json.ReplaceInline(TEXT("$pass"), TEXT(R"({"action_id":"$decline","action_kind":"pass","controller_id":null,
        "source_id":"core:pass","label":"Decline Command Re-roll","cost":[],"target_ids":[],"target_spec":null,
        "batching_mode":"none","payload":{"pass":true}})"));
    Json.ReplaceInline(TEXT("$reroll"), TEXT(R"({"action_id":"$use","action_kind":"reroll","controller_id":"$actor",
        "source_id":"core:command-reroll","label":"Command Re-roll","cost":[{"resource":"cp","amount":1}],
        "target_ids":["$unit"],"target_spec":{$target},"batching_mode":"one_of",
        "payload":{"stratagem_id":"command-reroll","option_id":"$use","roll_state":$roll}})"));
    Json.ReplaceInline(TEXT("$context"), TEXT(R"({"player_id":"$actor","game_id":"game-Test","battle_round":1,
        "phase":"$parent","active_player_id":"$active","trigger_kind":"after_dice_roll","timing_window_id":"view-window-$window",
        "trigger_payload":{$target,"source_phase":"shooting","dice_roll_state":$roll}})"));
    Json.ReplaceInline(TEXT("$target"), TEXT(R"("affected_unit_instance_id":"$unit","roll_id":"view-roll-$die",
        "roll_type":"$kind")"));
    Json.ReplaceInline(TEXT("$roll"), TEXT(R"({"original_result":{"roll_id":"view-roll-$die","source":"rng",
        "values":[$face],"total":$face,"spec":{"expression":{"quantity":1,"sides":6,"modifier":0},
            "actor_id":"$actor","roll_type":"$kind","reroll_forbidden_rule_ids":[],
            "reason":"$reason"}},
        "current_values":[$face],"current_total":$face,"rerolls":[],"result_override":null})"));
    Json.ReplaceInline(TEXT("$use"), TEXT("use-stratagem:command-reroll:target:$unit"));
    Json.ReplaceInline(TEXT("$decline"), TEXT("decline_stratagem_window"));
    Json.ReplaceInline(TEXT("$number"), bSecond ? TEXT("136") : TEXT("131"));
    Json.ReplaceInline(TEXT("$request"), *FString::ChrN(64, bSecond ? TEXT('9') : TEXT('1')));
    Json.ReplaceInline(TEXT("$record"), *FString::ChrN(64, TEXT('2')));
    Json.ReplaceInline(TEXT("$window"), *FString::ChrN(64, bSecond ? TEXT('a') : TEXT('3')));
    Json.ReplaceInline(TEXT("$descriptor"), *FString::ChrN(64, bSecond ? TEXT('b') : TEXT('4')));
    Json.ReplaceInline(TEXT("$event"), *FString::ChrN(64, bSecond ? TEXT('c') : TEXT('5')));
    Json.ReplaceInline(TEXT("$die"), *FString::ChrN(64, bSecond ? TEXT('d') : TEXT('6')));
    Json.ReplaceInline(TEXT("$state"), *FString::ChrN(64, bSecond ? TEXT('e') : TEXT('7')));
    Json.ReplaceInline(TEXT("$fingerprint"), *FString::ChrN(64, bSecond ? TEXT('f') : TEXT('8')));
    return Json;
}

// A hit or wound belongs to the shooter, an armour save to the other player.
// Only saves name a representative model. The 49.5 hit fixture needs no board.
static bool BuildRollRequest(TSharedPtr<FJsonObject>& Pending, int32 Face, int32 Attack, bool bWound,
    bool bDefence, bool bSecondTurn, const TSharedPtr<FJsonObject>& View, const TCHAR* AffectedUnit)
{
    const bool bInPhase = Attack != 0;
    const bool bActorB = bDefence != bSecondTurn;
    const TCHAR* Actor = bActorB ? TEXT("player-b") : TEXT("player-a");
    const TCHAR* Target = AffectedUnit ? AffectedUnit :
        bActorB ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit");
    static const FString First = ScoutRollTemplate(false);
    static const FString Second = ScoutRollTemplate(true);
    FString Json = Attack == 2 ? Second : First;
    Json.ReplaceInline(TEXT("$actor"), Actor);
    Json.ReplaceInline(TEXT("$active"), bSecondTurn ? TEXT("player-b") : TEXT("player-a"));
    const FString Reason = bInPhase && !bDefence
        ? FString::Printf(TEXT("%s roll for core-bolt-rifle:standard attack $sequence:pool-001:attack-%03d"), bWound ? TEXT("Wound") : TEXT("Hit"), Attack)
        : FString::Printf(TEXT("armour save for $member from $sequence:pool-%03d:attack-%03d"),
            bSecondTurn && !AffectedUnit ? 1 : 2, bDefence ? Attack : 1);
    Json.ReplaceInline(TEXT("$reason"), *Reason);
    Json.ReplaceInline(TEXT("$kind"), bInPhase && !bDefence ? (bWound ? TEXT("attack_sequence.wound") : TEXT("attack_sequence.hit")) : TEXT("attack_sequence.save.armour"));
    Json.ReplaceInline(TEXT("$parent"), bInPhase ? TEXT("shooting") : TEXT("movement"));
    Json.ReplaceInline(TEXT("$unit"), Target);
    if (View)
    {
        const auto& Members = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Target)
            ->GetArrayField(TEXT("model_instance_ids"));
        if (AffectedUnit ? Members.IsEmpty() : Members.Num() != 5) { return false; }
        const auto& Representative = AffectedUnit ? Members.Last() : Members[0];
        Json.ReplaceInline(TEXT("$member"), *Representative->AsString());
    }
    else if (!bInPhase || bDefence || AffectedUnit) { return false; }
    Json.ReplaceInline(TEXT("$sequence"), *ScoutSequence(bInPhase));
    Json.ReplaceInline(TEXT("$face"), *FString::FromInt(Face));
    Boundary::FReadError Error;
    return Boundary::ParseObject(Json, Pending, Error);
}

bool BuildScoutRoll(TSharedPtr<FJsonObject>& Pending, int32 Face, int32 Attack, bool bWound)
{
    return Attack > 0 && BuildRollRequest(Pending, Face, Attack, bWound, false, false, nullptr, nullptr);
}

static bool SetScoutReroll(const TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack,
    bool bWound, bool bDefence, bool bSecondTurn, const TCHAR* AffectedUnit = nullptr)
{
    const auto View = Root->GetObjectField(TEXT("projection"));
    TSharedPtr<FJsonObject> Pending;
    if (!BuildRollRequest(Pending, Face, Attack, bWound, bDefence, bSecondTurn, View, AffectedUnit)) { return false; }
    Root->SetNumberField(TEXT("session_revision"), Attack == 2 ? 137 : 132);
    View->SetField(TEXT("viewer_player_id"), Pending->TryGetField(TEXT("actor_id")));
    View->SetObjectField(TEXT("pending_decision"), Pending);
    View->SetField(TEXT("pending_proposal"), MakeShared<FJsonValueNull>());
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Board->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Board->SetArrayField(TEXT("selected_or_acting_entity_ids"), {});
    Board->SetArrayField(TEXT("legal_candidate_refs"), {});
    return true;
}

// A roll replaces the entire group request. Keep its board, grants and sequence
// without constructing a throwaway declaration and every group option.
static bool LoadScoutReroll(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack,
    bool bWound = false, bool bDefence = false, bool bSecondTurn = false)
{
    if (Attack != 0)
    {
        if (!LiveCoreOverwatchTest::Build(Test, Root, TEXT("game-Test"))) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        SetShootingTurn(View, bSecondTurn);
        if (!PositionScoutSquads(View, false)) { return false; }
    }
    else if (!LoadSnap(Test, Root, TEXT("game-Test"))) { return false; }
    return SetScoutReroll(Root, Face, Attack, bWound, bDefence, bSecondTurn);
}

bool LoadSnapArmour(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face)
{
    return LoadScoutReroll(Test, Root, Face, 0);
}

bool LoadScoutWound(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack)
{
    return Attack > 0 && LoadScoutReroll(Test, Root, Face, Attack, true);
}

bool LoadNormalHit(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face, int32 Attack)
{
    return Attack > 0 && LoadScoutReroll(Test, Root, Face, Attack);
}
}

namespace LiveCoreDeclarationTest
{
using EReplyStep = FLiveCoreShootingDie::EStep;

// Reuse the rifle opportunity and the round-two board. No prior editor state.
static bool LoadReplyDie(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, EReplyStep Step,
    int32 Face, int32 Attack, const TCHAR* AffectedUnit = nullptr)
{
    if (AffectedUnit)
    {
        if (!BuildSplitRifles(Test, Root, true)) { return false; }
    }
    else
    {
        if (!LoadInPhaseSquad(Test, Root, TEXT("game-Test"), false, true) || !PlaceScoutReserves(Root)) { return false; }
        AddScoutReplyTargets(Root);
    }
    if (!SetScoutReroll(Root, Face, Attack, Step == EReplyStep::Wound, Step == EReplyStep::Armour, true, AffectedUnit))
    { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    const auto Use = Request->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
    for (const auto& Part : {View, Payload->GetObjectField(TEXT("stratagem_context")), Use->GetObjectField(TEXT("context")),
        Payload->GetObjectField(TEXT("opportunity_window"))->GetObjectField(TEXT("timing_window"))})
    { Part->SetNumberField(TEXT("battle_round"), 2); }
    return true;
}

static bool ReadReplyDie(const TSharedPtr<FJsonObject>& Root, FLiveCoreState& State, const TCHAR* Viewer,
    LiveCoreProtocol::ECoreProfile Profile = LiveCoreProtocol::ECoreProfile::Core494)
{
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer,
        TEXT("game-Test"), nullptr, nullptr, Profile);
}

static bool ReplyChoices(const FLiveCoreState& State, const TSharedPtr<FJsonObject>& Request)
{
    const auto& Options = Request->GetArrayField(TEXT("options"));
    if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
        Options.Num() != 2 || !State.RequestId.Equals(Request->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) ||
        State.ScoutAttackRoll || State.ScoutArmour || State.OverwatchArmour || State.AttackCount) { return false; }
    for (int32 I = 0; I < 2; ++I)
    {
        const auto Row = Options[I]->AsObject();
        const auto Id = Row->GetStringField(TEXT("option_id"));
        const auto Label = Row->GetStringField(TEXT("label"));
        if (!State.HasAvailableOption(Id) || !State.Options[I].Id.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.Options[I].Label.Equals(Label, ESearchCase::CaseSensitive) ||
            !State.FiniteOptionLabel(I).Equals(Label, ESearchCase::CaseSensitive)) { return false; }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingDie494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingDie494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingDie494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    struct FDieCase { EReplyStep Step; const TCHAR* AffectedUnit; };
    constexpr FDieCase Cases[] = {
        {EReplyStep::Hit, nullptr}, {EReplyStep::Wound, nullptr}, {EReplyStep::Armour, nullptr},
        {EReplyStep::Armour, TEXT("army-alpha:deep-strike-unit")}
    };
    for (const auto& Example : Cases)
    {
        const auto Step = Example.Step;
        const bool bSave = Step == EReplyStep::Armour;
        const TCHAR* Actor = bSave ? TEXT("player-a") : TEXT("player-b");
        const TCHAR* Waiting = bSave ? TEXT("player-b") : TEXT("player-a");
        const TCHAR* Title = bSave ? TEXT("Armour save") :
            Step == EReplyStep::Hit ? TEXT("Bolt rifle hit roll") : TEXT("Bolt rifle wound roll");
        const TCHAR* Name = bSave ? TEXT("Armour") : Step == EReplyStep::Hit ? TEXT("Hit") : TEXT("Wound");
        for (const int32 Attack : {1, 2})
        {
            const int32 Face = Attack == 1 ? 6 : 1;
            TSharedPtr<FJsonObject> Root;
            if (!LoadReplyDie(*this, Root, Step, Face, Attack, Example.AffectedUnit)) { return false; }
            const auto View = Root->GetObjectField(TEXT("projection"));
            const auto Request = View->GetObjectField(TEXT("pending_decision"));
            const auto Options = Request->GetArrayField(TEXT("options"));
            const auto Trigger = Request->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
                ->GetObjectField(TEXT("trigger_payload"));
            if (Attack == 2)
            {
                const auto Limits = Request->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
                const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
                Request->SetArrayField(TEXT("options"), {Options[1], Options[0]});
                Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
            }
            FLiveCoreState State;
            if (!TestTrue(TEXT("Both choices retain their issued order, availability and labels"),
                ReadReplyDie(Root, State, Actor) && ReplyChoices(State, Request) && State.CurrentShootingDie() &&
                State.Models.Num() == 14 && State.UnplacedModelCount == 0 && State.AcceptedActionCount == 0)) { return false; }
            const auto* Detail = State.CurrentShootingDie();
            TestTrue(TEXT("B keeps the turn when A saves"), State.PlayerHeader() == (bSave ?
                TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A") : TEXT("PLAYER B   /   R2   /   TURN B   /   ACT B")));
            TestTrue(TEXT("Read the original die and price from this opportunity"), Detail->Step == Step &&
                Detail->Attack == Attack && Detail->Die == Face && Detail->Cost == 1 && Detail->Turn == State.BattleTurn &&
                Detail->GameId == TEXT("game-Test") && Detail->DeclineIndex == Attack - 1 &&
                Detail->RollId.Equals(Trigger->GetStringField(TEXT("roll_id")), ESearchCase::CaseSensitive) &&
                Detail->DeclineId.Equals(Options[0]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
                Detail->RerollId.Equals(Options[1]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive));
            TestEqualSensitive(TEXT("Roll title"), Detail->Title, FString(Title));
            TestEqualSensitive(TEXT("Face and choices"), Detail->Summary, FString::Printf(
                TEXT("Attack %d   /   %s die   /   %d\n\nDecline to keep this die for free. Command Re-roll costs 1 CP."),
                Attack, Name, Face));
            for (const auto& Option : State.Options)
            {
                Boundary::FCommandEnvelope Envelope;
                Boundary::FReadError Error;
                const FString Wire = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("choose"),
                    State.SessionRevision, State.RequestId, Option.Id);
                TestTrue(TEXT("The ordinary envelope sends only the selected ID"),
                    Boundary::ReadCommandEnvelope(Wire, Envelope, Error, Boundary::EWireProfile::Contract49) &&
                    Envelope.ExpectedSessionRevision == State.SessionRevision && Envelope.RequestId &&
                    Envelope.RequestId->Equals(State.RequestId, ESearchCase::CaseSensitive) &&
                    Envelope.SubmissionKind == TEXT("finite_option") &&
                    Envelope.Json->GetObjectField(TEXT("submission"))->Values.Num() == 2 &&
                    Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(
                        Option.Id, ESearchCase::CaseSensitive));
            }
            View->SetStringField(TEXT("viewer_player_id"), Waiting);
            FLiveCoreState Other;
            TestTrue(TEXT("The other player cannot see the die or either choice"), ReadReplyDie(Root, Other, Waiting) &&
                Other.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor &&
                Other.Options.IsEmpty() && !Other.ShootingDie && !Other.CurrentShootingDie());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingDieScope494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingDieScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingDieScope494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!LoadReplyDie(*this, Root, EReplyStep::Wound, 4, 1)) { return false; }
    FLiveCoreState State;
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Request->GetObjectField(TEXT("payload"));
    const auto Trigger = Payload->GetObjectField(TEXT("stratagem_context"))->GetObjectField(TEXT("trigger_payload"));
    const auto Roll = Trigger->GetObjectField(TEXT("dice_roll_state"));
    const auto Spec = Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"));
    const auto Window = Payload->GetObjectField(TEXT("opportunity_window"));
    const auto Reroll = Request->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-b")); };
    const auto Generic = [&]() { return !State.ShootingDie && !State.CurrentShootingDie() && ReplyChoices(State, Request); };
    if (!TestTrue(TEXT("A verified wound starts with detail"), Read() && State.CurrentShootingDie())) { return false; }
    TestTrue(TEXT("49.3 keeps its generic controls"), ReadReplyDie(Root, State, TEXT("player-b"),
        LiveCoreProtocol::ECoreProfile::Core493) && Generic());
    const auto Withhold = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Read() && Generic());
        Row->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* Text) { return MakeShared<FJsonValueString>(Text); };
    const auto Num = [](double Number) { return MakeShared<FJsonValueNumber>(Number); };
    Withhold(TEXT("Wrong active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Withhold(TEXT("Inconsistent round"), Window->GetObjectField(TEXT("timing_window")), TEXT("battle_round"), Num(1));
    Withhold(TEXT("Unknown roll"), Trigger, TEXT("roll_type"), Str(TEXT("attack_sequence.damage")));
    Withhold(TEXT("Wrong roll actor"), Spec, TEXT("actor_id"), Str(TEXT("player-a")));
    Withhold(TEXT("Wrong current total"), Roll, TEXT("current_total"), Num(5));
    Withhold(TEXT("Non-integer total"), Roll, TEXT("current_total"), Num(4.5));
    Withhold(TEXT("Modified expression"), Spec->GetObjectField(TEXT("expression")), TEXT("modifier"), Num(1));
    Withhold(TEXT("Conflicting target"), Reroll->GetObjectField(TEXT("target_binding")),
        TEXT("target_player_id"), Str(TEXT("player-a")));
    Withhold(TEXT("Changed fingerprint"), Reroll->GetObjectField(TEXT("opportunity_submission")),
        TEXT("legal_action_fingerprint"), Str(TEXT("other")));
    Withhold(TEXT("Legal action price differs"), Window->GetArrayField(TEXT("legal_actions"))[1]->AsObject()
        ->GetArrayField(TEXT("cost"))[0]->AsObject(), TEXT("amount"), Num(0));
    Withhold(TEXT("Missing grants"), View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject(),
        TEXT("transactions"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Withhold(TEXT("Scored already"), View->GetArrayField(TEXT("public_victory_point_ledgers"))[1]->AsObject(),
        TEXT("victory_points"), Num(1));
    Withhold(TEXT("Prior stratagem use"), View, TEXT("public_stratagem_use_records"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    TestTrue(TEXT("Restored offer shows the wound"), Read() && State.CurrentShootingDie());
    // Change only the delivery revision. Both actions still agree with the window.
    const double Boundary = Window->GetNumberField(TEXT("sequence_number"));
    const auto SavedRevision = Root->TryGetField(TEXT("session_revision"));
    for (const double Offset : {-1.0, 0.0, 2.0})
    {
        Root->SetNumberField(TEXT("session_revision"), Boundary + Offset);
        FLiveCoreState Fresh;
        TestTrue(TEXT("Future, equal and stale roll boundaries retain the ordinary choices only"),
            ReadReplyDie(Root, Fresh, TEXT("player-b")) && ReplyChoices(Fresh, Request) &&
            !Fresh.ShootingDie && !Fresh.CurrentShootingDie());
    }
    Root->SetField(TEXT("session_revision"), SavedRevision);
    for (const int32 Face : {0, 7})
    {
        if (!LoadReplyDie(*this, Root, EReplyStep::Hit, Face, 1)) { return false; }
        const auto Hit = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        TestTrue(TEXT("Matching copies cannot turn an invalid D6 into an annotation"), Read() &&
            !State.ShootingDie && ReplyChoices(State, Hit));
    }
    if (!LoadReplyDie(*this, Root, EReplyStep::Armour, 5, 1)) { return false; }
    const auto Save = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
    const auto NoSaveDetail = [&](const FString& Wire)
    {
        FLiveCoreState Defender;
        Defender.bHasSession = true;
        Defender.SessionId = Root->GetStringField(TEXT("session_id"));
        FString Error;
        return LiveCoreProtocol::ReadProjection(Wire, Defender.SessionId, Defender, Error, TEXT("player-a"),
            TEXT("game-Test"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494) &&
            !Defender.ShootingDie && ReplyChoices(Defender, Save);
    };
    const FString Original = DeclarationWire(Root);
    TestTrue(TEXT("An invulnerable save keeps ordinary choices"), NoSaveDetail(Original
        .Replace(TEXT("attack_sequence.save.armour"), TEXT("attack_sequence.save.invulnerable"))
        .Replace(TEXT("armour save for "), TEXT("invulnerable save for "))));
    TestTrue(TEXT("A save needs a representative from A's squad"),
        NoSaveDetail(Original.Replace(TEXT("armour save for "), TEXT("armour save for missing-"))));
    if (!LoadScoutReroll(*this, Root, 3, 1, false, false, true)) { return false; }
    return TestTrue(TEXT("Round one retains the existing Scout reader"), Read() && State.ScoutAttackRoll &&
        State.ScoutAttackRoll->Die == 3 && !State.ShootingDie && State.FiniteOptionLabel(0) == TEXT("Keep die") &&
        State.FiniteOptionLabel(1) == TEXT("Command Re-roll (1 CP)"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeSave494Test,
    "Warhammer.LiveCore.Unit.Shooting.DeepStrikeSave494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreDeepStrikeSave494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    constexpr const TCHAR* Deep = TEXT("army-alpha:deep-strike-unit");
    constexpr const TCHAR* Scouts = TEXT("army-alpha:scout-redeploy-unit");
    TSharedPtr<FJsonObject> Root;
    if (!LoadReplyDie(*this, Root, EReplyStep::Armour, 4, 2, Deep)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Request = View->GetObjectField(TEXT("pending_decision"));
    const auto Paid = Request->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Unit = Units->GetObjectField(Deep);
    const auto& Members = Unit->GetArrayField(TEXT("model_instance_ids"));
    if (!TestEqual(TEXT("Deep Strike members"), Members.Num(), 3)) { return false; }
    const FString Representative = Members.Last()->AsString();
    const auto Model = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(Representative);
    const auto Details = View->GetObjectField(TEXT("model_display_by_id"));
    FLiveCoreState State;
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-a")); };
    const auto Generic = [&]() { return !State.ShootingDie && !State.CurrentShootingDie() && ReplyChoices(State, Request); };
    if (!TestTrue(TEXT("An issued save needs no previous target selection"), Read() && State.CurrentShootingDie() &&
        !State.ShootingAllocation && !State.ResolveTargets)) { return false; }
    const auto Previous = State.ShootingDie;
    if (!TestTrue(TEXT("Refresh binds the same die to a new delivery"), Read() && State.CurrentShootingDie() &&
        State.ShootingDie != Previous && State.ShootingDie->RollId.Equals(Previous->RollId, ESearchCase::CaseSensitive) &&
        State.ShootingDie->Die == Previous->Die)) { return false; }
    auto Stale = State;
    Stale.ShootingDie = Previous;
    TestNull(TEXT("The previous delivery cannot caption the current save"), Stale.CurrentShootingDie());
    TestTrue(TEXT("The default profile retains both ordinary choices"), ReadReplyDie(Root, State, TEXT("player-a"),
        LiveCoreProtocol::ECoreProfile::Core493) && Generic());

    const auto Withhold = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const TCHAR* Wrong)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetStringField(Key, Wrong);
        TestTrue(Label, Read() && Generic());
        Row->SetField(Key, Saved);
    };
    Withhold(TEXT("Conflicting paid target"), Paid->GetObjectField(TEXT("target_binding")), TEXT("target_unit_instance_id"), Scouts);
    Withhold(TEXT("Conflicting physical unit"), Model, TEXT("unit_instance_id"), Scouts);
    Withhold(TEXT("Conflicting rules unit"), Model, TEXT("rules_unit_instance_id"), Scouts);
    Withhold(TEXT("Wrong model owner"), Model, TEXT("owner_player_id"), TEXT("player-b"));
    Withhold(TEXT("Missing representative"), Model, TEXT("state"), TEXT("destroyed"));
    Withhold(TEXT("Wrong reserve kind"), Model->GetObjectField(TEXT("state_context")), TEXT("reserve_kind"), TEXT("strategic_reserves"));
    Withhold(TEXT("Hidden unit card"), Unit, TEXT("visible_status"), TEXT("hidden"));
    Withhold(TEXT("Hidden representative"), Details->GetObjectField(Representative), TEXT("visible_status"), TEXT("hidden"));
    Withhold(TEXT("Another member has a different datasheet"), Details->GetObjectField(Members[0]->AsString()),
        TEXT("datasheet_id"), TEXT("core-intercessor-like-infantry"));
    if (!TestTrue(TEXT("Restored save"), Read() && State.CurrentShootingDie())) { return false; }

    // Change every copy together. A different placed model owned by A is insufficient.
    const FString Scout = Units->GetObjectField(Scouts)->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
    const FString Wire = DeclarationWire(Root);
    const auto ReadChanged = [&](const FString& From, const FString& To)
    {
        FString Error;
        return Wire.Contains(From, ESearchCase::CaseSensitive) && LiveCoreProtocol::ReadProjection(
            Wire.Replace(*From, *To, ESearchCase::CaseSensitive), State.SessionId, State, Error, TEXT("player-a"),
            TEXT("game-Test"), nullptr, nullptr, LiveCoreProtocol::ECoreProfile::Core494);
    };
    TestTrue(TEXT("The affected unit is independent of the pool ordinal"), ReadChanged(TEXT(":pool-002:"), TEXT(":pool-001:")) &&
        State.CurrentShootingDie() && State.CurrentShootingDie()->Attack == 2);
    TestTrue(TEXT("A Scout cannot represent Deep Strike"), ReadChanged(TEXT("armour save for ") + Representative,
        TEXT("armour save for ") + Scout) && Generic());
    TestTrue(TEXT("Invalid attack number"), ReadChanged(TEXT(":attack-002"), TEXT(":attack-000")) && Generic());
    TestTrue(TEXT("No out-of-phase substitution"), ReadChanged(TEXT(" from attack-sequence:"), TEXT(" from out-of-phase-attack-sequence:")) &&
        Generic());

    const auto OtherOffer = [&](EReplyStep Step, const TCHAR* AffectedUnit, const TCHAR* Actor)
    {
        TSharedPtr<FJsonObject> Other;
        FLiveCoreState Fresh;
        return LoadReplyDie(*this, Other, Step, 3, 1, AffectedUnit) && ReadReplyDie(Other, Fresh, Actor) &&
            !Fresh.ShootingDie && ReplyChoices(Fresh, Other->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision")));
    };
    TestTrue(TEXT("The other arrival keeps ordinary save controls"), OtherOffer(EReplyStep::Armour,
        TEXT("army-alpha:strategic-reserve-unit"), TEXT("player-a")));
    return TestTrue(TEXT("Deep Strike cannot be B's shooter"), OtherOffer(EReplyStep::Hit, Deep, TEXT("player-b")));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingDieRefresh494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingDieRefresh494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingDieRefresh494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!LoadReplyDie(*this, Root, EReplyStep::Armour, 2, 2)) { return false; }
    FLiveCoreState State;
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-a")); };
    if (!TestTrue(TEXT("A can inspect the current save"), Read() && State.CurrentShootingDie())) { return false; }
    const auto Previous = State.ShootingDie;
    const auto Revision = State.SessionRevision;
    if (!TestTrue(TEXT("A same-revision refresh replaces the delivery"), Read() && State.CurrentShootingDie() &&
        State.SessionRevision == Revision && State.ShootingDie != Previous)) { return false; }
    const auto Hide = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestNull(Label, Changed.CurrentShootingDie());
    };
    Hide(TEXT("Old save on a fresh turn snapshot"), [&](auto& S) { S.ShootingDie = Previous; });
    Hide(TEXT("Wrong session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Hide(TEXT("Wrong viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Hide(TEXT("Wrong request"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Hide(TEXT("New revision"), [](auto& S) { ++S.SessionRevision; });
    Hide(TEXT("New projection"), [](auto& S) { ++S.ProjectionVersion; });
    Hide(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Hide(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Hide(TEXT("Uncertain command"), [](auto& S) { S.bUnknown = true; });
    Hide(TEXT("Pending reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Hide(TEXT("Unavailable choice"), [](auto& S) { S.Options[0].bAvailable = false; });
    Hide(TEXT("Wrong paid option"), [](auto& S) { S.Options[1].Id += TEXT("-other"); });
    Hide(TEXT("Incomplete board"), [](auto& S) { S.Models.RemoveAt(0); });
    Hide(TEXT("Same count, different board"), [](auto& S) { S.Models[0].PositionInches.X += 1; });
    Hide(TEXT("No current points"), [](auto& S) { S.PublicPoints.Reset(); });
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears choices and detail"), !State.ShootingDie && State.Options.IsEmpty());
    if (!Read() || !State.CurrentShootingDie()) { return false; }
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    return TestTrue(TEXT("Refresh clears choices, detail and turn"), !State.ShootingDie && State.Options.IsEmpty() &&
        !State.BattleTurn && !State.CurrentShootingDie());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreSecondTurnHitTest,
    "Warhammer.LiveCore.Unit.Shooting.SecondTurnHit494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreSecondTurnHitTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    FLiveCoreState State;
    FString Error;
    const auto Parse = [&](const FString& Wire)
    {
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        State.bHasSession = true;
        return ReadProjection(Wire, State.SessionId, State, Error, TEXT("player-b"),
            TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494);
    };
    const auto Read = [&](int32 Face)
    { return LoadScoutReroll(*this, Root, Face, 1, false, false, true) && Parse(DeclarationWire(Root)); };
    for (int32 Face : {1, 6})
    {
        if (!TestTrue(TEXT("B sees the initial hit die and its price before answering"), Read(Face) &&
            State.DecisionPresentation == Presentation::FiniteOptions && State.ScoutAttackRoll &&
            State.ScoutAttackRoll->Die == Face && State.ScoutAttackRoll->Attack == 1 && !State.ScoutAttackRoll->bWound &&
            State.ScoutAttackRoll->TargetId.Equals(TEXT("army-beta:scout-redeploy-unit"), ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(0) == TEXT("Keep die") && State.FiniteOptionLabel(1) == TEXT("Command Re-roll (1 CP)") &&
            !State.WeaponGroups && !State.ScoutArmour)) { return false; }
    }
    const auto Blocked = [&]()
    {
        return Parse(DeclarationWire(Root)) && State.Options.IsEmpty() && !State.ScoutAttackRoll &&
            State.DecisionPresentation == Presentation::UnsupportedScoutAttackRoll;
    };
    FString Other = DeclarationWire(Root);
    Other.ReplaceInline(TEXT("army-alpha:scout-redeploy-unit"), TEXT("army-alpha:other-unit"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("B's unrelated opponent keeps the ordinary choices"), Parse(Other) && !State.ScoutAttackRoll &&
        State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
        State.Options[0].bAvailable && State.Options[1].bAvailable);
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Spec = Payload->GetObjectField(TEXT("stratagem_context"))->GetObjectField(TEXT("trigger_payload"))
        ->GetObjectField(TEXT("dice_roll_state"))->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"));
    PlaceUnrelatedScoutVehicle(View);
    TestTrue(TEXT("A's deployed vehicle leaves B's hit visible"), Parse(DeclarationWire(Root)) &&
        State.Models.Num() == 11 && State.UnplacedModelCount == 3 && State.ScoutAttackRoll &&
        State.ScoutAttackRoll->Die == 6 && State.FiniteOptionLabel(0) == TEXT("Keep die") &&
        State.FiniteOptionLabel(1) == TEXT("Command Re-roll (1 CP)"));
    View->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("B's hit with the wrong active player is blocked"), Blocked());
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    Spec->SetStringField(TEXT("reason"), TEXT("other"));
    TestTrue(TEXT("One changed reason cannot expose unverified actions"), Blocked());
    Pending->SetObjectField(TEXT("payload"), MakeShared<FJsonObject>());
    TestTrue(TEXT("The paid option still identifies B's hit"), Blocked());
    TestTrue(TEXT("B cannot use an impossible hit die"), Read(7) && !State.ScoutAttackRoll && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::UnsupportedScoutAttackRoll);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutRollActorTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutRollActor494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutRollActorTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    for (const int32 Scenario : {0, 1, 2})
    {
        const bool bSecondTurn = Scenario == 2;
        const TCHAR* Other = bSecondTurn ? TEXT("player-a") : TEXT("player-b");
        TSharedPtr<FJsonObject> Root;
        if (!LoadScoutReroll(*this, Root, 3, 1, Scenario == 1, false, bSecondTurn)) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        View->SetStringField(TEXT("viewer_player_id"), Other);
        FLiveCoreState State;
        State.SessionId = Root->GetStringField(TEXT("session_id"));
        State.bHasSession = true;
        FString Error;
        const auto Read = [&]()
        { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Other,
            TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
        TestTrue(TEXT("The waiting player has no reroll"), Read() && State.Options.IsEmpty() &&
            !State.ScoutAttackRoll && State.DecisionPresentation == Presentation::OtherActor);
        Pending->SetStringField(TEXT("actor_id"), Other);
        TestTrue(TEXT("Changing just the actor cannot expose the other squad's die"), Read() &&
            State.DecisionPresentation == Presentation::UnsupportedScoutAttackRoll &&
            !State.ScoutAttackRoll && State.Options.IsEmpty());
    }
    return true;
}

static bool CheckScoutAttackDie(FAutomationTestBase& Test, bool bWound)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!Test.TestTrue(TEXT("Synthetic Scout attack die"), LoadScoutReroll(Test, Root, 6, 1, bWound))) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Viewer = TEXT("player-a"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Decline = Options[0]->AsObject()->GetStringField(TEXT("option_id"));
    const auto Reroll = Options[1]->AsObject()->GetStringField(TEXT("option_id"));
    const auto Choices = [&](int32 Attack, int32 Keep)
    {
        const auto& Hit = State.ScoutAttackRoll;
        return State.DecisionPresentation == Presentation::FiniteOptions && State.Options.Num() == 2 &&
            State.Options[0].bAvailable && State.Options[1].bAvailable && Hit && Hit->bWound == bWound && Hit->Attack == Attack &&
            Hit->Die == 6 && Hit->Cost == 1 && Hit->Revision == State.ProjectionRevision &&
            Hit->GameId.Equals(TEXT("game-Test"), ESearchCase::CaseSensitive) &&
            Hit->RequestId.Equals(State.RequestId, ESearchCase::CaseSensitive) &&
            Hit->TargetId.Equals(TEXT("army-alpha:scout-redeploy-unit"), ESearchCase::CaseSensitive) &&
            Hit->DeclineId.Equals(Decline, ESearchCase::CaseSensitive) && Hit->RerollId.Equals(Reroll, ESearchCase::CaseSensitive) &&
            State.Options[Keep].Id.Equals(Decline, ESearchCase::CaseSensitive) &&
            State.Options[1 - Keep].Id.Equals(Reroll, ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(Keep).Equals(TEXT("Keep die"), ESearchCase::CaseSensitive) &&
            State.FiniteOptionLabel(1 - Keep).Equals(TEXT("Command Re-roll (1 CP)"), ESearchCase::CaseSensitive) &&
            State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 1 &&
            !State.WeaponGroups && !State.Shooting && !State.OverwatchArmour && !State.ScoutAllocation &&
            !State.HitRoll && !State.SaveRoll && !State.WoundRoll && !State.AttackDice && !State.AttackCount;
    };
    if (!Test.TestTrue(TEXT("A can keep or reroll even a six"), Read() && Choices(1, 0))) { return false; }
    const FString First = State.RequestId;
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    Test.TestTrue(TEXT("Permuting options alone leaves the price with its issued ID"), Read() && Choices(1, 1));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    Test.TestTrue(TEXT("B waits without A's choices or die"), Read(TEXT("player-b")) &&
        State.DecisionPresentation == Presentation::OtherActor && !State.ScoutAttackRoll && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    Test.TestTrue(TEXT("49.3 keeps the generic finite buttons in the issued order"), Read(TEXT("player-a"), ECoreProfile::Core493) &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.ScoutAttackRoll && State.Options.Num() == 2 &&
        State.Options[0].bAvailable && State.Options[1].bAvailable &&
        State.Options[0].Id.Equals(Reroll, ESearchCase::CaseSensitive) && State.Options[1].Id.Equals(Decline, ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(0).Equals(TEXT("Command Re-roll"), ESearchCase::CaseSensitive) &&
        State.FiniteOptionLabel(1).Equals(TEXT("Decline Stratagem Window"), ESearchCase::CaseSensitive));
    if (!Test.TestTrue(TEXT("The same face and option IDs belong to a new attack and request"),
        LoadScoutReroll(Test, Root, 6, 2, bWound) && Read() && Choices(2, 0) && !First.Equals(State.RequestId, ESearchCase::CaseSensitive)))
    { return false; }
    if (bWound)
    {
        const auto Fresh = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"));
        const auto Payload = Fresh->GetObjectField(TEXT("payload"));
        const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
        const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
        const auto Roll = Trigger->GetObjectField(TEXT("dice_roll_state"));
        const auto Reject = [&]() { return Read() && State.DecisionPresentation == Presentation::UnsupportedScoutAttackRoll &&
            !State.ScoutAttackRoll && State.Options.IsEmpty(); };
        Trigger->SetStringField(TEXT("roll_type"), TEXT("attack_sequence.hit"));
        Test.TestTrue(TEXT("A hit trigger cannot replace a wound"), Reject());
        Trigger->SetStringField(TEXT("roll_type"), TEXT("attack_sequence.wound"));
        Roll->SetNumberField(TEXT("current_total"), 5);
        Test.TestTrue(TEXT("Contradictory current wound face"), Reject());
        Roll->SetNumberField(TEXT("current_total"), 6);
        const auto Original = Roll->GetObjectField(TEXT("original_result"));
        Original->SetStringField(TEXT("source"), TEXT("manual"));
        Test.TestTrue(TEXT("Only the initial random wound die is supported"), Reject());
        Original->SetStringField(TEXT("source"), TEXT("rng"));
        Test.TestTrue(TEXT("Restored wound is selectable"), Read() && Choices(2, 0));
        const auto Choice = Fresh->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
        const auto Definition = Choice->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
        Definition->SetArrayField(TEXT("eligible_roll_types"), {MakeShared<FJsonValueString>(TEXT("hit_roll"))});
        Test.TestTrue(TEXT("Hit eligibility does not permit a wound re-roll"), Reject());
    }
    InvalidateProjectionPresentation(State);
    return Test.TestTrue(TEXT("Invalidation clears the die and both buttons without submission"),
        !State.ScoutAttackRoll && State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.AcceptedActionCount == 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalHitUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalHit494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalHitUnitTest::RunTest(const FString&)
{
    return CheckScoutAttackDie(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutWoundUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutWound494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutWoundUnitTest::RunTest(const FString&)
{
    return CheckScoutAttackDie(*this, true);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreNormalHitMalformedTest,
    "Warhammer.LiveCore.Unit.Shooting.NormalHitMalformed494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreNormalHitMalformedTest::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic first hit"), LoadNormalHit(*this, Root, 3, 1))) { return false; }
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const FString& Wire)
    { return ReadProjection(Wire, State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    const auto Blocked = [&](const FString& Wire)
    {
        return Read(Wire) && State.DecisionPresentation == Presentation::UnsupportedScoutAttackRoll &&
            !State.ScoutAttackRoll && State.Options.IsEmpty() && !State.OverwatchArmour && !State.HitRoll;
    };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, TSharedPtr<FJsonValue> Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Blocked(DeclarationWire(Root)));
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    const auto List = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Roll = Trigger->GetObjectField(TEXT("dice_roll_state"));
    const auto Spec = Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"));
    const auto Window = Payload->GetObjectField(TEXT("opportunity_window"));
    const auto Timing = Window->GetObjectField(TEXT("timing_window"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Submission = Use->GetObjectField(TEXT("opportunity_submission"));
    const auto Action = Submission->GetObjectField(TEXT("action"));
    const auto Definition = Use->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
    const FString Original = DeclarationWire(Root);
    if (!TestTrue(TEXT("Original hit offer"), Read(Original) && State.ScoutAttackRoll && State.ScoutAttackRoll->Die == 3)) { return false; }

    Block(TEXT("Options identify the hit even without the outer details"), Pending, TEXT("payload"),
        MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    const auto Cards = View->GetObjectField(TEXT("model_display_by_id"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Id = Units->GetObjectField(TEXT("army-beta:scout-redeploy-unit"))
        ->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
    const auto Card = Cards->TryGetField(Id);
    Cards->RemoveField(Id);
    TestTrue(TEXT("A missing model card cannot expose ordinary hit buttons"), Blocked(DeclarationWire(Root)));
    Cards->SetField(Id, Card);
    Block(TEXT("Missing timing descriptor identity"), Timing->GetObjectField(TEXT("descriptor")),
        TEXT("descriptor_id"), Str(TEXT("")));

    Block(TEXT("Wrong outer game"), Root, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Wrong decision type"), Pending, TEXT("decision_type"), Str(TEXT("other")));
    Block(TEXT("Stale board request"), Board, TEXT("request_id"), Str(TEXT("old")));
    Block(TEXT("Changed option order without descriptor"), Limits, TEXT("candidate_option_ids"), List({Ids[1], Ids[0]}));
    Block(TEXT("Wrong turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Wrong parent phase"), Context, TEXT("phase"), Str(TEXT("movement")));
    Block(TEXT("Wrong source phase"), Trigger, TEXT("source_phase"), Str(TEXT("movement")));
    Block(TEXT("Wrong opportunity phase"), Timing, TEXT("phase"), Str(TEXT("fight")));
    Block(TEXT("Wrong game in opportunity"), Timing, TEXT("game_id"), Str(TEXT("other")));
    Block(TEXT("Wrong event"), Timing, TEXT("trigger_event_id"), Str(TEXT("old")));
    Block(TEXT("Unexpected Stratagem use"), View, TEXT("public_stratagem_use_records"),
        List({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    for (const auto& Ledger : View->GetArrayField(TEXT("public_command_point_ledgers")))
    { Block(TEXT("Both players have one CP"), Ledger->AsObject(), TEXT("command_points"), MakeShared<FJsonValueNumber>(0)); }
    Block(TEXT("Wrong affected squad"), Trigger, TEXT("affected_unit_instance_id"), Str(TEXT("army-beta:scout-redeploy-unit")));
    Block(TEXT("Wrong roll class in one copy"), Trigger, TEXT("roll_type"), Str(TEXT("attack_sequence.wound")));
    Block(TEXT("Wrong roll actor"), Spec, TEXT("actor_id"), Str(TEXT("player-b")));
    Block(TEXT("Stale roll identity"), Window->GetObjectField(TEXT("metadata")), TEXT("roll_id"), Str(TEXT("old")));
    Block(TEXT("Replaced die"), Roll, TEXT("result_override"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Mismatched face"), Roll, TEXT("current_values"), List({MakeShared<FJsonValueNumber>(2)}));
    Block(TEXT("Changed reason in one copy"), Spec, TEXT("reason"), Str(TEXT("other")));
    Block(TEXT("Wrong action target"), Use->GetObjectField(TEXT("target_binding")),
        TEXT("target_unit_instance_id"), Str(TEXT("army-beta:scout-redeploy-unit")));
    Block(TEXT("Not eligible for hits"), Definition, TEXT("eligible_roll_types"), List({Str(TEXT("save_roll"))}));
    Block(TEXT("Wrong catalog price"), Definition, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(0));
    Block(TEXT("Stale submission"), Submission, TEXT("sequence_number"), MakeShared<FJsonValueNumber>(130));
    Block(TEXT("Stale fingerprint"), Submission, TEXT("legal_action_fingerprint"), Window->TryGetField(TEXT("state_hash")));
    Block(TEXT("Paid pass"), Options[0]->AsObject()->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("opportunity_submission"))
        ->GetObjectField(TEXT("action")), TEXT("cost"), Action->TryGetField(TEXT("cost")));
    const auto LegalCost = Window->GetArrayField(TEXT("legal_actions"))[1]->AsObject()->GetArrayField(TEXT("cost"))[0]->AsObject();
    const auto UseCost = Action->GetArrayField(TEXT("cost"))[0]->AsObject();
    Block(TEXT("Different price in legal action"), LegalCost, TEXT("amount"), MakeShared<FJsonValueNumber>(0));
    UseCost->SetNumberField(TEXT("amount"), 0);
    Block(TEXT("Both prices are zero"), LegalCost, TEXT("amount"), MakeShared<FJsonValueNumber>(0));
    UseCost->SetNumberField(TEXT("amount"), 1);

    // Corrupt every copy together so consistency alone cannot authorize the die.
    const auto ReplaceAll = [&](const TCHAR* From, const TCHAR* To)
    { return Original.Replace(From, To, ESearchCase::CaseSensitive); };
    TestTrue(TEXT("Zero attack index"), Blocked(ReplaceAll(TEXT(":attack-001"), TEXT(":attack-000"))));
    TestTrue(TEXT("Invalid attack index"), Blocked(ReplaceAll(TEXT(":attack-001"), TEXT(":attack-01X"))));
    TestTrue(TEXT("Rapid Fire third attack stays usable"), Read(ReplaceAll(TEXT(":attack-001"), TEXT(":attack-003"))) &&
        State.ScoutAttackRoll && State.ScoutAttackRoll->Attack == 3 && State.Options.Num() == 2);
    TestTrue(TEXT("Gathered rifle attack uses the issued ordinal"), Read(ReplaceAll(TEXT(":attack-001"), TEXT(":attack-012"))) &&
        State.ScoutAttackRoll && State.ScoutAttackRoll->Attack == 12 && State.Options.Num() == 2);
    TestTrue(TEXT("Invalid pool"), Blocked(ReplaceAll(TEXT(":pool-001"), TEXT(":pool-000"))));
    TestTrue(TEXT("Unsafe sequence"), Blocked(ReplaceAll(TEXT("attack-sequence:view-result-"), TEXT("attack-sequence:bad/"))));
    TestTrue(TEXT("Out-of-phase sequence"), Blocked(ReplaceAll(TEXT("attack-sequence:"), TEXT("out-of-phase-attack-sequence:"))));
    TSharedPtr<FJsonObject> InvalidDie;
    TestTrue(TEXT("Consistently out of range"), LoadNormalHit(*this, InvalidDie, 7, 1) && Blocked(DeclarationWire(InvalidDie)));
    const auto Generic = [&](const FString& Wire)
    {
        return Read(Wire) && State.DecisionPresentation == Presentation::FiniteOptions && !State.ScoutAttackRoll &&
            State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
            State.Options[0].Id.Equals(Ids[0]->AsString(), ESearchCase::CaseSensitive) &&
            State.Options[1].Id.Equals(Ids[1]->AsString(), ESearchCase::CaseSensitive);
    };
    const auto Token = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"))->GetObjectField(Id);
    const auto Origin = MakeShared<FJsonObject>();
    Origin->SetStringField(TEXT("split_id"), TEXT("Split.1"));
    Origin->SetStringField(TEXT("source_unit_instance_id"), TEXT("PreviousUnit"));
    Origin->SetNumberField(TEXT("successor_index"), 2);
    Token->SetObjectField(TEXT("split_origin"), Origin);
    TestTrue(TEXT("An invalid split index does not confirm a formation"), Blocked(DeclarationWire(Root)));
    Origin->SetNumberField(TEXT("successor_index"), 0);
    TestTrue(TEXT("An unrelated split on a Scout cannot enable ordinary actions"), Blocked(DeclarationWire(Root)));
    Token->RemoveField(TEXT("split_origin"));
    TestTrue(TEXT("Split checks use the original valid die"), Read(DeclarationWire(Root)) &&
        State.ScoutAttackRoll && State.ScoutAttackRoll->Die == 3);

    // Add a separate physical unit with two members from PreviousUnit.
    // The expected ID is independent of the client implementation.
    for (int32 Index : {0, 1})
    {
        TSharedPtr<FJsonObject> WithSplit;
        if (!LoadNormalHit(*this, WithSplit, 3, 1)) { return false; }
        const auto Alt = WithSplit->GetObjectField(TEXT("projection"));
        const auto AltBoard = Alt->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        const auto AltCards = Alt->GetObjectField(TEXT("model_display_by_id"));
        const auto AltUnits = Alt->GetObjectField(TEXT("unit_display_by_id"));
        const auto Unit = MakeShared<FJsonObject>(*AltUnits->GetObjectField(TEXT("army-beta:scout-redeploy-unit")));
        const FString Physical = FString(TEXT("PreviousUnit:split:c9f5d5e4835233d1770dc6ce4a86be511b395127f1bcba4c31867a9e96324a8e:")) +
            FString::FromInt(Index);
        Unit->SetStringField(TEXT("unit_instance_id"), Physical);
        TArray<TSharedPtr<FJsonValue>> Members;
        Origin->SetNumberField(TEXT("successor_index"), Index);
        for (const TCHAR* Name : {TEXT("PreviousUnit:1"), TEXT("PreviousUnit:2")})
        {
            const auto Model = MakeShared<FJsonObject>(*Token);
            const auto Detail = MakeShared<FJsonObject>(*Cards->GetObjectField(Id));
            for (const auto& Part : {Model, Detail})
            {
                Part->SetStringField(TEXT("model_instance_id"), Name);
                Part->SetStringField(TEXT("unit_instance_id"), Physical);
            }
            Model->SetStringField(TEXT("rules_unit_instance_id"), Physical);
            Model->SetObjectField(TEXT("split_origin"), MakeShared<FJsonObject>(*Origin));
            AltBoard->SetObjectField(Name, Model);
            AltCards->SetObjectField(Name, Detail);
            Members.Add(Str(Name));
        }
        Unit->SetArrayField(TEXT("model_instance_ids"), Members);
        AltUnits->SetObjectField(Physical, Unit);
        TestTrue(TEXT("Core split identity preserves the original finite options"), Generic(DeclarationWire(WithSplit)));
        AltBoard->GetObjectField(TEXT("PreviousUnit:2"))->RemoveField(TEXT("split_origin"));
        TestTrue(TEXT("A partial split is not a formation"), Blocked(DeclarationWire(WithSplit)));
    }

    // A different roster can use a larger squad with the same unit ID.
    // Preserve finite actions only for full, consistent membership.
    for (const TCHAR* Unit : {TEXT("army-alpha:scout-redeploy-unit"), TEXT("army-beta:scout-redeploy-unit")})
    {
        TSharedPtr<FJsonObject> Expanded;
        if (!LoadNormalHit(*this, Expanded, 3, 1)) { return false; }
        const auto ExpandedView = Expanded->GetObjectField(TEXT("projection"));
        const auto ExpandedCards = ExpandedView->GetObjectField(TEXT("model_display_by_id"));
        const auto Models = ExpandedView->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        const auto Squad = ExpandedView->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(Unit);
        auto Members = Squad->GetArrayField(TEXT("model_instance_ids"));
        const FString FirstId = Members[0]->AsString();
        const FString Extra = TEXT("AdditionalScout");
        const auto Member = MakeShared<FJsonObject>(*Models->GetObjectField(FirstId));
        const auto Pose = MakeShared<FJsonObject>(*Member->GetObjectField(TEXT("pose")));
        const auto Point = MakeShared<FJsonObject>(*Pose->GetObjectField(TEXT("position")));
        Point->SetNumberField(TEXT("x_inches"), 4.6);
        Pose->SetObjectField(TEXT("position"), Point);
        Member->SetObjectField(TEXT("pose"), Pose);
        Member->SetStringField(TEXT("model_instance_id"), Extra);
        Models->SetObjectField(Extra, Member);
        Members.Add(Str(*Extra));
        Squad->SetArrayField(TEXT("model_instance_ids"), Members);
        TestTrue(TEXT("An incomplete sixth member cannot enable hit actions"), Blocked(DeclarationWire(Expanded)));
        const auto ExtraCard = MakeShared<FJsonObject>(*ExpandedCards->GetObjectField(FirstId));
        ExtraCard->SetStringField(TEXT("model_instance_id"), Extra);
        ExpandedCards->SetObjectField(Extra, ExtraCard);
        TestTrue(TEXT("A larger verified squad keeps both choices"), Generic(DeclarationWire(Expanded)));

        // Reuse the sixth token as a separate physical component. Both
        // components have their own cards but the same rules identity.
        const FString Joined = TEXT("JoinedFormation");
        const FString Component = TEXT("LeaderComponent");
        for (const auto& Name : Members)
        { Models->GetObjectField(Name->AsString())->SetStringField(TEXT("rules_unit_instance_id"), Joined); }
        Members.Pop();
        Squad->SetArrayField(TEXT("model_instance_ids"), Members);
        const auto Leader = MakeShared<FJsonObject>(*Squad);
        Leader->SetStringField(TEXT("unit_instance_id"), Component);
        Leader->SetArrayField(TEXT("model_instance_ids"), {Str(*Extra)});
        ExpandedView->GetObjectField(TEXT("unit_display_by_id"))->SetObjectField(Component, Leader);
        ExtraCard->SetStringField(TEXT("unit_instance_id"), Component);
        Member->SetStringField(TEXT("unit_instance_id"), Component);
        TestTrue(TEXT("A joined formation keeps its existing choices"), Generic(DeclarationWire(Expanded)));
        ExpandedCards->RemoveField(Extra);
        TestTrue(TEXT("A missing component card does not confirm a formation"), Blocked(DeclarationWire(Expanded)));
    }
    FString Wound = ReplaceAll(TEXT("attack_sequence.hit"), TEXT("attack_sequence.wound"));
    Wound.ReplaceInline(TEXT("Hit roll for"), TEXT("Wound roll for"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("The same rifle's wound roll identifies the current die"), Read(Wound) && State.ScoutAttackRoll &&
        State.ScoutAttackRoll->bWound && State.ScoutAttackRoll->Attack == 1 && State.ScoutAttackRoll->Die == 3);
    Wound.ReplaceInline(TEXT("Wound roll for"), TEXT("Hit roll for"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("A wound offer cannot use the hit reason"), Blocked(Wound));
    TestTrue(TEXT("An unrelated opponent retains both ordinary actions"),
        Generic(ReplaceAll(TEXT("army-beta:scout-redeploy-unit"), TEXT("army-beta:other-unit"))));
    TestTrue(TEXT("A restored hit rebinds the die"), Read(Original) && State.ScoutAttackRoll && State.ScoutAttackRoll->Attack == 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreOverwatchArmourUnitTest,
    "Warhammer.LiveCore.Unit.Shooting.OverwatchArmour494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreOverwatchArmourUnitTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Scout armour offer"), LoadSnapArmour(*this, Root, 2))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Viewer = TEXT("player-a"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Viewer, TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto Choices = [&]()
    {
        if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions || State.Options.Num() != 2 ||
            !State.RequestId.Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive)) { return false; }
        for (int32 I = 0; I < 2; ++I)
        {
            const auto Issued = Pending->GetArrayField(TEXT("options"))[I]->AsObject();
            if (!State.Options[I].bAvailable ||
                !State.Options[I].Id.Equals(Issued->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) ||
                !State.Options[I].Label.Equals(Issued->GetStringField(TEXT("label")), ESearchCase::CaseSensitive)) { return false; }
        }
        return true;
    };
    if (!TestTrue(TEXT("A keeps both issued choices without a second editor"), Read() && Choices() &&
        State.OverwatchArmour && !State.SaveRoll && !State.WeaponGroups && !State.Overwatch && !State.Shooting &&
        State.PublicPoints && State.PublicPoints->CommandA == 1 && State.PublicPoints->CommandB == 0)) { return false; }
    TestTrue(TEXT("Display the current face and the offered price"), State.OverwatchArmour->Die == 2 &&
        State.OverwatchArmour->Cost == 1);
    TestEqualSensitive(TEXT("A's targeted squad"), State.OverwatchArmour->TargetId, FString(TEXT("army-alpha:scout-redeploy-unit")));
    TestEqualSensitive(TEXT("Decline ID"), State.OverwatchArmour->DeclineId, Options[0]->AsObject()->GetStringField(TEXT("option_id")));
    TestEqualSensitive(TEXT("Re-roll ID"), State.OverwatchArmour->RerollId, Options[1]->AsObject()->GetStringField(TEXT("option_id")));
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits without the armour offer or controls"), Read(TEXT("player-b")) &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty() && !State.OverwatchArmour);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("49.3 retains the ordinary finite presentation"), Read(TEXT("player-a"), ECoreProfile::Core493) &&
        Choices() && !State.OverwatchArmour);
    if (!TestTrue(TEXT("Return to the paid 49.4 offer"), Read() && State.OverwatchArmour)) { return false; }

    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Context = Payload->GetObjectField(TEXT("stratagem_context"));
    const auto Trigger = Context->GetObjectField(TEXT("trigger_payload"));
    const auto Roll = Trigger->GetObjectField(TEXT("dice_roll_state"));
    const auto Window = Payload->GetObjectField(TEXT("opportunity_window"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Submission = Use->GetObjectField(TEXT("opportunity_submission"));
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Paid = View->GetArrayField(TEXT("public_stratagem_use_records"))[0]->AsObject();
    // Keep legal_actions fixed. Each button must still refer to its own action.
    const auto Ids = Limits->GetArrayField(TEXT("candidate_option_ids"));
    Pending->SetArrayField(TEXT("options"), {Options[1], Options[0]});
    Limits->SetArrayField(TEXT("candidate_option_ids"), {Ids[1], Ids[0]});
    TestTrue(TEXT("Follow the issued order and match the price by ID"), Read() && Choices() && State.OverwatchArmour &&
        State.OverwatchArmour->RerollId.Equals(State.Options[0].Id, ESearchCase::CaseSensitive) &&
        State.OverwatchArmour->DeclineId.Equals(State.Options[1].Id, ESearchCase::CaseSensitive) &&
        State.OverwatchArmour->Cost == 1);
    Pending->SetArrayField(TEXT("options"), Options);
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    const auto Blocked = [&]()
    {
        return Read() && !State.OverwatchArmour && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedOverwatchArmour;
    };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Bad);
        TestTrue(Label, Blocked());
        Object->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* S) { return MakeShared<FJsonValueString>(FString(S)); };
    Block(TEXT("Mismatched decision type"), Pending, TEXT("decision_type"), Str(TEXT("wrong_type")));
    Block(TEXT("Stale battlefield request"), Board, TEXT("request_id"), Paid->TryGetField(TEXT("request_id")));
    Block(TEXT("Stale finite inventory"), Limits, TEXT("candidate_option_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Wrong turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    Block(TEXT("Misleading decline hint"), UI->GetObjectField(TEXT("display_hints")), TEXT("decline_label"), Str(TEXT("Pay")));
    Block(TEXT("Misleading action hint"), UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("display_label"), Str(TEXT("Other")));
    Block(TEXT("Stratagem outside Movement"), Context, TEXT("phase"), Str(TEXT("shooting")));
    Block(TEXT("Source is not Shooting"), Trigger, TEXT("source_phase"), Str(TEXT("movement")));
    Block(TEXT("Wrong timing phase"), Window->GetObjectField(TEXT("timing_window")), TEXT("phase"), Str(TEXT("movement")));
    Block(TEXT("Wrong die class"), Trigger, TEXT("roll_type"), Str(TEXT("attack_sequence.save.invulnerable")));
    Block(TEXT("Mismatched roll actor"), Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec")),
        TEXT("actor_id"), Str(TEXT("player-b")));
    Block(TEXT("Disagreeing current face"), Roll, TEXT("current_values"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueNumber>(3)}));
    Block(TEXT("Replaced die"), Roll, TEXT("result_override"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Wrong squad"), Use->GetObjectField(TEXT("target_binding")), TEXT("target_unit_instance_id"),
        Str(TEXT("army-beta:scout-redeploy-unit")));
    Block(TEXT("Wrong catalog"), Use->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition")),
        TEXT("handler_id"), Str(TEXT("core:fire-overwatch")));
    Block(TEXT("Reused paid reaction window"), Submission, TEXT("window_id"), Paid->TryGetField(TEXT("timing_window_id")));
    Block(TEXT("Stale fingerprint"), Submission, TEXT("legal_action_fingerprint"), Window->TryGetField(TEXT("state_hash")));
    const auto LegalCost = Window->GetArrayField(TEXT("legal_actions"))[1]->AsObject()->GetArrayField(TEXT("cost"))[0]->AsObject();
    const auto UseCost = Submission->GetObjectField(TEXT("action"))->GetArrayField(TEXT("cost"))[0]->AsObject();
    Block(TEXT("Legal price disagrees with the option"), LegalCost, TEXT("amount"), MakeShared<FJsonValueNumber>(0));
    UseCost->SetNumberField(TEXT("amount"), 0);
    Block(TEXT("Both prices changed on the paid Scout offer"), LegalCost, TEXT("amount"), MakeShared<FJsonValueNumber>(0));
    UseCost->SetNumberField(TEXT("amount"), 1);
    Block(TEXT("Pass cannot spend CP"), Options[0]->AsObject()->GetObjectField(TEXT("payload"))
        ->GetObjectField(TEXT("opportunity_submission"))->GetObjectField(TEXT("action")), TEXT("cost"),
        Submission->GetObjectField(TEXT("action"))->TryGetField(TEXT("cost")));
    Block(TEXT("Unresolved Overwatch"), Paid, TEXT("effects_resolved"), MakeShared<FJsonValueBoolean>(false));
    for (const auto& Row : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        const auto Ledger = Row->AsObject();
        if (Ledger->GetStringField(TEXT("player_id")) == TEXT("player-a"))
        { Block(TEXT("No CP remaining for A"), Ledger, TEXT("command_points"), MakeShared<FJsonValueNumber>(0)); }
        else
        { Block(TEXT("B's debit is unrelated"), Ledger->GetArrayField(TEXT("transactions")).Last()->AsObject(),
            TEXT("source_id"), Str(TEXT("Use.Other"))); }
    }
    TestTrue(TEXT("Restored data binds the original choices"), Read() && Choices() && State.OverwatchArmour);
    // Change each unit consistently across the board, display, payment,
    // decision and legal actions. Neither other roster needs this special HUD.
    for (const TCHAR* Unit : {TEXT("army-alpha:scout-redeploy-unit"), TEXT("army-beta:scout-redeploy-unit")})
    {
        FString Wire = DeclarationWire(Root);
        const FString NewUnit = FString(Unit) + TEXT("-other");
        Wire.ReplaceInline(Unit, *NewUnit, ESearchCase::CaseSensitive);
        TSharedPtr<FJsonObject> Other;
        Boundary::FReadError ParseError;
        if (!TestTrue(TEXT("Other squad projection"), Boundary::ParseObject(Wire, Other, ParseError))) { return false; }
        const auto OtherChoices = Other->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision"))
            ->GetArrayField(TEXT("options"));
        TestTrue(TEXT("A different squad retains the exact generic finite actions"),
            ReadProjection(Wire, State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
            !State.OverwatchArmour && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
            State.Options[0].Id.Equals(OtherChoices[0]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive) &&
            State.Options[1].Id.Equals(OtherChoices[1]->AsObject()->GetStringField(TEXT("option_id")), ESearchCase::CaseSensitive));
    }
    TestTrue(TEXT("Show the issued face even on a six"), LoadSnapArmour(*this, Root, 6) && Read() &&
        State.OverwatchArmour && State.OverwatchArmour->Die == 6);
    TestTrue(TEXT("Consistently copied seven is still invalid"), LoadSnapArmour(*this, Root, 7) && Blocked());
    TestTrue(TEXT("Refresh the original offer"), LoadSnapArmour(*this, Root, 2) && Read() && State.OverwatchArmour);
    InvalidateProjectionPresentation(State);
    return TestTrue(TEXT("Refresh clears armour details and both buttons without submission"),
        !State.OverwatchArmour && State.Options.IsEmpty() && State.AcceptedActionCount == 0);
}

namespace LiveCoreDeclarationTest
{
enum class EAllocationFixture { Overwatch, Opening, Reply, DeepStrikeReply };

static bool SetScoutAllocation(const TSharedPtr<FJsonObject>& View, const TSharedPtr<FJsonObject>& Pending,
    int32 Face, EAllocationFixture Fixture, int32 ReplyAttack, TArray<TSharedPtr<FJsonValue>>& Refs)
{
    const bool bInPhase = Fixture != EAllocationFixture::Overwatch;
    const bool bDeep = Fixture == EAllocationFixture::DeepStrikeReply;
    const bool bReply = Fixture == EAllocationFixture::Reply || bDeep;
    constexpr const TCHAR* Deep = TEXT("army-alpha:deep-strike-unit");
    const auto Roll = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
        ->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const bool bFiringA = Fixture == EAllocationFixture::Opening;
    const TCHAR* Target = bDeep ? Deep : bFiringA ? TEXT("army-beta:scout-redeploy-unit") : TEXT("army-alpha:scout-redeploy-unit");
    const TCHAR* Shooter = bFiringA ? TEXT("army-alpha:scout-redeploy-unit") : TEXT("army-beta:scout-redeploy-unit");
    const auto& Members = Units->GetObjectField(Target)->GetArrayField(TEXT("model_instance_ids"));
    const auto& Shooters = Units->GetObjectField(Shooter)->GetArrayField(TEXT("model_instance_ids"));
    if (Members.Num() != (bDeep ? 3 : 5) || Shooters.Num() != 5) { return false; }

    // Only hit and wound fields consumed by this reader are included.
    FString Json = TEXT(R"({
        "selection_kind":"damage_allocation_model",
        "attack_context":{"source_phase":"shooting","sequence_id":"$sequence","attack_context_id":"$sequence:pool-002:attack-001",
            "pool_index":1,"attack_index":0,"generated_hit_index":0,"attacker_player_id":"$attacker","defender_player_id":"$defender",
            "attacking_unit_instance_id":"$shooter","attacker_model_instance_id":"$bearer",
            "target_unit_instance_id":"$target","weapon_instance_id":"$weapon","weapon_profile_id":"core-bolt-rifle:standard",
            "is_psychic_attack":false,"selected_weapon_ability_ids":[],"damage_profile":{"fixed_damage":1,"dice_expression":null},
            "hit_roll":{"successful":true,"minimum_unmodified_success":$minimum},"wound_roll":{"successful":true},"allocation":null,"save_options":[]},
        "allocation_context":{"target_unit_instance_id":"$target","already_allocated_model_ids":[],"wounded_model_ids":[],
            "attached_unit_bodyguard_model_ids":[],"attached_unit_character_model_ids":[],"attacker_constraint":null},
        "allocation_group":{"group_id":"allocation-group:synthetic","target_unit_instance_id":"$target","role":"non_character",
            "wounds":2,"save":3,"invulnerable_save":null,"wounded":false,"already_allocated_model_ids":[],"wounded_model_ids":[],
            "bodyguard_model_ids":[],"character_model_ids":[],"role_evidence":["allocation-role:non_character"],
            "legality_reasons":["legal_allocation_group"]},
        "save_die":{}
    })");
    const FString Sequence = ScoutSequence(bInPhase);
    Json.ReplaceInline(TEXT("$sequence"), *Sequence);
    Json.ReplaceInline(TEXT("$minimum"), bInPhase ? TEXT("2") : TEXT("6"));
    Json.ReplaceInline(TEXT("$attacker"), bFiringA ? TEXT("player-a") : TEXT("player-b"));
    Json.ReplaceInline(TEXT("$defender"), bFiringA ? TEXT("player-b") : TEXT("player-a"));
    Json.ReplaceInline(TEXT("$shooter"), Shooter);
    Json.ReplaceInline(TEXT("$weapon"), *(TEXT("weapon-instance:") + FString::ChrN(64, TEXT('b'))));
    Json.ReplaceInline(TEXT("$bearer"), *Shooters[1]->AsString());
    Json.ReplaceInline(TEXT("$target"), Target);
    TSharedPtr<FJsonObject> Payload;
    Boundary::FReadError Error;
    if (!Boundary::ParseObject(Json, Payload, Error)) { return false; }

    if (bReply)
    {
        const auto Attack = Payload->GetObjectField(TEXT("attack_context"));
        Attack->SetNumberField(TEXT("pool_index"), bDeep ? 1 : 0);
        Attack->SetNumberField(TEXT("attack_index"), ReplyAttack - 1);
        Attack->SetStringField(TEXT("attack_context_id"), FString::Printf(TEXT("%s:pool-%03d:attack-%03d"),
            *Sequence, bDeep ? 2 : 1, ReplyAttack));
    }
    const auto Die = Payload->GetObjectField(TEXT("save_die"));
    Die->SetNumberField(TEXT("value"), Face);
    Die->SetObjectField(TEXT("roll_state"), Roll);
    Die->SetObjectField(TEXT("attack_context"), MakeShared<FJsonObject>(*Payload->GetObjectField(TEXT("attack_context"))));
    Payload->GetObjectField(TEXT("allocation_context"))->SetArrayField(TEXT("alive_model_ids"), Members);
    Payload->GetObjectField(TEXT("allocation_group"))->SetArrayField(TEXT("model_ids"), Members);

    const FString Kind = TEXT("select_damage_allocation_model");
    TArray<TSharedPtr<FJsonValue>> Options, Ids;
    const TArray<int32> Order = bDeep ? TArray<int32>{1, 2, 0} : TArray<int32>{4, 2, 0, 3, 1};
    for (int32 I : Order)
    {
        const auto Choice = MakeShared<FJsonObject>();
        Choice->SetStringField(TEXT("submission_kind"), Kind);
        Choice->SetField(TEXT("selected_model_id"), Members[I]);
        const auto Row = MakeShared<FJsonObject>();
        Row->SetField(TEXT("option_id"), Members[I]);
        Row->SetField(TEXT("label"), Members[I]);
        Row->SetObjectField(TEXT("payload"), Choice);
        const auto Ref = MakeShared<FJsonObject>();
        Ref->SetStringField(TEXT("reference_kind"), TEXT("decision_option"));
        Ref->SetField(TEXT("reference_id"), Members[I]);
        Options.Add(MakeShared<FJsonValueObject>(Row));
        Refs.Add(MakeShared<FJsonValueObject>(Ref));
        Ids.Add(Members[I]);
    }
    Pending->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('9')));
    Pending->SetStringField(TEXT("decision_type"), Kind);
    Pending->SetArrayField(TEXT("options"), MoveTemp(Options));
    Pending->SetObjectField(TEXT("payload"), Payload);
    Payload->SetArrayField(TEXT("legal_model_ids"), Ids);
    const auto UI = Pending->GetObjectField(TEXT("interaction"));
    const auto Limits = UI->GetObjectField(TEXT("constraints"));
    Limits->SetArrayField(TEXT("candidate_option_ids"), Ids);
    Limits->SetArrayField(TEXT("entity_kinds"), {MakeShared<FJsonValueString>(TEXT("model"))});
    const auto Hints = UI->GetObjectField(TEXT("display_hints"));
    Hints->SetStringField(TEXT("confirm_label"), TEXT("Confirm Selection"));
    Hints->SetField(TEXT("decline_label"), MakeShared<FJsonValueNull>());
    const auto Variant = UI->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    Variant->SetStringField(TEXT("display_label"), TEXT("Confirm Selection"));
    for (const auto& Shape : {UI, Variant})
    {
        Shape->SetStringField(TEXT("interaction_kind"), TEXT("entity_selection"));
        Shape->SetArrayField(TEXT("required_inputs"), {MakeShared<FJsonValueString>(TEXT("selected_entities"))});
    }
    return true;
}

bool BuildScoutAllocationRequest(const TSharedPtr<FJsonObject>& View, TSharedPtr<FJsonObject>& Pending, int32 Face)
{
    TArray<TSharedPtr<FJsonValue>> Refs;
    return BuildRollRequest(Pending, Face, 0, false, false, false, View, nullptr) &&
        SetScoutAllocation(View, Pending, Face, EAllocationFixture::Overwatch, 1, Refs);
}

static bool BuildScoutAllocation(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face,
    EAllocationFixture Fixture, int32 ReplyAttack = 1)
{
    const bool bDeep = Fixture == EAllocationFixture::DeepStrikeReply;
    if (Fixture == EAllocationFixture::Reply || bDeep)
    {
        if (!LoadReplyDie(Test, Root, EReplyStep::Armour, Face, ReplyAttack,
            bDeep ? TEXT("army-alpha:deep-strike-unit") : nullptr)) { return false; }
    }
    else
    {
        const bool bInPhase = Fixture == EAllocationFixture::Opening;
        if (!LoadScoutReroll(Test, Root, Face, bInPhase ? 1 : 0, false, bInPhase)) { return false; }
    }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    TArray<TSharedPtr<FJsonValue>> Refs;
    if (!SetScoutAllocation(View, Pending, Face, Fixture, ReplyAttack, Refs)) { return false; }
    Root->SetNumberField(TEXT("session_revision"), 137);
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    Board->SetField(TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Board->SetArrayField(TEXT("legal_candidate_refs"), MoveTemp(Refs));
    return true;
}

bool LoadScoutAllocation(FAutomationTestBase& Test, TSharedPtr<FJsonObject>& Root, int32 Face)
{
    return BuildScoutAllocation(Test, Root, Face, EAllocationFixture::Overwatch);
}

static void SetDefenderWounds(const TSharedPtr<FJsonObject>& View, int32 Index, int32 Wounds)
{
    const auto Unit = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("army-beta:scout-redeploy-unit"));
    const FString Id = Unit->GetArrayField(TEXT("model_instance_ids"))[Index]->AsString();
    View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Id)->SetNumberField(TEXT("wounds_remaining"), Wounds);
    if (Wounds == 0)
    {
        // Keep the pose. A destroyed model must never become a selectable token.
        View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->
            GetObjectField(TEXT("models_by_id"))->GetObjectField(Id)->SetStringField(TEXT("state"), TEXT("destroyed"));
    }
}

// Neither unit's representative comes first in the offered order.
static bool ReplyRecipients(const FLiveCoreState& State, const TSharedPtr<FJsonObject>& Pending, bool bGeneric, int32 Count = 5)
{
    const auto& Options = Pending->GetArrayField(TEXT("options"));
    if (State.DecisionPresentation != ELiveCoreDecisionPresentation::FiniteOptions ||
        !State.RequestId.Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) ||
        Options.Num() != Count || State.Options.Num() != Options.Num() || State.ScoutAllocation || State.ShootingDie ||
        (bGeneric && (State.ShootingAllocation || State.CurrentShootingAllocation()))) { return false; }
    for (int32 I = 0; I < Options.Num(); ++I)
    {
        const auto Row = Options[I]->AsObject();
        const FString Id = Row->GetStringField(TEXT("option_id"));
        const FString Label = Row->GetStringField(TEXT("label"));
        if (!State.HasAvailableOption(Id) || !State.Options[I].Id.Equals(Id, ESearchCase::CaseSensitive) ||
            !State.Options[I].Label.Equals(Label, ESearchCase::CaseSensitive) ||
            (bGeneric && !State.FiniteOptionLabel(I).Equals(Label, ESearchCase::CaseSensitive))) { return false; }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingAllocation494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingAllocation494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingAllocation494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    struct FCase { EAllocationFixture Fixture; int32 Attack; };
    constexpr FCase Cases[] = {
        {EAllocationFixture::Reply, 1}, {EAllocationFixture::Reply, 2},
        {EAllocationFixture::DeepStrikeReply, 1}, {EAllocationFixture::DeepStrikeReply, 2}
    };
    for (const auto& Example : Cases)
    {
        const bool bDeep = Example.Fixture == EAllocationFixture::DeepStrikeReply;
        const int32 Count = bDeep ? 3 : 5;
        const int32 Attack = Example.Attack;
        TSharedPtr<FJsonObject> Root;
        if (!BuildScoutAllocation(*this, Root, Attack == 1 ? 1 : 6, Example.Fixture, Attack)) { return false; }
        const auto View = Root->GetObjectField(TEXT("projection"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        const auto Payload = Pending->GetObjectField(TEXT("payload"));
        const auto& Members = Payload->GetObjectField(TEXT("allocation_group"))->GetArrayField(TEXT("model_ids"));
        if (Attack == 2)
        {
            // An earlier save can advance the group while every defender is still intact.
            Payload->GetObjectField(TEXT("allocation_context"))->SetArrayField(TEXT("already_allocated_model_ids"), Members);
        }
        FLiveCoreState State;
        if (!TestTrue(TEXT("All issued recipients are available after both arrivals"),
            ReadReplyDie(Root, State, TEXT("player-a")) && ReplyRecipients(State, Pending, false, Count) &&
            State.Models.Num() == 14 && State.UnplacedModelCount == 0 && State.AcceptedActionCount == 0 &&
            State.CurrentShootingAllocation() && State.ShootingAllocation->Labels.Num() == Count &&
            State.ShootingAllocation->ModelIds.Num() == Count)) { return false; }
        const auto& Detail = *State.ShootingAllocation;
        TestEqualSensitive(TEXT("A chooses during B's shooting"), State.PlayerHeader(),
            FString(TEXT("PLAYER A   /   R2   /   TURN B   /   ACT A")));
        TestEqualSensitive(TEXT("Allocation title"), Detail.Title,
            FString(bDeep ? TEXT("Choose a Deep Strike model") : TEXT("Choose a defending Scout")));
        TestEqualSensitive(TEXT("Defending unit"), Detail.UnitName,
            FString(bDeep ? TEXT("CORE Deep Strike Unit") : TEXT("CORE Intercessor-like Infantry")));
        TestEqualSensitive(TEXT("Target identity"), Detail.UnitId,
            Payload->GetObjectField(TEXT("attack_context"))->GetStringField(TEXT("target_unit_instance_id")));
        TestTrue(TEXT("The current unit and coordinate units are clear"), Detail.Turn == State.BattleTurn &&
            Detail.GameId == TEXT("game-Test") && Detail.Summary.Contains(Detail.UnitName, ESearchCase::CaseSensitive) &&
            Detail.Summary.Contains(TEXT("inches")));
        TestEqualSensitive(TEXT("The first choice need not be the save representative"), State.Options[0].Id,
            Members[bDeep ? 1 : 4]->AsString());
        const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
            ->GetObjectField(TEXT("models_by_id"));
        for (int32 I = 0; I < State.Options.Num(); ++I)
        {
            const auto Issued = Pending->GetArrayField(TEXT("options"))[I]->AsObject();
            const FString Id = Issued->GetStringField(TEXT("option_id"));
            const auto Position = Models->GetObjectField(Id)->GetObjectField(TEXT("pose"))->GetObjectField(TEXT("position"));
            const FString Caption = FString::Printf(TEXT("X %.2f   Y %.2f   /   Wounds 2 of 2"),
                Position->GetNumberField(TEXT("x_inches")), Position->GetNumberField(TEXT("y_inches")));
            TestEqualSensitive(TEXT("Caption follows the issued model"), Detail.ModelIds[I], Id);
            TestEqualSensitive(TEXT("Defender coordinates and wounds"), Detail.Labels[I], Caption);
            TestEqualSensitive(TEXT("The finite button uses the caption"), State.FiniteOptionLabel(I), Caption);

            Boundary::FCommandEnvelope Envelope;
            Boundary::FReadError Error;
            const FString Command = FString::Printf(TEXT("allocate-%d-%d"), Attack, I);
            const FString Wire = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, Command,
                State.SessionRevision, State.RequestId, State.Options[I].Id);
            TestTrue(TEXT("The command sends only the selected issued ID for this request and revision"),
                Boundary::ReadCommandEnvelope(Wire, Envelope, Error, Boundary::EWireProfile::Contract49) &&
                Envelope.CommandId.Equals(Command, ESearchCase::CaseSensitive) &&
                Envelope.SessionId.Equals(Root->GetStringField(TEXT("session_id")), ESearchCase::CaseSensitive) &&
                Envelope.ExpectedSessionRevision == 137 && Envelope.RequestId &&
                Envelope.RequestId->Equals(Pending->GetStringField(TEXT("request_id")), ESearchCase::CaseSensitive) &&
                Envelope.SubmissionKind == TEXT("finite_option") &&
                Envelope.Json->GetObjectField(TEXT("submission"))->Values.Num() == 2 &&
                Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")).Equals(
                    Id, ESearchCase::CaseSensitive));
        }
        View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
        FLiveCoreState Waiting;
        TestTrue(TEXT("B waits without choices or A's captions"), ReadReplyDie(Root, Waiting, TEXT("player-b")) &&
            Waiting.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Waiting.Options.IsEmpty() &&
            !Waiting.ShootingAllocation && !Waiting.CurrentShootingAllocation() && Waiting.FiniteOptionLabel(0).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeepStrikeAllocation494Test,
    "Warhammer.LiveCore.Unit.Shooting.DeepStrikeAllocation494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreDeepStrikeAllocation494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    constexpr const TCHAR* Deep = TEXT("army-alpha:deep-strike-unit");
    constexpr const TCHAR* Scouts = TEXT("army-alpha:scout-redeploy-unit");
    TSharedPtr<FJsonObject> Root;
    if (!BuildScoutAllocation(*this, Root, 5, EAllocationFixture::DeepStrikeReply, 2)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Group = Payload->GetObjectField(TEXT("allocation_group"));
    const auto Attack = Payload->GetObjectField(TEXT("attack_context"));
    const auto Save = Payload->GetObjectField(TEXT("save_die"));
    const auto Copy = Save->GetObjectField(TEXT("attack_context"));
    const auto Spec = Save->GetObjectField(TEXT("roll_state"))->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Details = View->GetObjectField(TEXT("model_display_by_id"));
    const FString Scout = Units->GetObjectField(Scouts)->GetArrayField(TEXT("model_instance_ids"))[0]->AsString();
    const auto& Members = Group->GetArrayField(TEXT("model_ids"));
    const auto First = Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Token = Models->GetObjectField(First->GetStringField(TEXT("option_id")));
    FLiveCoreState State;
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-a")); };
    const auto Generic = [&]() { return Read() && ReplyRecipients(State, Pending, true, 3); };
    if (!TestTrue(TEXT("Deep Strike starts with three captions"), Read() && State.CurrentShootingAllocation())) { return false; }
    const auto Previous = State.ShootingAllocation;
    if (!TestTrue(TEXT("A fresh delivery restores the same choices"), Read() && State.CurrentShootingAllocation() &&
        State.ShootingAllocation != Previous && State.ShootingAllocation->Labels == Previous->Labels)) { return false; }
    State.PublicPoints->CommandA = 3;
    TestNull(TEXT("A changed CP balance retires the captions"), State.CurrentShootingAllocation());
    State.PublicPoints->CommandA = 4;
    State.PublicPoints->VictoryB = 1;
    TestNull(TEXT("A changed score retires the captions"), State.CurrentShootingAllocation());
    State.PublicPoints->VictoryB = 0;
    State.ShootingAllocation = Previous;
    TestNull(TEXT("A previous delivery cannot caption this request"), State.CurrentShootingAllocation());
    TestTrue(TEXT("49.3 keeps the issued options"), ReadReplyDie(Root, State, TEXT("player-a"),
        LiveCoreProtocol::ECoreProfile::Core493) && ReplyRecipients(State, Pending, true, 3));

    const auto Withhold = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key, const FString& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetStringField(Key, Value);
        TestTrue(Label, Generic());
        Row->SetField(Key, Saved);
    };
    Withhold(TEXT("Conflicting attack target"), Copy, TEXT("target_unit_instance_id"), Scouts);
    Withhold(TEXT("Conflicting save group"), Group, TEXT("target_unit_instance_id"), Scouts);
    Withhold(TEXT("Conflicting live context"), Payload->GetObjectField(TEXT("allocation_context")),
        TEXT("target_unit_instance_id"), Scouts);
    Withhold(TEXT("A Scout cannot represent Deep Strike"), Spec, TEXT("reason"),
        TEXT("armour save for ") + Scout + TEXT(" from ") + Attack->GetStringField(TEXT("attack_context_id")));
    Withhold(TEXT("The first button cannot select another model"), First->GetObjectField(TEXT("payload")),
        TEXT("selected_model_id"), Members[0]->AsString());
    Withhold(TEXT("The name belongs to another squad"), Units->GetObjectField(Deep),
        TEXT("unit_display_name"), TEXT("CORE Intercessor-like Infantry"));
    Withhold(TEXT("Another reserve method"), Token->GetObjectField(TEXT("state_context")),
        TEXT("reserve_kind"), TEXT("strategic_reserves"));
    Withhold(TEXT("Missing recipient"), Token, TEXT("state"), TEXT("destroyed"));
    Withhold(TEXT("Custom labels stay intact"), First, TEXT("label"), TEXT("Issued defender"));
    Details->GetObjectField(Scout)->SetNumberField(TEXT("wounds_remaining"), 1);
    TestTrue(TEXT("A wounded Scout leaves Deep Strike choices intact"), Read() && State.CurrentShootingAllocation());
    Details->GetObjectField(Members[0]->AsString())->SetNumberField(TEXT("wounds_remaining"), 1);
    TestTrue(TEXT("Inconsistent defender health leaves ordinary choices"), Generic());
    Details->GetObjectField(Members[0]->AsString())->SetNumberField(TEXT("wounds_remaining"), 2);

    // Change the whole witness. The target identity is independent of resolution order.
    const auto ChangePool = [&](int32 Pool)
    {
        const FString Id = FString::Printf(TEXT("%s:pool-%03d:attack-002"), *Attack->GetStringField(TEXT("sequence_id")), Pool + 1);
        for (const auto& Part : {Attack, Copy})
        {
            Part->SetNumberField(TEXT("pool_index"), Pool);
            Part->SetStringField(TEXT("attack_context_id"), Id);
        }
        Spec->SetStringField(TEXT("reason"), TEXT("armour save for ") + Members.Last()->AsString() + TEXT(" from ") + Id);
    };
    ChangePool(2);
    TestTrue(TEXT("A third pool retains ordinary options"), Generic());
    ChangePool(0);
    if (!TestTrue(TEXT("Deep Strike can also be pool one"), Read() && State.CurrentShootingAllocation())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    return TestTrue(TEXT("Dispatch retires the captions and choices"), !State.ShootingAllocation && State.Options.IsEmpty());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingAllocationScope494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingAllocationScope494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingAllocationScope494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!BuildScoutAllocation(*this, Root, 4, EAllocationFixture::Reply)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Attack = Payload->GetObjectField(TEXT("attack_context"));
    const auto Die = Payload->GetObjectField(TEXT("save_die"));
    const auto Copy = Die->GetObjectField(TEXT("attack_context"));
    const auto Roll = Die->GetObjectField(TEXT("roll_state"));
    const auto Group = Payload->GetObjectField(TEXT("allocation_group"));
    const auto Context = Payload->GetObjectField(TEXT("allocation_context"));
    const auto Members = Group->GetArrayField(TEXT("model_ids"));
    const auto First = Pending->GetArrayField(TEXT("options"))[0]->AsObject();
    const auto Field = View->GetObjectField(TEXT("battlefield_view"));
    const auto Models = Field->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Card = View->GetObjectField(TEXT("unit_display_by_id"))->GetObjectField(TEXT("army-alpha:scout-redeploy-unit"));
    FLiveCoreState State;
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-a")); };
    const auto Generic = [&]() { return Read() && ReplyRecipients(State, Pending, true); };
    if (!TestTrue(TEXT("Verified offer starts with captions"), Read() && State.CurrentShootingAllocation())) { return false; }
    FString Error;
    TestTrue(TEXT("The default profile preserves all original labels"),
        LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test")) &&
        ReplyRecipients(State, Pending, true));

    const auto Withhold = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Row, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value)
    {
        const auto Saved = Row->TryGetField(Key);
        Row->SetField(Key, Value);
        TestTrue(Label, Generic());
        Row->SetField(Key, Saved);
    };
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(Value); };
    const auto Num = [](double Value) { return MakeShared<FJsonValueNumber>(Value); };
    const auto Array = [](TArray<TSharedPtr<FJsonValue>> Values) { return MakeShared<FJsonValueArray>(MoveTemp(Values)); };
    Withhold(TEXT("Later round"), View, TEXT("battle_round"), Num(3));
    Withhold(TEXT("Wrong turn owner"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Withhold(TEXT("Missing public grants"), View->GetArrayField(TEXT("public_command_point_ledgers"))[0]->AsObject(),
        TEXT("transactions"), Array({}));
    Withhold(TEXT("A prior stratagem"), View, TEXT("public_stratagem_use_records"),
        Array({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    Withhold(TEXT("Another target in the saved attack"), Copy, TEXT("target_unit_instance_id"),
        Str(TEXT("army-alpha:deep-strike-unit")));
    Withhold(TEXT("Inconsistent save value"), Die, TEXT("value"), Num(5));
    Withhold(TEXT("Unrelated save representative"), Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec")),
        TEXT("reason"), MakeShared<FJsonValueString>(
            TEXT("armour save for unknown from ") + Attack->GetStringField(TEXT("attack_context_id"))));
    Withhold(TEXT("Rerolled save"), Roll, TEXT("rerolls"), Array({MakeShared<FJsonValueObject>(MakeShared<FJsonObject>())}));
    Withhold(TEXT("Invulnerable save profile"), Group, TEXT("invulnerable_save"), Num(4));
    Withhold(TEXT("Different wound profile"), Group, TEXT("wounds"), Num(3));
    Withhold(TEXT("Earlier allocation in the saved group"), Group, TEXT("already_allocated_model_ids"), Array(Members));
    Withhold(TEXT("Incomplete current group"), Context, TEXT("alive_model_ids"), Array({Members[0], Members[1]}));
    Withhold(TEXT("Current wound missing from the board"), Context, TEXT("wounded_model_ids"), Array({Members[1]}));
    Withhold(TEXT("Contradictory selected model"), First->GetObjectField(TEXT("payload")), TEXT("selected_model_id"), Members[0]);
    Withhold(TEXT("A custom label is never overwritten"), First, TEXT("label"), Str(TEXT("Issued choice")));
    Withhold(TEXT("Wrong board reference"), Field->GetObjectField(TEXT("interaction"))
        ->GetArrayField(TEXT("legal_candidate_refs"))[0]->AsObject(), TEXT("reference_id"), Members[0]);
    Withhold(TEXT("Different candidate order"), Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")),
        TEXT("candidate_option_ids"), Array(Members));
    Withhold(TEXT("Unverified unit name"), Card, TEXT("unit_display_name"), Str(TEXT("Other squad")));
    Withhold(TEXT("Wounded defender"), View->GetObjectField(TEXT("model_display_by_id"))->GetObjectField(Members[4]->AsString()),
        TEXT("wounds_remaining"), Num(1));
    const auto Pose = [&](int32 Index) { return Models->GetObjectField(Members[Index]->AsString())->GetObjectField(TEXT("pose")); };
    const auto Near = MakeShared<FJsonObject>(*Pose(0)->GetObjectField(TEXT("position")));
    Near->SetNumberField(TEXT("x_inches"), Near->GetNumberField(TEXT("x_inches")) + 0.001);
    Withhold(TEXT("Two positions round to the same label"), Pose(4), TEXT("position"), MakeShared<FJsonValueObject>(Near));
    for (const auto& Part : {Attack, Copy}) { Part->SetStringField(TEXT("weapon_profile_id"), TEXT("other")); }
    TestTrue(TEXT("A different weapon keeps its finite controls"), Generic());
    for (const auto& Part : {Attack, Copy}) { Part->SetStringField(TEXT("weapon_profile_id"), TEXT("core-bolt-rifle:standard")); }
    const FString Sequence = Copy->GetStringField(TEXT("sequence_id"));
    Copy->SetStringField(TEXT("sequence_id"), Sequence + TEXT("-other"));
    TestTrue(TEXT("Conflicting sequences still reach the existing strict reader"), Read() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedScoutAllocation &&
        State.Options.IsEmpty() && !State.ShootingAllocation && !State.ScoutAllocation);
    Copy->SetStringField(TEXT("sequence_id"), Sequence);
    TestTrue(TEXT("Restored copies restore the captions"), Read() && State.CurrentShootingAllocation());
    if (!BuildScoutAllocation(*this, Root, 4, EAllocationFixture::Reply, 3)) { return false; }
    return TestTrue(TEXT("A consistent third attack keeps ordinary labels"), Read() &&
        ReplyRecipients(State, Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_decision")), true));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreShootingAllocationRefresh494Test,
    "Warhammer.LiveCore.Unit.Shooting.ShootingAllocationRefresh494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreShootingAllocationRefresh494Test::RunTest(const FString&)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!BuildScoutAllocation(*this, Root, 3, EAllocationFixture::Reply)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    FLiveCoreState State;
    const auto Read = [&]() { return ReadReplyDie(Root, State, TEXT("player-a")) && State.CurrentShootingAllocation(); };
    if (!TestTrue(TEXT("Current allocation"), Read())) { return false; }
    const auto Previous = State.ShootingAllocation;
    const auto Revision = State.SessionRevision;
    if (!TestTrue(TEXT("Same-revision refresh replaces the allocation"), Read() &&
        State.SessionRevision == Revision && Previous != State.ShootingAllocation &&
        Previous->Turn != State.BattleTurn)) { return false; }
    const auto Hide = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, !Changed.CurrentShootingAllocation() &&
            Changed.FiniteOptionLabel(0).Equals(Changed.Options[0].Label, ESearchCase::CaseSensitive));
    };
    Hide(TEXT("Earlier delivery"), [&](auto& S) { S.ShootingAllocation = Previous; });
    Hide(TEXT("Changed session"), [](auto& S) { S.SessionId += TEXT("-other"); });
    Hide(TEXT("Changed viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Hide(TEXT("Changed request"), [](auto& S) { S.RequestId += TEXT("-other"); });
    Hide(TEXT("Changed revision"), [](auto& S) { ++S.SessionRevision; });
    Hide(TEXT("Changed projection"), [](auto& S) { ++S.ProjectionVersion; });
    Hide(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    Hide(TEXT("Busy"), [](auto& S) { S.bBusy = true; });
    Hide(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
    Hide(TEXT("Reconciliation required"), [](auto& S) { S.bCanReconcile = true; });
    Hide(TEXT("No current points"), [](auto& S) { S.PublicPoints.Reset(); });
    Hide(TEXT("Unavailable last model"), [](auto& S) { S.Options.Last().bAvailable = false; });
    Hide(TEXT("Issued labels changed"), [](auto& S) { S.Options.Last().Label += TEXT("-other"); });
    Hide(TEXT("Reordered rows"), [](auto& S) { S.Options.Swap(0, 1); });
    Hide(TEXT("One model absent"), [](auto& S) { S.Models.RemoveAt(0); });
    Hide(TEXT("A moved model"), [](auto& S) { S.Models[0].PositionInches.X += 1; });
    Hide(TEXT("Missing wounds"), [](auto& S) { S.Models[0].Wounds.Reset(); });
    Hide(TEXT("Changed defender health"), [](auto& S)
    {
        for (auto& Model : S.Models)
        {
            if (Model.Id == S.Options[0].Id) { Model.Wounds->Remaining = 1; }
        }
    });
    State.ShootingAllocation.Reset();
    TestTrue(TEXT("Captions are optional for every offered model"), ReplyRecipients(State, Pending, true));
    if (!Read()) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch retires the captions and options"), !State.ShootingAllocation && State.Options.IsEmpty());
    if (!Read()) { return false; }
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    return TestTrue(TEXT("Refresh retires the turn, captions and options"), !State.ShootingAllocation &&
        !State.CurrentShootingAllocation() && !State.BattleTurn && State.Options.IsEmpty());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutArmour494Test,
    "Warhammer.LiveCore.Unit.Shooting.ScoutArmour494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutArmour494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic defending die"), LoadScoutReroll(*this, Root, 2, 2, false, true))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Window = Payload->GetObjectField(TEXT("opportunity_window"));
    const auto Options = Pending->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&](const TCHAR* Player = TEXT("player-b"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Player, TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto Blocked = [&]()
    { return Read() && State.DecisionPresentation == Presentation::UnsupportedScoutArmour &&
        State.Options.IsEmpty() && !State.ScoutArmour && !State.OverwatchArmour; };
    if (!TestTrue(TEXT("B owns the armour choice during A's shooting"), Read() && State.ScoutArmour &&
        State.ScoutArmour->Die == 2 && State.ScoutArmour->Attack == 2 && State.ScoutArmour->Cost == 1 &&
        State.ScoutArmour->Revision == State.ProjectionRevision && State.Options.Num() == 2 &&
        !State.OverwatchArmour && !State.ScoutAttackRoll && !State.SaveRoll)) { return false; }
    TestEqualSensitive(TEXT("Defending unit"), State.ScoutArmour->TargetId, FString(TEXT("army-beta:scout-redeploy-unit")));
    TestEqualSensitive(TEXT("Keep"), State.FiniteOptionLabel(0), FString(TEXT("Keep die")));
    TestEqualSensitive(TEXT("Paid"), State.FiniteOptionLabel(1), FString(TEXT("Command Re-roll (1 CP)")));
    for (int32 I = 0; I < 2; ++I)
    {
        TestEqualSensitive(TEXT("Preserves issued option"), State.Options[I].Id, Options[I]->AsObject()->GetStringField(TEXT("option_id")));
        TestEqualSensitive(TEXT("Preserves issued label"), State.Options[I].Label, Options[I]->AsObject()->GetStringField(TEXT("label")));
    }
    State.ScoutArmour.Reset();
    TestTrue(TEXT("Lost binding hides both actions"), State.FiniteOptionLabel(0).IsEmpty() && State.FiniteOptionLabel(1).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits"), Read(TEXT("player-a")) && !State.ScoutArmour && State.Options.IsEmpty() &&
        State.DecisionPresentation == Presentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("Default adapter retains finite labels"), Read(TEXT("player-b"), ECoreProfile::Core493) &&
        !State.ScoutArmour && State.Options.Num() == 2 && State.FiniteOptionLabel(0) == State.Options[0].Label);
    Window->SetStringField(TEXT("acting_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B cannot take A's turn"), Blocked());
    Window->SetStringField(TEXT("acting_player_id"), TEXT("player-a"));
    const auto Use = Options[1]->AsObject()->GetObjectField(TEXT("payload"));
    const auto Definition = Use->GetObjectField(TEXT("catalog_record"))->GetObjectField(TEXT("definition"));
    Definition->SetNumberField(TEXT("command_point_cost"), 2);
    TestTrue(TEXT("Conflicting price"), Blocked());
    Definition->SetNumberField(TEXT("command_point_cost"), 1);
    const auto Trigger = Payload->GetObjectField(TEXT("stratagem_context"))->GetObjectField(TEXT("trigger_payload"));
    const auto Spec = Trigger->GetObjectField(TEXT("dice_roll_state"))->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"));
    const FString Reason = Spec->GetStringField(TEXT("reason"));
    Spec->SetStringField(TEXT("reason"), Reason.Replace(TEXT(" from attack-sequence:"), TEXT(" from out-of-phase-attack-sequence:")));
    TestTrue(TEXT("A changed trigger alone cannot turn the save into return fire"), Blocked());
    Spec->SetStringField(TEXT("reason"), Reason);
    FString ReturnFire = DeclarationWire(Root);
    ReturnFire.ReplaceInline(TEXT(" from attack-sequence:"), TEXT(" from out-of-phase-attack-sequence:"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("Corroborated response during Shooting keeps the original die options"),
        ReadProjection(ReturnFire, State.SessionId, State, Error, TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.ScoutArmour && State.Options.Num() == 2 &&
        State.FiniteOptionLabel(0) == State.Options[0].Label && State.FiniteOptionLabel(1) == State.Options[1].Label);
    Trigger->SetStringField(TEXT("affected_unit_instance_id"), TEXT("army-alpha:scout-redeploy-unit"));
    TestTrue(TEXT("A contradictory target cannot expose raw buttons"), Blocked());
    Trigger->SetStringField(TEXT("affected_unit_instance_id"), TEXT("army-beta:scout-redeploy-unit"));
    SetDefenderWounds(View, 3, 1);
    TestTrue(TEXT("A prior wound still permits the save"), Read() && State.ScoutArmour);
    SetDefenderWounds(View, 3, 0);
    TestTrue(TEXT("B rolls after a verified casualty"), Read() && State.ScoutArmour);
    SetDefenderWounds(View, 3, 1);
    TestTrue(TEXT("Positive wounds on a destroyed row"), Blocked());
    for (bool bWound : {false, true})
    {
        if (!LoadScoutReroll(*this, Root, 4, 2, bWound)) { return false; }
        SetDefenderWounds(Root->GetObjectField(TEXT("projection")), 0, 0);
        TestTrue(TEXT("A's later rifle still has issued hit and wound choices"), Read(TEXT("player-a")) &&
            State.ScoutAttackRoll && State.ScoutAttackRoll->bWound == bWound && !State.ScoutArmour && State.Options.Num() == 2);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreVolleyAllocation494Test,
    "Warhammer.LiveCore.Unit.Shooting.VolleyAllocation494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreVolleyAllocation494Test::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic in-phase allocation"), BuildScoutAllocation(*this, Root, 6, EAllocationFixture::Opening)))
    { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Group = Payload->GetObjectField(TEXT("allocation_group"));
    const auto Context = Payload->GetObjectField(TEXT("allocation_context"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto Limits = Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints"));
    const auto Members = Group->GetArrayField(TEXT("model_ids"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    FString Error;
    const auto Read = [&](const TCHAR* Player = TEXT("player-b"))
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Player, TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494); };
    const auto Blocked = [&]()
    { return Read() && State.DecisionPresentation == Presentation::UnsupportedScoutAllocation &&
        !State.ScoutAllocation && State.Options.IsEmpty(); };
    if (!TestTrue(TEXT("A high die still offers B all issued recipients"), Read() && State.ScoutAllocation &&
        State.ScoutAllocation->bInPhase && State.ScoutAllocation->Die == 6 && State.Options.Num() == 5 &&
        !State.OverwatchArmour && !State.ScoutArmour)) { return false; }
    TestEqualSensitive(TEXT("First issued recipient"), State.Options[0].Id, Members[4]->AsString());
    TestEqualSensitive(TEXT("B's board position"), State.FiniteOptionLabel(0), FString(TEXT("X 2.80   Y 15.20")));
    State.ScoutAllocation.Reset();
    TestTrue(TEXT("Orphaned allocation cannot expose the raw ID"), State.FiniteOptionLabel(0).IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A waits for allocation"), Read(TEXT("player-a")) && !State.ScoutAllocation &&
        State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty());
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    const auto Attack = Payload->GetObjectField(TEXT("attack_context"));
    const auto Copy = Payload->GetObjectField(TEXT("save_die"))->GetObjectField(TEXT("attack_context"));
    Attack->SetStringField(TEXT("weapon_profile_id"), TEXT("other"));
    TestTrue(TEXT("Contradictory weapons"), Blocked());
    Copy->SetStringField(TEXT("weapon_profile_id"), TEXT("other"));
    TestTrue(TEXT("Different weapon retains ordinary buttons"), Read() && !State.ScoutAllocation &&
        State.Options.Num() == 5 && State.FiniteOptionLabel(0) == State.Options[0].Id);
    for (const auto& Part : {Attack, Copy}) { Part->SetStringField(TEXT("weapon_profile_id"), TEXT("core-bolt-rifle:standard")); }
    for (const TCHAR* Key : {TEXT("attacking_unit_instance_id"), TEXT("target_unit_instance_id")})
    {
        const FString OriginalUnit = Attack->GetStringField(Key);
        for (const auto& Part : {Attack, Copy}) { Part->SetStringField(Key, TEXT("foreign-unit")); }
        TestTrue(TEXT("Mirrored unit cannot contradict bearer or recipients"), Blocked());
        for (const auto& Part : {Attack, Copy}) { Part->SetStringField(Key, OriginalUnit); }
        FString Wire = DeclarationWire(Root);
        Wire.ReplaceInline(*OriginalUnit, *(OriginalUnit + TEXT("-other")), ESearchCase::CaseSensitive);
        TestTrue(TEXT("An independently verified other squad keeps ordinary actions"),
            ReadProjection(Wire, State.SessionId, State, Error, TEXT("player-b"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
            !State.ScoutAllocation && State.Options.Num() == 5 && State.FiniteOptionLabel(0) == State.Options[0].Id);
    }
    View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    TestTrue(TEXT("Normal sequence during Movement"), Blocked());
    View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
    const FString Sequence = Attack->GetStringField(TEXT("sequence_id"));
    const FString AttackId = Attack->GetStringField(TEXT("attack_context_id"));
    for (const auto& Part : {Attack, Copy})
    { Part->SetStringField(TEXT("sequence_id"), TEXT("out-of-phase-") + Sequence); }
    TestTrue(TEXT("Mirrored return fire contradicts Normal attack ID"), Blocked());
    for (const auto& Part : {Attack, Copy})
    { Part->SetStringField(TEXT("attack_context_id"), TEXT("out-of-phase-") + AttackId); }
    TestTrue(TEXT("Mirrored return fire contradicts save reason"), Blocked());
    for (const auto& Part : {Attack, Copy})
    {
        Part->SetStringField(TEXT("sequence_id"), Sequence);
        Part->SetStringField(TEXT("attack_context_id"), AttackId);
    }
    TestTrue(TEXT("Restored Normal request"), Read() && State.ScoutAllocation && State.Options.Num() == 5);
    const auto First = Pending->GetArrayField(TEXT("options"))[0]->AsObject()->GetObjectField(TEXT("payload"));
    First->SetField(TEXT("selected_model_id"), Members[0]);
    TestTrue(TEXT("Mismatched recipient"), Blocked());
    First->SetField(TEXT("selected_model_id"), Members[4]);
    Context->SetArrayField(TEXT("already_allocated_model_ids"), Members);
    TestTrue(TEXT("Group allocation advances before the saved group changes"), Read() && State.ScoutAllocation);
    SetDefenderWounds(View, 0, 1);
    TestTrue(TEXT("Stale wounded snapshot"), Blocked());
    SetDefenderWounds(View, 0, 0);
    TestTrue(TEXT("Never offer a destroyed recipient"), Blocked());
    auto Alive = Members;
    Alive.RemoveAt(0);
    Context->SetArrayField(TEXT("alive_model_ids"), Alive);
    Context->SetArrayField(TEXT("already_allocated_model_ids"), Alive);
    Group->SetBoolField(TEXT("wounded"), true);
    Group->SetArrayField(TEXT("wounded_model_ids"), {Members[0]});
    Group->SetArrayField(TEXT("already_allocated_model_ids"), Members);
    const auto RemoveCasualty = [](const TSharedPtr<FJsonObject>& Row, const TCHAR* Key)
    {
        auto Values = Row->GetArrayField(Key);
        Values.RemoveAt(2); // The representative was third in the issued order.
        Row->SetArrayField(Key, MoveTemp(Values));
    };
    RemoveCasualty(Pending, TEXT("options"));
    RemoveCasualty(Payload, TEXT("legal_model_ids"));
    RemoveCasualty(Limits, TEXT("candidate_option_ids"));
    RemoveCasualty(Board, TEXT("legal_candidate_refs"));
    if (!TestTrue(TEXT("The earlier representative is absent from the four current choices"), Read() &&
        State.ScoutAllocation && State.ScoutAllocation->bInPhase && State.Options.Num() == 4)) { return false; }
    TestEqualSensitive(TEXT("Preserve the new third option"), State.Options[2].Id, Members[3]->AsString());
    TestEqualSensitive(TEXT("Current third option position"), State.FiniteOptionLabel(2), FString(TEXT("X 2.80   Y 17.00")));
    Context->SetArrayField(TEXT("already_allocated_model_ids"), Members);
    TestTrue(TEXT("A dead model cannot be in the current allocated set"), Blocked());
    Context->SetArrayField(TEXT("already_allocated_model_ids"), Alive);
    TestTrue(TEXT("A clean refresh restores verified choices"), Read() && State.ScoutAllocation);
    InvalidateDecisionPresentation(State);
    return TestTrue(TEXT("Invalidation removes defence"), !State.ScoutAllocation && !State.ScoutArmour && State.Options.IsEmpty());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutAllocationTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutAllocation494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutAllocationTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Scout allocation"), LoadScoutAllocation(*this, Root, 6))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Die = Payload->GetObjectField(TEXT("save_die"));
    const auto Roll = Die->GetObjectField(TEXT("roll_state"));
    const auto Board = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("interaction"));
    const auto& Options = Pending->GetArrayField(TEXT("options"));
    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](const TCHAR* Player = TEXT("player-a"), ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, Player, TEXT("game-Test"), nullptr, nullptr, Profile); };
    if (!TestTrue(TEXT("Six still offers all five choices"), Read() && State.ScoutAllocation && State.ScoutAllocation->Die == 6 &&
        State.ScoutAllocation->OriginalDie == 0 &&
        !State.OverwatchArmour && !State.SaveRoll && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
        State.Options.Num() == 5 && State.ScoutAllocation->Labels.Num() == 5)) { return false; }
    TestEqualSensitive(TEXT("Verified game"), State.ScoutAllocation->GameId, FString(TEXT("game-Test")));
    TestEqualSensitive(TEXT("Current request"), State.ScoutAllocation->RequestId, Pending->GetStringField(TEXT("request_id")));
    TestEqual(TEXT("Current revision"), State.ScoutAllocation->Revision, State.ProjectionRevision);
    const TCHAR* Expected[] = {TEXT("X 6.80   Y 52.80"), TEXT("X 5.00   Y 54.60"), TEXT("X 5.00   Y 51.00"),
        TEXT("X 6.80   Y 51.00"), TEXT("X 5.00   Y 52.80")};
    for (int32 I = 0; I < 5; ++I)
    {
        const FString Id = Options[I]->AsObject()->GetStringField(TEXT("option_id"));
        TestEqualSensitive(TEXT("Issued ID"), State.Options[I].Id, Id);
        TestEqualSensitive(TEXT("Original label"), State.Options[I].Label, Id);
        TestEqualSensitive(TEXT("Position of this exact model"), State.FiniteOptionLabel(I), FString(Expected[I]));
        TestTrue(TEXT("Immediately available"), State.Options[I].bAvailable);
    }
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-b"));
    TestTrue(TEXT("B waits"), Read(TEXT("player-b")) && !State.ScoutAllocation && State.Options.IsEmpty() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    View->SetStringField(TEXT("viewer_player_id"), TEXT("player-a"));
    const auto Generic = [&]()
    {
        return !State.ScoutAllocation && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 5 && State.Options[0].bAvailable &&
            State.FiniteOptionLabel(0).Equals(State.Options[0].Id, ESearchCase::CaseSensitive);
    };
    TestTrue(TEXT("Default profile stays generic"), Read(TEXT("player-a"), ECoreProfile::Core493) && Generic());
    const auto Context = Payload->GetObjectField(TEXT("allocation_context"));
    Context->SetField(TEXT("already_allocated_model_ids"), Context->TryGetField(TEXT("alive_model_ids")));
    TestTrue(TEXT("An already allocated group keeps its ordinary buttons"), Read() && Generic());
    Context->SetArrayField(TEXT("already_allocated_model_ids"), {});
    const auto Paid = View->GetArrayField(TEXT("public_stratagem_use_records"))[0]->AsObject();
    for (const auto& Row : {View, Paid}) { Row->SetNumberField(TEXT("battle_round"), 2); }
    TestTrue(TEXT("Another round keeps its ordinary buttons"), Read() && Generic());
    for (const auto& Row : {View, Paid}) { Row->SetNumberField(TEXT("battle_round"), 1); }
    for (const TCHAR* Part : {TEXT("army-alpha:scout-redeploy-unit"), TEXT("army-beta:scout-redeploy-unit"),
        TEXT("core-bolt-rifle:standard")})
    {
        FString Wire = DeclarationWire(Root);
        Wire.ReplaceInline(Part, *(FString(Part) + TEXT("-other")), ESearchCase::CaseSensitive);
        TestTrue(TEXT("Other squads and weapons keep their actions"),
            ReadProjection(Wire, State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
            Generic());
    }
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Obj->TryGetField(Key);
        Obj->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.ScoutAllocation && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedScoutAllocation);
        Obj->SetField(Key, Saved);
    };
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    const auto Second = Options[1]->AsObject()->TryGetField(TEXT("option_id"));
    Block(TEXT("Game"), Root, TEXT("game_id"), Other);
    Block(TEXT("Decision"), Pending, TEXT("decision_type"), Other);
    Block(TEXT("Board request"), Board, TEXT("request_id"), Other);
    Block(TEXT("Board model"), Board->GetArrayField(TEXT("legal_candidate_refs"))[0]->AsObject(), TEXT("reference_id"), Second);
    Block(TEXT("Payment"), Paid, TEXT("effects_resolved"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Current round disagrees with payment"), View, TEXT("battle_round"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Missing legal IDs"), Payload, TEXT("legal_model_ids"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Stale candidates"), Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")),
        TEXT("candidate_option_ids"), Context->TryGetField(TEXT("alive_model_ids")));
    Block(TEXT("Only one selection"), Pending->GetObjectField(TEXT("interaction"))->GetObjectField(TEXT("constraints")),
        TEXT("maximum_selections"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Wrong selected model"), Options[0]->AsObject()->GetObjectField(TEXT("payload")), TEXT("selected_model_id"), Second);
    Block(TEXT("Overwatch with Shooting phase"), View, TEXT("current_battle_phase"),
        MakeShared<FJsonValueString>(TEXT("shooting")));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("shooting"));
    FString Response = DeclarationWire(Root);
    Response.ReplaceInline(TEXT("core-bolt-rifle:standard"), TEXT("other-profile"), ESearchCase::CaseSensitive);
    TestTrue(TEXT("Other out-of-phase weapons during Shooting keep ordinary controls"),
        ReadProjection(Response, State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, ECoreProfile::Core494) &&
        Generic());
    View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
    Block(TEXT("Overwatch with Normal sequence in save"), Die->GetObjectField(TEXT("attack_context")), TEXT("sequence_id"),
        MakeShared<FJsonValueString>(TEXT("attack-sequence:other")));
    Block(TEXT("Mismatched attack"), Die->GetObjectField(TEXT("attack_context")), TEXT("weapon_profile_id"), Other);
    Block(TEXT("Group target"), Payload->GetObjectField(TEXT("allocation_group")), TEXT("target_unit_instance_id"), Other);
    Block(TEXT("Current total"), Roll, TEXT("current_total"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Die copy"), Die, TEXT("value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Representative"), Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec")), TEXT("reason"), Other);
    TestTrue(TEXT("Even a consistent seven is invalid"), LoadScoutAllocation(*this, Root, 7) && Read() &&
        State.Options.IsEmpty() && !State.ScoutAllocation &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedScoutAllocation);
    TestTrue(TEXT("Read a fresh low die"), LoadScoutAllocation(*this, Root, 1) && Read() &&
        State.ScoutAllocation && State.ScoutAllocation->Die == 1 && State.Options.Num() == 5);
    InvalidateProjectionPresentation(State);
    return TestTrue(TEXT("No stale options or allocation on refresh"),
        !State.ScoutAllocation && State.Options.IsEmpty() && State.AcceptedActionCount == 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreScoutRerollAllocationTest,
    "Warhammer.LiveCore.Unit.Shooting.ScoutRerollAllocation494", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreScoutRerollAllocationTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using namespace LiveCoreProtocol;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic paid Scout save"), LoadScoutAllocation(*this, Root, 2))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Die = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("save_die"));
    const auto Roll = Die->GetObjectField(TEXT("roll_state"));
    const auto Original = Roll->GetObjectField(TEXT("original_result"));
    const auto Replacement = MakeShared<FJsonObject>(*Original);
    const auto Spec = MakeShared<FJsonObject>(*Original->GetObjectField(TEXT("spec")));
    Spec->SetStringField(TEXT("roll_type"), TEXT("attack_sequence.save.armour.reroll"));
    Spec->SetStringField(TEXT("reason"), TEXT("Reroll selected dice for ") + Spec->GetStringField(TEXT("reason")));
    Replacement->SetObjectField(TEXT("spec"), Spec);
    Replacement->SetStringField(TEXT("roll_id"), TEXT("view-roll-") + FString::ChrN(64, TEXT('7')));
    const auto Entry = MakeShared<FJsonObject>();
    Entry->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('4')));
    Entry->SetStringField(TEXT("decision_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('5')));
    Entry->SetArrayField(TEXT("selected_indices"), {MakeShared<FJsonValueNumber>(0)});
    Entry->SetObjectField(TEXT("replacement_result"), Replacement);
    const auto Record = MakeShared<FJsonValueObject>(Entry);
    Roll->SetArrayField(TEXT("rerolls"), {Record});

    const auto Overwatch = View->GetArrayField(TEXT("public_stratagem_use_records"))[0];
    const auto Command = MakeShared<FJsonObject>(*Overwatch->AsObject());
    const FString Unit = TEXT("army-alpha:scout-redeploy-unit");
    Command->SetStringField(TEXT("player_id"), TEXT("player-a"));
    Command->SetStringField(TEXT("stratagem_id"), TEXT("command-reroll"));
    Command->SetStringField(TEXT("handler_id"), TEXT("core:command-reroll"));
    Command->SetStringField(TEXT("source_id"), TEXT("gw-11e-core-stratagems:core:command-reroll"));
    Command->SetStringField(TEXT("selected_option_id"), TEXT("use-stratagem:command-reroll:target:") + Unit);
    Command->SetStringField(TEXT("request_id"), TEXT("view-request-") + FString::ChrN(64, TEXT('1')));
    Command->SetStringField(TEXT("result_id"), TEXT("view-result-") + FString::ChrN(64, TEXT('2')));
    Command->SetStringField(TEXT("timing_window_id"), TEXT("view-window-") + FString::ChrN(64, TEXT('3')));
    Command->SetStringField(TEXT("use_id"), TEXT("Use.2"));
    Command->SetStringField(TEXT("command_point_transaction_id"), TEXT("Debit.2"));
    const auto Target = MakeShared<FJsonObject>(*Command->GetObjectField(TEXT("target_binding")));
    Target->SetStringField(TEXT("target_player_id"), TEXT("player-a"));
    Target->SetStringField(TEXT("target_unit_instance_id"), Unit);
    Command->SetObjectField(TEXT("target_binding"), Target);
    for (const TCHAR* Key : {TEXT("affected_unit_instance_ids"), TEXT("targeted_unit_instance_ids")})
    { Command->SetArrayField(Key, {MakeShared<FJsonValueString>(Unit)}); }
    const auto Use = MakeShared<FJsonValueObject>(Command);
    View->SetArrayField(TEXT("public_stratagem_use_records"), {Use, Overwatch});
    TSharedPtr<FJsonObject> A, B;
    for (const auto& Row : View->GetArrayField(TEXT("public_command_point_ledgers")))
    {
        if (Row->AsObject()->GetStringField(TEXT("player_id")) == TEXT("player-a")) { A = Row->AsObject(); }
        else { B = Row->AsObject(); }
    }
    if (!TestTrue(TEXT("Both ledgers"), A && B)) { return false; }
    const auto DebitB = B->GetArrayField(TEXT("transactions")).Last()->AsObject();
    const auto DebitA = MakeShared<FJsonObject>(*DebitB);
    DebitA->SetStringField(TEXT("player_id"), TEXT("player-a"));
    DebitA->SetStringField(TEXT("transaction_id"), TEXT("Debit.2"));
    DebitA->SetStringField(TEXT("source_id"), TEXT("Use.2"));
    A->SetNumberField(TEXT("command_points"), 0);
    A->SetArrayField(TEXT("transactions"), {MakeShared<FJsonValueObject>(DebitA)});

    FLiveCoreState State;
    State.SessionId = Root->GetStringField(TEXT("session_id"));
    State.bHasSession = true;
    FString Error;
    const auto Read = [&](ECoreProfile Profile = ECoreProfile::Core494)
    { return ReadProjection(DeclarationWire(Root), State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test"), nullptr, nullptr, Profile); };
    const auto Bound = [&](int32 Face)
    {
        return Read() && State.ScoutAllocation && State.ScoutAllocation->OriginalDie == 2 && State.ScoutAllocation->Die == Face &&
            State.Options.Num() == 5 && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.FiniteOptionLabel(0).Equals(TEXT("X 6.80   Y 52.80"), ESearchCase::CaseSensitive);
    };
    TestTrue(TEXT("Same face still records the replacement"), Bound(2));
    Roll->SetArrayField(TEXT("rerolls"), {});
    TestTrue(TEXT("Another untouched die sorts first after payment"), Read() && !State.ScoutAllocation &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 5 &&
        State.FiniteOptionLabel(0).Equals(State.Options[0].Id, ESearchCase::CaseSensitive));
    Roll->SetArrayField(TEXT("rerolls"), {Record});
    View->SetArrayField(TEXT("public_stratagem_use_records"), {Overwatch, Use});
    Replacement->SetNumberField(TEXT("total"), 5);
    Replacement->SetArrayField(TEXT("values"), {MakeShared<FJsonValueNumber>(5)});
    Die->SetNumberField(TEXT("value"), 5);
    Roll->SetNumberField(TEXT("current_total"), 5);
    Roll->SetField(TEXT("current_values"), Replacement->TryGetField(TEXT("values")));
    TestTrue(TEXT("Uses in the other order, different face"), Bound(5));
    TestTrue(TEXT("Default stays generic"), Read(ECoreProfile::Core493) && !State.ScoutAllocation && State.Options.Num() == 5);
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const TSharedPtr<FJsonValue>& Bad)
    {
        const auto Saved = Obj->TryGetField(Key);
        Obj->SetField(Key, Bad);
        TestTrue(Label, Read() && !State.ScoutAllocation && State.Options.IsEmpty() &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::UnsupportedScoutAllocation);
        Obj->SetField(Key, Saved);
    };
    const auto Other = MakeShared<FJsonValueString>(TEXT("other"));
    const auto One = MakeShared<FJsonValueNumber>(1);
    Block(TEXT("Original total"), Original, TEXT("total"), One);
    Block(TEXT("Replacement total"), Replacement, TEXT("total"), One);
    Block(TEXT("Replacement identity"), Replacement, TEXT("roll_id"), Original->TryGetField(TEXT("roll_id")));
    Block(TEXT("Replacement reason"), Spec, TEXT("reason"), Other);
    Block(TEXT("Replacement kind"), Spec, TEXT("roll_type"), Other);
    Block(TEXT("Current face"), Roll, TEXT("current_values"), Original->TryGetField(TEXT("values")));
    Block(TEXT("Wrong index"), Entry, TEXT("selected_indices"), Original->TryGetField(TEXT("values")));
    Block(TEXT("Wrong automatic request"), Entry, TEXT("request_id"), Pending->TryGetField(TEXT("request_id")));
    Block(TEXT("Wrong automatic result"), Entry, TEXT("decision_id"), Command->TryGetField(TEXT("result_id")));
    Block(TEXT("Stale window"), Command, TEXT("timing_window_id"), Overwatch->AsObject()->TryGetField(TEXT("timing_window_id")));
    Block(TEXT("Wrong target"), Target, TEXT("target_unit_instance_id"), Other);
    Block(TEXT("Wrong price"), Command, TEXT("command_point_cost"), MakeShared<FJsonValueNumber>(0));
    Block(TEXT("Unresolved Overwatch"), Overwatch->AsObject(), TEXT("effects_resolved"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("A has not spent"), A, TEXT("command_points"), One);
    Block(TEXT("B has not spent"), B, TEXT("command_points"), One);
    Block(TEXT("Missing link to A's payment"), DebitA, TEXT("source_id"), Other);
    Block(TEXT("Missing link to B's payment"), DebitB, TEXT("transaction_id"), Other);
    Block(TEXT("Repeated replacement"), Roll, TEXT("rerolls"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Record, Record}));
    Block(TEXT("Missing replacement"), Roll, TEXT("rerolls"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{}));
    Block(TEXT("Missing use"), View, TEXT("public_stratagem_use_records"), MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Overwatch}));
    return TestTrue(TEXT("Restore the current paid allocation"), Bound(5));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerRifleTest,
    "Warhammer.LiveCore.Unit.Shooting.RangerRifle", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreRangerRifleTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic squad declaration"), LoadRangerRifle(Root))) { return false; }
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Test");
    FString Error;
    const auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root),
        State.SessionId, State, Error, TEXT("player-a"), TEXT("game-Test")); };
    if (!TestTrue(TEXT("Ten physical copies and one legal rifle"), Read() && State.Shooting &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Shooting && State.Options.IsEmpty() &&
        State.Shooting->bRangerRifle && State.Shooting->Weapons.Num() == 10 && State.Shooting->EligibleCount == 1 &&
        State.Shooting->EligibleIndex == 7)) { return false; }
    const auto Offer = State.Shooting;
    TestEqualSensitive(TEXT("Eligible observer"), Offer->AttackerModelId, FString(TEXT("Ranger.4")));
    TestEqualSensitive(TEXT("Legal copy identifies its model"), Offer->WeaponLabel(7), FString(TEXT("Ranger.4\n8. Long rifle")));
    TestEqualSensitive(TEXT("Unavailable copy identifies a different model"), Offer->WeaponLabel(1),
        FString(TEXT("Ranger.1\n2. Long rifle")));
    FLiveCoreShootingReview Review;
    TestTrue(TEXT("Cannot review an unavailable rifle"), !Review.Begin(Offer, {1}));
    TestTrue(TEXT("Cannot review a pistol"), !Review.Begin(Offer, {6}));
    TestTrue(TEXT("Review only the eligible copy"), Review.Begin(Offer, {7}) && Review.Matches(Offer) &&
        !Review.Holding() && Review.Includes(7) && !Review.Includes(0) && !Review.Begin(Offer, {}));
    Review.Cancel();
    TestFalse(TEXT("Cancel drops the binding"), Review.Matches(Offer) || Review.Includes(7));
    TestTrue(TEXT("Hold fire has a separate review"), Review.Begin(Offer, {}, ELiveCoreShootingChoice::HoldFire) &&
        Review.Holding() && !Review.Includes(7));
    Review.Cancel();
    TestTrue(TEXT("Review again"), Review.Begin(Offer, {7}) && !Review.Holding());
    const FString Id = TEXT("Rifle-Test.1");
    const FString Body = LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id, {7});
    TestEqualSensitive(TEXT("The single-copy shortcut agrees"), Body, LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id));
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ParseError;
    if (!TestTrue(TEXT("Ordinary command envelope"), Boundary::ReadCommandEnvelope(Body, Envelope, ParseError,
        Boundary::EWireProfile::Contract49))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
    if (!TestTrue(TEXT("One declaration"), Rows.Num() == 1 && Rows[0]->Type == EJson::Object)) { return false; }
    const auto Row = Rows[0]->AsObject();
    TestEqualSensitive(TEXT("Model"), Row->GetStringField(TEXT("attacker_model_instance_id")), FString(TEXT("Ranger.4")));
    TestEqualSensitive(TEXT("Copy"), Row->GetStringField(TEXT("weapon_instance_id")), FString(TEXT("Physical.8")));
    TestEqualSensitive(TEXT("Profile"), Row->GetStringField(TEXT("weapon_profile_id")), FString(TEXT("000000592:long-rifle:standard")));
    TestEqualSensitive(TEXT("Target"), Row->GetStringField(TEXT("target_unit_instance_id")), FString(TEXT("Unit-B")));
    TestTrue(TEXT("Unavailable, mixed and empty selections blocked"),
        LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id, {1}).IsEmpty() &&
        LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id, {7, 9}).IsEmpty() &&
        LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id, {}).IsEmpty());
    TestTrue(TEXT("Same-revision refresh invalidates the review"), Read() && State.Shooting &&
        !Review.Matches(State.Shooting) && LiveCoreProtocol::MakeShootingCommand(State, *Offer, Id, {7}).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreRangerRifleScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.RangerRifleScope", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreRangerRifleScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic squad declaration"), LoadRangerRifle(Root))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Units = View->GetObjectField(TEXT("unit_display_by_id"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))
        ->GetObjectField(TEXT("models_by_id"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Legal = Candidates[2]->AsObject();
    const auto Other = Candidates[0]->AsObject();
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Test");
    FString Error;
    const auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId,
        State, Error, TEXT("player-a"), TEXT("game-Test")); };
    const auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        TSharedPtr<FJsonValue> Value)
    {
        const auto Saved = Object->TryGetField(Key);
        Object->SetField(Key, Value);
        TestTrue(Label, Read() && !State.Shooting && State.DecisionPresentation ==
            ELiveCoreDecisionPresentation::ParameterizedUnsupported && State.Options.IsEmpty());
        if (Saved) { Object->SetField(Key, Saved); } else { Object->RemoveField(Key); }
    };
    const auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    const auto Ranger = Models->GetObjectField(TEXT("Ranger.1"));
    Block(TEXT("Unknown squad"), Units->GetObjectField(TEXT("Unit-A")), TEXT("datasheet_id"), Str(TEXT("other")));
    Block(TEXT("Other target"), Units->GetObjectField(TEXT("Unit-B")), TEXT("datasheet_id"), Str(TEXT("other")));
    Block(TEXT("Undisclosed squad"), Units->GetObjectField(TEXT("Unit-A")), TEXT("visible_status"), Str(TEXT("hidden")));
    Block(TEXT("Unplaced member"), Ranger, TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Attached member"), Ranger, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Split member"), Ranger, TEXT("split_origin"), Str(TEXT("other")));
    Block(TEXT("Wrong owner"), Ranger, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Foreign copy"), Weapons[0]->AsObject(), TEXT("model_instance_id"), Str(TEXT("Model-B")));
    Block(TEXT("Duplicate physical copy"), Weapons[0]->AsObject(), TEXT("weapon_instance_id"), Str(TEXT("Physical.8")));
    Block(TEXT("Case drift on unavailable member"), Weapons[0]->AsObject(), TEXT("model_instance_id"), Str(TEXT("ranger.1")));
    Block(TEXT("Two pistols on one member"), Weapons[0]->AsObject(), TEXT("model_instance_id"), Str(TEXT("Ranger.5")));
    Block(TEXT("Only the bound owner can fire"), Legal, TEXT("observer_model_id"), Str(TEXT("Ranger.5")));
    Block(TEXT("Unsupported hit modifier"), Legal, TEXT("hit_roll_modifier"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Witness refers to another member"), Legal->GetObjectField(TEXT("line_of_sight_witness")),
        TEXT("observer_model_id"), Str(TEXT("Ranger.1")));
    Block(TEXT("Unavailable row with a witness"), Other, TEXT("line_of_sight_witness"), Legal->TryGetField(TEXT("line_of_sight_witness")));
    Block(TEXT("Unavailable row with an observer"), Other, TEXT("observer_model_id"), Str(TEXT("Ranger.5")));
    Block(TEXT("Unavailable copy has other reason"), Other, TEXT("violation_code"), Str(TEXT("not_visible")));
    Block(TEXT("Unavailable copy claims range"), Other, TEXT("target_in_range_model_ids"), Legal->TryGetField(TEXT("target_in_range_model_ids")));
    const auto Second = MakeShared<FJsonObject>(*Legal);
    Second->SetStringField(TEXT("observer_model_id"), TEXT("Ranger.5"));
    const auto Witness = MakeShared<FJsonObject>(*Legal->GetObjectField(TEXT("line_of_sight_witness")));
    Witness->SetStringField(TEXT("observer_model_id"), TEXT("Ranger.5"));
    Second->SetObjectField(TEXT("line_of_sight_witness"), Witness);
    for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_ability_selection_context")})
    { Second->SetField(Key, Other->TryGetField(Key)); }
    auto Twice = Candidates;
    Twice[0] = MakeShared<FJsonValueObject>(Second);
    Block(TEXT("Two eligible rifles are out of scope"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(Twice));
    TestTrue(TEXT("Unmodified control still available"), Read() && State.Shooting && State.Shooting->bRangerRifle);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeclarationOfferTest,
    "Warhammer.LiveCore.Unit.Shooting.DeclarationOffer", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreDeclarationOfferTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal declaration"), LoadDeclaration(Root))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Shooter = Models->GetObjectField(TEXT("Model-A"));
    const auto Target = Models->GetObjectField(TEXT("Model-B"));
    const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Weapon = Weapons[1]->AsObject();
    const auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    const auto Legal = Candidates[0]->AsObject();
    const auto Unavailable = Candidates[1]->AsObject();
    const auto Context = Legal->GetObjectField(TEXT("weapon_ability_selection_context"));
    const auto TargetProfile = Context->GetArrayField(TEXT("target_profiles"))[0]->AsObject();
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    State.bHasSession = true;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test")); };
    if (!TestTrue(TEXT("One Normal target and two weapon rows"), Read() &&
        State.DecisionPresentation == Presentation::Shooting && State.Options.IsEmpty() && State.Shooting &&
        State.Shooting->Weapons.Num() == 2 && State.Shooting->EligibleCount == 1 &&
        State.Shooting->EligibleIndex == 1)) { return false; }
    const auto Original = State.Shooting;
    const auto& Shot = Original->Weapons[Original->EligibleIndex];
    const auto& Other = Original->Weapons[1 - Original->EligibleIndex];
    TestEqualSensitive(TEXT("Matched by physical copy"), Shot.WeaponId, FString(TEXT("Copy.23")));
    TestEqualSensitive(TEXT("Profile identity"), Shot.ProfileId, FString(TEXT("Profile-L")));
    TestEqualSensitive(TEXT("Wargear identity"), Shot.WargearId, FString(TEXT("Gear-L")));
    TestEqualSensitive(TEXT("Issued weapon name"), Shot.WeaponName, FString(TEXT("Long cannon")));
    TestEqualSensitive(TEXT("Visible target"), Original->TargetModelId, FString(TEXT("Model-B")));
    TestEqualSensitive(TEXT("Unavailable copy"), Other.WeaponId, FString(TEXT("Copy.12")));
    TestTrue(TEXT("Only the unavailable row carries Core's reason"), Shot.UnavailableReason.IsEmpty() &&
        Other.UnavailableReason.Contains(TEXT("out_of_range"), ESearchCase::CaseSensitive));
    TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId,
        State, Error, TEXT("player-b"), TEXT("game-Test")));
    Root->SetNumberField(TEXT("session_revision"), 86);
    TestFalse(TEXT("Older projection"), Read());
    TestTrue(TEXT("Failed reads are atomic"), State.Shooting == Original && State.SessionRevision == 87);
    Root->SetNumberField(TEXT("session_revision"), 87);

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value, Presentation Expected = Presentation::ParameterizedUnsupported)
    {
        const auto Saved = Object->TryGetField(Key);
        if (Value) { Object->SetField(Key, Value); } else { Object->RemoveField(Key); }
        TestTrue(Label, Read() && State.DecisionPresentation == Expected && !State.Shooting &&
            State.Options.IsEmpty() && !State.Deployment.IsSet() && !State.Overwatch);
        if (Saved) { Object->SetField(Key, Saved); } else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto List = [&](const TCHAR* Value) { return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(Value)}); };
    Block(TEXT("Different turn"), View, TEXT("active_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Other actor"), Pending, TEXT("actor_id"), Str(TEXT("player-b")), Presentation::OtherActor);
    Block(TEXT("Hidden request"), Pending, TEXT("decision_type"), Str(TEXT("hidden_decision")), Presentation::Hidden);
    TestTrue(TEXT("Hidden request clears identity"), State.RequestId.IsEmpty());
    Block(TEXT("Finite flag cannot create a submit button"), Pending, TEXT("is_parameterized"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Other phase"), View, TEXT("current_battle_phase"), Str(TEXT("movement")));
    Block(TEXT("Round drift"), Proposal, TEXT("battle_round"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Game drift"), Proposal, TEXT("game_id"), Str(TEXT("game-test")));
    Block(TEXT("Actor drift"), Proposal, TEXT("actor_id"), Str(TEXT("player-b")));
    Block(TEXT("Request drift"), Proposal, TEXT("request_id"), Str(TEXT("viewer-a:Declare.7")));
    Block(TEXT("Self-referential source"), Proposal, TEXT("source_decision_request_id"), Str(TEXT("viewer-A:Declare.7")));
    Block(TEXT("Missing source result"), Proposal, TEXT("source_decision_result_id"), nullptr);
    Block(TEXT("Missing ruleset identity"), Proposal, TEXT("ruleset_descriptor_hash"), Str(TEXT("")));
    const auto Conflict = MakeShared<FJsonObject>(*Proposal);
    Conflict->SetStringField(TEXT("source_decision_result_id"), TEXT("result.4"));
    Block(TEXT("Conflicting proposal copies"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Conflict));
    Block(TEXT("Selected unit drift"), Interaction, TEXT("selected_entity_ids"), List(TEXT("unit-A")));
    Block(TEXT("Wrong input kinds"), Interaction, TEXT("required_inputs"), List(TEXT("weapon_allocations")));
    Block(TEXT("Wrong submission variant"), Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("variant_id"), Str(TEXT("melee_declaration")));
    Block(TEXT("Wrong submission option"), Pending->GetArrayField(TEXT("options"))[0]->AsObject(), TEXT("option_id"), Str(TEXT("other")));
    Block(TEXT("Overwatch"), Proposal, TEXT("selected_shooting_type"), Str(TEXT("snap")));
    Block(TEXT("Out-of-phase context"), Payload, TEXT("request_context"), MakeShared<FJsonValueObject>(MakeShared<FJsonObject>()));
    Block(TEXT("Nested proposal choice"), Payload, TEXT("nested_interaction_requests"), List(TEXT("choice")));
    Block(TEXT("Nested projection choice"), View, TEXT("nested_interaction_requests"), List(TEXT("choice")));
    Block(TEXT("Firing Deck"), Proposal, TEXT("firing_deck_value"), MakeShared<FJsonValueNumber>(1));
    Block(TEXT("Selection limits"), Proposal, TEXT("shooting_weapon_selection_limits"), List(TEXT("limit")));
    Block(TEXT("Targetless variant"), Proposal, TEXT("targetless_weapon_candidates"), List(TEXT("choice")));
    Block(TEXT("Foreign shooter"), Shooter, TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Friendly target"), Target, TEXT("owner_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Unplaced attacker"), Shooter, TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Unplaced target"), Target, TEXT("state"), Str(TEXT("reserves")));
    Block(TEXT("Attached target"), Target, TEXT("rules_unit_instance_id"), Str(TEXT("other")));
    Block(TEXT("Split shooter"), Shooter, TEXT("split_origin"), Str(TEXT("split")));
    const auto Additional = MakeShared<FJsonObject>(*Target);
    Additional->SetStringField(TEXT("model_instance_id"), TEXT("Model-C"));
    Block(TEXT("Multiple target models"), Models, TEXT("Model-C"), MakeShared<FJsonValueObject>(Additional));
    Block(TEXT("Foreign copy owner"), Weapon, TEXT("model_instance_id"), Str(TEXT("Model-B")));
    Block(TEXT("Duplicate copy"), Weapon, TEXT("weapon_instance_id"), Str(TEXT("Copy.12")));
    Block(TEXT("Missing wargear"), Weapon, TEXT("wargear_id"), nullptr);
    Block(TEXT("Profile mismatch"), Weapon->GetObjectField(TEXT("weapon_profile")), TEXT("profile_id"), Str(TEXT("Profile-S")));
    const auto Witness = Legal->GetObjectField(TEXT("line_of_sight_witness"));
    Block(TEXT("Missing visibility witness"), Legal, TEXT("line_of_sight_witness"), nullptr);
    Block(TEXT("Null visibility witness"), Legal, TEXT("line_of_sight_witness"), MakeShared<FJsonValueNull>());
    Block(TEXT("Stale witness"), Witness, TEXT("los_cache_key"), Str(TEXT("Visible.41")));
    Block(TEXT("Wrong witness ruleset"), Witness, TEXT("ruleset_descriptor_hash"), Str(TEXT("rules-test")));
    Block(TEXT("Wrong witness observer"), Witness, TEXT("observer_model_id"), Str(TEXT("model-A")));
    Block(TEXT("Wrong witness target"), Witness, TEXT("target_model_ids"), List(TEXT("Model-C")));
    Block(TEXT("Wrong witness visibility"), Witness, TEXT("visible_model_ids"), List(TEXT("Model-C")));
    Block(TEXT("Hidden unit"), Witness, TEXT("unit_visible"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Conflicting full visibility"), Witness, TEXT("unit_fully_visible"), MakeShared<FJsonValueBoolean>(false));
    const auto Record = Witness->GetArrayField(TEXT("model_records"))[0]->AsObject();
    Block(TEXT("Wrong witness member"), Record, TEXT("target_model_id"), Str(TEXT("model-B")));
    Block(TEXT("Hidden member"), Record, TEXT("model_visible"), MakeShared<FJsonValueBoolean>(false));
    const auto Evidence = Record->GetObjectField(TEXT("evidence"));
    Block(TEXT("Absent evidence"), Record, TEXT("evidence"), nullptr);
    Block(TEXT("Evidence contradicts member"), Evidence, TEXT("model_visible"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Evidence contradicts full visibility"), Evidence, TEXT("model_fully_visible"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Wrong observer"), Legal, TEXT("observer_model_id"), Str(TEXT("model-A")));
    Block(TEXT("Other unit"), Legal, TEXT("target_unit_instance_id"), Str(TEXT("Unit-C")));
    Block(TEXT("Visible model mismatch"), Legal, TEXT("target_visible_model_ids"), List(TEXT("Model-C")));
    Block(TEXT("In-range model mismatch"), Legal, TEXT("target_in_range_model_ids"), List(TEXT("Model-C")));
    Block(TEXT("Wrong legal type"), Legal, TEXT("shooting_types"), List(TEXT("indirect")));
    Block(TEXT("Contradictory legality"), Legal, TEXT("is_legal"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Inconsistent visibility"), Legal, TEXT("visibility_cache_key"), Str(TEXT("visible.42")));
    Block(TEXT("Stale unavailable row"), Unavailable, TEXT("visibility_cache_key"), Str(TEXT("Visible.41")));
    Block(TEXT("Unavailable copy mismatch"), Unavailable, TEXT("weapon_instance_id"), Str(TEXT("Copy.23")));
    Block(TEXT("Case-sensitive copy identity"), Legal, TEXT("weapon_instance_id"), Str(TEXT("copy.23")));
    Block(TEXT("Missing reason"), Unavailable, TEXT("violation_code"), MakeShared<FJsonValueNull>());
    Block(TEXT("Profile mismatch on legal copy"), Legal, TEXT("weapon_profile_id"), Str(TEXT("profile-L")));
    Block(TEXT("Unresolved ability"), Legal, TEXT("required_weapon_ability_selections"), List(TEXT("ability")));
    Block(TEXT("Selection copy drift"), Context, TEXT("weapon_instance_id"), Str(TEXT("Copy.12")));
    Block(TEXT("Selection request drift"), Context, TEXT("source_request_id"), Str(TEXT("viewer-A:Select.4")));
    Block(TEXT("Selection target drift"), TargetProfile, TEXT("target_unit_instance_id"), Str(TEXT("Unit-C")));
    Block(TEXT("Conflicting weapon name"), TargetProfile->GetObjectField(TEXT("weapon_profile")), TEXT("name"), Str(TEXT("Other")));
    Block(TEXT("Selection profile drift"), TargetProfile->GetObjectField(TEXT("weapon_profile")), TEXT("profile_id"), Str(TEXT("Profile-S")));
    Block(TEXT("Missing candidate"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{Candidates[0]}));
    const auto NoShot = MakeShared<FJsonObject>(*Unavailable);
    for (const TCHAR* Key : {TEXT("weapon_instance_id"), TEXT("weapon_profile_id"), TEXT("weapon_ability_selection_context")})
    { NoShot->SetField(Key, Legal->TryGetField(Key)); }
    Block(TEXT("No available weapon"), Proposal, TEXT("target_candidates"), MakeShared<FJsonValueArray>(
        TArray<TSharedPtr<FJsonValue>>{MakeShared<FJsonValueObject>(NoShot), Candidates[1]}));
    TestTrue(TEXT("The original offer still parses"), Read() && State.Shooting);
    Witness->SetBoolField(TEXT("unit_fully_visible"), false);
    Witness->SetArrayField(TEXT("fully_visible_model_ids"), TArray<TSharedPtr<FJsonValue>>{});
    Record->SetBoolField(TEXT("model_fully_visible"), false);
    Evidence->SetBoolField(TEXT("model_fully_visible"), false);
    TestTrue(TEXT("Core can offer a partially visible target"), Read() && State.Shooting);

    OfferBothWeapons(Proposal);
    if (!TestTrue(TEXT("Two legal weapons have no implicit selection"), Read() && State.Shooting &&
        State.DecisionPresentation == Presentation::Shooting && State.Shooting->EligibleCount == 2 &&
        State.Shooting->EligibleIndex == INDEX_NONE && State.Shooting->Weapons.Num() == 2)) { return false; }
    const auto Both = State.Shooting;
    const auto& Rows = Both->Weapons;
    TestTrue(TEXT("Opposite candidate order keeps both weapons in inventory order"),
        Rows[0].WeaponId.Equals(TEXT("Copy.12"), ESearchCase::CaseSensitive) && Rows[0].UnavailableReason.IsEmpty() &&
        Rows[1].WeaponId.Equals(TEXT("Copy.23"), ESearchCase::CaseSensitive) && Rows[1].UnavailableReason.IsEmpty());
    const auto Second = Proposal->GetArrayField(TEXT("target_candidates"))[1]->AsObject();
    Block(TEXT("Inconsistent second target"), Second, TEXT("target_unit_instance_id"), Str(TEXT("Unit-C")));
    Block(TEXT("Second candidate reuses first copy"), Second, TEXT("weapon_instance_id"), Str(TEXT("Copy.23")));
    Block(TEXT("Second profile drift"), Second, TEXT("weapon_profile_id"), Str(TEXT("Profile-L")));
    Block(TEXT("Second candidate missing its own visibility"), Second, TEXT("line_of_sight_witness"), nullptr);
    Block(TEXT("Second candidate requires a nested choice"), Second, TEXT("required_weapon_ability_selections"), List(TEXT("choice")));
    AppendLongCannon(Proposal, TEXT("Copy.24"));
    if (!TestTrue(TEXT("Three eligible weapons including a repeated profile"), Read() && State.Shooting &&
        State.Shooting->EligibleCount == 3 && State.Shooting->EligibleIndex == INDEX_NONE &&
        State.Shooting->Weapons.Num() == 3 &&
        State.Shooting->Weapons[2].WeaponId.Equals(TEXT("Copy.24"), ESearchCase::CaseSensitive))) { return false; }
    const auto Third = Proposal->GetArrayField(TEXT("target_candidates"))[0]->AsObject();
    Block(TEXT("Repeated physical weapon"), Proposal->GetArrayField(TEXT("available_weapons"))[2]->AsObject(),
        TEXT("weapon_instance_id"), Str(TEXT("Copy.23")));
    Block(TEXT("Repeated candidate despite matching profile"), Third, TEXT("weapon_instance_id"), Str(TEXT("Copy.23")));
    Block(TEXT("Third candidate bound to another copy"), Third->GetObjectField(TEXT("weapon_ability_selection_context")),
        TEXT("weapon_instance_id"), Str(TEXT("Copy.23")));
    Block(TEXT("Third candidate lacks its own visibility"), Third, TEXT("line_of_sight_witness"), nullptr);
    Block(TEXT("Third candidate requires a nested choice"), Third, TEXT("required_weapon_ability_selections"), List(TEXT("choice")));
    AppendLongCannon(Proposal, TEXT("Copy.25"));
    TestTrue(TEXT("A fourth legal weapon cannot be silently dropped"), Read() &&
        State.DecisionPresentation == Presentation::ParameterizedUnsupported && !State.Shooting && State.Options.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreDeclarationCommandTest,
    "Warhammer.LiveCore.Unit.Shooting.DeclarationCommand", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreDeclarationCommandTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal declaration"), LoadDeclaration(Root))) { return false; }
    const FString Wire = DeclarationWire(Root);
    const FString CommandId = TEXT("Declare-Test.9");
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Test");
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test")) && State.Shooting; };
    if (!TestTrue(TEXT("Initial offer"), Read())) { return false; }
    const auto Previous = State.Shooting;
    if (!TestTrue(TEXT("Refresh at the same revision"), Read())) { return false; }
    const auto Current = State.Shooting;
    TestTrue(TEXT("Earlier review is stale despite identical bytes"), Current->Revision == Previous->Revision &&
        Current->ProjectionVersion > Previous->ProjectionVersion &&
        LiveCoreProtocol::MakeShootingCommand(State, *Previous, CommandId).IsEmpty());
    const FLiveCoreShootingOffer Copy = *Current;
    TestTrue(TEXT("Matching IDs cannot substitute for the current offer"),
        LiveCoreProtocol::MakeShootingCommand(State, Copy, CommandId).IsEmpty());

    const FString Body = LiveCoreProtocol::MakeShootingCommand(State, *Current, CommandId);
    auto Explicit = [&](const TArray<int32>& Selected)
    { return LiveCoreProtocol::MakeShootingCommand(State, *Current, CommandId, Selected); };
    TestEqualSensitive(TEXT("Explicit selection matches the only available shot"), Explicit({1}), Body);
    TestTrue(TEXT("Empty selection never implies the available row"), Explicit({}).IsEmpty());
    TestTrue(TEXT("Cannot select the unavailable row"), Explicit({0}).IsEmpty());
    TestTrue(TEXT("Mixed eligibility rejects the whole selection"), Explicit({1, 0}).IsEmpty());
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ReadError;
    if (!TestTrue(TEXT("Ordinary parameterized player command"),
        Boundary::ReadCommandEnvelope(Body, Envelope, ReadError, Boundary::EWireProfile::Contract49) &&
        Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
    TestEqualSensitive(TEXT("Command"), Envelope.CommandId, CommandId);
    TestEqualSensitive(TEXT("Session"), Envelope.SessionId, FString(TEXT("session-Test")));
    TestEqualSensitive(TEXT("Result"), Envelope.ResultId.GetValue(), CommandId + TEXT("-result"));
    TestEqualSensitive(TEXT("Request"), Envelope.RequestId.GetValue(), FString(TEXT("viewer-A:Declare.7")));
    TestEqual(TEXT("Exact visible revision"), Envelope.ExpectedSessionRevision, int64(87));
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    TestEqual(TEXT("Only the declaration payload fields"), Payload->Values.Num(), 10);
    TestEqualSensitive(TEXT("Proposal kind"), Payload->GetStringField(TEXT("proposal_kind")), FString(TEXT("shooting_declaration")));
    TestEqualSensitive(TEXT("Proposal request"), Payload->GetStringField(TEXT("proposal_request_id")), Envelope.RequestId.GetValue());
    TestEqualSensitive(TEXT("Player"), Payload->GetStringField(TEXT("player_id")), FString(TEXT("player-a")));
    TestEqualSensitive(TEXT("Unit"), Payload->GetStringField(TEXT("unit_instance_id")), FString(TEXT("Unit-A")));
    TestEqualSensitive(TEXT("Source request"), Payload->GetStringField(TEXT("source_decision_request_id")), FString(TEXT("viewer-A:Select.4")));
    TestEqualSensitive(TEXT("Source result"), Payload->GetStringField(TEXT("source_decision_result_id")), FString(TEXT("Result.4")));
    TestEqualSensitive(TEXT("Visibility"), Payload->GetStringField(TEXT("visibility_cache_key")), FString(TEXT("Visible.42")));
    int64 Round = 0;
    TestTrue(TEXT("Exact battle round"), Boundary::ReadExactRevision(Payload->TryGetField(TEXT("battle_round")), Round, ReadError) && Round == 2);
    TestTrue(TEXT("No Firing Deck selection"), Payload->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")));
    const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
    if (!TestTrue(TEXT("Only one declaration"), Rows.Num() == 1 && Rows[0]->Type == EJson::Object)) { return false; }
    const auto Row = Rows[0]->AsObject();
    TestEqual(TEXT("Only the weapon declaration fields"), Row->Values.Num(), 9);
    TestEqualSensitive(TEXT("Attacker"), Row->GetStringField(TEXT("attacker_model_instance_id")), FString(TEXT("Model-A")));
    TestEqualSensitive(TEXT("Target unit"), Row->GetStringField(TEXT("target_unit_instance_id")), FString(TEXT("Unit-B")));
    TestEqualSensitive(TEXT("Physical copy"), Row->GetStringField(TEXT("weapon_instance_id")), FString(TEXT("Copy.23")));
    TestEqualSensitive(TEXT("Wargear"), Row->GetStringField(TEXT("wargear_id")), FString(TEXT("Gear-L")));
    TestEqualSensitive(TEXT("Profile"), Row->GetStringField(TEXT("weapon_profile_id")), FString(TEXT("Profile-L")));
    TestEqualSensitive(TEXT("Normal shot"), Row->GetStringField(TEXT("shooting_type")), FString(TEXT("normal")));
    TestTrue(TEXT("No abilities or Firing Deck source"), Row->HasTypedField<EJson::Array>(TEXT("selected_weapon_ability_ids")) &&
        Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
        Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
        Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")));

    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, LiveCoreProtocol::MakeShootingCommand(Changed, *Current, CommandId).IsEmpty() &&
            LiveCoreProtocol::MakeShootingCommand(Changed, *Current, CommandId, {1}).IsEmpty());
    };
    Block(TEXT("Cross-viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-b"); });
    Block(TEXT("Different session"), [](auto& S) { S.SessionId = TEXT("session-test"); });
    Block(TEXT("Different request"), [](auto& S) { S.RequestId = TEXT("viewer-a:Declare.7"); });
    Block(TEXT("Different decision"), [](auto& S) { S.RequestType = TEXT("select_shooting_type"); });
    Block(TEXT("New receipt"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("New snapshot"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("Detached"), [](auto& S) { S.bHasSession = false; });
    Block(TEXT("In flight"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Unknown outcome"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Pending reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Private handoff"), [](auto& S) { S.bHandoffPending = true; });
    auto ChangedOffer = MakeShared<FLiveCoreShootingOffer>(*Current);
    ChangedOffer->EligibleIndex = 1 - Current->EligibleIndex;
    auto ChangedState = State;
    ChangedState.Shooting = ChangedOffer;
    TestTrue(TEXT("An unavailable row cannot be sent even if marked selected"),
        LiveCoreProtocol::MakeShootingCommand(ChangedState, *ChangedOffer, CommandId).IsEmpty());
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation removes the command"), !State.Shooting &&
        LiveCoreProtocol::MakeShootingCommand(State, *Current, CommandId).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreHoldFireTest,
    "Warhammer.LiveCore.Unit.Shooting.HoldFire", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreHoldFireTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    for (const int32 Count : {1, 2, 3})
    {
        TSharedPtr<FJsonObject> Root;
        if (!TestTrue(TEXT("Normal shooting offer"), LoadDeclaration(Root))) { return false; }
        const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
        if (Count > 1) { OfferBothWeapons(Proposal); }
        if (Count == 3) { AppendLongCannon(Proposal, TEXT("Copy.24")); }
        const FString Wire = DeclarationWire(Root);
        const FString CommandId = TEXT("Hold-Fire.8");
        FLiveCoreState State;
        State.SessionId = TEXT("session-Test");
        State.bHasSession = true;
        FString Error;
        auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error,
            TEXT("player-a"), TEXT("game-Test")) && State.Shooting && State.Shooting->EligibleCount == Count; };
        if (!TestTrue(TEXT("Eligible Normal shooter"), Read())) { return false; }
        const auto Offer = State.Shooting;
        auto Hold = [&]() { return LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId, {},
            ELiveCoreShootingChoice::HoldFire); };
        TestTrue(TEXT("Deselection alone never means hold fire"),
            LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId, {}).IsEmpty());
        TestTrue(TEXT("Cannot combine a selected weapon and hold fire"),
            LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId, {Count > 1 ? 0 : Offer->EligibleIndex},
                ELiveCoreShootingChoice::HoldFire).IsEmpty());
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError ReadError;
        if (!TestTrue(TEXT("Explicit empty declaration"), Boundary::ReadCommandEnvelope(Hold(), Envelope, ReadError,
            Boundary::EWireProfile::Contract49) && Envelope.SubmissionKind == TEXT("parameterized_payload") &&
            Envelope.RequestId.IsSet() && *Envelope.RequestId == Offer->RequestId &&
            Envelope.ExpectedSessionRevision == Offer->Revision)) { return false; }
        const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        TestTrue(TEXT("No selected weapon or target, full issued context"), Payload->Values.Num() == 10 &&
            Payload->GetStringField(TEXT("proposal_kind")) == TEXT("shooting_declaration") &&
            Payload->GetStringField(TEXT("proposal_request_id")) == Offer->RequestId &&
            Payload->GetStringField(TEXT("unit_instance_id")) == Offer->UnitId &&
            Payload->GetStringField(TEXT("player_id")) == Offer->ViewerId &&
            Payload->GetNumberField(TEXT("battle_round")) == Offer->Round &&
            Payload->GetStringField(TEXT("source_decision_request_id")) == Offer->SourceRequestId &&
            Payload->GetStringField(TEXT("source_decision_result_id")) == Offer->SourceResultId &&
            Payload->GetStringField(TEXT("visibility_cache_key")) == Offer->VisibilityKey &&
            Payload->HasTypedField<EJson::Null>(TEXT("firing_deck_selection")) &&
            Payload->HasTypedField<EJson::Array>(TEXT("declarations")) &&
            Payload->GetArrayField(TEXT("declarations")).IsEmpty());
        State.bHandoffPending = true;
        TestTrue(TEXT("No command during handoff"), Hold().IsEmpty());
        State.bHandoffPending = false;
        State.bBusy = true;
        TestTrue(TEXT("No in-flight confirmation"), Hold().IsEmpty());
        State.bBusy = false;
        TestTrue(TEXT("The previous offer expires on refresh"), Read() && State.Shooting != Offer && Hold().IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWeaponSelectionTest,
    "Warhammer.LiveCore.Unit.Shooting.WeaponSelection", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreWeaponSelectionTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal declaration"), LoadDeclaration(Root))) { return false; }
    OfferBothWeapons(Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal")));
    const FString Wire = DeclarationWire(Root);
    const FString CommandId = TEXT("Declare-Both.8");
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    State.bHasSession = true;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test")) && State.Shooting && State.Shooting->EligibleCount == 2 &&
        State.Shooting->EligibleIndex == INDEX_NONE; };
    if (!TestTrue(TEXT("Both weapons available"), Read())) { return false; }
    const auto Offer = State.Shooting;
    auto Command = [&](const TArray<int32>& Selected)
    { return LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId, Selected); };
    TestTrue(TEXT("Two eligible rows require an explicit selection"),
        LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId).IsEmpty());
    TestTrue(TEXT("No selection"), Command({}).IsEmpty());
    TestTrue(TEXT("Repeated physical copy"), Command({0, 0}).IsEmpty());
    TestTrue(TEXT("Negative index"), Command({INDEX_NONE}).IsEmpty());
    TestTrue(TEXT("Index past the inventory"), Command({2}).IsEmpty());
    TestTrue(TEXT("No partial command for a malformed selection"), Command({1, 2}).IsEmpty());

    auto Check = [&](const TCHAR* Label, const TArray<int32>& Selected, const TArray<int32>& Expected)
    {
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError ReadError;
        if (!TestTrue(Label, Boundary::ReadCommandEnvelope(Command(Selected), Envelope, ReadError,
            Boundary::EWireProfile::Contract49) && Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"),
            ESearchCase::CaseSensitive) && Envelope.RequestId.IsSet())) { return; }
        TestEqualSensitive(TEXT("Issued declaration request"), Envelope.RequestId.GetValue(), FString(TEXT("viewer-A:Declare.7")));
        TestEqualSensitive(TEXT("One command identity"), Envelope.CommandId, CommandId);
        TestEqual(TEXT("Current player revision"), Envelope.ExpectedSessionRevision, int64(87));
        const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        TestEqual(TEXT("One proposal"), Payload->Values.Num(), 10);
        TestEqualSensitive(TEXT("Pending proposal"), Payload->GetStringField(TEXT("proposal_request_id")), Envelope.RequestId.GetValue());
        TestEqualSensitive(TEXT("Source request"), Payload->GetStringField(TEXT("source_decision_request_id")), FString(TEXT("viewer-A:Select.4")));
        TestEqualSensitive(TEXT("Source result"), Payload->GetStringField(TEXT("source_decision_result_id")), FString(TEXT("Result.4")));
        TestEqualSensitive(TEXT("Visibility"), Payload->GetStringField(TEXT("visibility_cache_key")), FString(TEXT("Visible.42")));
        const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
        if (!TestEqual(Label, Rows.Num(), Expected.Num())) { return; }
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
        {
            if (!TestTrue(Label, Rows[Index]->Type == EJson::Object)) { return; }
            const auto Row = Rows[Index]->AsObject();
            const bool bFirst = Expected[Index] == 0;
            TestEqual(TEXT("Only the issued weapon fields"), Row->Values.Num(), 9);
            TestEqualSensitive(TEXT("Selected physical copy in offer order"), Row->GetStringField(TEXT("weapon_instance_id")),
                FString(bFirst ? TEXT("Copy.12") : TEXT("Copy.23")));
            TestEqualSensitive(TEXT("Copy's wargear"), Row->GetStringField(TEXT("wargear_id")),
                FString(bFirst ? TEXT("Gear-S") : TEXT("Gear-L")));
            TestEqualSensitive(TEXT("Copy's profile"), Row->GetStringField(TEXT("weapon_profile_id")),
                FString(bFirst ? TEXT("Profile-S") : TEXT("Profile-L")));
            TestEqualSensitive(TEXT("Same shooter"), Row->GetStringField(TEXT("attacker_model_instance_id")), FString(TEXT("Model-A")));
            TestEqualSensitive(TEXT("Same target"), Row->GetStringField(TEXT("target_unit_instance_id")), FString(TEXT("Unit-B")));
            TestEqualSensitive(TEXT("Normal shooting"), Row->GetStringField(TEXT("shooting_type")), FString(TEXT("normal")));
            TestTrue(TEXT("No added abilities or Firing Deck source"), Row->HasTypedField<EJson::Array>(TEXT("selected_weapon_ability_ids")) &&
                Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty() &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_unit_instance_id")) &&
                Row->HasTypedField<EJson::Null>(TEXT("firing_deck_source_model_instance_id")));
        }
    };
    Check(TEXT("Only the first weapon"), {0}, {0});
    Check(TEXT("Only the second weapon"), {1}, {1});
    Check(TEXT("Both selected in reverse"), {1, 0}, {0, 1});
    Check(TEXT("Both selected in order"), {0, 1}, {0, 1});

    const FLiveCoreShootingOffer Copy = *Offer;
    TestTrue(TEXT("Copied offer is not current"),
        LiveCoreProtocol::MakeShootingCommand(State, Copy, CommandId, {0, 1}).IsEmpty());
    auto Other = State;
    Other.ViewerPlayerId = TEXT("player-b");
    TestTrue(TEXT("Another player cannot use the selection"),
        LiveCoreProtocol::MakeShootingCommand(Other, *Offer, CommandId, {1, 0}).IsEmpty());
    if (!TestTrue(TEXT("Refresh at same revision"), Read())) { return false; }
    TestTrue(TEXT("An earlier review cannot confirm against the refreshed projection"),
        State.Shooting->ProjectionVersion > Offer->ProjectionVersion && Command({1, 0}).IsEmpty());
    const auto Refreshed = State.Shooting;
    TestFalse(TEXT("A new review can use the refreshed offer"),
        LiveCoreProtocol::MakeShootingCommand(State, *Refreshed, CommandId, {1, 0}).IsEmpty());
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Invalidation clears both selections"), !State.Shooting &&
        LiveCoreProtocol::MakeShootingCommand(State, *Refreshed, CommandId, {1, 0}).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCorePhysicalCopiesTest,
    "Warhammer.LiveCore.Unit.Shooting.PhysicalCopies", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCorePhysicalCopiesTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic Normal declaration"), LoadDeclaration(Root))) { return false; }
    const auto Proposal = Root->GetObjectField(TEXT("projection"))->GetObjectField(TEXT("pending_proposal"));
    const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Candidates = Proposal->GetArrayField(TEXT("target_candidates"));
    Proposal->SetArrayField(TEXT("available_weapons"), TArray<TSharedPtr<FJsonValue>>{Weapons[1]});
    Proposal->SetArrayField(TEXT("target_candidates"), TArray<TSharedPtr<FJsonValue>>{Candidates[0]});
    // Neither candidate order nor sorting the IDs gives inventory order.
    AppendLongCannon(Proposal, TEXT("Copy.71"));
    AppendLongCannon(Proposal, TEXT("Copy.04"));
    const TArray<FString> Ids{TEXT("Copy.23"), TEXT("Copy.71"), TEXT("Copy.04")};
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    State.bHasSession = true;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-a"), TEXT("game-Test")) && State.DecisionPresentation == ELiveCoreDecisionPresentation::Shooting &&
        State.Shooting && State.Shooting->EligibleCount == 3 && State.Shooting->EligibleIndex == INDEX_NONE; };
    if (!TestTrue(TEXT("Three physical copies with one target"), Read() && State.Shooting->Weapons.Num() == 3 &&
        State.Shooting->TargetModelId.Equals(TEXT("Model-B"), ESearchCase::CaseSensitive))) { return false; }
    const auto Offer = State.Shooting;
    for (int32 Index = 0; Index < Ids.Num(); ++Index)
    {
        const auto& Shot = Offer->Weapons[Index];
        TestEqualSensitive(TEXT("Physical copy in inventory order"), Shot.WeaponId, Ids[Index]);
        TestEqualSensitive(TEXT("Shared weapon name"), Shot.WeaponName, FString(TEXT("Long cannon")));
        TestEqualSensitive(TEXT("Shared weapon profile"), Shot.ProfileId, FString(TEXT("Profile-L")));
        TestTrue(TEXT("Individually eligible"), Shot.UnavailableReason.IsEmpty());
    }

    const FString CommandId = TEXT("Declare-Copies.9");
    auto Command = [&](const TArray<int32>& Selected)
    { return LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId, Selected); };
    TestTrue(TEXT("No implicit selection"), LiveCoreProtocol::MakeShootingCommand(State, *Offer, CommandId).IsEmpty());
    TestTrue(TEXT("Duplicate invalidates the entire selection"), Command({2, 0, 2}).IsEmpty());
    TestTrue(TEXT("Invalid index cannot produce a partial declaration"), Command({2, 3}).IsEmpty());
    auto Check = [&](const TCHAR* Label, const TArray<int32>& Selected, const TArray<int32>& Expected)
    {
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError ReadError;
        if (!TestTrue(Label, Boundary::ReadCommandEnvelope(Command(Selected), Envelope, ReadError,
            Boundary::EWireProfile::Contract49) && Envelope.RequestId.IsSet())) { return; }
        TestEqualSensitive(TEXT("Issued request"), Envelope.RequestId.GetValue(), FString(TEXT("viewer-A:Declare.7")));
        const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
        if (!TestEqual(Label, Rows.Num(), Expected.Num())) { return; }
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
        {
            if (!TestTrue(Label, Rows[Index]->Type == EJson::Object)) { return; }
            const auto Row = Rows[Index]->AsObject();
            TestEqualSensitive(Label, Row->GetStringField(TEXT("weapon_instance_id")), Ids[Expected[Index]]);
            TestEqualSensitive(TEXT("Wargear"), Row->GetStringField(TEXT("wargear_id")), FString(TEXT("Gear-L")));
            TestEqualSensitive(TEXT("Profile"), Row->GetStringField(TEXT("weapon_profile_id")), FString(TEXT("Profile-L")));
            TestEqualSensitive(TEXT("Shooter"), Row->GetStringField(TEXT("attacker_model_instance_id")), FString(TEXT("Model-A")));
            TestEqualSensitive(TEXT("Target"), Row->GetStringField(TEXT("target_unit_instance_id")), FString(TEXT("Unit-B")));
            TestEqualSensitive(TEXT("Normal shot"), Row->GetStringField(TEXT("shooting_type")), FString(TEXT("normal")));
        }
    };
    Check(TEXT("Third then first sends only first and third"), {2, 0}, {0, 2});
    Check(TEXT("Second copy alone"), {1}, {1});
    Check(TEXT("All three in inventory order"), {1, 2, 0}, {0, 1, 2});
    TestTrue(TEXT("Same-revision refresh invalidates the reviewed pair"), Read() &&
        State.Shooting->Revision == Offer->Revision && State.Shooting->ProjectionVersion > Offer->ProjectionVersion &&
        Command({2, 0}).IsEmpty());

    // Restore the unavailable short cannon between two eligible copies.
    auto MixedWeapons = Proposal->GetArrayField(TEXT("available_weapons"));
    auto MixedCandidates = Proposal->GetArrayField(TEXT("target_candidates"));
    MixedWeapons.Insert(Weapons[0], 1);
    MixedCandidates.Insert(Candidates[1], 2);
    Proposal->SetArrayField(TEXT("available_weapons"), MoveTemp(MixedWeapons));
    Proposal->SetArrayField(TEXT("target_candidates"), MoveTemp(MixedCandidates));
    if (!TestTrue(TEXT("Only eligible copies count toward the limit"), Read() && State.Shooting->Weapons.Num() == 4 &&
        !State.Shooting->Weapons[1].UnavailableReason.IsEmpty())) { return false; }
    TestTrue(TEXT("Unavailable copy invalidates the whole selection"),
        LiveCoreProtocol::MakeShootingCommand(State, *State.Shooting, CommandId, {3, 1, 0}).IsEmpty());
    TestFalse(TEXT("Third eligible copy can be selected past an unavailable row"),
        LiveCoreProtocol::MakeShootingCommand(State, *State.Shooting, CommandId, {3, 0}).IsEmpty());
    return true;
}

namespace LiveCoreDeclarationTest
{
// Synthetic attacks are intentionally different from both the raw profile
// and the live game's values. Only the target-specific count goes on the wire.
bool LoadMeleeDeclaration(TSharedPtr<FJsonObject>& Root, bool bReturn = false)
{
    if (!LoadDeclaration(Root)) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Constraints = Interaction->GetObjectField(TEXT("constraints"));
    const auto Variant = Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject();
    const TCHAR* Actor = bReturn ? TEXT("player-a") : TEXT("player-b");
    View->SetStringField(TEXT("viewer_player_id"), Actor);
    View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    View->SetStringField(TEXT("current_battle_phase"), TEXT("fight"));
    View->SetNumberField(TEXT("battle_round"), 1);
    Pending->SetStringField(TEXT("actor_id"), Actor);
    Pending->SetStringField(TEXT("request_id"), bReturn ? TEXT("A-Declare") : TEXT("B-Declare"));
    Pending->SetStringField(TEXT("decision_type"), TEXT("submit_melee_declaration"));
    Interaction->SetStringField(TEXT("proposal_kind"), TEXT("melee_declaration"));
    Interaction->SetArrayField(TEXT("selected_entity_ids"), TArray<TSharedPtr<FJsonValue>>{
        MakeShared<FJsonValueString>(bReturn ? TEXT("Unit-A") : TEXT("Unit-B"))});
    Constraints->SetArrayField(TEXT("entity_kinds"), TArray<TSharedPtr<FJsonValue>>{
        MakeShared<FJsonValueString>(TEXT("attacking_model")), MakeShared<FJsonValueString>(TEXT("target_unit"))});
    const TCHAR* Schema = TEXT("proposal-payload.schema.json#/$defs/melee_declaration");
    Constraints->SetStringField(TEXT("proposal_schema_ref"), Schema);
    Variant->SetStringField(TEXT("variant_id"), TEXT("melee_declaration"));
    Variant->SetStringField(TEXT("proposal_schema_ref"), Schema);

    FString Json = TEXT(R"({
        "request_id":"@side-Declare","decision_type":"submit_melee_declaration","actor_id":"@actor",
        "proposal_kind":"melee_declaration","game_id":"game-Test","battle_round":1,"phase":"fight",
        "active_player_id":"player-b","unit_instance_id":"Unit-@side","ruleset_descriptor_hash":"rules-Test",
        "source_decision_request_id":"@side-Activate","source_decision_result_id":"@side-Result",
        "target_unit_instance_ids":["Unit-@enemy"],"available_weapons":[$first,$second]
    })");
    auto Weapon = [](const TCHAR* Name, int32 Raw, int32 Count)
    {
        FString Row = TEXT(R"({
            "weapon_instance_id":"Copy.17","model_instance_id":"Model-@side","wargear_id":"Gear-1",
            "weapon_profile_id":"Profile-$name","is_extra_attacks":false,"required_weapon_ability_selections":[],
            "maximum_declared_targets":$count,"fixed_attacks":$count,"engaged_target_unit_instance_ids":["Unit-@enemy"],
            "weapon_profile":{$common,"attack_profile":{"dice_expression":null,"fixed_attacks":$raw}},
            "weapon_ability_selection_context":{"source_request_id":"@side-Context","weapon_instance_id":"Copy.17",
                "target_profiles":[{"target_unit_instance_id":"Unit-@enemy","weapon_profile":{$common,
                    "attack_profile":{"dice_expression":null,"fixed_attacks":$count,"source_fixed_value":$raw}}}]}
        })");
        Row.ReplaceInline(TEXT("$common"), TEXT(R"("name":"@blade - $name","profile_id":"Profile-$name",
            "range_profile":{"kind":"melee","distance_inches":null},"abilities":[],"keywords":[])"));
        Row.ReplaceInline(TEXT("$name"), Name);
        Row.ReplaceInline(TEXT("$count"), *FString::FromInt(Count));
        Row.ReplaceInline(TEXT("$raw"), *FString::FromInt(Raw));
        return Row;
    };
    Json.ReplaceInline(TEXT("$first"), *(bReturn ? Weapon(TEXT("sweep"), 18, 19) : Weapon(TEXT("Sweep"), 8, 10)));
    Json.ReplaceInline(TEXT("$second"), *(bReturn ? Weapon(TEXT("strike"), 6, 7) : Weapon(TEXT("Strike"), 3, 5)));
    Json.ReplaceInline(TEXT("@actor"), Actor);
    Json.ReplaceInline(TEXT("@side"), bReturn ? TEXT("A") : TEXT("B"));
    Json.ReplaceInline(TEXT("@enemy"), bReturn ? TEXT("B") : TEXT("A"));
    Json.ReplaceInline(TEXT("@blade"), bReturn ? TEXT("Great cleaver of Khorne") : TEXT("Blade"));
    TSharedPtr<FJsonObject> Proposal;
    Boundary::FReadError Error;
    if (!Boundary::ParseObject(Json, Proposal, Error)) { return false; }
    const auto Payload = Pending->GetObjectField(TEXT("payload"));
    Payload->RemoveField(TEXT("request_context"));
    Payload->SetObjectField(TEXT("proposal_request"), Proposal);
    View->SetObjectField(TEXT("pending_proposal"), Proposal);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMeleeOfferTest,
    "Warhammer.LiveCore.Unit.Fight.MeleeOffer", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreMeleeOfferTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    using Presentation = ELiveCoreDecisionPresentation;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic melee projection"), LoadMeleeDeclaration(Root))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Pending = View->GetObjectField(TEXT("pending_decision"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    const auto Interaction = Pending->GetObjectField(TEXT("interaction"));
    const auto Models = View->GetObjectField(TEXT("battlefield_view"))->GetObjectField(TEXT("authoritative"))->GetObjectField(TEXT("models_by_id"));
    const auto Weapons = Proposal->GetArrayField(TEXT("available_weapons"));
    const auto Weapon = Weapons[1]->AsObject();
    const auto Context = Weapon->GetObjectField(TEXT("weapon_ability_selection_context"));
    const auto Target = Context->GetArrayField(TEXT("target_profiles"))[0]->AsObject();
    const auto Profile = Target->GetObjectField(TEXT("weapon_profile"));
    const auto Count = Profile->GetObjectField(TEXT("attack_profile"));
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    State.bHasSession = true;
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-Test")); };
    if (!TestTrue(TEXT("Two profiles for one physical weapon"), Read() &&
        State.DecisionPresentation == Presentation::Melee && State.Options.IsEmpty() && !State.Shooting &&
        State.Melee && State.Melee->Profiles.Num() == 2)) { return false; }
    const auto Initial = State.Melee;
    TestEqualSensitive(TEXT("Weapon"), Initial->WeaponId, FString(TEXT("Copy.17")));
    TestEqualSensitive(TEXT("Attacker"), Initial->AttackerModelId, FString(TEXT("Model-B")));
    TestEqualSensitive(TEXT("Sole opponent"), Initial->TargetModelId, FString(TEXT("Model-A")));
    TestEqualSensitive(TEXT("Issued order"), Initial->Profiles[0].WeaponName, FString(TEXT("Blade - Sweep")));
    TestEqualSensitive(TEXT("Distinct profile"), Initial->Profiles[1].ProfileId, FString(TEXT("Profile-Strike")));
    TestTrue(TEXT("Uses effective counts"), Initial->Profiles[0].Attacks == 10 && Initial->Profiles[1].Attacks == 5);
    TestFalse(TEXT("Wrong authenticated viewer"), LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId,
        State, Error, TEXT("player-a"), TEXT("game-Test")));
    TestTrue(TEXT("Failed read is atomic"), State.Melee == Initial);

    auto Block = [&](const TCHAR* Label, const TSharedPtr<FJsonObject>& Object, const TCHAR* Key,
        const TSharedPtr<FJsonValue>& Value, Presentation Expected = Presentation::ParameterizedUnsupported)
    {
        const auto Saved = Object->TryGetField(Key);
        if (Value) { Object->SetField(Key, Value); } else { Object->RemoveField(Key); }
        TestTrue(Label, Read() && State.DecisionPresentation == Expected && !State.Melee &&
            State.Options.IsEmpty() && !State.Deployment.IsSet() && !State.Shooting);
        if (Saved) { Object->SetField(Key, Saved); } else { Object->RemoveField(Key); }
    };
    auto Str = [](const TCHAR* Value) { return MakeShared<FJsonValueString>(FString(Value)); };
    auto List = [&](const TCHAR* Value) { return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Str(Value)}); };
    Block(TEXT("Other actor"), Pending, TEXT("actor_id"), Str(TEXT("player-a")), Presentation::OtherActor);
    Block(TEXT("Private opponent request"), Pending, TEXT("decision_type"), Str(TEXT("hidden_decision")), Presentation::Hidden);
    Block(TEXT("Finite flag cannot create a button"), Pending, TEXT("is_parameterized"), MakeShared<FJsonValueBoolean>(false));
    Block(TEXT("Wrong phase"), View, TEXT("current_battle_phase"), Str(TEXT("shooting")));
    Block(TEXT("Wrong active player"), View, TEXT("active_player_id"), Str(TEXT("player-a")));
    Block(TEXT("Nested decision"), Pending->GetObjectField(TEXT("payload")), TEXT("nested_interaction_requests"), List(TEXT("choice")));
    Block(TEXT("Wrong selected entity"), Interaction, TEXT("selected_entity_ids"), List(TEXT("Unit-A")));
    Block(TEXT("Wrong variant"), Interaction->GetArrayField(TEXT("submission_variants"))[0]->AsObject(),
        TEXT("variant_id"), Str(TEXT("shooting_declaration")));
    Block(TEXT("Wrong proposal schema"), Interaction->GetObjectField(TEXT("constraints")),
        TEXT("proposal_schema_ref"), Str(TEXT("proposal-payload.schema.json#/$defs/shooting_declaration")));
    Block(TEXT("Proposal game drift"), Proposal, TEXT("game_id"), Str(TEXT("game-test")));
    Block(TEXT("Request drift"), Proposal, TEXT("request_id"), Str(TEXT("B-declare")));
    Block(TEXT("Missing activation result"), Proposal, TEXT("source_decision_result_id"), nullptr);
    Block(TEXT("Circular source"), Proposal, TEXT("source_decision_request_id"), Str(TEXT("B-Declare")));
    const auto Conflict = MakeShared<FJsonObject>(*Proposal);
    Conflict->SetStringField(TEXT("source_decision_result_id"), TEXT("B-result"));
    Block(TEXT("Different proposal copies"), View, TEXT("pending_proposal"), MakeShared<FJsonValueObject>(Conflict));
    Block(TEXT("Additional commitment"), Proposal, TEXT("melee_weapon_commitment"), List(TEXT("other")));
    Block(TEXT("Friendly target"), Models->GetObjectField(TEXT("Model-A")), TEXT("owner_player_id"), Str(TEXT("player-b")));
    Block(TEXT("Unplaced attacker"), Models->GetObjectField(TEXT("Model-B")), TEXT("state"), Str(TEXT("destroyed")));
    Block(TEXT("Attached target"), Models->GetObjectField(TEXT("Model-A")), TEXT("rules_unit_instance_id"), Str(TEXT("Other")));
    Block(TEXT("Repeated profile"), Proposal, TEXT("available_weapons"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Weapons[0], Weapons[0]}));
    Block(TEXT("Additional weapon"), Proposal, TEXT("available_weapons"),
        MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{Weapons[0], Weapons[1], Weapons[1]}));
    Block(TEXT("Other weapon"), Weapon, TEXT("weapon_instance_id"), Str(TEXT("Copy.18")));
    Block(TEXT("Other gear"), Weapon, TEXT("wargear_id"), Str(TEXT("Gear-2")));
    Block(TEXT("Foreign model"), Weapon, TEXT("model_instance_id"), Str(TEXT("Model-A")));
    Block(TEXT("Extra attacks"), Weapon, TEXT("is_extra_attacks"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Different engagement"), Weapon, TEXT("engaged_target_unit_instance_ids"), List(TEXT("Unit-C")));
    Block(TEXT("Unresolved ability"), Weapon, TEXT("required_weapon_ability_selections"), List(TEXT("ability")));
    Block(TEXT("Boolean count"), Weapon, TEXT("fixed_attacks"), MakeShared<FJsonValueBoolean>(true));
    Block(TEXT("Random count"), Weapon, TEXT("fixed_attacks"), MakeShared<FJsonValueNull>());
    Block(TEXT("Maximum drift"), Weapon, TEXT("maximum_declared_targets"), MakeShared<FJsonValueNumber>(3));
    Block(TEXT("Different context"), Context, TEXT("source_request_id"), Str(TEXT("B-context")));
    Block(TEXT("Context copy drift"), Context, TEXT("weapon_instance_id"), Str(TEXT("Copy.18")));
    Block(TEXT("Different context target"), Target, TEXT("target_unit_instance_id"), Str(TEXT("Unit-B")));
    Block(TEXT("Different profile"), Profile, TEXT("profile_id"), Str(TEXT("Profile-Sweep")));
    Block(TEXT("Contradictory names"), Profile, TEXT("name"), Str(TEXT("Blade - Sweep")));
    Block(TEXT("Optional ability"), Profile, TEXT("abilities"), List(TEXT("ability")));
    Block(TEXT("Base count drift"), Count, TEXT("source_fixed_value"), MakeShared<FJsonValueNumber>(2));
    Block(TEXT("Effective count drift"), Count, TEXT("fixed_attacks"), MakeShared<FJsonValueNumber>(3));
    Block(TEXT("Mixed random and fixed"), Count, TEXT("dice_expression"), Str(TEXT("1d6")));
    TestTrue(TEXT("Original offer remains supported"), Read() && State.Melee);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreReturnMeleeTest,
    "Warhammer.LiveCore.Unit.Fight.ReturnMelee", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreReturnMeleeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic return Strike"), LoadMeleeDeclaration(Root, true))) { return false; }
    const auto View = Root->GetObjectField(TEXT("projection"));
    const auto Proposal = View->GetObjectField(TEXT("pending_proposal"));
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Test");
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(DeclarationWire(Root), State.SessionId,
        State, Error, TEXT("player-a"), TEXT("game-Test")); };
    if (!TestTrue(TEXT("A can fight during B's turn"), Read() && State.Melee &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::Melee && State.Melee->Profiles.Num() == 2 &&
        State.Melee->AttackerModelId == TEXT("Model-A") && State.Melee->TargetModelId == TEXT("Model-B") &&
        State.Melee->Profiles[0].Attacks == 19 && State.Melee->Profiles[1].Attacks == 7)) { return false; }
    const auto Offer = State.Melee;
    auto Strike = [&]() { return LiveCoreProtocol::MakeMeleeCommand(State, *Offer, TEXT("strike"), 1); };
    Boundary::FCommandEnvelope Envelope;
    Boundary::FReadError ParseError;
    if (!TestTrue(TEXT("Return Strike uses the issued declaration"), Boundary::ReadCommandEnvelope(Strike(), Envelope,
        ParseError, Boundary::EWireProfile::Contract49) && Envelope.RequestId.IsSet() &&
        Envelope.RequestId->Equals(TEXT("A-Declare"), ESearchCase::CaseSensitive))) { return false; }
    const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
    const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
    if (!TestTrue(TEXT("A's selection and originating activation"), Rows.Num() == 1 &&
        Payload->GetStringField(TEXT("player_id")) == TEXT("player-a") &&
        Payload->GetStringField(TEXT("unit_instance_id")) == TEXT("Unit-A") &&
        Payload->GetStringField(TEXT("source_decision_request_id")) == TEXT("A-Activate") &&
        Payload->GetStringField(TEXT("source_decision_result_id")) == TEXT("A-Result"))) { return false; }
    const auto Row = Rows[0]->AsObject();
    const auto& Targets = Row->GetArrayField(TEXT("target_allocations"));
    TestTrue(TEXT("Seven effective attacks on B"), Row->GetStringField(TEXT("attacker_model_instance_id")) == TEXT("Model-A") &&
        Row->GetStringField(TEXT("weapon_profile_id")).Equals(TEXT("Profile-strike"), ESearchCase::CaseSensitive) &&
        Targets.Num() == 1 && Targets[0]->AsObject()->GetStringField(TEXT("target_unit_instance_id")) == TEXT("Unit-B") &&
        Targets[0]->AsObject()->GetNumberField(TEXT("attacks")) == 7);
    TestTrue(TEXT("Refresh expires the declaration"), Read() && State.Melee && Strike().IsEmpty());
    Proposal->SetStringField(TEXT("active_player_id"), TEXT("player-a"));
    TestTrue(TEXT("A cannot be active"), Read() && !State.Melee);
    Proposal->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
    const auto Weapon = Proposal->GetArrayField(TEXT("available_weapons"))[1]->AsObject();
    const auto Target = Weapon->GetObjectField(TEXT("weapon_ability_selection_context"))->GetArrayField(TEXT("target_profiles"))[0]->AsObject();
    for (const auto& Source : {Weapon, Target}) { Source->GetObjectField(TEXT("weapon_profile"))->SetStringField(TEXT("name"), TEXT("Blade")); }
    TestTrue(TEXT("Two matching names cannot authorize a different weapon"), Read() && !State.Melee);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreMeleeCommandTest,
    "Warhammer.LiveCore.Unit.Fight.MeleeCommand", LiveCoreDeclarationTest::DeclarationFlags)
bool FLiveCoreMeleeCommandTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreDeclarationTest;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("Synthetic melee projection"), LoadMeleeDeclaration(Root))) { return false; }
    const FString Wire = DeclarationWire(Root);
    const FString CommandId = TEXT("Melee-Test.14");
    FLiveCoreState State;
    State.bHasSession = true;
    State.SessionId = TEXT("session-Test");
    FString Error;
    auto Read = [&]() { return LiveCoreProtocol::ReadProjection(Wire, State.SessionId, State, Error,
        TEXT("player-b"), TEXT("game-Test")) && State.Melee; };
    if (!TestTrue(TEXT("Initial offer"), Read())) { return false; }
    const auto Previous = State.Melee;
    if (!TestTrue(TEXT("Same-revision refresh"), Read())) { return false; }
    const auto Current = State.Melee;
    TestTrue(TEXT("Refresh invalidates the old review"), Current->ProjectionVersion > Previous->ProjectionVersion &&
        LiveCoreProtocol::MakeMeleeCommand(State, *Previous, CommandId, 0).IsEmpty());
    const FLiveCoreMeleeOffer Copy = *Current;
    TestTrue(TEXT("Matching IDs cannot replace the offer"), LiveCoreProtocol::MakeMeleeCommand(State, Copy, CommandId, 0).IsEmpty());
    auto Command = [&](int32 Index) { return LiveCoreProtocol::MakeMeleeCommand(State, *Current, CommandId, Index); };
    TestTrue(TEXT("No implicit profile"), Command(INDEX_NONE).IsEmpty() && Command(2).IsEmpty());

    for (int32 Index = 0; Index < 2; ++Index)
    {
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError ReadError;
        if (!TestTrue(TEXT("Ordinary parameterized player command"),
            Boundary::ReadCommandEnvelope(Command(Index), Envelope, ReadError, Boundary::EWireProfile::Contract49) &&
            Envelope.SubmissionKind.Equals(TEXT("parameterized_payload"), ESearchCase::CaseSensitive))) { return false; }
        TestEqualSensitive(TEXT("Command"), Envelope.CommandId, CommandId);
        TestEqualSensitive(TEXT("Session"), Envelope.SessionId, FString(TEXT("session-Test")));
        TestEqualSensitive(TEXT("Decision"), Envelope.RequestId.GetValue(), FString(TEXT("B-Declare")));
        TestEqual(TEXT("Visible revision"), Envelope.ExpectedSessionRevision, int64(87));
        const auto Payload = Envelope.Json->GetObjectField(TEXT("submission"))->GetObjectField(TEXT("payload"));
        TestEqual(TEXT("Only melee declaration fields"), Payload->Values.Num(), 8);
        TestEqualSensitive(TEXT("Kind"), Payload->GetStringField(TEXT("proposal_kind")), FString(TEXT("melee_declaration")));
        TestEqualSensitive(TEXT("Proposal request"), Payload->GetStringField(TEXT("proposal_request_id")), Envelope.RequestId.GetValue());
        TestEqualSensitive(TEXT("Player"), Payload->GetStringField(TEXT("player_id")), FString(TEXT("player-b")));
        TestEqualSensitive(TEXT("Unit"), Payload->GetStringField(TEXT("unit_instance_id")), FString(TEXT("Unit-B")));
        TestEqualSensitive(TEXT("Activation request"), Payload->GetStringField(TEXT("source_decision_request_id")), FString(TEXT("B-Activate")));
        TestEqualSensitive(TEXT("Activation result"), Payload->GetStringField(TEXT("source_decision_result_id")), FString(TEXT("B-Result")));
        int64 Value = 0;
        TestTrue(TEXT("Round"), Boundary::ReadExactRevision(Payload->TryGetField(TEXT("battle_round")), Value, ReadError) && Value == 1);
        const auto& Rows = Payload->GetArrayField(TEXT("declarations"));
        if (!TestTrue(TEXT("One row"), Rows.Num() == 1 && Rows[0]->Type == EJson::Object)) { return false; }
        const auto Row = Rows[0]->AsObject();
        TestEqual(TEXT("Only weapon fields"), Row->Values.Num(), 6);
        TestEqualSensitive(TEXT("Attacker"), Row->GetStringField(TEXT("attacker_model_instance_id")), FString(TEXT("Model-B")));
        TestEqualSensitive(TEXT("Physical copy"), Row->GetStringField(TEXT("weapon_instance_id")), FString(TEXT("Copy.17")));
        TestEqualSensitive(TEXT("Wargear"), Row->GetStringField(TEXT("wargear_id")), FString(TEXT("Gear-1")));
        TestEqualSensitive(TEXT("Selected profile"), Row->GetStringField(TEXT("weapon_profile_id")),
            FString(Index == 0 ? TEXT("Profile-Sweep") : TEXT("Profile-Strike")));
        TestTrue(TEXT("No selected abilities"), Row->HasTypedField<EJson::Array>(TEXT("selected_weapon_ability_ids")) &&
            Row->GetArrayField(TEXT("selected_weapon_ability_ids")).IsEmpty());
        const auto& Targets = Row->GetArrayField(TEXT("target_allocations"));
        if (!TestTrue(TEXT("One allocation"), Targets.Num() == 1 && Targets[0]->Type == EJson::Object)) { return false; }
        const auto Target = Targets[0]->AsObject();
        TestEqual(TEXT("Only allocation fields"), Target->Values.Num(), 2);
        TestEqualSensitive(TEXT("Target unit"), Target->GetStringField(TEXT("target_unit_instance_id")), FString(TEXT("Unit-A")));
        TestTrue(TEXT("All effective attacks"), Boundary::ReadExactRevision(Target->TryGetField(TEXT("attacks")), Value, ReadError) &&
            Value == (Index == 0 ? 10 : 5));
    }

    auto Block = [&](const TCHAR* Label, auto Change)
    {
        auto Changed = State;
        Change(Changed);
        TestTrue(Label, LiveCoreProtocol::MakeMeleeCommand(Changed, *Current, CommandId, 1).IsEmpty());
    };
    Block(TEXT("Other viewer"), [](auto& S) { S.ViewerPlayerId = TEXT("player-a"); });
    Block(TEXT("Different session"), [](auto& S) { S.SessionId = TEXT("session-test"); });
    Block(TEXT("Different request"), [](auto& S) { S.RequestId = TEXT("B-declare"); });
    Block(TEXT("New projection"), [](auto& S) { ++S.ProjectionVersion; });
    Block(TEXT("New receipt"), [](auto& S) { ++S.SessionRevision; });
    Block(TEXT("In flight"), [](auto& S) { S.bBusy = true; });
    Block(TEXT("Uncertain acceptance"), [](auto& S) { S.bUnknown = true; });
    Block(TEXT("Reconciliation"), [](auto& S) { S.bCanReconcile = true; });
    Block(TEXT("Handoff"), [](auto& S) { S.bHandoffPending = true; });
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Invalidation clears melee"), !State.Melee && Command(1).IsEmpty());
    return true;
}
#endif
