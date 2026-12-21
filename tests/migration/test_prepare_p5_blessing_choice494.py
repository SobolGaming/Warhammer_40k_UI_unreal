"""Synthetic public 49.4 histories for one single Blessing. No host or credentials."""

import hashlib
import importlib.util
import json
import runpy
import sys
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, mock_open, patch

here = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("choice494", here / "prepare_p5_blessing_choice494.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_blessings494.py")))
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, CHARGER = base.HERO, base.LORD, base.CHARGER
MODELS = base.check.pair.MODELS
SINGLE = "world_eaters:blessings:unbridled_bloodlust"
BLESSING = "unbridled_bloodlust"
LABEL = "Unbridled Bloodlust"
PREFIX = "p5blessingchoice494-"
ENV = "WH_P5BLESSINGCHOICE494_DISPOSABLE_SESSION"
CHECKPOINT = "primary_scoring_commit_checkpoint_recorded"


def sha(value):
    return hashlib.sha256(json.dumps(value, separators=(",", ":"), sort_keys=True).encode()).hexdigest()


def opening(viewer, n):
    player = base.base.fixture(viewer, n)
    base.base.complete(viewer, player)
    player.final["pending_decision"] = base.offer(viewer, A, [3] * 8 + [5])
    for ledger in player.final["public_command_point_ledgers"]:
        actor = ledger["player_id"]
        ledger["transactions"] = [dict(transaction_id=f"old-{viewer}-{actor}-{i}", amount=1) for i in (1, 2)]
    return player


def select_none(viewer, p):
    base.choose_none(viewer, p, [2, 5, 3, 4, 5, 6, 1, 6, 4])
    req = p.final["pending_decision"]
    choice = req["options"][1]["payload"]
    choice["consumed_dice_by_blessing_id"][BLESSING] = [1, 4]
    both = dict(deepcopy(choice), selected_blessing_ids=[BLESSING, "total_carnage"],
                selected_blessing_labels=[LABEL, "Total Carnage"],
                consumed_dice_by_blessing_id={BLESSING: [1, 4], "total_carnage": [5, 7]})
    req["options"].insert(1, dict(option_id=SINGLE + "+total_carnage", label=LABEL + ", Total Carnage", payload=both))
    sync_offer(p)


