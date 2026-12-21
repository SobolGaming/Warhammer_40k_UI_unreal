"""Synthetic public Command-to-Movement histories. No Core installation, host or live game."""

import hashlib
import importlib.util
import json
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch


def load(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).with_name(name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


paid = load("prepare_p5_unshakeable494")
prior = load("test_prepare_p5_command_mode494")
A, B = paid.PLAYERS
GAME = prior.GAME = prior.prior.GAME = "p5unshake494-" + "e" * 32
SESSION = prior.SESSION = prior.prior.SESSION = "session-" + GAME
TURN = dict(game_id=GAME, battle_round=1, active_player_id=A)
SCOPE = prior.SCOPE = prior.prior.SCOPE = dict(TURN, phase="command")
UNIT, OTHER = "court-a:fulgrim", "court-b:fulgrim"
MODEL = UNIT + ":000004077:fulgrim-epic-hero:001"
USE = "use-stratagem:000010015003:target:court-a:fulgrim"
PROFILE = "phase17s:stratagem:emperors-children:coterie-of-the-conceited:000010015003"
SOURCE = "gw-11e-phase17e-exact-faction-subrules-2026-27:stratagem:emperors-children:coterie-of-the-conceited:000010015003"
EVENTS = ["decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_target_bound",
          "rule_execution_effect_applied", "battle_shock_step_snapshot_created", "battle_shock_step_completed",
          "timing_window_opened", "timing_window_resolved", "end_boundary_objective_control_determined",
          "timing_window_opened", "timing_window_resolved", "battle_phase_completed",
          "timing_window_opened", "timing_window_resolved", "movement_phase_entered", "decision_requested"]


def board(view):
    rows, shown = {}, {}
    for player, unit, point in ((A, UNIT, (4.0, 55.5, 0)), (B, OTHER, (40.0, 4.5, 180))):
        key = unit + ":000004077:fulgrim-epic-hero:001"
        model = dict(model_instance_id=key, unit_instance_id=unit)
        pose = dict(position=dict(x_inches=point[0], y_inches=point[1], z_inches=0), facing_degrees=point[2])
        rows[key] = dict(model, rules_unit_instance_id=unit, state="placed", entity_kind="model",
                         owner_player_id=player, pose=pose)
        shown[key] = dict(model, datasheet_id="000004077", visible_status="visible", starting_wounds=16,
                          wounds_remaining=16)
    view.update(battlefield_view=dict(authoritative=dict(models_by_id=rows, objectives_by_id={"center": {}})),
                model_display_by_id=shown, public_stratagem_use_records=[],
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in (A, B)])


