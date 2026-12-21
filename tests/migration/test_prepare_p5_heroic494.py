"""Synthetic 49.4 Heroic Intervention histories. No live sessions or credentials."""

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
spec = importlib.util.spec_from_file_location("heroic494", here / "prepare_p5_heroic494.py")
hi = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hi)
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_decline494.py")))
single = base.single
A, B, GAME, SESSION = base.A, base.B, base.GAME, base.SESSION
HERO, LORD, CHARGER = base.HERO, base.LORD, base.CHARGER
SUBMIT = "submit_parameterized_payload"


def fixture(viewer, revision):
    p = base.fixture(viewer, revision)
    for view in (p.before, p.after, p.final):
        ledgers = view["public_victory_point_ledgers"]
        ledgers[1]["transactions"] = []
        if viewer == B:
            ledgers.reverse()
        board = view["battlefield_view"]["authoritative"]["objectives_by_id"]
        board["disruption-vs-disruption-layout-3-expansion-01"] = board.pop("center")
    # Complete the previous slice's minimal reaction with the published 49.4 descriptor.
    req = p.final["pending_decision"]
    req["interaction"] = single.base.player(viewer, revision).before["pending_decision"]["interaction"]
    payload = req["payload"]
    proposal = payload["proposal_request"]
    catalog = proposal["catalog_record"]
    catalog.update(availability_kind="core", detachment_id=None)
    catalog["definition"].update(name="Heroic Intervention", stratagem_id="heroic-intervention",
                                 source_id="gw-11e-core-stratagems:core:heroic-intervention",
                                 timing=dict(phase="charge", trigger_kind="end_phase", timing_window_id=None),
                                 target_spec=dict(target_kind="friendly_unit", target_policy_id="heroic_intervention_unit",
                                                  enumerable=False))
    payload["handler_payload"]["proposal_request"] = deepcopy(proposal)
    timing = payload["reaction_window"]["timing_window"]
    timing["trigger_event_id"] = None
    timing["descriptor"].update(descriptor_id="core-heroic-intervention-end-opponent-charge",
                                source_rule_id="core:heroic-intervention",
                                metadata=deepcopy(proposal["context"]["trigger_payload"]))
    p.delta[-2]["payload"]["reaction_window"] = deepcopy(payload["reaction_window"])
    p.delta[-1]["payload"] = deepcopy(hi.co.decision(req))
    return p