def sync_offer(p):
    req = p.final["pending_decision"]
    req["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in req["options"]]
    p.delta[3]["payload"] = deepcopy(check.co.decision(req))


def movement(viewer):
    units = [(HERO, "Khârn The Betrayer"), (LORD, "Khorne Lord of Skulls")]
    context = dict(game_id=GAME, battle_round=2, phase="movement", active_player_id=A,
                   source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    options = [dict(option_id=unit, label=label, payload=dict(unit_instance_id=unit, unit_location="battlefield",
                    component_unit_instance_ids=[unit], model_instance_ids=[MODELS[unit]])) for unit, label in units]
    limits = dict(candidate_option_ids=[HERO, LORD], entity_kinds=["unit"], minimum_selections=1,
                  maximum_selections=1, proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", required_inputs=["selected_entities"],
                   interaction_kind="entity_selection", proposal_schema_ref=None)
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", proposal_kind=None,
              interaction_kind="entity_selection", selected_entity_ids=[], required_inputs=["selected_entities"],
              submission_variants=[variant], constraints=limits)
    return dict(request_id="move-" + viewer, decision_type="select_movement_unit", actor_id=A, options=options,
                payload=context, is_parameterized=False, interaction=ui,
                schema_version="decision-request-view-v6-viewer-identities")


def checkpoint(control, command):
    models = []
    for unit, model in MODELS.items():
        actor = B if unit == CHARGER else A
        placement = dict(army_id=base.check.co.rect.ARMIES[actor], player_id=actor, unit_instance_id=unit,
                         model_instance_id=model, pose=base.check.pair.pose(base.check.pair.END[unit]))
        models.append(dict(owner_player_id=actor, rules_unit_instance_id=unit, component_unit_instance_id=unit,
                           model_instance_id=model, alive=True, presence="battlefield", model_placement_json=json.dumps(placement),
                           wounds_remaining=5 if unit == HERO else 24))
    row = dict(command, schema_version="primary-mission-boundary-checkpoint-v1", boundary_kind="primary_scoring_commit",
               player_id=A, battle_shocked_unit_instance_ids=[], model_states=models, active_primary_marker_jsons=[])
    key = sha(row)
    row.update(checkpoint_id="primary-mission-boundary:" + key, checkpoint_hash=key)
    return dict(scoring_player_id=A, scoring_boundary_kind="ordinary", checkpoint=row, objective_control_record_id=control)


def select_single(viewer, p):
    """Simulate one Unreal command followed only by the automatic phase events."""
    p.start += len(p.delta)
    view = p.final
    req = view["pending_decision"]
    choice = deepcopy(req["options"][2]["payload"])
    result = dict(request_id=req["request_id"], result_id="selected-" + viewer, decision_type=base.NEXT, actor_id=B,
                  selected_option_id=SINGLE, payload=choice)
    record = dict(request=check.co.decision(req), record_id="recorded-" + viewer, result=result)
    detail = dict(choice, request_id=req["request_id"], result_id=result["result_id"], phase="command",
                  selected_option_id=SINGLE)
    del detail["submission_kind"]
    effect = dict(effect_id=base.HOOK + ":player-b:round-02:active-blessings", owner_player_id=B, source_rule_id=base.RULE,
                  target_unit_instance_ids=[CHARGER], started_battle_round=2, started_phase="command",
                  expiration=dict(expiration_kind="end_battle_round", battle_round=2, phase=None, player_id=None),
                  effect_payload=detail)
    selected = dict(game_id=GAME, phase="command", battle_round=2, player_id=B, hook_id=base.HOOK,
                    source_rule_id=base.RULE, bloodshed_points_spent=0, selected_blessing_ids=[BLESSING],
                    persisting_effect=effect)
    rows = [("decision_recorded", record), ("world_eaters_blessings_of_khorne_selected", selected)]
    turn = dict(game_id=GAME, battle_round=2, active_player_id=A)
    command = dict(turn, phase="command")

    def window(trigger, phase, step):
        key = f"{viewer}-{trigger}-{step}"
        rule = "rule:08:08.04:1" if step == "command_abilities" else "core-rules-lifecycle-timing"
        descriptor = dict(trigger_kind=trigger, source_rule_id=rule, source_step=step, phase=phase, metadata=None,
                          descriptor_id="descriptor-" + key)
        timing = dict(turn, descriptor=descriptor, trigger_event_id=None, window_id="window-" + key, phase=phase)
        order = ["non_mission_rules", "mission_rules"] if trigger == "end_phase" else []
        event = dict(timing_window=timing, resolution_order=order)
        if trigger != "start_battle_round":
            rows.append(("timing_window_opened", event))
        rows.append(("timing_window_resolved", event))

    window("start_battle_round", None, "battle_round")
    window("start_turn", None, "player_turn")
    window("start_phase", "command", "command")
    providers = [dict(hook_id="synthetic", source_id="synthetic")]
    common = dict(command, provider_registry_fingerprint=sha(providers), provider_dispositions=[])
    hooks = dict(common, provider_binding_inventory=providers)
    rows.extend([("command_phase_start_synchronous_hooks_completed", hooks),
                 ("command_phase_start_effect_pass_completed", dict(common, effect_pass_index=1)),
                 ("command_phase_start_boundary_completed", hooks)])
    gains = []
    for ledger in view["public_command_point_ledgers"]:
        actor = ledger["player_id"]
        source = dict(player_id=actor, source_kind="command_phase_start", battle_round=2,
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")
        tx = dict(source, cap_exempt=True, amount=1, transaction_id=f"new-{actor}-{viewer}")
        ledger["transactions"].append(tx)
        ledger["command_points"] += 1
        gain = dict(source, requested_amount=1, applied_amount=1, capped_reason=None, status="applied", transaction=tx)
        gains.append(gain)
        rows.append(("command_points_gained", gain))
    rows.append(("command_step_started", dict(command, command_point_gains=gains)))
    rows.append(("command_phase_scoring_hooks_resolved", dict(command, timing="command_step_after_cp_before_battle_shock")))
    candidates = []
    for unit, wounds in ((HERO, 5), (LORD, 24)):
        strength = dict(player_id=A, unit_instance_id=unit, starting_model_count=1, current_model_count=1,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
        candidates.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], forced_test_applications=[],
                               below_half_strength_context=strength, is_battle_shocked=False, eligibility_reasons=[]))
    rows.append(("battle_shock_step_snapshot_created", dict(command, battle_shock_phase_start_unit_ids=[],
                                                            battle_shock_candidate_inventory=candidates)))
    rows.append(("battle_shock_step_completed", dict(command, battle_shock_test_count=0, battle_shock_results=[],
                                                     completed_battle_shock_test_request_ids=[])))
    window("during_phase", "command", "command_abilities")
    control = "control-" + viewer
    rule = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"
    rows.append(("end_boundary_objective_control_determined", dict(game_id=GAME, phase="command", battle_round=2,
                                                                   record_ids=[control], source_rule_id=rule)))
    window("end_phase", "command", "command")
    if viewer == A:
        rows.append((CHECKPOINT, checkpoint(control, command)))
    rows.append(("battle_phase_completed", dict(turn, completed_phase="command", next_phase="movement",
                                                 phase_body_status="command_phase_complete")))
    window("start_phase", "movement", "movement")
    rows.append(("movement_phase_entered", dict(turn, phase="movement")))
    next_req = movement(viewer)
    rows.append(("decision_requested", check.co.decision(next_req)))
    p.delta = base.base.single.returned.events(rows, p.start)
    view.update(current_battle_phase="movement", pending_decision=next_req, projection_state_hash="f" * 64)


