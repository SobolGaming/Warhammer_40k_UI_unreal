#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"

namespace LiveCoreAttackDieTest
{
constexpr EAutomationTestFlags DieFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

// Synthetic 49.3 player projection. The option for index 1 comes first.
FString DieProjection()
{
    FString Wire = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"session-Test",
        "visibility_role":"player","session_revision":73,"projection_state_hash":"snapshot",
        "projection":{
            "projection_schema":"game-view-v14-viewer-identities","projection_state_hash":"snapshot",
            "viewer_role":"player","viewer_player_id":"player-a","game_id":"game-Test",
            "stage":"battle","current_setup_step":null,"current_battle_phase":"shooting",
            "battle_round":2,"active_player_id":"player-a","public_secondary_mission_choices":[],
            "battlefield_view":{
                "coordinate_space":"battlefield_inches_right_handed_z_up",
                "bounds":{"min_x_inches":0,"min_y_inches":0,"max_x_inches":44,"max_y_inches":60},
                "authoritative":{"terrain_features_by_id":{},"objectives_by_id":{},"models_by_id":{}}
            },
            "pending_proposal":null,"pending_decision":{
                "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Request-Die",
                "decision_type":"select_dice_reroll","actor_id":"player-a","is_parameterized":false,
                "options":[
                    {"option_id":"reroll:1","label":"Reroll dice 1","payload":{"selected_indices":[1]}},
                    {"option_id":"reroll:0","label":"Reroll dice 0","payload":{"selected_indices":[0]}}
                ],
                "interaction":{
                    "schema_version":"interaction-descriptor-v2-variants","interaction_kind":"dice_selection",
                    "submission_kind":"finite","proposal_kind":null,"required_inputs":["selected_dice"],
                    "selected_entity_ids":[],"display_hints":{"confirm_label":"Confirm Dice","decline_label":null},
                    "constraints":{
                        "candidate_option_ids":["reroll:1","reroll:0"],"entity_kinds":["die"],"placement_kinds":[],
                        "minimum_selections":null,"maximum_selections":null,"maximum_distance_in":null,
                        "minimum_enemy_distance_in":null,"exact_model_count":null,"must_preserve_coherency":null,
                        "may_enter_engagement_range":null,"submission_schema_ref":"finite-submission.schema.json",
                        "proposal_schema_ref":null
                    },
                    "submission_variants":[{"variant_id":"finite_option","interaction_kind":"dice_selection",
                        "required_inputs":["selected_dice"],"display_label":"Confirm Dice","proposal_schema_ref":null}]
                },
                "payload":{
                    "roll_id":"Roll-A","roll_type":"number_of_attacks_roll","current_values":[6,2],
                    "allowed_selections":[[0],[1]],
                    "permission":{"source_id":"Source-A","timing_window":"Window-A","owning_player_id":"player-a",
                        "eligible_roll_type":"number_of_attacks_roll","component_selection_policy":"component_selection",
                        "allowed_component_selections":[[0],[1]]},
                    "command_reroll_context":{
                        "stratagem_use":{
                            "use_id":"Use-A","player_id":"player-a","active_player_id":"player-a",
                            "battle_round":2,"phase":"shooting","timing_window_id":"Window-A","request_id":"Request-Use",
                            "result_id":"Result-Use","selected_option_id":"use-stratagem:command-reroll:target:Unit-A",
                            "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"Unit-A"},
                            "targeted_unit_instance_ids":["Unit-A"],"affected_unit_instance_ids":["Unit-A"],
                            "command_point_cost":1,"command_point_transaction_id":"Spend-A",
                            "source_id":"Source-A","handler_id":"core:command-reroll","stratagem_id":"command-reroll",
                            "effects_resolved":true,"unresolved_reason":null,"effect_selection":null,"effect_payload":null
                        },
                        "stratagem_context":{
                            "game_id":"game-Test","player_id":"player-a","active_player_id":"player-a",
                            "phase":"shooting","battle_round":2,"timing_window_id":"Window-A","trigger_kind":"after_dice_roll",
                            "trigger_payload":{"roll_id":"Roll-A","roll_type":"number_of_attacks_roll","source_phase":"shooting",
                                "affected_unit_instance_id":"Unit-A","ranged_attack_count_scope_id":"Scope-A","dice_roll_state":$roll}
                        },
                        "roll_state":$roll
                    }
                }
            }
        }
    })");
    Wire.ReplaceInline(TEXT("$roll"), TEXT(R"({"original_result":{"roll_id":"Roll-A","source":"rng","values":[6,2],"total":8,
        "spec":{"expression":{"quantity":2,"sides":6,"modifier":0},"actor_id":"player-a","roll_type":"number_of_attacks_roll",
            "reason":"Attack count","reroll_forbidden_rule_ids":[]}},
        "current_values":[6,2],"current_total":8,"rerolls":[],"result_override":null})"));
    return Wire;
}