def complete(viewer, p):
    req = p.final["pending_decision"]
    reaction = req["payload"]["reaction_window"]
    result = dict(actor_id=A, request_id=req["request_id"], decision_type="submit_stratagem_target_proposal",
                  result_id="kept-" + viewer, selected_option_id=SUBMIT,
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(record_id="heroic-" + viewer, request=hi.co.decision(req), result=result)
    declined = dict(game_id=GAME, phase="charge", battle_round=1, active_player_id=B, player_id=A,
                    request_id=req["request_id"], decision_type=result["decision_type"], result_id=result["result_id"],
                    timing_window_id=reaction["timing_window"]["window_id"], trigger_kind="end_phase")
    resumed = dict(parent_phase="charge", parent_step="charge_phase_end_reactions",
                   reaction_window=reaction, decision_record=record)
    p.start += len(p.delta)
    rows = [("decision_recorded", record), ("stratagem_window_declined", declined),
            ("reaction_window_resolved", resumed), ("reaction_parent_resumed", resumed)]
    opening = single.returned.events(rows, p.start)
    delta, after = single.returned.rebind(single.completed(viewer, p.after, p.start + 2), {single.GAME: GAME})
    # The shared synthetic handoff started with eight dice. The placed Lord adds the ninth.
    die = delta[-3]["payload"]
    die["values"].append(5)
    die["total"] += 5
    die["spec"]["expression"]["quantity"] = 9
    asked = after["pending_decision"]
    offer = asked["payload"]
    offer.update(target_unit_instance_ids=[HERO, LORD], base_dice_count=8, dice_values=deepcopy(die["values"]))
    offer["roll_state"].update(original_result=deepcopy(die), current_total=die["total"], current_values=die["values"])
    asked["options"][0]["payload"].update(submission_kind="select_world_eaters_blessings", dice_values=die["values"])
    delta[-2]["payload"] = deepcopy(hi.co.decision(asked))
    rule = "outmaneuver-first-round-objectives"
    meta = dict(scoring_rule_id=rule, scoring_rule_condition="each_non_home_objective_controlled_first_battle_round",
                primary_scoring_achieved_rule_ids=[rule], primary_scoring_selected_rule_ids=[rule],
                controlled_objective_ids=["disruption-vs-disruption-layout-3-expansion-01"],
                home_objective_ids=["home"], score_count=1, victory_points_per_count=4,
                objective_control_record_id="control-7")
    award = dict(player_id=B, phase="fight", battle_round=1, scoring_timing="turn_end", source_id="primary-outmaneuver",
                 source_kind="primary", amount=4, hidden=False, metadata=meta)
    next(row for row in after["public_victory_point_ledgers"] if row["player_id"] == B).update(
        transactions=[award], victory_points=4)
    p.delta, p.final = opening + delta[2:], after
    p.final["projection_state_hash"] = "d" * 64


class HeroicDeclineTests(unittest.TestCase):
    projection = base.PairDeclineTests.projection
    read = base.PairDeclineTests.read

    def setUp(self):
        self.players = {p: fixture(p, n) for p, n in ((A, 180), (B, 193))}
        self.step = "move"
        self.enterContext(patch.object(hi, "os", SimpleNamespace(environ={hi.ENV: SESSION})))
        self.commands = self.enterContext(patch.object(hi.ow, "command", side_effect=self.command))
        self.projections = self.enterContext(patch.object(hi.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(hi.core, "request", side_effect=self.read))
        moves = {}
        for viewer in (A, B):
            frame = hi.pair.snapshot(SESSION, viewer, hi.pair.MOVE)
            summary = hi.pair.public_summary(frame.view["pending_proposal"]["context"], frame.points)
            moves[viewer] = dict(frame.row, summary=hi.digest(summary))
        self.moves = dict(session_id=SESSION, version="49.4.0", build=hi.ow.BUILD, baseline=moves)
        self.prior = self.enterContext(patch.object(hi.prior, "prepare", return_value=self.moves))
        self.reads.reset_mock()
        self.projections.reset_mock()

    def command(self, session, actor, revision, submission, key, *, prefix):
        p = self.players[B]
        req = p.after["pending_decision"]
        self.assertEqual((self.step, session, actor, revision, key, prefix),
                         ("move", SESSION, B, p.start, req["request_id"], "p5heroic494-"))
        expected = dict(proposal_request_id=key, proposal_kind="charge_move", movement_phase_action="charge_move",
                        movement_mode="charge", unit_instance_id=CHARGER, charge_target_unit_instance_ids=[])
        self.assertEqual(submission, dict(submission_kind="parameterized_payload", payload=expected))
        self.step = "final"

    def ready(self):
        self.saved = json.loads(json.dumps(hi.prepare()))
        self.prior.assert_called_once_with()
        self.commands.assert_called_once()
        self.assertEqual([c.args[0] for c in self.reads.call_args_list if "/events?" in c.args[1]], [A, B])
        for viewer, p in self.players.items():
            complete(viewer, p)
        self.reads.reset_mock()
        self.projections.reset_mock()
        self.commands.reset_mock()

    def reject(self, *changes):
        for row, key, value in changes:
            with self.subTest(key=key), patch.dict(row, {key: value}), self.assertRaises(SystemExit):
                hi.verify(self.saved)
        self.commands.assert_not_called()

    def test_only_b_declines_during_setup_and_verify_is_read_only(self):
        self.ready()
        rows = self.saved["baseline"]
        self.assertEqual([rows[p]["revision"] for p in (A, B)], [188, 201])
        for key in ("decision", "request", "cursor", "cp", "vp"):
            self.assertNotEqual(rows[A][key], rows[B][key])
        self.assertEqual(rows[A]["summary"], rows[B]["summary"])
        self.assertLess(len(json.dumps(self.saved)), 8192)
        for text in ("catalog-", "handler_payload", "private-", "proposal_request", "roll_state"):
            self.assertNotIn(text, json.dumps(self.saved))
        hi.verify(self.saved)
        self.assertEqual(self.projections.call_args_list, [call(SESSION, A), call(SESSION, B)])
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()

    def test_receipt_cli_is_exclusive_and_scoped(self):
        path = here / ("p5heroic494-" + "a" * 32 + ".json")
        other = here / ("p4pairdecline494-" + "a" * 32 + ".json")
        self.enterContext(patch.object(hi.single.core, "LOCAL", here))
        self.enterContext(patch.object(hi.single.os, "environ", {k: "synthetic" for k in hi.single.core.TOKENS.values()}))
        printed = self.enterContext(patch.object(hi, "print", create=True))
        stream = self.enterContext(patch.object(Path, "open", mock_open()))
        with patch.object(sys, "argv", ["helper", "--prepare", str(other)]), self.assertRaises(SystemExit):
            hi.main()
        self.commands.assert_not_called()
        stream.assert_not_called()
        with patch.object(sys, "argv", ["helper", "--prepare", str(path)]):
            hi.main()
        stream.assert_called_once_with("x", encoding="utf-8")
        self.assertEqual(json.loads(stream.return_value.write.call_args.args[0])["session_id"], SESSION)
        self.assertNotIn(SESSION, printed.call_args.args[0])
        self.commands.assert_called_once()

    def test_stale_or_mandatory_move_prevents_setup_command(self):
        before = self.moves["baseline"][B]
        for key, value in (("decision", "a" * 64), ("revision", before["revision"] - 1), ("request", "stale")):
            with self.subTest(key=key), patch.dict(before, {key: value}), self.assertRaises(SystemExit):
                hi.prepare()
        view = self.players[B].after
        proposal = view["pending_proposal"]
        proposal["context"][single.REQUIRED] = [HERO]
        view["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
        before["decision"] = hi.digest(hi.co.decision(view["pending_decision"]))
        with self.assertRaises(SystemExit):
            hi.prepare()
        self.commands.assert_not_called()

    def test_uncertain_command_is_not_retried(self):
        self.commands.side_effect = OSError("interrupted")
        with self.assertRaises(OSError):
            hi.prepare()
        self.commands.assert_called_once()

    def test_wrong_move_history_or_public_offer_stops_preparation(self):
        p = self.players[B]
        p.delta[0]["payload"]["result"]["payload"]["witness"] = None
        with self.assertRaises(SystemExit):
            hi.prepare()
        self.commands.assert_called_once()

    def test_offer_requires_both_viewers_to_see_the_same_rule(self):
        p = self.players[B]
        req = p.final["pending_decision"]
        proposal = req["payload"]["proposal_request"]
        proposal["catalog_record"]["definition"]["when_descriptor"] = "unrelated"
        req["payload"]["handler_payload"]["proposal_request"] = deepcopy(proposal)
        p.delta[-1]["payload"] = deepcopy(hi.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "offers or points disagree"):
            hi.prepare()
        self.commands.assert_called_once()

    def test_opening_requires_the_49_4_descriptor(self):
        ui = self.players[A].final["pending_decision"]["interaction"]
        ui["submission_variants"][0]["proposal_schema_ref"] = "proposal-payload.schema.json#/$defs/stratagem_target_binding"
        with self.assertRaises(SystemExit):
            hi.prepare()
        self.commands.assert_called_once()

    def test_receipt_checked_before_reads(self):
        self.ready()
        row = self.saved["baseline"][B]
        self.reject((self.saved, "session_id", "session-p5heroic494-" + "a" * 32),
                    (hi.os.environ, hi.ENV, SESSION + "x"), (self.saved, "version", "49.3.0"),
                    (self.saved, "build", "different"), (row, "viewer", A), (row, "revision", True),
                    (row, "summary", "f" * 64), (row, "decision", "bad"), (row, "cursor", ""))
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_exact_actor_result_decline_and_two_matching_resumes(self):
        self.ready()
        events = self.players[B].delta
        record, declined, resolved, resumed = (e["payload"] for e in events[:4])
        result = record["result"]
        self.reject((result, "actor_id", B), (result, "request_id", "other"),
                    (result, "selected_option_id", "decline_stratagem_window"),
                    (result["payload"], "proposal", {}), (result["payload"], "submission_kind", "use_stratagem"),
                    (declined, "result_id", "stale"), (declined, "timing_window_id", "other"),
                    (declined, "player_id", B), (declined, "trigger_kind", "after_dice_roll"),
                    (resolved, "parent_step", "fight"), (resumed, "parent_phase", "movement"),
                    (resumed["decision_record"], "record_id", "other"),
                    (resumed["reaction_window"], "eligible_player_ids", [B]),
                    (events[4]["payload"], "skipped_unit_ids", [CHARGER]))

    def test_recorded_rule_and_window_checked_even_if_receipt_digest_matches(self):
        self.ready()
        events = self.players[A].delta
        issued = events[0]["payload"]["request"]
        payload = issued["payload"]
        proposal = payload["proposal_request"]
        rule = proposal["catalog_record"]["definition"]
        timing = payload["reaction_window"]["timing_window"]
        for row, key, value in ((rule, "command_point_cost", True), (rule, "handler_id", "core:fire-overwatch"),
                                (proposal["catalog_record"], "record_id", ""), (proposal, "target_binding", {}),
                                (payload, "declinable", False), (timing, "trigger_event_id", "other"),
                                (timing["descriptor"], "source_rule_id", "core:counteroffensive")):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(payload["handler_payload"], proposal_request=deepcopy(proposal)), \
                    patch.dict(self.saved["baseline"][A], decision=hi.digest(issued)), self.assertRaisesRegex(
                        SystemExit, "rule, target policy or cost|wrong Charge reaction"):
                hi.verify(self.saved)
        self.commands.assert_not_called()

    def test_no_extra_actions_spend_or_wrong_viewer_checkpoint(self):
        self.ready()
        a, b = self.players[A], self.players[B]
        checkpoint, = (e for e in b.delta if e["event_type"] == hi.fight.consolidate.CHECKPOINT)
        self.reject((checkpoint["payload"], "scoring_player_id", A),
                    (checkpoint["payload"], "objective_control_record_id", "unrelated"),
                    (a.delta[4], "event_id", a.delta[0]["event_id"]), (a.delta[-1], "sequence_number", 1))
        for kind in ("decision_recorded", "stratagem_window_declined", "stratagem_used", "command_points_spent",
                     "charge_move_completed", "fight_movement_completed", hi.fight.consolidate.CHECKPOINT):
            extra = dict(event_type=kind, event_id="extra", sequence_number=a.start + len(a.delta) + 1, payload={})
            with self.subTest(kind=kind), patch.object(a, "delta", [*a.delta, extra]), self.assertRaises(SystemExit):
                hi.verify(self.saved)
        self.commands.assert_not_called()

    def test_five_fight_states_exclude_combat_and_displacement(self):
        self.ready()
        states = [e["payload"]["fight_phase_state"] for e in self.players[A].delta
                  if "fight_phase_state" in e["payload"]]
        self.assertEqual(len(states), 5)
        for state in states:
            order = state["fight_order_state"]
            self.reject((order["fights_first_registry"], "sources", [dict(unit_instance_id=CHARGER)]),
                        (order, "selected_to_fight_unit_ids", [HERO]), (order, "activation_selections", [{}]),
                        (order, "engaged_at_fight_step_start_unit_ids", [LORD]),
                        (state, "active_activation", {}), (state, "attack_sequence", {}),
                        (state["pile_in_state"], "completed_unit_ids", [LORD]),
                        (state["consolidate_state"], "completed_unit_ids", [HERO]))

    def test_require_single_public_turn_end_award_in_each_view(self):
        self.ready()
        for player in self.players.values():
            rows = {row["player_id"]: row for row in player.final["public_victory_point_ledgers"]}
            award, = rows[B]["transactions"]
            self.reject((rows[A], "victory_points", 4), (rows[A], "transactions", [award]),
                        (rows[B], "transactions", []), (rows[B], "transactions", [award, award]),
                        (rows[B], "victory_points", 0), (award, "source_id", "other"), (award, "amount", 4.0),
                        (award, "hidden", True), (award, "player_id", A), (award, "battle_round", 2),
                        (award, "scoring_timing", "phase_end"), (award, "phase", "charge"))

    def test_require_exact_scoring_objective_and_viewer_control_record(self):
        self.ready()
        for viewer, player in self.players.items():
            rows = player.final["public_victory_point_ledgers"]
            meta = next(r for r in rows if r["player_id"] == B)["transactions"][0]["metadata"]
            self.reject((meta, "controlled_objective_ids", ["other"]), (meta, "score_count", True),
                        (meta, "home_objective_ids", meta["controlled_objective_ids"]),
                        (meta, "victory_points_per_count", 3), (meta, "scoring_rule_id", "other"),
                        (meta, "objective_control_record_id", "control-3"),
                        (self.saved["baseline"][viewer], "vp", "f" * 64))
        checkpoint = next(e["payload"] for e in self.players[B].delta
                          if e["event_type"] == "primary_scoring_commit_checkpoint_recorded")
        self.reject((checkpoint, "objective_control_record_id", "another"))

    def test_distinct_end_of_turn_objective_control_in_both_histories(self):
        self.ready()
        for viewer, player in self.players.items():
            charge, fight, turn = [e["payload"] for e in player.delta
                                   if e["event_type"] == "end_boundary_objective_control_determined"]
            self.reject((turn, "record_ids", "prefix-control-7"), (turn, "record_ids", ["control-7", "other"]),
                        (turn, "record_ids", []), (turn, "phase", "charge"), (turn, "game_id", "other"),
                        (turn, "battle_round", True), (fight, "record_ids", charge["record_ids"]))
            rows = player.final["public_victory_point_ledgers"]
            meta = next(r for r in rows if r["player_id"] == B)["transactions"][0]["metadata"]
            # B sees the scoring checkpoint too. Reuse the earlier ID everywhere it is visible.
            checkpoint = next((e["payload"] for e in player.delta
                               if e["event_type"] == "primary_scoring_commit_checkpoint_recorded"), {})
            stale = fight["record_ids"][0]
            with (patch.dict(turn, record_ids=[stale]), patch.dict(meta, objective_control_record_id=stale),
                  patch.dict(checkpoint, objective_control_record_id=stale)):
                with self.assertRaisesRegex(SystemExit, "reused control boundary"):
                    hi.verify(self.saved)
        self.commands.assert_not_called()

    def test_both_views_keep_poses_health_public_points_and_pending_actor(self):
        self.ready()
        for p in self.players.values():
            view = p.final
            board = view["battlefield_view"]["authoritative"]
            models, req = board["models_by_id"], view["pending_decision"]
            self.reject((models[hi.pair.MODELS[CHARGER]]["pose"]["position"], "x_inches", 26.25),
                        (models[hi.pair.MODELS[HERO]]["pose"], "facing_degrees", 90),
                        (view["model_display_by_id"][hi.pair.MODELS[LORD]], "wounds_remaining", 23),
                        (board, "objectives_by_id", {}), (view["public_command_point_ledgers"][0], "command_points", 1),
                        (view["public_command_point_ledgers"][1], "transactions", [{}]),
                        (view["public_victory_point_ledgers"][1], "victory_points", 1),
                        (view, "public_stratagem_use_records", [{}]), (view, "battle_round", 1),
                        (view, "current_battle_phase", "charge"), (view, "active_player_id", B),
                        (req, "actor_id", B), (req, "decision_type", "use_stratagem"),
                        (p.delta[-1]["payload"], "request_id", "stale"))

    def test_blessings_bind_both_targets_lord_idol_dice_and_options(self):
        self.ready()
        p = self.players[B]
        req = p.final["pending_decision"]
        payload = req["payload"]
        for row, key, value in ((payload, "target_unit_instance_ids", [LORD]),
                                (payload, "target_unit_instance_ids", [HERO, HERO]),
                                (payload, "idol_source_model_ids", [hi.pair.MODELS[HERO]]),
                                (payload, "bloodshed_points_spent", 1), (payload, "dice_values", [6] * 9),
                                (req["options"][0]["payload"], "player_id", B),
                                (req["options"][0]["payload"], "dice_values", [6] * 9)):
            with self.subTest(key=key), patch.dict(row, {key: value}), \
                    patch.dict(p.delta[-2], payload=deepcopy(hi.co.decision(req))), self.assertRaises(SystemExit):
                hi.verify(self.saved)
        self.reject((p.delta[-3]["payload"], "total", 9), (req["interaction"], "submission_kind", "parameterized"))
        req["options"][0]["label"] = "unrelated"
        p.delta[-2]["payload"] = deepcopy(hi.co.decision(req))
        with self.assertRaisesRegex(SystemExit, "public Blessings offers disagree"):
            hi.verify(self.saved)
        self.commands.assert_not_called()


if __name__ == "__main__":
    unittest.main()
