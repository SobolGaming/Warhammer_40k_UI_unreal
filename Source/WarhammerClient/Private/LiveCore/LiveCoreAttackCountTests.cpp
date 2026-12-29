#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Migration/CoreBoundaryEvidence.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace LiveCoreAttackCountTest
{
constexpr EAutomationTestFlags CountFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;
constexpr const TCHAR* UseId = TEXT("use-stratagem:command-reroll:target:Unit-A");
constexpr const TCHAR* PassId = TEXT("decline_stratagem_window");

// Synthetic public 49.3 fields. Options and legal actions have opposite orders.
FString CountProjection()
{
    FString Wire = TEXT(R"({
        "schema_version":"session-projection-v10-viewer-identities","session_id":"session-Test",
        "visibility_role":"player","session_revision":56,"projection_state_hash":"snapshot",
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
                "schema_version":"decision-request-view-v6-viewer-identities","request_id":"Request-A",
                "decision_type":"use_stratagem","actor_id":"player-a","is_parameterized":false,
                "options":[
                    {"option_id":"$use","label":"Command Re-roll","payload":{
                        "submission_kind":"use_stratagem","context":$context,"effect_selection":null,
                        "catalog_record":{"availability_kind":"core","disabled":false,"definition":{
                            "stratagem_id":"command-reroll","handler_id":"core:command-reroll","name":"Command Re-roll",
                            "timing":{"trigger_kind":"after_dice_roll","phase":null,"timing_window_id":null},
                            "target_spec":{"target_kind":"friendly_unit"},"command_point_cost":1,
                            "eligible_roll_types":["hit_roll","number_of_attacks_roll"]}},
                        "target_binding":{"target_kind":"friendly_unit","target_player_id":"player-a","target_unit_instance_id":"Unit-A"},
                        "opportunity_submission":{$submission,"action":$reroll}}},
                    {"option_id":"$decline","label":"Decline Stratagem Window","payload":{
                        "submission_kind":"decline_stratagem_window","opportunity_submission":{$submission,"action":$pass}}}
                ],
                "payload":{
                    "finite":true,"submission_family":"opportunity_window","opportunity_window_id":"Window-A",
                    "legal_action_fingerprint":"Fingerprint","stratagem_context":$context,
                    "opportunity_window":{
                        "window_id":"Window-A","state_hash":"State-A","sequence_number":51,"revision":1,
                        "anchor_event_ids":["Event-A"],"acting_player_id":"player-a","priority_order":["player-a"],
                        "eligible_player_ids":["player-a"],"default_action_id":"$decline",
                        "legal_actions":[$pass,$reroll],"closes_on":"all_players_pass_current_revision",
                        "metadata":{"roll_id":"Roll-A","roll_type":"number_of_attacks_roll","phase":"shooting"},
                        "timing_window":{"window_id":"Window-A","game_id":"game-Test","battle_round":2,
                            "phase":"shooting","active_player_id":"player-a","trigger_event_id":"Event-A",
                            "descriptor":{"descriptor_id":"descriptor","trigger_kind":"after_dice_roll","phase":"shooting",
                                "source_rule_id":"core:command-reroll","source_step":"number_of_attacks_roll",
                                "metadata":{$target}}}
                    }
                }
            }
        }
    })");
    Wire.ReplaceInline(TEXT("$submission"), TEXT(R"("submission_kind":"opportunity_action","window_id":"Window-A",
        "legal_action_fingerprint":"Fingerprint","sequence_number":51,"revision":1,"state_hash":"State-A")"));
    Wire.ReplaceInline(TEXT("$pass"), TEXT(R"({"action_id":"$decline","action_kind":"pass","controller_id":null,
        "source_id":"core:pass","label":"Decline Command Re-roll","cost":[],"target_ids":[],"target_spec":null,
        "batching_mode":"none","payload":{"pass":true}})"));
    Wire.ReplaceInline(TEXT("$reroll"), TEXT(R"({"action_id":"$use","action_kind":"reroll","controller_id":"player-a",
        "source_id":"core:command-reroll","label":"Command Re-roll","cost":[{"resource":"cp","amount":1}],
        "target_ids":["Unit-A"],"target_spec":{$target},"batching_mode":"one_of",
        "payload":{"stratagem_id":"command-reroll","option_id":"$use","roll_state":$roll}})"));
    Wire.ReplaceInline(TEXT("$context"), TEXT(R"({"player_id":"player-a","game_id":"game-Test","battle_round":2,
        "phase":"shooting","active_player_id":"player-a","trigger_kind":"after_dice_roll","timing_window_id":"Window-A",
        "trigger_payload":{$target,"source_phase":"shooting","ranged_attack_count_scope_id":"Scope-A","dice_roll_state":$roll}})"));
    Wire.ReplaceInline(TEXT("$target"), TEXT(R"("affected_unit_instance_id":"Unit-A","roll_id":"Roll-A","roll_type":"number_of_attacks_roll")"));
    Wire.ReplaceInline(TEXT("$roll"), TEXT(R"({"original_result":{"roll_id":"Roll-A","source":"rng","values":[5,2],"total":7,
        "spec":{"expression":{"quantity":2,"sides":6,"modifier":0},"actor_id":"player-a","roll_type":"number_of_attacks_roll",
            "reason":"Attack count","reroll_forbidden_rule_ids":[]}},
        "current_values":[5,2],"current_total":7,"rerolls":[],"result_override":null})"));
    Wire.ReplaceInline(TEXT("$use"), UseId);
    Wire.ReplaceInline(TEXT("$decline"), PassId);
    return Wire;
}