bool ReadDie(const FString& Wire, FLiveCoreState& State, const TCHAR* Viewer = TEXT("player-a"))
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, Viewer, TEXT("game-Test"));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackDieChoicesTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackDieChoices", LiveCoreAttackDieTest::DieFlags)
bool FLiveCoreAttackDieChoicesTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackDieTest;
    namespace Boundary = Warhammer::Migration::E01;
    const FString Wire = DieProjection();
    FLiveCoreState State;
    State.SessionId = TEXT("session-Test");
    auto Read = [&](const FString& Body)
    {
        return ReadDie(Body, State) && State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions &&
            State.Options.Num() == 2 && State.AttackDice.IsSet() && !State.AttackCount.IsSet();
    };
    if (!TestTrue(TEXT("The two private die choices remain finite"), Read(Wire))) { return false; }
    TestEqualSensitive(TEXT("Affected unit"), State.AttackDice->UnitId, FString(TEXT("Unit-A")));
    TestTrue(TEXT("Faces retain the original roll order"), State.AttackDice->Faces[0] == 6 && State.AttackDice->Faces[1] == 2);
    TestEqualSensitive(TEXT("First offered option selects the second die"), State.Options[0].Label, FString(TEXT("Die 2   /   showing 2")));
    TestEqualSensitive(TEXT("Second offered option selects the first die"), State.Options[1].Label, FString(TEXT("Die 1   /   showing 6")));

    // Give equal dice distinct opaque aliases. The submitted ID must come from the
    // option, even when neither its label nor its position identifies the die.
    const FString Tied = Wire.Replace(TEXT("[6,2]"), TEXT("[4,4]"))
        .Replace(TEXT("reroll:1"), TEXT("Issued:Z.8")).Replace(TEXT("reroll:0"), TEXT("Issued:A.3"));
    if (!TestTrue(TEXT("Equal faces have two separate choices"), Read(Tied))) { return false; }
    TestTrue(TEXT("The refreshed faces replace the previous values"), State.AttackDice->Faces[0] == 4 && State.AttackDice->Faces[1] == 4);
    TestEqualSensitive(TEXT("Second die alias"), State.AttackDice->OptionIds[1], FString(TEXT("Issued:Z.8")));
    TestEqualSensitive(TEXT("First die alias"), State.AttackDice->OptionIds[0], FString(TEXT("Issued:A.3")));
    TestEqualSensitive(TEXT("Second die on a tie"), State.Options[0].Label, FString(TEXT("Die 2   /   showing 4")));
    TestEqualSensitive(TEXT("First die on a tie"), State.Options[1].Label, FString(TEXT("Die 1   /   showing 4")));
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const auto& Option = State.Options[Index];
        TestTrue(TEXT("Choice remains available"), Option.bAvailable);
        TestEqualSensitive(TEXT("Option ID mapped by die index"), Option.Id, State.AttackDice->OptionIds[1 - Index]);
        const FString Command = LiveCoreProtocol::MakeFiniteCommand(State.SessionId, TEXT("choose-Test"), State.SessionRevision,
            State.RequestId, Option.Id);
        Boundary::FCommandEnvelope Envelope;
        Boundary::FReadError Error;
        if (!TestTrue(TEXT("Ordinary issued finite submission"), Boundary::ReadCommandEnvelope(
            Command, Envelope, Error, Boundary::EWireProfile::Contract49) && Envelope.SubmissionKind == TEXT("finite_option"))) { return false; }
        TestEqual(TEXT("Viewer's current revision"), Envelope.ExpectedSessionRevision, int64(73));
        TestEqualSensitive(TEXT("Private request, not the prior use"), Envelope.RequestId.GetValue(), FString(TEXT("Request-Die")));
        TestEqualSensitive(TEXT("Exact selected option on the wire"),
            Envelope.Json->GetObjectField(TEXT("submission"))->GetStringField(TEXT("option_id")), Option.Id);
    }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("No stale dice after dispatch"), !State.AttackDice.IsSet() && State.Options.IsEmpty() && State.RequestId.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackDieScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackDieScope", LiveCoreAttackDieTest::DieFlags)
bool FLiveCoreAttackDieScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackDieTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Wire = DieProjection();
    FLiveCoreState State;
    auto Refresh = [&]() { return ReadDie(Wire, State) && State.AttackDice.IsSet(); };
    auto Plain = [&]()
    {
        return State.DecisionPresentation == Presentation::FiniteOptions && !State.AttackDice.IsSet() &&
            State.Options.Num() == 2 && State.Options[0].Id == TEXT("reroll:1") && State.Options[1].Id == TEXT("reroll:0") &&
            State.Options[0].Label.Equals(TEXT("Reroll dice 1"), ESearchCase::CaseSensitive) &&
            State.Options[1].Label.Equals(TEXT("Reroll dice 0"), ESearchCase::CaseSensitive);
    };
    if (!TestTrue(TEXT("Initial private choices"), Refresh())) { return false; }
    auto Fallback = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        FString Changed = Wire;
        if (!TestEqual(Label, Changed.ReplaceInline(From, To, ESearchCase::CaseSensitive), 1)) { return; }
        TestTrue(Label, ReadDie(Changed, State) && Plain());
    };
    Fallback(TEXT("Duplicate index"), TEXT(R"("selected_indices":[1])"), TEXT(R"("selected_indices":[0])"));
    Fallback(TEXT("Index outside roll"), TEXT(R"("selected_indices":[1])"), TEXT(R"("selected_indices":[2])"));
    Fallback(TEXT("Boolean index"), TEXT(R"("selected_indices":[0])"), TEXT(R"("selected_indices":[false])"));
    Fallback(TEXT("Fractional index"), TEXT(R"("selected_indices":[1])"), TEXT(R"("selected_indices":[1.0])"));
    Fallback(TEXT("Two selected dice"), TEXT(R"("selected_indices":[0])"), TEXT(R"("selected_indices":[0,1])"));
    Fallback(TEXT("Unknown candidate"), TEXT(R"(["reroll:1","reroll:0"])"), TEXT(R"(["reroll:1","reroll:9"])"));
    Fallback(TEXT("Wrong variant"), TEXT(R"("variant_id":"finite_option")"), TEXT(R"("variant_id":"other")"));
    Fallback(TEXT("Duplicate allowed selection"), TEXT(R"("allowed_selections":[[0],[1]])"), TEXT(R"("allowed_selections":[[1],[1]])"));
    Fallback(TEXT("Contradictory selection limit"), TEXT(R"("minimum_selections":null)"), TEXT(R"("minimum_selections":2)"));
    Fallback(TEXT("Empty use identity"), TEXT(R"("use_id":"Use-A")"), TEXT(R"("use_id":"  ")"));
    Fallback(TEXT("Missing permission"), TEXT(R"("permission":)"), TEXT(R"("unknown":)"));
    Fallback(TEXT("Wrong owner"), TEXT(R"("owning_player_id":"player-a")"), TEXT(R"("owning_player_id":"player-b")"));
    Fallback(TEXT("Other source"), TEXT(R"("permission":{"source_id":"Source-A")"), TEXT(R"("permission":{"source_id":"source-A")"));
    Fallback(TEXT("Different window"), TEXT(R"("timing_window":"Window-A")"), TEXT(R"("timing_window":"Window-B")"));
    Fallback(TEXT("Whole roll"), TEXT(R"("component_selection")"), TEXT(R"("whole_roll")"));
    Fallback(TEXT("Permission omits one die"), TEXT(R"("allowed_component_selections":[[0],[1]])"),
        TEXT(R"("allowed_component_selections":[[0]])"));
    Fallback(TEXT("Permission for another roll"), TEXT(R"("eligible_roll_type":"number_of_attacks_roll")"),
        TEXT(R"("eligible_roll_type":"hit_roll")"));
    Fallback(TEXT("Mismatched requested faces"), TEXT(R"("roll_type":"number_of_attacks_roll","current_values":[6,2])"),
        TEXT(R"("roll_type":"number_of_attacks_roll","current_values":[2,6])"));
    Fallback(TEXT("Mismatched trigger identity"), TEXT(R"("trigger_payload":{"roll_id":"Roll-A")"),
        TEXT(R"("trigger_payload":{"roll_id":"Roll-B")"));
    Fallback(TEXT("Other unit"), TEXT(R"("target_unit_instance_id":"Unit-A")"), TEXT(R"("target_unit_instance_id":"Unit-B")"));
    Fallback(TEXT("Unresolved use"), TEXT(R"("effects_resolved":true)"), TEXT(R"("effects_resolved":false)"));
    Fallback(TEXT("Reused parent request"), TEXT("Request-Use"), TEXT("Request-Die"));
    Fallback(TEXT("Different roll copy"), TEXT(R"("roll_state":{"original_result":{"roll_id":"Roll-A")"),
        TEXT(R"("roll_state":{"original_result":{"roll_id":"Roll-B")"));
    Fallback(TEXT("Wrong phase"), TEXT(R"("current_battle_phase":"shooting")"), TEXT(R"("current_battle_phase":"fight")"));
    Fallback(TEXT("No ranged count scope"), TEXT("Scope-A"), TEXT(" "));
    if (!TestTrue(TEXT("Valid choices before refresh"), Refresh())) { return false; }
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Another viewer cannot restore these details"), ReadDie(Wire, State, TEXT("player-b")));
    TestFalse(TEXT("Older response cannot restore these details"),
        ReadDie(Wire.Replace(TEXT(R"("session_revision":73)"), TEXT(R"("session_revision":72)")), State));
    TestTrue(TEXT("Refresh invalidates the private offer"), !State.AttackDice.IsSet() && State.Options.IsEmpty());
    FString Error;
    TestTrue(TEXT("Unverified game retains the plain choices"), Refresh() &&
        LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error) && Plain());
    TestTrue(TEXT("Another actor has no controls"), Refresh() && ReadDie(Wire.Replace(
        TEXT(R"("decision_type":"select_dice_reroll","actor_id":"player-a")"),
        TEXT(R"("decision_type":"select_dice_reroll","actor_id":"player-b")")), State) &&
        State.DecisionPresentation == Presentation::OtherActor && State.Options.IsEmpty() && !State.AttackDice.IsSet());
    const int32 At = Wire.Find(TEXT("\"pending_decision\":"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic pending request"), At != INDEX_NONE)) { return false; }
    const FString Hidden = Wire.Left(At)
        + TEXT(R"("pending_decision":{"schema_version":"decision-request-view-v6-viewer-identities","request_id":"hidden-request",
            "actor_id":null,"decision_type":"hidden_decision","is_parameterized":false,"interaction":null,
            "options":[],"payload":{"hidden":true,"secret":true}}}})");
    TestTrue(TEXT("Hidden replacement clears all die details"), Refresh() && ReadDie(Hidden, State) &&
        State.DecisionPresentation == Presentation::Hidden && State.RequestId.IsEmpty() && State.Options.IsEmpty() && !State.AttackDice.IsSet());
    TestTrue(TEXT("No decision clears the offer"), Refresh() && ReadDie(Wire.Left(At) + TEXT(R"("pending_decision":null}})"), State) &&
        State.DecisionPresentation == Presentation::NoPending && State.Options.IsEmpty() && !State.AttackDice.IsSet());
    return true;
}

#endif