def event(player, name):
    return next(row["payload"] for row in player.delta if row["event_type"] == name)


class BlessingChoiceTests(unittest.TestCase):
    projection = base.BlessingsTests.projection
    read = base.BlessingsTests.read

    def setUp(self):
        self.players = {p: opening(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "final"
        self.enterContext(patch.object(check, "os", SimpleNamespace(environ={ENV: SESSION})))
        self.commands = self.enterContext(patch.object(check.ow, "command", side_effect=self.command))
        core = check.prior.hi.core
        self.projections = self.enterContext(patch.object(core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(core, "request", side_effect=self.read))
        self.start = {}
        for viewer in (A, B):
            frame = check.pair.capture_board(check.co.pending(check.co.read(SESSION, viewer)))
            check.prior.check_frame(frame, A)
            public = [dict(frame.issued["payload"], roll_state=None), frame.issued["options"]]
            self.start[viewer] = dict(frame.row, summary=check.digest(public))
        saved = dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=self.start)
        self.prior = self.enterContext(patch.object(check.prior, "prepare", return_value=saved))
        self.projections.reset_mock()
        self.reads.reset_mock()

    def command(self, session, actor, revision, submission, key, *, prefix):
        p = self.players[A]
        req = p.final["pending_decision"]
        self.assertEqual((session, actor, revision, key, prefix),
                         (SESSION, A, p.start + len(p.delta), req["request_id"], PREFIX))
        self.assertEqual(submission, dict(submission_kind="finite_option", option_id="world_eaters:blessings:none"))
        for viewer, player in self.players.items():
            self.handoff(viewer, player)

    def handoff(self, viewer, p):
        select_none(viewer, p)

    def ready(self):
        self.saved = json.loads(json.dumps(check.prepare()))
        self.prior.assert_called_once_with()
        self.commands.assert_called_once()
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        for viewer, player in self.players.items():
            select_single(viewer, player)
        self.commands.reset_mock()
        self.projections.reset_mock()
        self.reads.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()

    def test_one_setup_command_then_read_only_verification_of_both_histories(self):
        self.ready()
        rows = self.saved["baseline"]
        self.assertEqual(rows[A]["summary"], rows[B]["summary"])
        for key in ("request", "decision", "cursor", "revision", "cp", "vp"):
            self.assertNotEqual(rows[A][key], rows[B][key])
        self.assertLess(len(json.dumps(self.saved)), 8192)
        for text in ("roll_state", "dice_values", "consumed_dice", "persisting_effect", "old-player", "checkpoint"):
            self.assertNotIn(text, json.dumps(self.saved))
        self.assertEqual([len(self.players[p].delta) for p in (A, B)], [27, 26])
        check.verify(self.saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_private_receipt_cli_rejects_prior_prefix_and_creates_exclusively(self):
        path = here / (PREFIX + "a" * 32 + ".json")
        old = here / ("p5blessingssecond494-" + "a" * 32 + ".json")
        cli = check.prior.hi.single
        self.enterContext(patch.object(cli.core, "LOCAL", here))
        self.enterContext(patch.object(cli.os, "environ", {key: "synthetic" for key in cli.core.TOKENS.values()}))
        printed = self.enterContext(patch.object(check, "print", create=True))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(old)]), self.assertRaises(SystemExit):
            check.main()
        self.commands.assert_not_called()
        stream.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            check.main()
        stream.assert_called_once_with("x", encoding="utf-8")
        self.assertEqual(json.loads(stream.return_value.write.call_args.args[0])["session_id"], SESSION)
        self.assertIn("Unbridled Bloodlust alone", printed.call_args.args[0])
        self.assertNotIn(SESSION, printed.call_args.args[0])

    def test_stale_a_or_inconsistent_descriptor_cannot_submit(self):
        before = self.start[A]
        req = self.players[A].final["pending_decision"]
        for row, key, value in ((before, "revision", before["revision"] - 1), (before, "request", "stale"),
                                (before, "cursor", "wrong"), (before, "decision", "1" * 64),
                                (before, "board", "2" * 64), (req, "actor_id", B),
                                (req["interaction"], "submission_kind", "parameterized"),
                                (req["interaction"]["constraints"], "candidate_option_ids", [SINGLE])):
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.prepare()
        self.commands.assert_not_called()

    def test_uncertain_command_never_retried(self):
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            check.prepare()
        self.commands.assert_called_once()
        self.assertFalse(any("/events?" in c.args[1] for c in self.reads.call_args_list))

    def test_requires_both_histories_of_a_no_blessing(self):
        def wrong(viewer, p):
            select_none(viewer, p)
            if viewer == B:
                p.delta[1]["payload"]["persisting_effect"]["effect_payload"]["selected_option_id"] = SINGLE

        with patch.object(self, "handoff", side_effect=wrong), self.assertRaises(SystemExit):
            check.prepare()
        self.commands.assert_called_once()

    def test_combination_does_not_authorize_a_single(self):
        def missing(viewer, p):
            select_none(viewer, p)
            p.final["pending_decision"]["options"].pop()
            sync_offer(p)

        with patch.object(self, "handoff", side_effect=missing), self.assertRaisesRegex(SystemExit, "missing single"):
            check.prepare()
        self.commands.assert_called_once()

    def test_both_public_pools_must_agree_on_the_issued_pair(self):
        def different(viewer, p):
            select_none(viewer, p)
            if viewer == B:
                data = p.final["pending_decision"]["options"][2]["payload"]
                data["consumed_dice_by_blessing_id"][BLESSING] = [5, 7]
                sync_offer(p)

        with patch.object(self, "handoff", side_effect=different), self.assertRaisesRegex(SystemExit, "public offers"):
            check.prepare()
        self.commands.assert_called_once()

    def test_selection_requires_exact_b_pool_effect_label_and_indices(self):
        p = self.players[B]
        select_none(B, p)
        req = check.co.decision(p.final["pending_decision"])
        payload = req["payload"]
        state = payload["roll_state"]
        other = req["options"][2]
        choice = other["payload"]
        used = choice["consumed_dice_by_blessing_id"]
        for row, key, value in ((req, "actor_id", A), (payload, "target_unit_instance_ids", [LORD]),
                                (payload, "idol_source_model_ids", [MODELS[LORD]]), (payload, "base_dice_count", 9),
                                (payload, "bloodshed_points_spent", 1), (state, "rerolls", [{}]),
                                (state["original_result"]["spec"], "actor_id", A),
                                (state, "current_values", [3] * 9), (state["original_result"], "total", 3),
                                (choice, "rules_update_sources", []), (choice, "player_id", A),
                                (choice, "effect_kind", "other"), (other, "label", "other"),
                                (used, BLESSING, [1]), (used, BLESSING, [1, 1]), (used, BLESSING, [1, 2]),
                                (used, BLESSING, [True, 4]), (used, BLESSING, [-1, 8]),
                                (used, BLESSING, [1, 4, 6]), (used, BLESSING, [0, 9])):
            with self.subTest(key=key, value=value), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                check.single_blessing(req, GAME)
        self.commands.assert_not_called()

    def test_bad_receipt_stops_before_reads(self):
        self.ready()
        row = self.saved["baseline"][B]
        self.reject((self.saved, "session_id", "session-p5heroic494-" + "d" * 32),
                    (check.os.environ, ENV, SESSION + "x"), (self.saved, "version", "49.3.0"),
                    (self.saved, "build", "other"), (row, "cursor", ""), (row, "request", ""),
                    (row, "decision", "bad"), (row, "viewer", A), (row, "revision", True),
                    (row, "summary", "a" * 64), (row, "cp", "bad"), (row, "board", "bad"))
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_exact_b_result_and_effect_for_only_the_charger(self):
        self.ready()
        record, selected = (e["payload"] for e in self.players[B].delta[:2])
        req, result = record["request"], record["result"]
        combo = req["options"][1]
        effect = selected["persisting_effect"]
        detail = effect["effect_payload"]
        self.reject((req, "actor_id", A), (req, "request_id", "stale"), (result, "actor_id", A),
                    (result, "selected_option_id", base.NONE), (result, "selected_option_id", combo["option_id"]),
                    (result, "payload", combo["payload"]), (result, "request_id", "other"),
                    (selected, "player_id", A), (selected, "battle_round", 1), (selected, "selected_blessing_ids", []),
                    (selected, "bloodshed_points_spent", False), (effect, "owner_player_id", A),
                    (effect, "effect_id", "wrong"), (effect, "target_unit_instance_ids", [LORD]),
                    (effect, "target_unit_instance_ids", [CHARGER, HERO]), (effect, "started_phase", "movement"),
                    (effect["expiration"], "battle_round", 3), (effect["expiration"], "expiration_kind", "end_turn"),
                    (detail, "request_id", "other"), (detail, "result_id", "other"),
                    (detail, "selected_option_id", base.NONE),
                    (detail, "rules_update_sources", []), (detail, "selected_blessing_labels", []),
                    (detail, "dice_values", [6] * 9), (detail, "consumed_dice_by_blessing_id", {BLESSING: [5, 7]}))

    def test_cannot_substitute_another_equal_pair_even_with_a_consistent_effect(self):
        self.ready()
        record, selected = (e["payload"] for e in self.players[A].delta[:2])
        for payload in (record["request"]["options"][2]["payload"], record["result"]["payload"],
                        selected["persisting_effect"]["effect_payload"]):
            payload["consumed_dice_by_blessing_id"] = {BLESSING: [5, 7]}
        with self.assertRaisesRegex(SystemExit, "recorded request"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_exact_events_and_checkpoint_visibility(self):
        self.ready()
        for viewer, p in self.players.items():
            for i in range(len(p.delta)):
                missing = deepcopy(p.delta[:i] + p.delta[i + 1:])
                for j, row in enumerate(missing, p.start + 1):
                    row["sequence_number"] = j
                with self.subTest(viewer=viewer, removed=i), patch.object(p, "delta", missing), \
                        self.assertRaises(SystemExit):
                    check.verify(self.saved)
            for kind in ("decision_recorded", "decision_requested", "dice_rolled", "command_points_spent", CHECKPOINT):
                extra = dict(event_id="extra", event_type=kind, payload={}, sequence_number=p.start + len(p.delta) + 1)
                with self.subTest(viewer=viewer, extra=kind), patch.object(p, "delta", [*p.delta, extra]), \
                        self.assertRaises(SystemExit):
                    check.verify(self.saved)
            self.reject((p.delta[1], "event_id", p.delta[0]["event_id"]), (p.delta[1], "sequence_number", 1))
        b = self.players[B]
        leaked = deepcopy(b.delta)
        leaked.insert(-5, dict(event_type=CHECKPOINT, payload=event(self.players[A], CHECKPOINT), event_id="leaked"))
        for j, row in enumerate(leaked, b.start + 1):
            row["sequence_number"] = j
        with patch.object(b, "delta", leaked), self.assertRaises(SystemExit):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_command_windows_shock_and_scoring_checkpoint(self):
        self.ready()
        p = self.players[A]
        opened = event(p, "timing_window_opened")
        shock = event(p, "battle_shock_step_snapshot_created")
        commit = event(p, CHECKPOINT)
        checkpoint = commit["checkpoint"]
        self.reject((opened, "resolution_order", ["mission_rules"]), (opened["timing_window"], "window_id", "wrong"),
                    (opened["timing_window"]["descriptor"], "source_step", "other"),
                    (event(p, "command_phase_start_synchronous_hooks_completed"), "active_player_id", B),
                    (event(p, "command_phase_start_effect_pass_completed"), "effect_pass_index", True),
                    (event(p, "command_phase_start_boundary_completed"), "provider_dispositions", [{}]),
                    (event(p, "command_phase_scoring_hooks_resolved"), "timing", "after"),
                    (shock, "battle_shock_candidate_inventory", []),
                    (event(p, "battle_shock_step_completed"), "battle_shock_test_count", 1),
                    (event(p, "end_boundary_objective_control_determined"), "record_ids", ["other"]),
                    (commit, "scoring_player_id", B), (commit, "objective_control_record_id", "other"),
                    (checkpoint, "player_id", B), (checkpoint, "phase", "fight"), (checkpoint, "checkpoint_hash", "f" * 64),
                    (event(p, "battle_phase_completed"), "completed_phase", "fight"))
        checkpoint["model_states"][0]["wounds_remaining"] = 0
        key = sha({k: v for k, v in checkpoint.items() if k not in ("checkpoint_id", "checkpoint_hash")})
        checkpoint.update(checkpoint_id="primary-mission-boundary:" + key, checkpoint_hash=key)
        with self.assertRaisesRegex(SystemExit, "scoring model"):
            check.verify(self.saved)

    def test_command_checkpoint_detects_intermediate_movement_even_if_final_board_matches(self):
        self.ready()
        row = event(self.players[A], CHECKPOINT)["checkpoint"]
        placement = json.loads(row["model_states"][1]["model_placement_json"])
        placement["pose"]["position"]["x"] = 99
        row["model_states"][1]["model_placement_json"] = json.dumps(placement)
        key = sha({k: v for k, v in row.items() if k not in ("checkpoint_id", "checkpoint_hash")})
        row.update(checkpoint_id="primary-mission-boundary:" + key, checkpoint_hash=key)
        with self.assertRaisesRegex(SystemExit, "changed model placement"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_both_credits_without_spending_changed_prior_balances_or_vp(self):
        self.ready()
        for p in self.players.values():
            view = p.final
            gains = [e["payload"] for e in p.delta if e["event_type"] == "command_points_gained"]
            self.reject((event(p, "command_step_started"), "command_point_gains", gains[::-1]),
                        (view["public_victory_point_ledgers"][0], "transactions", [{}]),
                        (view["public_victory_point_ledgers"][1], "victory_points", 9))
            for gain, ledger in zip(gains, view["public_command_point_ledgers"], strict=True):
                tx = ledger["transactions"]
                self.reject((ledger, "command_points", 2), (tx[0], "amount", 4), (tx[-1], "transaction_id", "wrong"),
                            (gain, "applied_amount", True), (gain, "source_id", "other"), (gain, "battle_round", 1),
                            (gain["transaction"], "cap_exempt", False), (gain["transaction"], "amount", 2))

    def test_cp_credits_cannot_reuse_a_transaction_even_if_gain_step_and_ledger_match(self):
        self.ready()
        p = self.players[B]
        gain = event(p, "command_points_gained")
        step = event(p, "command_step_started")
        transactions = p.final["public_command_point_ledgers"][0]["transactions"]
        for tx in (gain["transaction"], step["command_point_gains"][0]["transaction"], transactions[-1]):
            tx["transaction_id"] = transactions[0]["transaction_id"]
        with self.assertRaisesRegex(SystemExit, "reused CP transaction"):
            check.verify(self.saved)
        self.commands.assert_not_called()

    def test_model_identity_poses_wounds_and_authoritative_board(self):
        self.ready()
        for p in self.players.values():
            view = p.final
            board = view["battlefield_view"]["authoritative"]
            self.reject((board, "objectives_by_id", {}), (board, "terrain_areas_by_id", {"other": {}}),
                        (view, "public_stratagem_use_records", [{}]), (view, "nested_interaction_requests", [{}]),
                        (view, "pending_proposal", {}), (view, "active_player_id", B), (view, "battle_round", 3),
                        (view, "current_battle_phase", "command"))
            for model in MODELS.values():
                row = board["models_by_id"][model]
                self.reject((row, "unit_instance_id", "other"), (row["pose"]["position"], "x_inches", 0),
                            (view["model_display_by_id"][model], "wounds_remaining", 2))

    def test_a_movement_requires_exact_choices_and_descriptor(self):
        self.ready()
        p = self.players[B]
        req = p.final["pending_decision"]
        ui = req["interaction"]
        self.reject((ui, "submission_kind", "parameterized"), (ui, "selected_entity_ids", [LORD]),
                    (ui["constraints"], "candidate_option_ids", [LORD]), (ui["constraints"], "entity_kinds", ["model"]),
                    (ui["submission_variants"][0], "required_inputs", ["selected_option"]),
                    (p.delta[-1]["payload"], "request_id", "wrong"))
        for row, key, value in ((req, "actor_id", B), (req, "decision_type", "select_movement_action"),
                                (req, "options", req["options"][:1]), (req["payload"], "active_player_id", B),
                                (req["options"][0], "label", "Other"), (req["options"][1], "option_id", CHARGER),
                                (req["options"][1]["payload"], "model_instance_ids", [MODELS[CHARGER]])):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(p.delta[-1], payload=deepcopy(check.co.decision(req))), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