void AddRollInteraction(FString& Wire)
{
    Wire.ReplaceInline(TEXT(R"("is_parameterized":false,)"), TEXT(R"("is_parameterized":false,
        "interaction":{"schema_version":"interaction-descriptor-v2-variants","interaction_kind":"opportunity_window",
            "submission_kind":"finite","proposal_kind":null,"selected_entity_ids":[],"required_inputs":["selected_option"],
            "constraints":{"candidate_option_ids":["$use","$decline"],"entity_kinds":[],"placement_kinds":[],
                "exact_model_count":null,"minimum_selections":1,"maximum_selections":1,"maximum_distance_in":null,
                "minimum_enemy_distance_in":null,"may_enter_engagement_range":null,"must_preserve_coherency":null,
                "proposal_schema_ref":null,"submission_schema_ref":"finite-submission.schema.json"},
            "display_hints":{"confirm_label":"Resolve Opportunity","decline_label":"Decline"},
            "submission_variants":[{"variant_id":"finite_option","interaction_kind":"opportunity_window",
                "required_inputs":["selected_option"],"display_label":"Resolve Opportunity","proposal_schema_ref":null}]},)"));
    Wire.ReplaceInline(TEXT("$use"), UseId);
    Wire.ReplaceInline(TEXT("$decline"), PassId);
}

FString D3Projection(const TCHAR* Face = TEXT("3"))
{
    FString Wire = CountProjection();
    AddRollInteraction(Wire);
    Wire.ReplaceInline(TEXT(R"("session_id":"session-Test")"), TEXT(R"("session_id":"session-Test","game_id":"game-Test")"));
    Wire.ReplaceInline(TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":null,"nested_interaction_requests":[])"));
    Wire.ReplaceInline(TEXT(R"("models_by_id":{})"), TEXT(R"("models_by_id":{
        "Shooter":{"model_instance_id":"Shooter","owner_player_id":"player-a","entity_kind":"model","state":"placed",
            "unit_instance_id":"Unit-A","rules_unit_instance_id":"Unit-A",
            "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
            "geometry":{"support_shape":{"kind":"ellipse","length_inches":4.75,"width_inches":3.625,
                "radius_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}},
            "pose":{"position":{"x_inches":20,"y_inches":20,"z_inches":0},"facing_degrees":90}}
    })"));
    Wire.ReplaceInline(TEXT(R"("quantity":2,"sides":6)"), TEXT(R"("quantity":1,"sides":3)"));
    Wire.ReplaceInline(TEXT("[5,2]"), *FString::Printf(TEXT("[%s]"), Face));
    Wire.ReplaceInline(TEXT(R"("total":7)"), *FString::Printf(TEXT("\"total\":%s"), Face));
    Wire.ReplaceInline(TEXT(R"("current_total":7)"), *FString::Printf(TEXT("\"current_total\":%s"), Face));
    return Wire;
}

FString ChargeProjection()
{
    FString Wire = CountProjection();
    Wire.ReplaceInline(TEXT("shooting"), TEXT("charge"));
    Wire.ReplaceInline(TEXT("number_of_attacks_roll"), TEXT("charge_roll"));
    Wire.ReplaceInline(TEXT("ranged_attack_count_scope_id"), TEXT("charge_action_id"));
    Wire.ReplaceInline(TEXT("Scope-A"), TEXT("charge-roll:Result-A"));
    Wire.ReplaceInline(TEXT("Attack count"), TEXT("Charge distance for Unit-A"));
    return Wire;
}

bool ReadCount(const FString& Wire, FLiveCoreState& State, const TCHAR* Viewer = TEXT("player-a"))
{
    FString Error;
    return LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, Viewer, TEXT("game-Test"));
}

bool HasChoices(const FLiveCoreState& State)
{
    return State.DecisionPresentation == ELiveCoreDecisionPresentation::FiniteOptions && State.Options.Num() == 2 &&
        State.Options[0].Id.Equals(UseId, ESearchCase::CaseSensitive) && State.Options[1].Id.Equals(PassId, ESearchCase::CaseSensitive);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackCountDetailsTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackCountDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreAttackCountDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    const FString Wire = CountProjection();
    FLiveCoreState State;
    if (!TestTrue(TEXT("Two issued choices and optional roll details"), ReadCount(Wire, State) &&
        HasChoices(State) && State.AttackCount.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Affected unit"), State.AttackCount->UnitId, FString(TEXT("Unit-A")));
    TestEqualSensitive(TEXT("Issued reroll option"), State.AttackCount->RerollOption, State.Options[0].Id);
    TestTrue(TEXT("Ordered faces, pending total and CP cost"), State.AttackCount->First == 5 &&
        State.AttackCount->Second == 2 && State.AttackCount->Total == 7 && State.AttackCount->Cost == 1);
    TestTrue(TEXT("Price follows the matching legal action"), ReadCount(Wire.Replace(TEXT("\"amount\":1"), TEXT("\"amount\":2")), State)
        && HasChoices(State) && State.AttackCount.IsSet() && State.AttackCount->Cost == 2);

    TestTrue(TEXT("A Core discount can reduce the offered CP cost to zero"),
        ReadCount(Wire.Replace(TEXT(R"("amount":1)"), TEXT(R"("amount":0)")), State)
        && HasChoices(State) && State.AttackCount.IsSet() && State.AttackCount->Cost == 0);

    // Change all matching copies by default. Changing just one checks the joins.
    auto Withheld = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bOneCopy = false)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bOneCopy ? Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From)) :
            Wire.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, ReadCount(Changed, State) && HasChoices(State) && !State.AttackCount.IsSet());
    };
    Withheld(TEXT("Other phase"), TEXT(R"("current_battle_phase":"shooting")"), TEXT(R"("current_battle_phase":"fight")"));
    Withheld(TEXT("Stale round"), TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":1)"), true);
    Withheld(TEXT("Nonfinite payload"), TEXT(R"("finite":true)"), TEXT(R"("finite":false)"));
    Withheld(TEXT("Wrong descriptor source"), TEXT(R"("source_rule_id":"core:command-reroll")"), TEXT(R"("source_rule_id":"other")"));
    Withheld(TEXT("Wrong pass label"), TEXT("Decline Stratagem Window"), TEXT("Command Re-roll"));
    Withheld(TEXT("Other roll"), TEXT("number_of_attacks_roll"), TEXT("charge_roll"));
    Withheld(TEXT("Missing count scope"), TEXT("Scope-A"), TEXT(" "));
    Withheld(TEXT("Wrong die count"), TEXT(R"("quantity":2)"), TEXT(R"("quantity":1)"));
    Withheld(TEXT("Non-D6"), TEXT(R"("sides":6)"), TEXT(R"("sides":8)"));
    Withheld(TEXT("Fractional face"), TEXT("[5,2]"), TEXT("[5.0,2]"));
    Withheld(TEXT("Out of range faces"), TEXT("[5,2]"), TEXT("[7,0]"));
    Withheld(TEXT("Missing die"), TEXT("[5,2]"), TEXT("[5]"));
    Withheld(TEXT("Reordered current dice"), TEXT(R"("current_values":[5,2])"), TEXT(R"("current_values":[2,5])"));
    Withheld(TEXT("Inconsistent total"), TEXT(R"("current_total":7)"), TEXT(R"("current_total":8)"));
    Withheld(TEXT("Original roll drift"), TEXT(R"("original_result":{"roll_id":"Roll-A")"), TEXT(R"("original_result":{"roll_id":"roll-A")"));
    Withheld(TEXT("Already rerolled"), TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Withheld(TEXT("Replacement result"), TEXT(R"("result_override":null)"), TEXT(R"("result_override":{})"));
    Withheld(TEXT("Option context drift"), TEXT("Scope-A"), TEXT("Scope-B"), true);
    Withheld(TEXT("Stale window sequence"), TEXT(R"("sequence_number":51)"), TEXT(R"("sequence_number":50)"), true);
    Withheld(TEXT("Stale revision"), TEXT(R"("revision":1)"), TEXT(R"("revision":2)"), true);
    Withheld(TEXT("Stale state hash"), TEXT("State-A"), TEXT("State-B"), true);
    Withheld(TEXT("Stale legal action fingerprint"), TEXT("Fingerprint"), TEXT("Other"), true);
    Withheld(TEXT("Other eligible player"), TEXT(R"("eligible_player_ids":["player-a"])"), TEXT(R"("eligible_player_ids":["player-b"])"));
    Withheld(TEXT("Changed binding"), TEXT(R"("target_unit_instance_id":"Unit-A")"), TEXT(R"("target_unit_instance_id":"unit-A")"));
    Withheld(TEXT("Different action controller"), TEXT(R"("controller_id":"player-a")"), TEXT(R"("controller_id":"player-b")"));
    Withheld(TEXT("Ambiguous targets"), TEXT(R"("target_ids":["Unit-A"])"), TEXT(R"("target_ids":["Unit-A","Unit-B"])"));
    Withheld(TEXT("Mismatched action copies"), TEXT(R"("amount":1)"), TEXT(R"("amount":2)"), true);
    Withheld(TEXT("Bad CP amount"), TEXT(R"("amount":1)"), TEXT(R"("amount":"1")"));
    Withheld(TEXT("Different resource"), TEXT(R"("resource":"cp")"), TEXT(R"("resource":"other")"));
    Withheld(TEXT("Missing catalog"), TEXT("catalog_record"), TEXT("missing"));
    Withheld(TEXT("Wrong catalog entry"), TEXT(R"("stratagem_id":"command-reroll")"), TEXT(R"("stratagem_id":"other")"), true);
    Withheld(TEXT("Wrong catalog handler"), TEXT(R"("handler_id":"core:command-reroll")"), TEXT(R"("handler_id":"other")"));
    Withheld(TEXT("Disabled catalog entry"), TEXT(R"("disabled":false)"), TEXT(R"("disabled":true)"));
    Withheld(TEXT("Ineligible roll"), TEXT(R"("hit_roll","number_of_attacks_roll")"), TEXT(R"("hit_roll")"));
    Withheld(TEXT("Pass assigned to opponent"), TEXT(R"("controller_id":null)"), TEXT(R"("controller_id":"player-b")"));
    Withheld(TEXT("Pass carries a different instruction"), TEXT(R"("pass":true)"), TEXT(R"("pass":false)"));
    Withheld(TEXT("Negative CP"), TEXT(R"("amount":1)"), TEXT(R"("amount":-1)"));
    Withheld(TEXT("Wrong decline kind"), TEXT(R"("action_kind":"pass")"), TEXT(R"("action_kind":"reroll")"));
    Withheld(TEXT("Action target drift"), TEXT(R"("target_spec":{"affected_unit_instance_id":"Unit-A")"),
        TEXT(R"("target_spec":{"affected_unit_instance_id":"Unit-B")"));
    Withheld(TEXT("Timing target drift"), TEXT(R"("metadata":{"affected_unit_instance_id":"Unit-A")"),
        TEXT(R"("metadata":{"affected_unit_instance_id":"Unit-B")"));
    Withheld(TEXT("Action roll drift"), TEXT(R"("target_spec":{"affected_unit_instance_id":"Unit-A","roll_id":"Roll-A")"),
        TEXT(R"("target_spec":{"affected_unit_instance_id":"Unit-A","roll_id":"Roll-B")"));
    Withheld(TEXT("Timing roll drift"), TEXT(R"("metadata":{"affected_unit_instance_id":"Unit-A","roll_id":"Roll-A")"),
        TEXT(R"("metadata":{"affected_unit_instance_id":"Unit-A","roll_id":"Roll-B")"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreAttackCountScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.AttackCountScope", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreAttackCountScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Wire = CountProjection();
    FLiveCoreState State;
    auto Refresh = [&]() { return ReadCount(Wire, State) && HasChoices(State) && State.AttackCount.IsSet(); };
    auto Cleared = [&](Presentation Expected)
    {
        return State.DecisionPresentation == Expected && !State.AttackCount.IsSet() && State.Options.IsEmpty();
    };
    if (!TestTrue(TEXT("Initial request"), Refresh())) { return false; }
    const uint64 Version = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh clears the details and choices together"), Cleared(Presentation::Unavailable));
    TestFalse(TEXT("Older response cannot restore details"),
        ReadCount(Wire.Replace(TEXT("\"session_revision\":56"), TEXT("\"session_revision\":55")), State));
    TestFalse(TEXT("Another viewer cannot restore A's details"), ReadCount(Wire, State, TEXT("player-b")));
    TestTrue(TEXT("No stale details after failed reads"), Cleared(Presentation::Unavailable));
    TestTrue(TEXT("Same-revision refresh restores the current offer"), Refresh() && State.ProjectionVersion > Version);
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears details and identity"), Cleared(Presentation::Unavailable) &&
        State.RequestId.IsEmpty() && State.RequestType.IsEmpty());

    FLiveCoreState Other;
    const FString B = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("Only A can act on A's roll"), ReadCount(B, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == Presentation::OtherActor && Other.Options.IsEmpty() && !Other.AttackCount.IsSet());
    TestTrue(TEXT("Other actor replaces a valid offer"), Refresh() && ReadCount(Wire.Replace(
        TEXT(R"("decision_type":"use_stratagem","actor_id":"player-a")"),
        TEXT(R"("decision_type":"use_stratagem","actor_id":"player-b")")), State) && Cleared(Presentation::OtherActor));
    FString Error;
    TestTrue(TEXT("Without a verified game, retain plain finite options only"), Refresh() &&
        LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error) && HasChoices(State) && !State.AttackCount.IsSet());

    const int32 At = Wire.Find(TEXT("\"pending_decision\":"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic pending request"), At != INDEX_NONE)) { return false; }
    const FString Prefix = Wire.Left(At) + TEXT("\"pending_decision\":");
    const FString Hidden = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "decision_type":"hidden_decision","options":[]}}})");
    TestTrue(TEXT("Hidden replacement drops the roll and request ID"), Refresh() && ReadCount(Hidden, State) &&
        Cleared(Presentation::Hidden) && State.RequestId.IsEmpty());
    TestTrue(TEXT("No pending decision drops the roll"), Refresh() && ReadCount(Prefix + TEXT("null}}"), State) &&
        Cleared(Presentation::NoPending));
    const FString Next = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "decision_type":"select_dice_reroll","actor_id":"player-a","request_id":"Request-Next","is_parameterized":false,
        "options":[{"option_id":"reroll:0","label":"First"},{"option_id":"reroll:1","label":"Second"}]}}})");
    TestTrue(TEXT("The next choice has its own IDs and no stale roll"), Refresh() && ReadCount(Next, State) &&
        State.DecisionPresentation == Presentation::FiniteOptions && !State.AttackCount.IsSet() &&
        State.RequestId.Equals(TEXT("Request-Next"), ESearchCase::CaseSensitive) && State.Options.Num() == 2 &&
        State.Options[0].Id == TEXT("reroll:0") && State.Options[1].Id == TEXT("reroll:1"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreD3AttackCountDetailsTest,
    "Warhammer.LiveCore.Unit.Shooting.D3AttackCountDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreD3AttackCountDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    FLiveCoreState State;
    auto Finite = [&](const FString& Text)
    {
        return ReadCount(Text, State) && HasChoices(State) && State.Options[0].bAvailable && State.Options[1].bAvailable &&
            !State.ChargeRoll.IsSet() && !State.HitRoll.IsSet() && !State.AttackDice.IsSet();
    };
    for (int32 Face = 1; Face <= 3; ++Face)
    {
        if (!TestTrue(TEXT("One unmodified D3 and both issued choices"),
            Finite(D3Projection(*FString::FromInt(Face))) && State.AttackCount.IsSet())) { return false; }
        const auto& Roll = State.AttackCount.GetValue();
        TestTrue(TEXT("Single face, pending total and offered price"), Roll.Sides == 3 && Roll.First == Face &&
            Roll.Second == 0 && Roll.Total == Face && Roll.Cost == 1);
        TestEqualSensitive(TEXT("Affected shooter"), Roll.UnitId, FString(TEXT("Unit-A")));
        TestEqualSensitive(TEXT("Original re-roll ID"), Roll.RerollOption, State.Options[0].Id);
    }
    const FString Wire = D3Projection();
    TestTrue(TEXT("Use the issued price even when the catalog shows one CP"),
        Finite(Wire.Replace(TEXT(R"("amount":1)"), TEXT(R"("amount":0)"))) &&
        State.AttackCount.IsSet() && State.AttackCount->Cost == 0);
    for (const TCHAR* Token : {TEXT("0"), TEXT("4"), TEXT("3.0"), TEXT("true")})
    {
        TestTrue(FString::Printf(TEXT("Reject invalid D3 face %s"), Token),
            Finite(D3Projection(Token)) && !State.AttackCount.IsSet());
    }
    auto Withheld = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bOneCopy = false)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bOneCopy ? Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From)) :
            Wire.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, Finite(Changed) && !State.AttackCount.IsSet());
    };
    Withheld(TEXT("Missing envelope game"), TEXT(R"("game_id":"game-Test",)"), TEXT(""), true);
    Withheld(TEXT("Conflicting envelope game"), TEXT(R"("game_id":"game-Test")"), TEXT(R"("game_id":"game-test")"), true);
    Withheld(TEXT("Zero revision throughout"), TEXT(R"("revision":1)"), TEXT(R"("revision":0)"));
    Withheld(TEXT("Later revision throughout"), TEXT(R"("revision":1)"), TEXT(R"("revision":2)"));
    Withheld(TEXT("D6 count"), TEXT(R"("sides":3)"), TEXT(R"("sides":6)"));
    Withheld(TEXT("Extra die with the same total"), TEXT("[3]"), TEXT("[1,2]"));
    Withheld(TEXT("Wrong quantity"), TEXT(R"("quantity":1)"), TEXT(R"("quantity":2)"));
    Withheld(TEXT("Modifier"), TEXT(R"("modifier":0)"), TEXT(R"("modifier":1)"));
    Withheld(TEXT("Changed initial face"), TEXT(R"("values":[3])"), TEXT(R"("values":[2])"));
    Withheld(TEXT("Changed total"), TEXT(R"("current_total":3)"), TEXT(R"("current_total":2)"));
    Withheld(TEXT("Previous replacement"), TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Withheld(TEXT("Override"), TEXT(R"("result_override":null)"), TEXT(R"("result_override":{})"));
    Withheld(TEXT("Wrong source"), TEXT(R"("source":"rng")"), TEXT(R"("source":"injected")"));
    Withheld(TEXT("Wrong roll actor"), TEXT(R"("actor_id":"player-a","roll_type")"), TEXT(R"("actor_id":"player-b","roll_type")"));
    Withheld(TEXT("Other phase"), TEXT(R"("current_battle_phase":"shooting")"), TEXT(R"("current_battle_phase":"fight")"));
    Withheld(TEXT("Charge scope mixed in"), TEXT(R"("source_phase":)"), TEXT(R"("charge_action_id":"other","source_phase":)"));
    Withheld(TEXT("Missing scope"), TEXT("Scope-A"), TEXT(" "));
    Withheld(TEXT("Scope drift"), TEXT("Scope-A"), TEXT("Scope-B"), true);
    Withheld(TEXT("Another game"), TEXT(R"("game_id":"game-Test","battle_round")"), TEXT(R"("game_id":"other","battle_round")"));
    Withheld(TEXT("Nested interaction"), TEXT(R"("nested_interaction_requests":[])"), TEXT(R"("nested_interaction_requests":[{}])"));
    Withheld(TEXT("Other shooter"), TEXT(R"("owner_player_id":"player-a")"), TEXT(R"("owner_player_id":"player-b")"));
    Withheld(TEXT("Stale candidates"), TEXT(R"("candidate_option_ids":[")"), TEXT(R"("candidate_option_ids":["old-)"));
    Withheld(TEXT("Unrelated catalog entry"), TEXT(R"("hit_roll","number_of_attacks_roll")"), TEXT(R"("hit_roll")"));
    Withheld(TEXT("Wrong action controller"), TEXT(R"("controller_id":"player-a")"), TEXT(R"("controller_id":"player-b")"));
    Withheld(TEXT("Stale action"), TEXT("Fingerprint"), TEXT("Other"), true);
    Withheld(TEXT("Conflicting prices"), TEXT(R"("amount":1)"), TEXT(R"("amount":2)"), true);
    Withheld(TEXT("Invalid pass"), TEXT(R"("pass":true)"), TEXT(R"("pass":false)"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreD3AttackCountScopeTest,
    "Warhammer.LiveCore.Unit.Shooting.D3AttackCountScope", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreD3AttackCountScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Wire = D3Projection();
    FLiveCoreState State;
    auto Refresh = [&]()
    {
        return ReadCount(Wire, State) && HasChoices(State) && State.AttackCount.IsSet() &&
            State.AttackCount->Sides == 3 && State.AttackCount->First == 3 && State.AttackCount->Total == 3;
    };
    if (!TestTrue(TEXT("Initial D3 offer"), Refresh())) { return false; }
    const uint64 Version = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Invalidation clears the roll, choices and identity"), !State.AttackCount.IsSet() &&
        State.Options.IsEmpty() && State.RequestId.IsEmpty() && State.DecisionPresentation == Presentation::Unavailable);
    FLiveCoreState Other;
    const FString B = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B waits without A's roll or options"), ReadCount(B, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == Presentation::OtherActor && !Other.AttackCount.IsSet() && Other.Options.IsEmpty());
    TestTrue(TEXT("Stale response cannot restore the roll"),
        !ReadCount(Wire.Replace(TEXT(R"("session_revision":56)"), TEXT(R"("session_revision":55)")), State) &&
        !State.AttackCount.IsSet() && State.Options.IsEmpty());
    TestTrue(TEXT("A refresh restores the same pending offer on a new delivery"),
        Refresh() && State.ProjectionVersion > Version && State.SessionRevision == 56);
    TestTrue(TEXT("A subsequent 2D6 offer replaces the single die"), ReadCount(CountProjection(), State) &&
        HasChoices(State) && State.AttackCount.IsSet() && State.AttackCount->Sides == 6 && State.AttackCount->Second == 2);
    FString Error;
    TestTrue(TEXT("Missing verified game leaves original options only"), Refresh() &&
        LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error) && HasChoices(State) && !State.AttackCount.IsSet());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeRollDetailsTest,
    "Warhammer.LiveCore.Unit.Charge.RollDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreChargeRollDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Shooting = CountProjection();
    const FString Wire = ChargeProjection();

    FLiveCoreState State;
    auto Refresh = [&]()
    {
        return ReadCount(Wire, State) && HasChoices(State) && State.ChargeRoll.IsSet() && !State.AttackCount.IsSet();
    };
    if (!TestTrue(TEXT("Only the Charge offer annotates the issued choices"), Refresh())) { return false; }
    TestEqualSensitive(TEXT("Charging unit"), State.ChargeRoll->UnitId, FString(TEXT("Unit-A")));
    TestEqualSensitive(TEXT("Issued re-roll ID"), State.ChargeRoll->RerollOption, State.Options[0].Id);
    TestTrue(TEXT("Original ordered dice, pending total and price"), State.ChargeRoll->First == 5 &&
        State.ChargeRoll->Second == 2 && State.ChargeRoll->Total == 7 && State.ChargeRoll->Cost == 1);
    TestTrue(TEXT("The offered price can be zero despite the catalog cost"),
        ReadCount(Wire.Replace(TEXT(R"("amount":1)"), TEXT(R"("amount":0)")), State) &&
        HasChoices(State) && State.ChargeRoll.IsSet() && State.ChargeRoll->Cost == 0);

    // Corrupt both copies unless testing the join between an option and its window.
    auto Withheld = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bOneCopy = false)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bOneCopy ? Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From)) :
            Wire.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, ReadCount(Changed, State) && HasChoices(State) && !State.ChargeRoll.IsSet() && !State.AttackCount.IsSet());
    };
    Withheld(TEXT("Wrong battle phase"), TEXT(R"("current_battle_phase":"charge")"), TEXT(R"("current_battle_phase":"fight")"));
    Withheld(TEXT("Wrong source phase"), TEXT(R"("source_phase":"charge")"), TEXT(R"("source_phase":"shooting")"));
    Withheld(TEXT("Wrong roll type"), TEXT("charge_roll"), TEXT("number_of_attacks_roll"));
    Withheld(TEXT("Blank charge action"), TEXT("charge-roll:Result-A"), TEXT(" "));
    Withheld(TEXT("Other scope"), TEXT("charge_action_id"), TEXT("ranged_attack_count_scope_id"));
    Withheld(TEXT("Additional trigger field"), TEXT(R"("charge_action_id":)"), TEXT(R"("extra":true,"charge_action_id":)"));
    Withheld(TEXT("Different action in the option"), TEXT("charge-roll:Result-A"), TEXT("charge-roll:Result-B"), true);
    Withheld(TEXT("Modified roll"), TEXT(R"("modifier":0)"), TEXT(R"("modifier":1)"));
    Withheld(TEXT("Invalid D6 faces"), TEXT("[5,2]"), TEXT("[7,0]"));
    Withheld(TEXT("Inconsistent total"), TEXT(R"("current_total":7)"), TEXT(R"("current_total":8)"));
    Withheld(TEXT("Already re-rolled"), TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Withheld(TEXT("Ineligible catalog entry"), TEXT(R"("hit_roll","charge_roll")"), TEXT(R"("hit_roll")"));
    Withheld(TEXT("Wrong controller"), TEXT(R"("controller_id":"player-a")"), TEXT(R"("controller_id":"player-b")"));
    Withheld(TEXT("Stale submission"), TEXT("Fingerprint"), TEXT("Other"), true);
    Withheld(TEXT("Contradictory CP costs"), TEXT(R"("amount":1)"), TEXT(R"("amount":2)"), true);
    Withheld(TEXT("Negative CP cost"), TEXT(R"("amount":1)"), TEXT(R"("amount":-1)"));

    FLiveCoreState Other;
    const FString B = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B cannot see A's roll or act"), ReadCount(B, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == Presentation::OtherActor && Other.Options.IsEmpty() && !Other.ChargeRoll.IsSet());
    TestTrue(TEXT("Shooting replaces the Charge summary"), Refresh() && ReadCount(Shooting, State) &&
        HasChoices(State) && State.AttackCount.IsSet() && !State.ChargeRoll.IsSet());
    if (!TestTrue(TEXT("Charge replaces the shooting summary"), Refresh())) { return false; }
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("A stale response cannot restore the roll after refresh"),
        !ReadCount(Wire.Replace(TEXT(R"("session_revision":56)"), TEXT(R"("session_revision":55)")), State) &&
        State.DecisionPresentation == Presentation::Unavailable && State.Options.IsEmpty() && !State.ChargeRoll.IsSet());
    if (!TestTrue(TEXT("A current response restores the Charge offer"), Refresh())) { return false; }
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears the roll and its choices"), !State.ChargeRoll.IsSet() && State.Options.IsEmpty());
    return true;
}

