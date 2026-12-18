#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreWeaponGroupTest
{
constexpr EAutomationTestFlags GroupFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr const TCHAR* SkullGroup = TEXT("attack-group:13aa14b307000001");
constexpr const TCHAR* IchorGroup = TEXT("attack-group:72de11ac00000002");

// Synthetic public 49.3 contribution. The order of group choices need not
// follow the order of physical weapons in the accepted declaration.
FString GroupOption(bool bSkull)
{
    FString Option = TEXT(R"({
        "option_id":"$id","label":"$id","payload":{
            "submission_kind":"select_attack_weapon_group","sequence_id":"Sequence-A","target_unit_instance_id":"Unit-B",
            "gathered_group":{
                "group_id":"$id","target_unit_instance_id":"Unit-B","target_has_character":false,
                "signature":{"attacker_model_instance_id":"Model-A","target_visible_model_ids":["Model-B"],
                    "target_in_range_model_ids":["Model-B"],"hit_basis":"hit_target:4","hit_roll_modifier":0,
                    "wound_roll_modifiers":[],"strength":"$strength","armor_penetration":"-2","damage":"$damage",
                    "weapon_rule_tokens":[],"targeting_rule_ids":[],"shooting_type":"normal",
                    "firing_deck_source_unit_instance_id":null,"firing_deck_source_model_instance_id":null},
                "pool_indices":[$pool],"total_attacks":0,
                "contributions":[{"pool_index":$pool,"weapon_instance_id":"$copy","attacker_model_instance_id":"Model-A",
                    "wargear_id":"000002642:$gear","weapon_profile_id":"000002642:$gear:standard",
                    "target_unit_instance_id":"Unit-B","attacks":0,
                    "firing_deck_source_unit_instance_id":null,"firing_deck_source_model_instance_id":null}]
            }
        }
    })");
    Option.ReplaceInline(TEXT("$id"), bSkull ? SkullGroup : IchorGroup);
    Option.ReplaceInline(TEXT("$strength"), bSkull ? TEXT("14") : TEXT("7"));
    Option.ReplaceInline(TEXT("$damage"), bSkull ? TEXT("3") : TEXT("2"));
    Option.ReplaceInline(TEXT("$pool"), bSkull ? TEXT("1") : TEXT("0"));
    Option.ReplaceInline(TEXT("$copy"), bSkull ? TEXT("Copy.23") : TEXT("Copy.12"));
    Option.ReplaceInline(TEXT("$gear"), bSkull ? TEXT("skullhurler") : TEXT("ichor-cannon"));
    return Option;
}

