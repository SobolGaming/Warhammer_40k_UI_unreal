#include "LiveCore/LiveCoreSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveCoreChargeRollDetailsTest,
    "Warhammer.LiveCore.Unit.Charge.RollDetails", LiveCoreAttackCountTest::CountFlags)
bool FLiveCoreChargeRollDetailsTest::RunTest(const FString& Parameters)
{
    using namespace LiveCoreAttackCountTest;
    using Presentation = ELiveCoreDecisionPresentation;
    const FString Shooting = CountProjection();
    FString Wire = Shooting;
    Wire.ReplaceInline(TEXT("shooting"), TEXT("charge"));
    Wire.ReplaceInline(TEXT("number_of_attacks_roll"), TEXT("charge_roll"));
    Wire.ReplaceInline(TEXT("ranged_attack_count_scope_id"), TEXT("charge_action_id"));
    Wire.ReplaceInline(TEXT("Scope-A"), TEXT("charge-roll:Result-A"));
    Wire.ReplaceInline(TEXT("Attack count"), TEXT("Charge distance for Unit-A"));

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

#endif