namespace LiveCoreAttackCountTest
{
namespace Outcome = LiveCoreAttackOutcome;
namespace Boundary = Warhammer::Migration::E01;

struct FChargeMissTrace
{
    FLiveCoreState State;
    Outcome::FRead History;
    FString Projection;
    FString Delta;

    bool Load()
    {
        const FString Wire = ChargeProjection();
        TSharedPtr<FJsonObject> Envelope, Next;
        Boundary::FReadError Error;
        if (!ReadCount(Wire, State) || !State.ChargeRoll.IsSet() || !HasChoices(State) ||
            !Boundary::ParseObject(Wire, Envelope, Error)) { return false; }
        const auto View = Envelope->GetObjectField(TEXT("projection"));
        const auto Pending = View->GetObjectField(TEXT("pending_decision"));
        History.Choice = {Outcome::DecisionDigest(Pending), PassId, INDEX_NONE, true};
        if (History.Choice.RequestDigest.IsEmpty() ||
            !State.ChargeRoll->RequestDigest.Equals(History.Choice.RequestDigest, ESearchCase::CaseSensitive)) { return false; }
        History.Range = {TEXT("session-Test"), TEXT("game-Test"), TEXT("player-a"), FString::ChrN(64, TEXT('F')),
            FString::ChrN(64, TEXT('T')), FString::ChrN(64, TEXT('a')), State.SessionRevision, 63};

        const auto Encode = [](const TSharedPtr<FJsonObject>& Object)
        {
            FString Text;
            FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
            return Text;
        };
        // The recorded request omits the view metadata. Keep the issued pass payload and original dice.
        Pending->RemoveField(TEXT("schema_version"));
        Pending->RemoveField(TEXT("is_parameterized"));
        const auto Pass = Pending->GetArrayField(TEXT("options"))[1]->AsObject()->GetObjectField(TEXT("payload"));
        const auto Roll = Pending->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("stratagem_context"))
            ->GetObjectField(TEXT("trigger_payload"))->GetObjectField(TEXT("dice_roll_state"));
        const FString Movement = TEXT(R"({"actor_id":"player-b","request_id":"Request-Next","decision_type":"select_movement_unit",
            "options":[{"option_id":"Unit-B","label":"Unit B","payload":{"unit_instance_id":"Unit-B"}}],"payload":{"finite":true}})");
        Delta = TEXT(R"({"schema_version":"event-delta-v6-viewer-identities","visibility_role":"player",
            "session_id":"session-Test","game_id":"game-Test","from_revision":56,"to_revision":63,
            "supplied_cursor":"$from","next_cursor":"$to","projection_state_hash":"$hash",
            "has_more":false,"resync_required":false,"resync_reason":null,"command_id":null,
            "retention_limit":500,"revision_retention_limit":500,"events":[
                {"sequence_number":57,"event_id":"E1","event_type":"decision_recorded","payload":{
                    "request":$request,"result":{"actor_id":"player-a","decision_type":"use_stratagem","request_id":"Request-A",
                        "result_id":"Decline-A","selected_option_id":"decline_stratagem_window","payload":$pass}}},
                {"sequence_number":58,"event_id":"E2","event_type":"stratagem_window_declined","payload":{
                    "game_id":"game-Test","player_id":"player-a","phase":"charge","battle_round":2,"active_player_id":"player-a",
                    "trigger_kind":"after_dice_roll","timing_window_id":"Window-A","decision_type":"use_stratagem",
                    "request_id":"Request-A","result_id":"Decline-A"}},
                {"sequence_number":59,"event_id":"E3","event_type":"charge_roll_resolved","payload":$resolution},
                {"sequence_number":60,"event_id":"E4","event_type":"charge_no_move_possible","payload":$resolution},
                {"sequence_number":61,"event_id":"E5","event_type":"charge_phase_completed","payload":{
                    "game_id":"game-Test","battle_round":2,"active_player_id":"player-a","phase":"charge",
                    "phase_body_status":"charge_phase_complete","skipped_unit_ids":[]}},
                {"sequence_number":62,"event_id":"E6","event_type":"command_points_gained","payload":{}},
                {"sequence_number":63,"event_id":"E7","event_type":"decision_requested","payload":$next}
            ]})");
        Delta.ReplaceInline(TEXT("$resolution"), TEXT(R"({"phase":"charge","phase_body_status":"no_move_possible",
            "unit_instance_id":"Unit-A","maximum_distance_inches":7,"charge_move_available":false,"charge_roll_modifiers":[],
            "reachable_target_distances_inches":{},"reachable_target_unit_instance_ids":[],
            "roll_result":{"status":"no_move_possible","move_available":false,"value":7,"reachable_target_distances_inches":{},
                "request":{"request_id":"Request-Roll","game_id":"game-Test","battle_round":2,"player_id":"player-a",
                    "unit_instance_id":"Unit-A","roll_modifiers":[],"take_to_the_skies":false,"spec":$spec,
                    "source_decision_request_id":"Request-Select","source_decision_result_id":"Result-A"},
                "roll_state":$roll,"modified_roll":$modified,
                "movement_budget":{"maximum_distance_inches":7,"distance_modifiers":[],"roll_limit":null,"modified_roll":$modified}}})"));
        Delta.ReplaceInline(TEXT("$modified"), TEXT(R"({"unmodified":{"roll_id":"Roll-A","roll_type":"charge_roll","value":7,
            "component_values":[5,2],"result_override":null},"intrinsic_offset":0,"modifiers":[],"unbounded_value":7,
            "modified_value":7,"final_value":7,"applied_modifier_ids":[]})"));
        Delta.ReplaceInline(TEXT("$from"), *History.Range.FromCursor);
        Delta.ReplaceInline(TEXT("$to"), *History.Range.ToCursor);
        Delta.ReplaceInline(TEXT("$hash"), *History.Range.ProjectionHash);
        Delta.ReplaceInline(TEXT("$request"), *Encode(Pending));
        Delta.ReplaceInline(TEXT("$pass"), *Encode(Pass));
        Delta.ReplaceInline(TEXT("$roll"), *Encode(Roll));
        Delta.ReplaceInline(TEXT("$spec"), *Encode(Roll->GetObjectField(TEXT("original_result"))->GetObjectField(TEXT("spec"))));
        Delta.ReplaceInline(TEXT("$next"), *Movement);

        if (!Boundary::ParseObject(Movement, Next, Error)) { return false; }
        Next->SetStringField(TEXT("schema_version"), TEXT("decision-request-view-v6-viewer-identities"));
        Next->SetBoolField(TEXT("is_parameterized"), false);
        View->SetObjectField(TEXT("pending_decision"), Next);
        View->SetStringField(TEXT("current_battle_phase"), TEXT("movement"));
        View->SetStringField(TEXT("active_player_id"), TEXT("player-b"));
        View->SetStringField(TEXT("projection_state_hash"), History.Range.ProjectionHash);
        Envelope->SetStringField(TEXT("projection_state_hash"), History.Range.ProjectionHash);
        Envelope->SetStringField(TEXT("event_cursor"), History.Range.ToCursor);
        Envelope->SetNumberField(TEXT("session_revision"), 63);
        Projection = Encode(Envelope);
        FString ReadError;
        return LiveCoreProtocol::ReadProjection(Projection, History.Range.Session, State, ReadError,
            History.Range.Viewer, History.Range.Game, &History, nullptr, LiveCoreProtocol::ECoreProfile::Core493) &&
            !History.NextDigest.IsEmpty();
    }

    TOptional<Outcome::FChargeResult> Read(const FString& Text) const
    {
        return Outcome::ReadChargeMiss(Text, History.Range, History.Choice, History.NextDigest);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeMissDetailsTest,
    "Warhammer.LiveCore.Unit.Charge.MissDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreChargeMissDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    FChargeMissTrace Trace;
    if (!TestTrue(TEXT("Synthetic decline and next Movement projection"), Trace.Load())) { return false; }
    const auto Result = Trace.Read(Trace.Delta);
    if (!TestTrue(TEXT("A declined re-roll can be followed by a CP gain"), Result.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Original charger"), Result->UnitId, FString(TEXT("Unit-A")));
    TestTrue(TEXT("Settled dice, total and Core's no-move result"), Result->Values[0] == 5 &&
        Result->Values[1] == 2 && Result->Total == 7 && !Result->bMoveAvailable);

    // Change both resolution events together, leaving the offered request intact.
    const int32 At = Trace.Delta.Find(TEXT("charge_roll_resolved"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic resolution events"), At != INDEX_NONE)) { return false; }
    auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        FString Tail = Trace.Delta.Mid(At);
        if (!TestTrue(Label, Tail.ReplaceInline(From, To, ESearchCase::CaseSensitive) >= 2)) { return; }
        TestFalse(Label, Trace.Read(Trace.Delta.Left(At) + Tail).IsSet());
    };
    Reject(TEXT("Different charger"), TEXT("Unit-A"), TEXT("unit-A"));
    Reject(TEXT("Different roll identity"), TEXT("Roll-A"), TEXT("Roll-B"));
    Reject(TEXT("Reordered dice with the same total"), TEXT("[5,2]"), TEXT("[2,5]"));
    Reject(TEXT("Altered settled components"), TEXT(R"("component_values":[5,2])"), TEXT(R"("component_values":[4,3])"));
    Reject(TEXT("Missing selection result"), TEXT(R"("source_decision_result_id":"Result-A")"), TEXT(R"("other":"Result-A")"));
    Reject(TEXT("Empty selection request"), TEXT(R"("source_decision_request_id":"Request-Select")"),
        TEXT(R"("source_decision_request_id":" ")"));
    Reject(TEXT("Intermediate roll drift"), TEXT(R"("modified_value":7)"), TEXT(R"("modified_value":9)"));
    Reject(TEXT("Unexpected cap"), TEXT(R"("roll_limit":null)"), TEXT(R"("roll_limit":3)"));
    Reject(TEXT("Unexpected distance modifier"), TEXT(R"("distance_modifiers":[])"), TEXT(R"("distance_modifiers":[{}])"));
    Reject(TEXT("Modified total"), TEXT(R"("final_value":7)"), TEXT(R"("final_value":8)"));
    Reject(TEXT("Wrong distance"), TEXT(R"("maximum_distance_inches":7)"), TEXT(R"("maximum_distance_inches":8)"));
    Reject(TEXT("Reachable enemy"), TEXT(R"("reachable_target_distances_inches":{})"),
        TEXT(R"("reachable_target_distances_inches":{"Unit-B":6})"));
    Reject(TEXT("Move available"), TEXT(R"("move_available":false)"), TEXT(R"("move_available":true)"));
    Reject(TEXT("Other phase status"), TEXT(R"("phase_body_status":"no_move_possible")"), TEXT(R"("phase_body_status":"move_pending")"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeMissScopeTest,
    "Warhammer.LiveCore.Unit.Charge.MissScope", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreChargeMissScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    FChargeMissTrace Trace;
    if (!TestTrue(TEXT("Matching history before mutation"), Trace.Load() && Trace.Read(Trace.Delta).IsSet())) { return false; }
    auto Reject = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To)
    {
        const int32 At = Trace.Delta.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        TestFalse(Label, Trace.Read(Trace.Delta.Left(At) + To + Trace.Delta.Mid(At + FCString::Strlen(From))).IsSet());
    };
    const auto& Range = Trace.History.Range;
    Reject(TEXT("Stale cursor"), *Range.FromCursor, *Range.ToCursor);
    Reject(TEXT("Wrong game"), TEXT("game-Test"), TEXT("game-test"));
    Reject(TEXT("Wrong revision"), TEXT(R"("to_revision":63)"), TEXT(R"("to_revision":64)"));
    Reject(TEXT("Partial history"), TEXT(R"("has_more":false)"), TEXT(R"("has_more":true)"));
    Reject(TEXT("Changed offered request"), TEXT("Fingerprint"), TEXT("Other"));
    Reject(TEXT("Wrong result ID"), TEXT("Decline-A"), TEXT("Decline-B"));
    Reject(TEXT("Different selection"), TEXT(R"("selected_option_id":"decline_stratagem_window")"),
        TEXT(R"("selected_option_id":"use_stratagem")"));
    Reject(TEXT("Changed pass payload"), TEXT(R"("selected_option_id":"decline_stratagem_window","payload":{)"),
        TEXT(R"("selected_option_id":"decline_stratagem_window","payload":{"extra":true,)"));
    Reject(TEXT("Conflicting event copies"), TEXT("Request-Roll"), TEXT("Other-Roll"));
    Reject(TEXT("No explicit miss"), TEXT("charge_no_move_possible"), TEXT("charge_move_required"));
    Reject(TEXT("Other completion game"), TEXT(R"("game_id":"game-Test","battle_round":2,"active_player_id")"),
        TEXT(R"("game_id":"other","battle_round":2,"active_player_id")"));
    Reject(TEXT("Missing completion"), TEXT("charge_phase_completed"), TEXT("phase_started"));
    Reject(TEXT("Second command"), TEXT("command_points_gained"), TEXT("decision_recorded"));
    Reject(TEXT("Re-roll"), TEXT("command_points_gained"), TEXT("dice_reroll_resolved"));
    Reject(TEXT("CP spend"), TEXT("command_points_gained"), TEXT("command_points_spent"));
    Reject(TEXT("Further charge"), TEXT("command_points_gained"), TEXT("charge_move_required"));
    Reject(TEXT("Wrong next decision"), TEXT("Request-Next"), TEXT("Request-Other"));
    auto Other = Range;
    Other.Viewer = TEXT("player-b");
    TestFalse(TEXT("Wrong viewer"), Outcome::ReadChargeMiss(Trace.Delta, Other, Trace.History.Choice, Trace.History.NextDigest).IsSet());
    auto Wrong = Trace.History.Choice;
    Wrong.bChargeDecline = false;
    TestFalse(TEXT("Unrelated command"), Outcome::ReadChargeMiss(Trace.Delta, Range, Wrong, Trace.History.NextDigest).IsSet());

    auto& State = Trace.State;
    State.ChargeOutcome = Trace.Read(Trace.Delta);
    TestTrue(TEXT("Only the settled roll remains while A waits"), State.ChargeOutcome.IsSet() && !State.ChargeRoll.IsSet() &&
        State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && State.Options.IsEmpty());
    TestTrue(TEXT("A new delivery at the same revision clears the result"),
        ReadCount(Trace.Projection, State) && !State.ChargeOutcome.IsSet());
    State.ChargeOutcome = Trace.Read(Trace.Delta);
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestFalse(TEXT("Refresh hides the previous result immediately"), State.ChargeOutcome.IsSet());
    FString Error;
    const FString WrongPhase = Trace.Projection.Replace(TEXT(R"("current_battle_phase":"movement")"),
        TEXT(R"("current_battle_phase":"charge")"));
    TestTrue(TEXT("A different phase still loads but cannot trigger a history read"),
        LiveCoreProtocol::ReadProjection(WrongPhase, Range.Session, State, Error, Range.Viewer, Range.Game, &Trace.History,
            nullptr, LiveCoreProtocol::ECoreProfile::Core493) &&
        Trace.History.NextDigest.IsEmpty() && State.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor);
    return true;
}

namespace LiveCoreAttackCountTest
{
// Synthetic Fight opportunity. Keep the opaque option and unit IDs from CountProjection.
// The affected model now belongs to B and the catalog class differs from the roll type.
FString HitProjection()
{
    FString Wire = CountProjection();
    Wire.ReplaceInline(TEXT("player-a"), TEXT("player-b"));
    Wire.ReplaceInline(TEXT(R"("battle_round":2)"), TEXT(R"("battle_round":1)"));
    Wire.ReplaceInline(TEXT("shooting"), TEXT("fight"));
    Wire.ReplaceInline(TEXT(R"("ranged_attack_count_scope_id":"Scope-A",)"), TEXT(""));
    Wire.ReplaceInline(TEXT("number_of_attacks_roll"), TEXT("attack_sequence.hit"));
    Wire.ReplaceInline(TEXT(R"("hit_roll","attack_sequence.hit")"), TEXT(R"("hit_roll","wound_roll")"));
    Wire.ReplaceInline(TEXT("Attack count"), TEXT("Hit roll for synthetic Strike"));
    Wire.ReplaceInline(TEXT(R"("quantity":2)"), TEXT(R"("quantity":1)"));
    Wire.ReplaceInline(TEXT("[5,2]"), TEXT("[5]"));
    Wire.ReplaceInline(TEXT(R"("total":7)"), TEXT(R"("total":5)"));
    Wire.ReplaceInline(TEXT(R"("current_total":7)"), TEXT(R"("current_total":5)"));
    Wire.ReplaceInline(TEXT(R"("models_by_id":{})"), TEXT(R"("models_by_id":{
        "Fighter":{"model_instance_id":"Fighter","owner_player_id":"player-b",
            "unit_instance_id":"Unit-A","rules_unit_instance_id":"Unit-A",$placed,
            "pose":{"position":{"x_inches":20,"y_inches":20,"z_inches":0},"facing_degrees":90}},
        "Target":{"model_instance_id":"Target","owner_player_id":"player-a",
            "unit_instance_id":"Enemy","rules_unit_instance_id":"Enemy",$placed,
            "pose":{"position":{"x_inches":20,"y_inches":27.25,"z_inches":0},"facing_degrees":270}}
    })"));
    Wire.ReplaceInline(TEXT("$placed"), TEXT(R"("entity_kind":"model","state":"placed",
        "state_context":{"reserve_kind":null,"transport_unit_instance_id":null},
        "geometry":{"support_shape":{"kind":"rectangle","length_inches":7,"width_inches":5,
            "radius_inches":null,"rotation_degrees":0,"vertices":[],"center":{"x_inches":0,"y_inches":0}}})"));
    AddRollInteraction(Wire);
    return Wire;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightHitRollDetailsTest,
    "Warhammer.LiveCore.Unit.Fight.HitRollDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreFightHitRollDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    const FString Wire = HitProjection();
    FLiveCoreState State;
    auto Finite = [&](const FString& Text)
    {
        return ReadCount(Text, State, TEXT("player-b")) && HasChoices(State) &&
            State.Options[0].bAvailable && State.Options[1].bAvailable && !State.AttackCount.IsSet() &&
            !State.ChargeRoll.IsSet() && !State.FightStratagem.IsSet();
    };
    if (!TestTrue(TEXT("B can inspect the hit before choosing"), Finite(Wire) && State.HitRoll.IsSet())) { return false; }
    TestEqualSensitive(TEXT("Affected fighter"), State.HitRoll->UnitId, FString(TEXT("Unit-A")));
    TestEqualSensitive(TEXT("Issued paid option"), State.HitRoll->RerollOption, State.Options[0].Id);
    TestTrue(TEXT("Single original D6 and price"), State.HitRoll->First == 5 && State.HitRoll->Second == 0 &&
        State.HitRoll->Total == 5 && State.HitRoll->Cost == 1);

    // Vary every copy of the roll together to isolate the range and integer checks.
    auto Face = [&](const TCHAR* Token)
    {
        FString Changed = Wire;
        Changed.ReplaceInline(TEXT("[5]"), *FString::Printf(TEXT("[%s]"), Token));
        Changed.ReplaceInline(TEXT(R"("total":5)"), *FString::Printf(TEXT("\"total\":%s"), Token));
        Changed.ReplaceInline(TEXT(R"("current_total":5)"), *FString::Printf(TEXT("\"current_total\":%s"), Token));
        return Finite(Changed);
    };
    TestTrue(TEXT("The lowest face is still an offer"), Face(TEXT("1")) && State.HitRoll.IsSet() && State.HitRoll->First == 1);
    TestTrue(TEXT("The highest face is still an offer"), Face(TEXT("6")) && State.HitRoll.IsSet() && State.HitRoll->First == 6);
    for (const TCHAR* Token : {TEXT("0"), TEXT("7"), TEXT("5.0"), TEXT("true")})
    {
        TestTrue(FString::Printf(TEXT("Not a D6 integer (%s)"), Token), Face(Token) && !State.HitRoll.IsSet());
    }

    auto Withheld = [&](const TCHAR* Label, const TCHAR* From, const TCHAR* To, bool bOneCopy = false)
    {
        const int32 At = Wire.Find(From, ESearchCase::CaseSensitive);
        if (!TestTrue(Label, At != INDEX_NONE)) { return; }
        const FString Changed = bOneCopy ? Wire.Left(At) + To + Wire.Mid(At + FCString::Strlen(From)) :
            Wire.Replace(From, To, ESearchCase::CaseSensitive);
        TestTrue(Label, Finite(Changed) && !State.HitRoll.IsSet());
    };
    Withheld(TEXT("Runtime type cannot substitute for catalog class"), TEXT("hit_roll"), TEXT("attack_sequence.hit"));
    Withheld(TEXT("Ambiguous catalog class"), TEXT("wound_roll"), TEXT("hit_roll"));
    Withheld(TEXT("Catalog class cannot substitute for runtime type"), TEXT("attack_sequence.hit"), TEXT("hit_roll"));
    Withheld(TEXT("Other source phase"), TEXT(R"("source_phase":"fight")"), TEXT(R"("source_phase":"shooting")"));
    Withheld(TEXT("Other round"), TEXT(R"("battle_round":1)"), TEXT(R"("battle_round":2)"));
    Withheld(TEXT("Other active player"), TEXT(R"("active_player_id":"player-b")"), TEXT(R"("active_player_id":"player-a")"));
    Withheld(TEXT("Pending proposal"), TEXT(R"("pending_proposal":null)"), TEXT(R"("pending_proposal":{})"));
    Withheld(TEXT("Unrelated scope"), TEXT(R"("source_phase":"fight")"), TEXT(R"("source_phase":"fight","charge_action_id":"other")"));
    Withheld(TEXT("Missing fighter"), TEXT(R"("rules_unit_instance_id":"Unit-A")"), TEXT(R"("rules_unit_instance_id":"other")"));
    Withheld(TEXT("Opponent's model"), TEXT(R"("owner_player_id":"player-b")"), TEXT(R"("owner_player_id":"player-a")"));
    Withheld(TEXT("Destroyed model with retained pose"), TEXT(R"("state":"placed")"), TEXT(R"("state":"destroyed")"), true);
    Withheld(TEXT("Stale descriptor candidates"), TEXT(R"("candidate_option_ids":[")"), TEXT(R"("candidate_option_ids":["old-)"));
    Withheld(TEXT("Other variant"), TEXT(R"("variant_id":"finite_option")"), TEXT(R"("variant_id":"other")"));
    Withheld(TEXT("Prior re-roll"), TEXT(R"("rerolls":[])"), TEXT(R"("rerolls":[{}])"));
    Withheld(TEXT("Overridden roll"), TEXT(R"("result_override":null)"), TEXT(R"("result_override":{})"));
    Withheld(TEXT("Re-roll forbidden"), TEXT(R"("reroll_forbidden_rule_ids":[])"), TEXT(R"("reroll_forbidden_rule_ids":["blocked"])"));
    Withheld(TEXT("Wrong die"), TEXT(R"("sides":6)"), TEXT(R"("sides":8)"));
    Withheld(TEXT("Modified roll"), TEXT(R"("modifier":0)"), TEXT(R"("modifier":1)"));
    Withheld(TEXT("Wrong quantity"), TEXT(R"("quantity":1)"), TEXT(R"("quantity":2)"));
    Withheld(TEXT("Extra die with same total"), TEXT("[5]"), TEXT("[3,2]"));
    Withheld(TEXT("Changed face"), TEXT(R"("current_values":[5])"), TEXT(R"("current_values":[4])"));
    Withheld(TEXT("Changed total"), TEXT(R"("current_total":5)"), TEXT(R"("current_total":4)"));
    Withheld(TEXT("Stale context"), TEXT("Roll-A"), TEXT("Roll-B"), true);
    Withheld(TEXT("Timing drift"), TEXT(R"("source_step":"attack_sequence.hit")"), TEXT(R"("source_step":"attack_sequence.wound")"));
    Withheld(TEXT("Mismatched action price"), TEXT(R"("amount":1)"), TEXT(R"("amount":2)"), true);
    Withheld(TEXT("Stale window revision"), TEXT(R"("revision":1)"), TEXT(R"("revision":2)"), true);
    Withheld(TEXT("Wrong legal action fingerprint"), TEXT("Fingerprint"), TEXT("other"), true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightHitRollScopeTest,
    "Warhammer.LiveCore.Unit.Fight.HitRollScope", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreFightHitRollScopeTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Wire = HitProjection();
    FLiveCoreState State;
    auto Refresh = [&]() { return ReadCount(Wire, State, TEXT("player-b")) && HasChoices(State) && State.HitRoll.IsSet(); };
    auto Cleared = [&](Presentation Expected)
    {
        return State.DecisionPresentation == Expected && State.Options.IsEmpty() && !State.HitRoll.IsSet();
    };
    if (!TestTrue(TEXT("Initial B hit"), Refresh())) { return false; }
    const uint64 Delivery = State.ProjectionVersion;
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh clears the offer"), Cleared(Presentation::Unavailable));
    TestFalse(TEXT("Stale revision"), ReadCount(Wire.Replace(TEXT(R"("session_revision":56)"),
        TEXT(R"("session_revision":55)")), State, TEXT("player-b")));
    TestFalse(TEXT("B's projection cannot satisfy A's read"), ReadCount(Wire, State, TEXT("player-a")));
    TestTrue(TEXT("Rejected reads leave no stale details"), Cleared(Presentation::Unavailable));
    TestTrue(TEXT("New delivery at the same revision"), Refresh() && State.ProjectionVersion > Delivery);
    LiveCoreProtocol::InvalidateDecisionPresentation(State);
    TestTrue(TEXT("Dispatch clears details and identity"), Cleared(Presentation::Unavailable) &&
        State.RequestId.IsEmpty() && State.RequestType.IsEmpty());

    const FString A = Wire.Replace(TEXT(R"("viewer_player_id":"player-b")"), TEXT(R"("viewer_player_id":"player-a")"));
    FLiveCoreState Other;
    TestTrue(TEXT("A waits for B"), ReadCount(A, Other, TEXT("player-a")) &&
        Other.DecisionPresentation == Presentation::OtherActor && Other.Options.IsEmpty() && !Other.HitRoll.IsSet());
    FString ForA = Wire;
    ForA.ReplaceInline(TEXT("player-b"), TEXT("$temporary"));
    ForA.ReplaceInline(TEXT("player-a"), TEXT("player-b"));
    ForA.ReplaceInline(TEXT("$temporary"), TEXT("player-a"));
    TestTrue(TEXT("The corresponding A activation remains generic"), ReadCount(ForA, Other, TEXT("player-a")) &&
        HasChoices(Other) && !Other.HitRoll.IsSet());
    FString Error;
    TestTrue(TEXT("Without the authenticated game keep the issued choices only"), Refresh() &&
        LiveCoreProtocol::ReadProjection(Wire, TEXT("session-Test"), State, Error, TEXT("player-b")) &&
        HasChoices(State) && !State.HitRoll.IsSet());

    const int32 At = Wire.Find(TEXT("\"pending_decision\":"), ESearchCase::CaseSensitive);
    if (!TestTrue(TEXT("Synthetic hit request"), At != INDEX_NONE)) { return false; }
    const FString Prefix = Wire.Left(At) + TEXT("\"pending_decision\":");
    const FString Hidden = Prefix + TEXT(R"({"schema_version":"decision-request-view-v6-viewer-identities",
        "decision_type":"hidden_decision","options":[]}}})");
    TestTrue(TEXT("Hidden replacement"), Refresh() && ReadCount(Hidden, State, TEXT("player-b")) &&
        Cleared(Presentation::Hidden) && State.RequestId.IsEmpty());
    TestTrue(TEXT("No pending decision"), Refresh() && ReadCount(Prefix + TEXT("null}}"), State, TEXT("player-b")) &&
        Cleared(Presentation::NoPending));
    const FString Next = Wire.Replace(TEXT("Roll-A"), TEXT("Roll-Next")).Replace(TEXT("Request-A"), TEXT("Request-Next"));
    TestTrue(TEXT("Same face and labels can belong to a new roll"), Refresh() && ReadCount(Next, State, TEXT("player-b")) &&
        State.HitRoll.IsSet() && State.HitRoll->First == 5 &&
        State.RequestId.Equals(TEXT("Request-Next"), ESearchCase::CaseSensitive) && HasChoices(State));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreFightSaveDetailsTest,
    "Warhammer.LiveCore.Unit.Fight.DefenderSave", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreFightSaveDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    FString Wire = HitProjection();
    Wire.ReplaceInline(TEXT("player-b"), TEXT("$defender"));
    Wire.ReplaceInline(TEXT("player-a"), TEXT("player-b"));
    Wire.ReplaceInline(TEXT("$defender"), TEXT("player-a"));
    Wire.ReplaceInline(TEXT(R"("active_player_id":"player-a")"), TEXT(R"("active_player_id":"player-b")"));
    Wire.ReplaceInline(TEXT(R"("acting_player_id":"player-a")"), TEXT(R"("acting_player_id":"player-b")"));
    Wire.ReplaceInline(TEXT("attack_sequence.hit"), TEXT("attack_sequence.save.invulnerable"));
    Wire.ReplaceInline(TEXT("hit_roll"), TEXT("save_roll"));
    Wire.ReplaceInline(TEXT("Hit roll for synthetic Strike"), TEXT("Invulnerable save for synthetic model"));

    FLiveCoreState State;
    if (!TestTrue(TEXT("A owns a save during B's turn"), ReadCount(Wire, State, TEXT("player-a")) && HasChoices(State) &&
        State.SaveRoll.IsSet() && !State.WoundRoll.IsSet() && !State.HitRoll.IsSet())) { return false; }
    TestTrue(TEXT("Defender, price and die"), State.SaveRoll->UnitId == TEXT("Unit-A") &&
        State.SaveRoll->First == 5 && State.SaveRoll->Cost == 1 && State.SaveRoll->Second == 0);
    const FString Binding = State.SaveRoll->RequestDigest;
    const FString Replaced = Wire.Replace(TEXT("Roll-A"), TEXT("DifferentDie"));
    State.SaveOutcome.Emplace();
    TestTrue(TEXT("A new die with the same face clears the result and has a fresh binding"),
        !Binding.IsEmpty() && ReadCount(Replaced, State, TEXT("player-a")) && State.SaveRoll.IsSet() &&
        !State.SaveRoll->RequestDigest.IsEmpty() && !State.SaveRoll->RequestDigest.Equals(Binding, ESearchCase::CaseSensitive) &&
        State.SaveRoll->First == 5 && !State.SaveOutcome.IsSet());
    FLiveCoreState Other;
    const FString Attacker = Wire.Replace(TEXT(R"("viewer_player_id":"player-a")"), TEXT(R"("viewer_player_id":"player-b")"));
    TestTrue(TEXT("B waits without seeing save controls"), ReadCount(Attacker, Other, TEXT("player-b")) &&
        Other.DecisionPresentation == ELiveCoreDecisionPresentation::OtherActor && Other.Options.IsEmpty() && !Other.SaveRoll.IsSet());

    auto Generic = [&](const TCHAR* From, const TCHAR* To)
    {
        const FString Changed = Wire.Replace(From, To, ESearchCase::CaseSensitive);
        return !Changed.Equals(Wire, ESearchCase::CaseSensitive) && ReadCount(Changed, State, TEXT("player-a")) &&
            HasChoices(State) && !State.SaveRoll.IsSet() && !State.WoundRoll.IsSet() && !State.HitRoll.IsSet();
    };
    TestTrue(TEXT("Wrong active player"), Generic(TEXT(R"("active_player_id":"player-b")"), TEXT(R"("active_player_id":"player-a")")));
    TestTrue(TEXT("Wrong acting player"), Generic(TEXT(R"("acting_player_id":"player-b")"), TEXT(R"("acting_player_id":"player-a")")));
    TestTrue(TEXT("Wrong controller"), Generic(TEXT(R"("controller_id":"player-a")"), TEXT(R"("controller_id":"player-b")")));
    TestTrue(TEXT("Wrong catalog"), Generic(TEXT("save_roll"), TEXT("wound_roll")));
    TestTrue(TEXT("No-save allocation is not a saving throw"), Generic(TEXT("attack_sequence.save.invulnerable"), TEXT("attack_sequence.allocation_order.no_save")));
    State.WoundOutcome.Emplace();
    State.SaveOutcome.Emplace();
    LiveCoreProtocol::InvalidateProjectionPresentation(State);
    TestTrue(TEXT("Refresh invalidates both results and the prior offer"),
        !State.WoundOutcome.IsSet() && !State.SaveOutcome.IsSet() && !State.SaveRoll.IsSet());
    return true;
}
#endif