def refresh_hash(rule):
    body = dict(rule, ir_hash="")
    rule["ir_hash"] = hashlib.sha256(json.dumps(body, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def definition(issued):
    return issued["options"][1]["payload"]["catalog_record"]["definition"]


def activation():
    span = dict(text="stratagem_activation_target_binding", start=0, end=35)
    target = dict(kind="friendly_unit", parameters=[], source_span=span)
    binding = dict(clause_id=PROFILE + ":target-binding", source_span=span, effects=[],
                   template_id="phase17s:stratagem-activation-target-binding",
                   duration=None, trigger=None, conditions=[], target=target, diagnostics=[], unsupported_reason=None)
    return dict(rule_id=PROFILE, source_id=SOURCE, clauses=[binding], diagnostics=[], normalized_text=span["text"],
                parser_version="phase17s-stratagem-activation-template-v2", schema_version="phase17c-rule-ir-v1")


def add_rule(issued):
    rule = activation()
    binding = rule["clauses"][0]
    text = "Optional attacker modifiers until the end of the turn"
    span = dict(text=text, start=36, end=36 + len(text))
    params = [dict(key="ability", value="modifier_ignore_permission"), dict(key="attack_role", value="attacker"),
              dict(key="modifier_kinds", value=["ballistic_skill_characteristic", "weapon_skill_characteristic",
                                                "hit_roll", "wound_roll"]), dict(key="selection", value="any_or_all")]
    duration = dict(kind="until_timing_endpoint", source_span=span, parameters=[dict(key="endpoint", value="turn")])
    grant = dict(kind="grant_ability", source_span=span, parameters=params)
    clause = dict(binding, clause_id=PROFILE + ":modifier-ignore", source_span=span, effects=[grant], duration=duration)
    rule["normalized_text"] += " " + text
    rule["clauses"].append(clause)
    refresh_hash(rule)
    desc = definition(issued)
    desc["source_id"] = SOURCE
    desc["effect_descriptor"] = span["text"]
    desc["target_spec"].update(target_policy_id="friendly_unit", required_faction_keywords=["EMPEROR'S CHILDREN"])
    desc["effect_payload"].update(rule_ir=rule, activation_template_id="phase17s:stratagem-activation-target-binding")


def payment(viewer, issued):
    choice = deepcopy(issued["options"][1]["payload"])
    result = dict(actor_id=A, decision_type="use_stratagem", request_id=issued["request_id"],
                  result_id="result-" + viewer, selected_option_id=USE, payload=choice)
    record = dict(record_id="record-" + viewer, request=issued, result=result)
    source = dict(player_id=A, source_id="use-" + viewer, battle_round=1, source_kind="stratagem_spend")
    tx = dict(source, transaction_id="transaction-" + viewer, amount=-1, cap_exempt=False)
    spend = dict(source, transaction=tx, requested_amount=1, applied_amount=1, status="applied", insufficient_reason=None)
    context = choice["context"]
    use = dict(player_id=A, active_player_id=A, phase="command", battle_round=1, request_id=issued["request_id"],
               result_id=result["result_id"], use_id=source["source_id"], stratagem_id="000010015003",
               selected_option_id=USE, timing_window_id=context["timing_window_id"], source_id=SOURCE,
               handler_id="generic:rule-ir", command_point_transaction_id=tx["transaction_id"], command_point_cost=1,
               command_point_modifier_ids=[], command_point_modifier_source_ids=[], target_binding=choice["target_binding"],
               targeted_unit_instance_ids=[UNIT], affected_unit_instance_ids=[UNIT], effects_resolved=True,
               unresolved_reason=None, effect_selection=None, effect_payload=definition(issued)["effect_payload"])
    bound = dict(rule_id=PROFILE, source_id=SOURCE, clause_id=PROFILE + ":target-binding",
                 target_kind="friendly_unit", target_player_id=A, target_unit_instance_ids=[UNIT])
    trigger = dict(stratagem_id="000010015003", stratagem_use_id=use["use_id"], stratagem_context=context,
                   effect_selection=None)
    scope = dict(SCOPE, player_id=A, target_player_id=A, target_unit_instance_ids=[UNIT], source_unit_instance_id=UNIT,
                 source_model_instance_id=None, source_keywords=[], timing_window_id=context["timing_window_id"],
                 trigger_payload=trigger, record_persisting_effects=True)
    ir = use["effect_payload"]["rule_ir"]
    clause = ir["clauses"][1]
    applied = dict(rule_id=PROFILE, source_id=SOURCE, rule_ir_hash=ir["ir_hash"], effect_kind="generic_rule_execution",
                   effect_index=0, clause_id=PROFILE + ":modifier-ignore", target=clause["target"],
                   target_unit_instance_ids=[UNIT], source_span=clause["source_span"], duration=clause["duration"],
                   effect=clause["effects"][0], context=scope)
    return [record, spend, use, bound, applied]


def window(viewer, phase, trigger, source, step):
    key = viewer + "-" + trigger
    descriptor = dict(descriptor_id="descriptor-" + key, phase=phase, trigger_kind=trigger, source_step=step,
                      source_rule_id=source, metadata=None)
    value = dict(TURN, window_id=key, phase=phase, descriptor=descriptor, trigger_event_id=None)
    order = ["non_mission_rules", "mission_rules"] if trigger == "end_phase" else []
    return [dict(timing_window=value, resolution_order=order)] * 2


def transition(viewer):
    strength = dict(player_id=A, unit_instance_id=UNIT, starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=16, single_model_wounds_remaining=16,
                    is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
    unit = dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT], is_battle_shocked=False,
                eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
    snapshot = dict(SCOPE, battle_shock_candidate_inventory=[unit], battle_shock_phase_start_unit_ids=[])
    done = dict(SCOPE, battle_shock_test_count=0, battle_shock_results=[], completed_battle_shock_test_request_ids=[])
    control = dict(game_id=GAME, phase="command", battle_round=1, record_ids=["control-" + viewer],
                   source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")
    change = dict(TURN, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    source = "core-rules-lifecycle-timing"
    return [snapshot, done, *window(viewer, "command", "during_phase", "rule:08:08.04:1", "command_abilities"),
            control, *window(viewer, "command", "end_phase", source, "command"), change,
            *window(viewer, "movement", "start_phase", source, "movement"), dict(TURN, phase="movement")]


def movement(viewer):
    context = dict(TURN, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    option = dict(option_id=UNIT, label="Fulgrim", payload=dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT],
                                                          model_instance_ids=[MODEL], unit_location="battlefield"))
    return dict(request_id="movement-" + viewer, actor_id=A, decision_type="select_movement_unit",
                options=[option], payload=context)


def scenario(viewer, revision):
    speed = prior.scenario(viewer, revision)
    for frame in (speed.earlier.end, speed.end):
        board(frame.view)
    add_rule(speed.end.request)
    issued = deepcopy(paid.ow.decision(speed.end.request))
    speed.events[-2]["payload"] = deepcopy(issued)
    entries = [*payment(viewer, issued), *transition(viewer), movement(viewer)]
    events = [dict(event_type=k, event_id=f"paid-{viewer}-{i}", sequence_number=speed.end.revision + i + 1,
                   payload=deepcopy(entry)) for i, (k, entry) in enumerate(zip(EVENTS, entries, strict=True))]
    end = deepcopy(speed.end)
    end.revision += len(events)
    end.meta["event_cursor"] = "end-" + viewer
    end.view["current_battle_phase"] = "movement"
    end.view["public_stratagem_use_records"] = [deepcopy(entries[2])]
    end.view["public_command_point_ledgers"][0]["command_points"] = 1
    end.view["public_command_point_ledgers"][0]["transactions"].append(deepcopy(entries[1]["transaction"]))
    end.request.update(deepcopy(entries[-1]))
    end.meta["lifecycle_status"].update(pending_request_id=end.request["request_id"], decision_type="select_movement_unit")
    ui = end.request["interaction"]
    ui.update(interaction_kind="entity_selection", required_inputs=["selected_entities"],
              display_hints=dict(confirm_label="Confirm Selection", decline_label=None))
    ui["constraints"].update(candidate_option_ids=[UNIT], entity_kinds=["unit"])
    ui["submission_variants"][0].update(interaction_kind="entity_selection", required_inputs=["selected_entities"],
                                        display_label="Confirm Selection")
    return SimpleNamespace(speed=speed, events=events, end=end)


class UnshakeableTests(unittest.TestCase):
    def setUp(self):
        self.games = {A: scenario(A, 61), B: scenario(B, 42)}
        self.env = {"WH_P5UNSHAKE494_DISPOSABLE_SESSION": SESSION}
        for module in (paid, paid.mode):
            self.enterContext(patch.object(module, "os", SimpleNamespace(environ=self.env)))
        self.read = self.enterContext(patch.object(paid.co, "read"))
        self.command = self.enterContext(patch.object(paid.ow, "command"))
        self.events = self.enterContext(patch.object(paid.ow.multi, "viewer_events"))
        self.read.side_effect = lambda s, v: self.games[v].speed.earlier.end
        self.initial = dict(session_id=SESSION, version="49.4.0", build=paid.ow.BUILD, baseline={})
        for v, game in self.games.items():
            frame = paid.mode.punishment.snapshot(SESSION, v, paid.mode.CHOICE)
            self.initial["baseline"][v] = dict(frame.row, stable=paid.mode.stable(frame.view),
                                               option=frame.request["options"][1]["option_id"],
                                               notice=paid.digest(game.speed.earlier.events[-1]["payload"]),
                                               window=paid.digest(game.speed.earlier.events[3]["payload"]))
        self.start = self.enterContext(patch.object(paid.mode, "prepare", side_effect=lambda: deepcopy(self.initial)))
        self.read.reset_mock()
        self.read.side_effect = lambda s, v: self.games[v].speed.end if self.command.called else self.games[v].speed.earlier.end
        self.events.side_effect = lambda s, v, *args: self.games[v].speed.events

    def prepared(self):
        saved = paid.prepare()
        self.read.reset_mock()
        self.events.reset_mock()
        self.command.reset_mock()
        self.command.side_effect = AssertionError("verification attempted to submit")
        self.read.side_effect = lambda s, v: self.games[v].end
        self.events.side_effect = lambda s, v, *args: self.games[v].events
        return saved

    def test_activation_hash_matches_core_494_before_the_modifier_clause_is_added(self):
        # Static binding fingerprint from faction_stratagem_activation_2026_27.json.
        known = "88a9bc71956ff821b4983c946f7c4e910c456eed3f66499cfa10f10432302096"
        binding = activation()
        refresh_hash(binding)
        self.assertEqual(binding["ir_hash"], known)
        self.assertEqual(paid.rule_hash(binding), known)

    def test_prepare_submits_only_bs_issued_speed_once(self):
        saved = paid.prepare()
        for module in (paid, paid.mode, paid.mode.punishment, paid.pledge):
            self.assertEqual((module.PREFIX, module.ENV), ("p5unshake494-", "WH_P5UNSHAKE494_DISPOSABLE_SESSION"))
        self.start.assert_called_once_with()
        current = self.games[B].speed.earlier.end
        answer = dict(submission_kind="finite_option", option_id=current.request["options"][1]["option_id"])
        self.command.assert_called_once_with(SESSION, B, current.revision, answer, "ability-" + B, prefix="p5unshake494-")
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (B, A, B)])
        self.assertEqual([row["option"] for row in saved["baseline"].values()], [USE, USE])
        self.assertLess(len(json.dumps(saved).encode()), 8192)

    def test_verify_reads_only_the_two_scoped_histories(self):
        saved = self.prepared()
        original = deepcopy(saved)
        paid.verify(saved)
        self.assertEqual(saved, original)
        self.assertEqual(self.read.call_args_list, [call(SESSION, v) for v in (A, B)])
        self.assertEqual(self.events.call_args_list, [
            call(SESSION, v, saved["baseline"][v], g.end.row, g.end.view) for v, g in self.games.items()])
        self.command.assert_not_called()

    def test_wrong_prior_game_or_speed_never_submits(self):
        row = self.initial["baseline"][B]
        for obj, key, bad in (
            (self.initial, "session_id", "session-p5commandmode494-" + "e" * 32), (self.initial, "version", "49.3.0"),
            (row, "option", "wrong"), (row, "decision", "a" * 64), (row, "request", "stale"), (row, "revision", 2),
            (row, "viewer", A), (self.env, paid.ENV, "other"),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                paid.prepare()
        self.command.assert_not_called()
        self.events.assert_not_called()

    def test_no_retry_after_uncertain_submission(self):
        self.command.side_effect = TimeoutError
        with self.assertRaises(TimeoutError):
            paid.prepare()
        self.command.assert_called_once()
        self.events.assert_not_called()

    def test_reject_wrong_history_or_unusable_offer_for_either_viewer(self):
        for v, game in self.games.items():
            selected = game.speed.events[1]["payload"]
            displayed = game.speed.end.request
            for obj, key, bad in (
                (selected, "player_id", A), (selected["persisting_effect"], "target_unit_instance_ids", [UNIT]),
                (game.speed.events[7]["payload"], "applied_amount", 2), (game.speed.events[-1]["payload"], "player_id", B),
                (game.speed.end.view["model_display_by_id"][MODEL], "wounds_remaining", 15),
                (displayed["interaction"]["constraints"], "candidate_option_ids", [USE]),
            ):
                self.command.reset_mock()
                with self.subTest(viewer=v, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    paid.prepare()
                self.command.assert_called_once()

    def test_reject_matching_but_malformed_offers_and_grants(self):
        game = self.games[A].speed
        for path, key, bad in (
            (("payload",), "finite", 1), (("options", 1), "option_id", "wrong"),
            (("options", 1, "payload", "target_binding"), "target_unit_instance_id", OTHER),
            (("options", 1, "payload"), "effect_selection", {}), (("options", 0), "label", "Use"),
        ):
            self.command.reset_mock()
            shown, asked = game.end.request, game.events[-2]["payload"]
            for name in path:
                shown, asked = shown[name], asked[name]
            with self.subTest(field=key), patch.dict(shown, {key: bad}), patch.dict(asked, {key: bad}), \
                    self.assertRaises(SystemExit):
                paid.prepare()
        data = definition(game.end.request)
        rule = data["effect_payload"]["rule_ir"]
        bind, clause = rule["clauses"]
        params = clause["effects"][0]["parameters"]
        for obj, key, bad in (
            (data, "source_id", "other"), (data["target_spec"], "target_policy_id", "enemy_unit"),
            (rule, "rule_id", "wrong"), (bind, "effects", [{}]), (clause, "conditions", [{}]),
            (clause["target"], "kind", "enemy_unit"), (clause["duration"]["parameters"][0], "value", "phase"),
            (params[1], "value", "target"), (params[2], "value", ["damage_characteristic"]),
            (params[3], "value", "all"), (clause, "effects", []),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                refresh_hash(rule)
                paid.check_rule(data)
        refresh_hash(rule)
        with patch.dict(rule, ir_hash="0" * 64), self.assertRaises(SystemExit):
            paid.check_rule(data)

    def test_bad_receipt_rejected_before_reads(self):
        saved = self.prepared()
        a, b = saved["baseline"].values()
        for obj, key, bad in (
            (saved, "session_id", SESSION + "1"), (saved, "version", "49.3.0"), (saved, "build", "other"),
            (self.env, paid.ENV, "other"), (b, "viewer", A), (a, "option", "decline_stratagem_window"),
            (a, "revision", True), (b, "request", ""), (b, "cursor", ""), (a, "board", "wrong"),
            (b, "decision", "invalid"), (a, "ledgers", "other"), (b, "stable", "3"),
        ):
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                paid.verify(saved)
        self.read.assert_not_called()
        self.events.assert_not_called()
        self.command.assert_not_called()

    def test_reject_wrong_decision_spend_and_attack_permission(self):
        saved = self.prepared()
        for v, game in self.games.items():
            record, spend, use, bound, effect = [e["payload"] for e in game.events[:5]]
            before, view = saved["baseline"][v], game.end.view
            result = record["result"]
            a, b = view["public_command_point_ledgers"]
            context = effect["context"]
            for obj, key, bad in (
                (before, "revision", game.end.revision), (before, "request", "stale"), (before, "decision", "0" * 64),
                (record["request"], "actor_id", B), (result, "actor_id", B), (result, "result_id", "stale"),
                (result, "selected_option_id", "decline_stratagem_window"), (result["payload"], "effect_selection", {}),
                (spend, "applied_amount", True), (spend, "requested_amount", 2), (spend, "status", "rejected"),
                (spend["transaction"], "amount", 1), (spend["transaction"], "source_id", "unlinked"),
                (use, "player_id", B), (use, "command_point_cost", True), (use, "command_point_modifier_ids", ["x"]),
                (use, "effects_resolved", False), (use, "timing_window_id", "other"), (use, "selected_option_id", "x"),
                (use, "command_point_transaction_id", "wrong"), (use, "targeted_unit_instance_ids", [OTHER]),
                (use, "affected_unit_instance_ids", [OTHER]), (use["target_binding"], "target_player_id", B),
                (bound, "target_unit_instance_ids", [OTHER]), (bound, "clause_id", "other"),
                (effect, "target_unit_instance_ids", [OTHER]), (effect, "effect_index", False),
                (effect["duration"]["parameters"][0], "value", "phase"), (effect["effect"], "kind", "modify_roll"),
                (context, "target_unit_instance_ids", [OTHER]), (context, "record_persisting_effects", False),
                (context["trigger_payload"], "stratagem_use_id", "other"), (effect, "rule_ir_hash", "0" * 64),
                (view, "public_stratagem_use_records", [use, use]), (view, "public_stratagem_use_records", []),
                (a, "command_points", 2), (b, "command_points", 1), (a["transactions"][1], "amount", 0),
                (b["transactions"][0], "amount", 2), (a["transactions"][2], "amount", -2),
                (a, "transactions", a["transactions"] * 2),
            ):
                with self.subTest(viewer=v, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    paid.verify(saved)
        self.command.assert_not_called()

    def test_no_other_mutation_or_movement_answer(self):
        saved = self.prepared()
        for v, game in self.games.items():
            view, req = game.end.view, game.end.request
            events = game.events
            snapshot, completed, opened, closed, control, end, done, change, start, ready, entered, asked = [
                e["payload"] for e in events[5:]]
            for obj, key, bad in (
                (events[1], "event_type", "decision_recorded"), (events[3], "sequence_number", 1),
                (events[4], "event_id", events[3]["event_id"]), (snapshot, "battle_shock_candidate_inventory", []),
                (completed, "battle_shock_test_count", 1), (closed, "resolution_order", ["wrong"]),
                (control, "record_ids", []), (done["timing_window"], "phase", "fight"),
                (change, "next_phase", "shooting"), (ready["timing_window"], "active_player_id", B),
                (entered, "battle_round", True), (asked, "actor_id", B), (req, "decision_type", "select_movement_action"),
                (view, "pending_proposal", {}), (view, "nested_interaction_requests", [{}]),
                (view, "active_player_id", B), (view, "current_battle_phase", "command"),
                (view["model_display_by_id"][MODEL], "wounds_remaining", 15),
                (view["battlefield_view"]["authoritative"]["models_by_id"][MODEL], "state", "destroyed"),
                (view["public_victory_point_ledgers"][1], "victory_points", 1),
                (view["primary_mission_progress_state"], "condemned_selections", []),
                (req["interaction"]["constraints"], "maximum_selections", True),
                (req["interaction"], "submission_variants", []),
            ):
                with self.subTest(viewer=v, field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                    paid.verify(saved)
            for key, bad in (("unit_instance_id", OTHER), ("model_instance_ids", []), ("unit_location", "reserves")):
                with self.subTest(viewer=v, field=key), patch.dict(req["options"][0]["payload"], {key: bad}), \
                        patch.dict(asked["options"][0]["payload"], {key: bad}), self.assertRaises(SystemExit):
                    paid.verify(saved)
            with patch.object(game, "events", [*events, events[0]]), self.assertRaises(SystemExit):
                paid.verify(saved)
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
