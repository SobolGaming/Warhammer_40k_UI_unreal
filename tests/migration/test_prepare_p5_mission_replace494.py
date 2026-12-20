"""Synthetic two-player mission replacement histories without a server or private data."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_mission_replace494.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_new_orders494.py")))
A, B, SESSION = prior.A, prior.B, prior.SESSION
TURN = dict(game_id=prior.TURN["game_id"], battle_round=1, active_player_id=A)
COMMAND = dict(TURN, phase="command")
MOVEMENT = dict(TURN, phase="movement")
KEEP = "decline_tactical_secondary_replacement"
SCORING = "primary_scoring_commit_checkpoint_recorded"


def window(viewer, phase, trigger, order):
    desc = dict(descriptor_id=phase + "-descriptor", phase=phase, trigger_kind=trigger,
                source_rule_id="core-rules-lifecycle-timing", source_step=phase, metadata=None)
    timing = dict(TURN, phase=phase, window_id=viewer + "-" + phase, descriptor=desc, trigger_event_id=None)
    return dict(timing_window=timing, resolution_order=order)


def fixture(viewer, start):
    issued = start["pending_decision"]
    option, = (o for o in issued["options"] if o["option_id"] == KEEP)
    result = dict(request_id=issued["request_id"], actor_id=A, result_id=viewer + "-kept",
                  decision_type="replace_tactical_secondary_mission", selected_option_id=KEEP,
                  payload=deepcopy(option["payload"]))
    record = dict(record_id=viewer + "-replacement", request=check.ow.decision(issued), result=result)
    decline = dict(COMMAND, player_id=A, source_id=prior.SOURCE, timing="end_of_command_phase")
    control = dict(prior.draw.TURN, record_ids=[viewer + "-objective"],
                   source_rule_id="gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first")
    ending = window(viewer, "command", "end_phase", ["non_mission_rules", "mission_rules"])
    rows = [("decision_recorded", record), ("tactical_secondary_replacement_declined", decline),
            ("end_boundary_objective_control_determined", control), ("timing_window_opened", ending),
            ("timing_window_resolved", ending)]
    if viewer == A:
        ids = issued["payload"]["legal_secondary_mission_ids"]
        commit = dict(COMMAND, schema_version="primary-mission-boundary-checkpoint-v1", player_id=A,
                      boundary_kind="primary_scoring_commit", active_secondary_mission_ids=ids)
        rows.append((SCORING, dict(scoring_player_id=A, scoring_boundary_kind="ordinary", checkpoint=commit,
                                   objective_control_record_id=viewer + "-objective")))
    transition = dict(TURN, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    opening = window(viewer, "movement", "start_phase", [])
    models = start["battlefield_view"]["authoritative"]["models_by_id"]
    options = []
    for unit, location in (("army-alpha:deep-strike-unit", "strategic_reserves"),
                           ("army-alpha:scout-redeploy-unit", "battlefield"),
                           ("army-alpha:strategic-reserve-unit", "strategic_reserves")):
        members = sorted(key for key, model in models.items() if model["unit_instance_id"] == unit)
        payload = dict(unit_instance_id=unit, unit_location=location, model_instance_ids=members,
                       component_unit_instance_ids=[unit])
        options.append(dict(option_id=unit, label="Unit", payload=payload))
    context = dict(MOVEMENT, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    request = prior.request(viewer, A, "select_movement_unit", "entity_selection", context, options)
    rows.extend([("battle_phase_completed", transition), ("timing_window_opened", opening),
                 ("timing_window_resolved", opening), ("movement_phase_entered", MOVEMENT),
                 ("decision_requested", check.ow.decision(request))])
    events = [dict(event_id=f"{viewer}-after-{i}", event_type=kind, payload=deepcopy(data))
              for i, (kind, data) in enumerate(rows)]
    end = dict(deepcopy(start), pending_decision=request, current_battle_phase="movement", projection_state_hash="d" * 64)
    return start, end, events


class MissionReplacementTests(unittest.TestCase):
    projection = prior.draw.prior.OverwatchTests.projection
    read = prior.draw.prior.OverwatchTests.read

    def setUp(self):
        self.enterContext(patch.object(check.os, "environ", {check.VARIABLE: SESSION}))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.commands = self.enterContext(patch.object(check.ow, "command"))
        self.initial = self.enterContext(patch.object(check.orders, "prepare"))
        self.prepare(("outflank", "beacon"))

    def prepare(self, cards, shuffled=False):
        self.views = {p: prior.fixture(p, cards) for p in (A, B)}
        self.revisions = {A: 121, B: 88}
        self.index = 0
        for start, end, events in self.views.values():
            for view in (start, end):
                req = view["pending_decision"]
                req["options"].sort(key=lambda opt: opt["option_id"])
                req["interaction"]["constraints"]["candidate_option_ids"] = [o["option_id"] for o in req["options"]]
            events[0]["payload"]["request"] = deepcopy(check.ow.decision(start["pending_decision"]))
            events[-1]["payload"] = deepcopy(check.ow.decision(end["pending_decision"]))
        if shuffled:
            for viewer in (A, B):
                for index in (0, 1):
                    card = self.views[viewer][index]["public_secondary_mission_card_states"][-1]
                    card["source_result_id"] = "view-result-" + ("b" if viewer == B and index else "a") * 64
        baseline = {p: check.orders.checkpoint(SESSION, p, False)[0] for p in (A, B)}
        if shuffled:
            baseline[B].update(shuffle=cards[-1], cards=check.orders.card_inventory(self.views[B][0], B, cards[-1]))
        self.initial.return_value = dict(session_id=SESSION, version="49.4.0", build=check.ow.BUILD, baseline=baseline)
        self.index = 1
        self.saved = json.loads(json.dumps(check.prepare()))
        self.commands.assert_called_once_with(SESSION, A, 121, dict(submission_kind="finite_option",
                                             option_id="decline_stratagem_window"), A + "-use_stratagem",
                                             prefix="p5replace494-")
        self.revisions = {p: self.projection(SESSION, p)[0] for p in (A, B)}
        self.views = {p: fixture(p, self.views[p][1]) for p in (A, B)}
        if shuffled:
            self.views[B][1]["public_secondary_mission_card_states"][-1]["source_result_id"] = "view-result-" + "c" * 64
        self.projections.reset_mock()
        self.reads.reset_mock()
        self.commands.reset_mock()

    def test_free_decline_leaves_movement_unanswered_in_independent_histories(self):
        self.assertEqual([len(self.views[p][2]) for p in (A, B)], [11, 10])
        check.verify(self.saved)
        self.assertEqual([c.args[0] for c in self.reads.call_args_list], [A, A, B, B])
        self.commands.assert_not_called()
        self.assertNotIn("selection_payload", json.dumps(self.saved))

    def test_other_cards_and_visible_opponent_state(self):
        self.prepare(("burden-of-trust", "cleanse"))
        check.verify(self.saved)
        b_cards = self.views[B][1]["public_secondary_mission_card_states"]
        with patch.dict(b_cards[-1], selection_payload={}), self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_only_proven_opponent_shuffle_alias_can_change_after_each_decline(self):
        self.prepare(("outflank", "beacon"), shuffled=True)
        rows = self.saved["baseline"]
        self.assertNotIn("shuffle", rows[A])
        self.assertEqual(rows[B]["shuffle"], "beacon")
        self.assertEqual(rows[B]["cards"], self.initial.return_value["baseline"][B]["cards"])
        check.verify(self.saved)
        a_cards = self.views[A][1]["public_secondary_mission_card_states"]
        b_cards = self.views[B][1]["public_secondary_mission_card_states"]
        different = "view-result-" + "d" * 64
        for card, value in ((a_cards[-1], different), (b_cards[-2], different), (b_cards[-1], "invalid"),
                            (b_cards[-1], b_cards[-2]["source_result_id"])):
            with self.subTest(card=card["secondary_mission_id"], value=value), patch.dict(
                    card, source_result_id=value), self.assertRaises(SystemExit):
                check.verify(self.saved)
        with patch.dict(rows[B], shuffle="outflank"), self.assertRaises(SystemExit):
            check.verify(self.saved)
        del rows[B]["shuffle"]
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_invalid_shuffle_receipt_rejected_before_reads(self):
        for player, card in ((A, "beacon"), (B, ""), (B, "unknown")):
            with self.subTest(player=player, card=card), patch.dict(
                    self.saved["baseline"][player], shuffle=card), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.projections.assert_not_called()
        self.reads.assert_not_called()

    def test_no_payment_or_substitution_for_previous_new_orders_decline(self):
        events = self.views[B][2]
        record, declined = (e["payload"] for e in events[:2])
        result = record["result"]
        for obj, change in ((record, dict(record_id=B + "-choice")), (result, dict(result_id=B + "-result")),
                            (record["request"], dict(request_id="other")), (result, dict(actor_id=B)),
                            (result, dict(selected_option_id="decline_stratagem_window")),
                            (result, dict(selected_option_id="replace:beacon")),
                            (result["payload"], dict(replacement_cost_cp=True)), (declined, dict(player_id=B)),
                            (declined, dict(source_id="other")), (declined, dict(timing="start_phase"))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_extra_answer_expenditure_or_repeated_identity_rejected(self):
        events = self.views[A][2]
        for kind in ("decision_recorded", "command_points_spent", "tactical_secondary_mission_replaced"):
            events.append(dict(event_id="other", event_type=kind, payload={}))
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                check.verify(self.saved)
            events.pop()
        with patch.dict(events[-1], event_id=events[0]["event_id"]), self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_only_a_sees_current_primary_checkpoint(self):
        events = self.views[A][2]
        score = events[5]["payload"]
        for obj, change in ((score, dict(objective_control_record_id="foreign")),
                            (score, dict(scoring_player_id=B)), (score["checkpoint"], dict(battle_round=True)),
                            (score["checkpoint"], dict(active_secondary_mission_ids=["beacon", "cleanse"])),
                            (score["checkpoint"], dict(active_secondary_mission_card_jsons=[]))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)
        self.views[B][2].insert(5, deepcopy(events[5]))
        with self.assertRaises(SystemExit):
            check.verify(self.saved)
        self.views[B][2].pop(5)
        del events[5]
        with self.assertRaises(SystemExit):
            check.verify(self.saved)

    def test_wrong_phase_or_window_and_stale_next_request(self):
        events = self.views[B][2]
        control, opened, closed, phase, start, ready, entered, asked = (e["payload"] for e in events[2:])
        for obj, change in ((control, dict(phase="fight")), (opened, dict(resolution_order=[])),
                            (closed["timing_window"], dict(window_id="unrelated")),
                            (phase, dict(next_phase="shooting")), (start["timing_window"], dict(active_player_id=B)),
                            (ready["timing_window"]["descriptor"], dict(trigger_kind="end_phase")),
                            (entered, dict(phase="command")), (asked, dict(request_id="other"))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)
        for field in ("request", "previous_request"):
            key = self.saved["baseline"][B][field]
            with patch.dict(self.views[B][1]["pending_decision"], request_id=key), patch.dict(
                    asked, request_id=key), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_movement_requires_each_exact_unit_location_and_model_set(self):
        view = self.views[A][1]
        request = view["pending_decision"]
        deep, scouts, vehicle = request["options"]
        for obj, change in ((request, dict(decision_type="select_movement_action")), (request, dict(actor_id=B)),
                            (request["payload"], dict(source_rule_id="other")), (request, dict(is_parameterized=True)),
                            (request["interaction"]["constraints"], dict(entity_kinds=[])),
                            (deep["payload"], dict(unit_location="deep_strike")),
                            (scouts["payload"], dict(component_unit_instance_ids=[deep["option_id"]])),
                            (vehicle["payload"], dict(model_instance_ids=["foreign"])),
                            (scouts["payload"], dict(model_instance_ids=scouts["payload"]["model_instance_ids"][:-1]))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.movement(view)

    def test_hand_model_wounds_or_points_changes_rejected(self):
        view = self.views[B][1]
        key = prior.draw.prior.SCOUTS[A][0]
        model = view["battlefield_view"]["authoritative"]["models_by_id"][key]
        for obj, change in ((model["pose"], dict(facing_degrees=90)),
                            (view["model_display_by_id"][key], dict(wounds_remaining=1)),
                            (view["public_command_point_ledgers"][0], dict(command_points=0)),
                            (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                            (view["public_secondary_mission_card_states"][-1], dict(source_result_id="other")),
                            (view["public_secondary_mission_card_states"][0], dict(status="discarded"))):
            with self.subTest(change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                check.verify(self.saved)

    def test_foreign_receipt_rejected_before_reads(self):
        rows = self.saved["baseline"]
        for change in (dict(session_id="session-p5ow494-" + "e" * 32), dict(version="49.3.0"), dict(build="other"),
                       dict(baseline={B: rows[A], A: rows[B]}), dict(baseline=self.initial.return_value["baseline"])):
            with self.subTest(keys=list(change)), self.assertRaises(SystemExit):
                check.verify(dict(self.saved, **change))
        self.projections.assert_not_called()
        self.reads.assert_not_called()
        self.commands.assert_not_called()