FString GroupProjection(bool bIchorFirst = false)
{
    FString Wire = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"session-Test",
        "visibility_role":"player","session_revision":93,"projection_state_hash":"synthetic",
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
            "pending_proposal":null,"pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","actor_id":"player-a",
                "request_id":"viewer-A:Groups.7","decision_type":"select_attack_weapon_group","is_parameterized":false,
                "options":[$option1,$option2],
                "interaction":{
                    "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"weapon_allocation_matrix",
                    "proposal_kind":null,"submission_kind":"finite",
                    "required_inputs":["weapon_allocations","target_allocations"],"selected_entity_ids":["Unit-B"],
                    "display_hints":{"confirm_label":"Submit Allocations","decline_label":null},
                    "constraints":{
                        "candidate_option_ids":["$first","$second"],"entity_kinds":["weapon_group"],"placement_kinds":[],
                        "minimum_selections":null,"maximum_selections":null,"exact_model_count":null,
                        "maximum_distance_in":null,"minimum_enemy_distance_in":null,"may_enter_engagement_range":null,
                        "must_preserve_coherency":null,"submission_schema_ref":"finite-submission.schema.json",
                        "proposal_schema_ref":null
                    },
                    "submission_variants":[{"variant_id":"finite_option","interaction_kind":"weapon_allocation_matrix",
                        "required_inputs":["weapon_allocations","target_allocations"],"display_label":"Submit Allocations",
                        "proposal_schema_ref":null}]
                },
                "payload":{"submission_kind":"select_attack_weapon_group","game_id":"game-Test","battle_round":2,
                    "phase":"shooting","sequence_id":"Sequence-A","attacker_player_id":"player-a",
                    "attacking_unit_instance_id":"Unit-A","target_unit_instance_id":"Unit-B","group_ids":["$first","$second"]}
            }
        }
    })");
    Wire.ReplaceInline(TEXT("$placed"), TEXT(R"("entity_kind":"model","state":"placed",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
        "geometry":{"support_shape":{"kind":"rectangle","length_inches":7,"width_inches":5,
            "radius_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}})"));
    Wire.ReplaceInline(TEXT("$first"), bIchorFirst ? IchorGroup : SkullGroup);
    Wire.ReplaceInline(TEXT("$second"), bIchorFirst ? SkullGroup : IchorGroup);
    Wire.ReplaceInline(TEXT("$option1"), *GroupOption(!bIchorFirst));
    Wire.ReplaceInline(TEXT("$option2"), *GroupOption(bIchorFirst));
    return Wire;
}

bool ReadGroups(const FString& Wire, FLiveCoreState& State, const TCHAR* Viewer = TEXT("player-a"))
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, Viewer, TEXT("game-Test"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWeaponGroupChoicesTest,
    "Warhammer.LiveCore.Unit.Shooting.WeaponGroupChoices", LiveCoreWeaponGroupTest::GroupFlags)
bool FLiveCoreWeaponGroupChoicesTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreWeaponGroupTest;
    namespace Boundary = Warhammer::Migration::E01;
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    for (bool bIchorFirst : {false, true})
    {
        if (!TestTrue(TEXT("Two pending groups are ordinary finite choices"), ReadGroups(GroupProjection(bIchorFirst), State) &&
            State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.WeaponGroups.IsSet() &&
            State.Options.Num() == 2 && !State.Shooting && !State.AttackCount.IsSet() && !State.AttackDice.IsSet())) { return false; }
        TestEqualSensitive(TEXT("Shooting unit"), State.WeaponGroups->ShooterId, FString(TEXT("Unit-A")));
        TestEqualSensitive(TEXT("Target unit"), State.WeaponGroups->TargetId, FString(TEXT("Unit-B")));
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const bool bIchor = bIchorFirst == (Index == 0);
            const FString Id = bIchor ? IchorGroup : SkullGroup;
            const auto& Option = State.Options[Index];
            TestTrue(TEXT("Offered group is actionable"), Option.bAvailable);
            TestEqualSensitive(TEXT("The option retains its issued identity"), Option.Id, Id);
            TestEqualSensitive(TEXT("Profile determines the name, without displaying zero attacks"), Option.Label,
                FString(bIchor ? TEXT("Resolve Ichor cannon") : TEXT("Resolve Skullhurler")));
            const FString Body = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("choose-group"), State.SessionRevision,
                State.RequestId, Option.Id);
            Boundary::FCommandEnvelope Envelope;
            Boundary::FReadError Error;
            if (!TestTrue(TEXT("Ordinary finite command"), Boundary::ReadCommandEnvelope(
                Body, Envelope, Error, Boundary::EWireProfile::Contract49) && Envelope.RequestId.IsSet() &&
                Envelope.SubmissionKind.Equals(TEXT("finite_option"), ESearchCase::CaseSensitive))) { return false; }
            TestEqualSensitive(TEXT("Group request"), Envelope.RequestId.GetValue(), FString(TEXT("viewer-A:Groups.7")));
            TestEqual(TEXT("Current viewer revision"), Envelope.ExpectedSessionRevision, int64(93));
            const auto Submission = Envelope.Json->GetObjectField(TEXT("submission"));
            TestEqual(TEXT("No group details added to submission"), Submission->Values.Num(), 2);
            TestEqualSensitive(TEXT("Exact group selection"), Submission->GetStringField(TEXT("option_id")), Id);
        }
    }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears issuer and controls"), !State.WeaponGroups.IsSet() && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreWeaponGroupScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.WeaponGroupScope", LiveCoreWeaponGroupTest::GroupFlags)
bool FLiveCoreWeaponGroupScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreWeaponGroupTest;
    using Presentation = ELiveCoreDecisionPresentation;
    FLiveCoreState State;
    const FString Wire = GroupProjection();
    auto Refresh = [&]() { return ReadGroups(Wire, State) && State.WeaponGroups.IsSet(); };
    auto Plain = [&]()
    {
        return State.DecisionPresentation == Presentation::FiniteOptions && !State.WeaponGroups.IsSet() &&
            State.Options.Num() == 2 && State.Options[0].bAvailable && State.Options[1].bAvailable &&
            State.Options[0].Id.Equals(SkullGroup, ESearchCase::CaseSensitive) &&
            State.Options[1].Id.Equals(IchorGroup, ESearchCase::CaseSensitive) &&
            State.Options[0].Label.Equals(SkullGroup, ESearchCase::CaseSensitive) &&
            State.Options[1].Label.Equals(IchorGroup, ESearchCase::CaseSensitive);
    };
    auto Cleared = [&](Presentation Expected)
    { return State.DecisionPresentation == Expected && !State.WeaponGroups.IsSet() && State.Options.IsEmpty(); };
    if (!TestTrue(TEXT("Valid group selection"), Refresh())) { return false; }
    // The options precede the request context, so a one-site mutation of a
    // repeated key changes just the first option. Both labels must fall back.
    auto Fallback = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From));
        TestTrue(Label, ReadGroups(Changed, State) && Plain());
    };
    Fallback(TEXT("Different phase"), TEXT(R"("phase":"shooting")"), TEXT(R"("phase":"fight")"));
    Fallback(TEXT("Different round"), TEXT(R"("game_id":"game-Test","battle_round":2)"), TEXT(R"("game_id":"game-Test","battle_round":1)"));
    Fallback(TEXT("Different attacker"), TEXT(R"("attacker_player_id":"player-a")"), TEXT(R"("attacker_player_id":"player-b")"));
    Fallback(TEXT("Unknown shooter"), TEXT(R"("attacking_unit_instance_id":"Unit-A")"), TEXT(R"("attacking_unit_instance_id":"Unit-C")"));
    Fallback(TEXT("Other formation"), TEXT(R"("rules_unit_instance_id":"Unit-B")"), TEXT(R"("rules_unit_instance_id":"Unit-C")"));
    Fallback(TEXT("Friendly target"), TEXT(R"("owner_player_id":"player-b")"), TEXT(R"("owner_player_id":"player-a")"));
    Fallback(TEXT("Other selected unit"), TEXT(R"("selected_entity_ids":["Unit-B"])"), TEXT(R"("selected_entity_ids":["Unit-A"])"));
    Fallback(TEXT("Wrong entity kind"), TEXT(R"("entity_kinds":["weapon_group"])"), TEXT(R"("entity_kinds":["die"])"));
    Fallback(TEXT("Wrong interaction"), TEXT(R"("interaction_kind":"weapon_allocation_matrix")"), TEXT(R"("interaction_kind":"dice_selection")"));
    Fallback(TEXT("Wrong inputs"), TEXT(R"(["weapon_allocations","target_allocations"])"), TEXT(R"(["selected_option"])"));
    Fallback(TEXT("Wrong variant"), TEXT(R"("variant_id":"finite_option")"), TEXT(R"("variant_id":"other")"));
    Fallback(TEXT("Unknown candidate"), TEXT(R"("candidate_option_ids":["attack-group:13aa14b307000001")"),
        TEXT(R"("candidate_option_ids":["unissued")"));
    Fallback(TEXT("Wrong group inventory"), TEXT(R"("group_ids":["attack-group:13aa14b307000001")"), TEXT(R"("group_ids":["other")"));
    Fallback(TEXT("Group identity drift"), TEXT(R"("group_id":"attack-group:13aa14b307000001")"), TEXT(R"("group_id":"other")"));
    Fallback(TEXT("Not a group selection"), TEXT(R"("submission_kind":"select_attack_weapon_group")"), TEXT(R"("submission_kind":"other")"));
    Fallback(TEXT("Wrong attack sequence"), TEXT("Sequence-A"), TEXT("sequence-A"));
    Fallback(TEXT("Wrong selection target"), TEXT(R"("target_unit_instance_id":"Unit-B")"), TEXT(R"("target_unit_instance_id":"Unit-C")"));
    Fallback(TEXT("Wrong group target"), TEXT(R"("target_unit_instance_id":"Unit-B","target_has_character")"),
        TEXT(R"("target_unit_instance_id":"Unit-C","target_has_character")"));
    Fallback(TEXT("Wrong contribution target"), TEXT(R"("target_unit_instance_id":"Unit-B","attacks")"),
        TEXT(R"("target_unit_instance_id":"Unit-C","attacks")"));
    Fallback(TEXT("Wrong signature shooter"), TEXT(R"("signature":{"attacker_model_instance_id":"Model-A")"),
        TEXT(R"("signature":{"attacker_model_instance_id":"Model-C")"));
    Fallback(TEXT("Wrong visible model"), TEXT(R"("target_visible_model_ids":["Model-B"])"), TEXT(R"("target_visible_model_ids":["Model-C"])"));
    Fallback(TEXT("Out of range"), TEXT(R"("target_in_range_model_ids":["Model-B"])"), TEXT(R"("target_in_range_model_ids":[])"));
    Fallback(TEXT("Snap shot"), TEXT(R"("shooting_type":"normal")"), TEXT(R"("shooting_type":"snap")"));
    Fallback(TEXT("Firing Deck signature"), TEXT(R"("firing_deck_source_unit_instance_id":null)"),
        TEXT(R"("firing_deck_source_unit_instance_id":"Unit-C")"));
    Fallback(TEXT("Multiple physical pools"), TEXT(R"("pool_indices":[1])"), TEXT(R"("pool_indices":[1,0])"));
    Fallback(TEXT("Boolean pool index"), TEXT(R"("pool_indices":[1])"), TEXT(R"("pool_indices":[true])"));
    Fallback(TEXT("Missing contributions"), TEXT(R"("contributions":)"), TEXT(R"("other":)"));
    Fallback(TEXT("Different contribution index"), TEXT(R"("pool_index":1)"), TEXT(R"("pool_index":0)"));
    Fallback(TEXT("Group already rolled"), TEXT(R"("total_attacks":0)"), TEXT(R"("total_attacks":5)"));
    Fallback(TEXT("Contribution already rolled"), TEXT(R"("attacks":0)"), TEXT(R"("attacks":5)"));
    Fallback(TEXT("Repeated weapon instance"), TEXT("Copy.23"), TEXT("Copy.12"));
    Fallback(TEXT("Other physical shooter"), TEXT(R"("Copy.23","attacker_model_instance_id":"Model-A")"),
        TEXT(R"("Copy.23","attacker_model_instance_id":"Model-C")"));
    Fallback(TEXT("Wargear mismatch"), TEXT(R"("wargear_id":"000002642:skullhurler")"), TEXT(R"("wargear_id":"000002642:ichor-cannon")"));
    Fallback(TEXT("Other profile"), TEXT("000002642:ichor-cannon:standard"), TEXT("000002642:ichor-cannon:alternate"));
    Fallback(TEXT("Firing Deck contribution"), TEXT(R"("firing_deck_source_model_instance_id":null}])"),
        TEXT(R"("firing_deck_source_model_instance_id":"Model-C"}])"));
    const FString DuplicatePool = Wire.Replace(TEXT(R"("pool_indices":[1])"), TEXT(R"("pool_indices":[0])"))
        .Replace(TEXT(R"("pool_index":1)"), TEXT(R"("pool_index":0)"));
    TestTrue(TEXT("Two internally consistent groups cannot reuse a pool"), ReadGroups(DuplicatePool, State) && Plain());
    const FString OutOfRange = Wire.Replace(TEXT(R"("pool_indices":[1])"), TEXT(R"("pool_indices":[2])"))
        .Replace(TEXT(R"("pool_index":1)"), TEXT(R"("pool_index":2)"));
    TestTrue(TEXT("Pool must be one of the two contributions"), ReadGroups(OutOfRange, State) && Plain());
    FString Error;
    TestTrue(TEXT("Unverified game keeps the finite choices only"), Refresh() &&
        LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error) && Plain());
    if (!TestTrue(TEXT("Valid choices before refresh"), Refresh())) { return false; }
    const uint64 Version = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Invalidation clears group context and options"), Cleared(Presentation::Unavailable));
    TestFalse(TEXT("Another viewer cannot restore this projection"), ReadGroups(Wire, State, TEXT("player-b")));
    TestFalse(TEXT("Older response cannot restore the controls"),
        ReadGroups(Wire.Replace(TEXT(R"("session_revision":93)"), TEXT(R"("session_revision":92)")), State));
    TestTrue(TEXT("Only a current refresh restores the groups"), Cleared(Presentation::Unavailable) &&
        Refresh() && State.ProjectionVersion > Version);
    TestTrue(TEXT("Another actor removes both controls"), ReadGroups(Wire.Replace(
        TEXT(R"("actor_id":"player-a")"), TEXT(R"("actor_id":"player-b")")), State) && Cleared(Presentation::OtherActor));
    FLiveCoreState Other;
    const FString OpposingView = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("Opposing viewer sees no group actions"), ReadGroups(OpposingView, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.WeaponGroups.IsSet() && Other.Options.IsEmpty());
    const int32 At = Wire.Find(TEXT("\"pending_decision\":"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic group request"), At != INDEX_NONE)) { return false; }
    const FString Prefix = Wire.Left(At) + TEXT("\"pending_decision\":");
    const FString Hidden = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "decision_type":"hidden_decision","options":[]}}})");
    TestTrue(TEXT("Hidden replacement removes the request and options"), Refresh() && ReadGroups(Hidden, State) &&
        Cleared(Presentation::Hidden) && State.RequestId.IsEmpty());
    TestTrue(TEXT("No pending request clears the group view"), Refresh() && ReadGroups(Prefix + TEXT("null}}"), State) &&
        Cleared(Presentation::NoPending));
    return true;
}

#endif
