"""Synthetic player GETs through one free Fire Overwatch decline on Standard 49.5.0."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

holds = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_holds495.py"))))
first, probe = holds.first, holds.probe
A, B, GAME = first.A, first.B, first.GAME
DEEP, SCOUT, VEHICLE = first.DEEP, first.SCOUT, first.VEHICLE
SHOOT = dict(first.TURN, phase="shooting")
COMPLETE = "complete_shooting_phase"


def replies(viewer, vehicle_first=False, deep_first=False):
    meta, data, delta = holds.replies(viewer, 10, vehicle_first, deep_first)
    events = delta["events"]
    base = first.BASE[viewer]

    def alias(kind, n):
        return f"view-{kind}-{base + n:064x}"

    def add(kind, payload):
        n = len(events) + 1
        events.append(dict(sequence_number=base + n, event_id=alias("event", n),
                           event_type=kind, payload=deepcopy(payload)))

    movement_window = events[-3]["payload"]
    request = events[-1]["payload"]
    reaction = request["payload"]["reaction_window"]
    ids = dict(request_id=request["request_id"], result_id=alias("result", 10))
    result = dict(ids, actor_id=B, decision_type=holds.REACTION, selected_option_id="submit_parameterized_payload",
                  payload=dict(submission_kind="decline_stratagem_window"))
    record = dict(request=request, result=result, record_id=alias("record", 12))
    add("decision_recorded", record)
    add("stratagem_window_declined", dict(first.MOVE, **ids, player_id=B, decision_type=holds.REACTION,
        trigger_kind="end_phase", timing_window_id=alias("window", 7)))
    resumed = dict(reaction_window=reaction, parent_step=holds.STEP, parent_phase="movement", decision_record=record)
    add("reaction_window_resolved", resumed)
    add("reaction_parent_resumed", resumed)
    add("timing_window_resolved", movement_window)
    add("battle_phase_completed", dict(first.TURN, completed_phase="movement", next_phase="shooting",
                                        phase_body_status="move_units_complete"))
    descriptor = dict(descriptor_id=f"timing-window:{GAME}:round-01:turn:player-a:phase:shooting:start:descriptor",
                      source_step="shooting", phase="shooting", trigger_kind="start_phase",
                      source_rule_id="core-rules-lifecycle-timing", metadata=None)
    timing = dict(SHOOT, descriptor=descriptor, window_id=alias("window", 8), trigger_event_id=None)
    for action in ("timing_window_opened", "timing_window_resolved"):
        add(action, dict(timing_window=timing, resolution_order=[]))
    options = [dict(option_id=DEEP, label="CORE Deep Strike Unit", payload=dict(unit_instance_id=DEEP)),
               dict(option_id=SCOUT, label="CORE Intercessor-like Infantry", payload=dict(unit_instance_id=SCOUT)),
               dict(option_id=COMPLETE, label="Complete Shooting Phase", payload=dict(
                   SHOOT, submission_kind=COMPLETE, phase_body_status="shooting_phase_complete",
                   skipped_unit_ids=[DEEP, SCOUT]))]
    key = alias("request", 11)
    shooting = dict(request_id=key, actor_id=A, decision_type="select_shooting_unit",
                    payload=SHOOT.copy(), options=options)
    add("decision_requested", shooting)

    view = data["projection"]
    view.update(current_battle_phase="shooting", pending_proposal=None)
    pending = view["pending_decision"]
    pending.update(shooting, is_parameterized=False)
    ui = pending["interaction"]
    choices = [DEEP, SCOUT, COMPLETE]
    ui.update(submission_kind="finite", proposal_kind=None)
    ui["constraints"].update(candidate_option_ids=choices, entity_kinds=["unit"],
                             submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)
    ui["submission_variants"][0].update(variant_id="finite_option", proposal_schema_ref=None)
    refs = [dict(reference_kind="decision_option", reference_id=o) for o in choices]
    view["battlefield_view"]["interaction"].update(request_id=key, legal_candidate_refs=refs)
    meta["lifecycle_status"].update(actor_id=A, pending_request_id=key, decision_type="select_shooting_unit")
    revision = events[-1]["sequence_number"]
    cursor = f"{revision:064d}"
    view["projection_state_hash"] = f"{revision:064x}"
    for obj in (meta, data):
        obj.update(projection_state_hash=view["projection_state_hash"], event_cursor=cursor, session_revision=revision)
    delta.update(projection_state_hash=view["projection_state_hash"], next_cursor=cursor, to_revision=revision)
    return meta, data, delta


class FixedOverwatch495(unittest.TestCase):
    get = first.FixedMove495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare(False)

    def prepare(self, deep_first):
        self.responses = {p: first.replies(p, 0, deep_first) for p in (A, B)}
        self.saved = probe.prepare(fixed=True)

    def stage(self, vehicle_first=False, deep_first=False):
        self.responses = {p: replies(p, vehicle_first, deep_first) for p in (A, B)}

    def test_two_deployments_and_both_movement_orders(self):
        for deep_first in (False, True):
            self.prepare(deep_first)
            for vehicle_first in (False, True):
                with self.subTest(deep_first=deep_first, vehicle_first=vehicle_first):
                    self.stage(vehicle_first, deep_first)
                    self.assertEqual([len(row[2]["events"]) for row in self.responses.values()], [74, 73])
                    probe.verify(self.saved, 11, fixed=True)
                    self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
                    for stop in range(4, 11):
                        with self.assertRaises(SystemExit):
                            probe.verify(self.saved, stop, fixed=True)
        self.prepare(False)
        self.responses = {p: holds.replies(p, 10) for p in (A, B)}
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 11, fixed=True)

    def test_both_histories_must_have_the_same_three_holds(self):
        self.stage()
        self.responses[B] = replies(B, vehicle_first=True)
        with self.assertRaisesRegex(SystemExit, "disagree on the Movement order"):
            probe.verify(self.saved, 11, fixed=True)

    def test_decline_record_and_reaction_must_match_each_viewers_offer(self):
        for viewer in (A, B):
            for case in range(23):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    events = self.responses[viewer][2]["events"]
                    p = [e["payload"] for e in events[-10:]]
                    record, declined, resolved, resumed = p[1:5]
                    result = record["result"]
                    other = self.responses[B if viewer == A else A][2]["events"][-8]["payload"]
                    target, changes = [
                        (p[0], dict(actor_id=A)), (record["request"], dict(actor_id=A)),
                        (record, dict(record_id=p[0]["payload"]["proposal_request"]["catalog_record"]["record_id"])),
                        (result, dict(actor_id=A)), (result, dict(selected_option_id="decline_stratagem_window")),
                        (result["payload"], dict(proposal={})), (result, dict(request_id=p[-1]["request_id"])),
                        (result, dict(payload=dict(submission_kind="parameterized"))),
                        (declined, dict(player_id=A)), (declined, dict(active_player_id=B)),
                        (declined, dict(timing_window_id=p[5]["timing_window"]["window_id"])),
                        (declined, dict(result_id=other["result_id"])),
                        (resolved, dict(parent_step="move_units")), (resumed, dict(resume_token="private")),
                        (resumed["decision_record"]["result"], dict(actor_id=A)),
                        (p[5], dict(resolution_order=[])), (p[6], dict(next_phase="fight")),
                        (p[7]["timing_window"], dict(window_id=declined["timing_window_id"])),
                        (p[8]["timing_window"]["descriptor"], dict(trigger_kind="end_phase")),
                        (events[-2], dict(event_type="stratagem_window_declined")),
                        (events[-1], dict(event_type="decision_recorded")),
                        (events[-1], dict(event_id=events[-9]["event_id"])),
                        (p[-1], dict(request_id=p[0]["request_id"])),
                    ][case]
                    target.update(changes)
                    probe.verify(self.saved, 11, fixed=True)

    def test_missing_or_extra_decline_even_with_an_updated_cursor(self):
        for viewer in (A, B):
            for extra in (False, True):
                with self.subTest(viewer=viewer, extra=extra):
                    self.stage()
                    meta, data, delta = self.responses[viewer]
                    events = delta["events"]
                    if extra:
                        duplicate = deepcopy(events[-8])
                        duplicate["event_id"] = "view-event-" + "f" * 64
                        events.insert(-8, duplicate)
                    else:
                        events.pop(-8)
                    for number, event in enumerate(events, first.BASE[viewer] + 1):
                        event["sequence_number"] = number
                    revision = events[-1]["sequence_number"]
                    cursor = f"{revision:064d}"
                    for obj in (meta, data):
                        obj.update(session_revision=revision, event_cursor=cursor)
                    delta.update(to_revision=revision, next_cursor=cursor)
                    with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                        probe.verify(self.saved, 11, fixed=True)

    def test_consistent_rewrites_of_the_historical_offer_still_fail(self):
        for viewer in (A, B):
            self.stage()
            events = self.responses[viewer][2]["events"]
            p = [e["payload"] for e in events[-10:]]
            for request in (p[0], p[1]["request"], p[3]["decision_record"]["request"],
                            p[4]["decision_record"]["request"]):
                payload = request["payload"]
                for handler in (payload, payload["handler_payload"]):
                    handler["proposal_request"]["catalog_record"]["definition"]["handler_id"] = "core:rapid-ingress"
            with self.assertRaisesRegex(SystemExit, "Fire Overwatch offer"):
                probe.verify(self.saved, 11, fixed=True)

    def test_unchanged_board_balances_and_unanswered_projection(self):
        for viewer in (A, B):
            for case in range(17):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    pending = view["pending_decision"]
                    ui = pending["interaction"]
                    board = view["battlefield_view"]
                    rows = board["authoritative"]["models_by_id"]
                    target, changes = [
                        (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(current_battle_phase="movement")),
                        (view, dict(active_player_id=B)), (view, dict(viewer_player_id=B if viewer == A else A)),
                        (view, dict(pending_proposal={})), (view, dict(public_stratagem_use_records=[{}])),
                        (view["public_command_point_ledgers"][1], dict(command_points=0)),
                        (view["public_command_point_ledgers"][0], dict(transactions=[{}, {}])),
                        (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                        (rows[first.prior.UNITS[SCOUT][1]]["pose"], dict(facing_degrees=90)),
                        (rows[first.prior.UNITS[VEHICLE][0]], dict(state="placed")),
                        (pending, dict(is_parameterized=True)), (ui, dict(selected_entity_ids=[SCOUT])),
                        (ui["constraints"], dict(candidate_option_ids=[SCOUT])),
                        (board["interaction"], dict(legal_candidate_refs=[])),
                        (delta, dict(has_more=True)), (delta, dict(next_cursor=delta["supplied_cursor"])),
                    ][case]
                    target.update(changes)
                    probe.verify(self.saved, 11, fixed=True)

    def test_matching_but_wrong_shooting_choices_or_repeated_request(self):
        for viewer in (A, B):
            for case in range(7):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage()
                    meta, data, delta = self.responses[viewer]
                    view = data["projection"]
                    events = delta["events"]
                    key = events[-10]["payload"]["request_id"]
                    for request in (view["pending_decision"], events[-1]["payload"]):
                        options = request["options"]
                        target, changes = [
                            (request, dict(actor_id=B)), (request, dict(decision_type="select_movement_unit")),
                            (request["payload"], dict(phase="movement")), (options[0], dict(option_id=VEHICLE)),
                            (options[1]["payload"], dict(unit_instance_id=DEEP)),
                            (options[2]["payload"], dict(skipped_unit_ids=[SCOUT, DEEP])),
                            (request, dict(request_id=key)),
                        ][case]
                        target.update(changes)
                    if case == 6:
                        meta["lifecycle_status"]["pending_request_id"] = key
                        view["battlefield_view"]["interaction"]["request_id"] = key
                    probe.verify(self.saved, 11, fixed=True)

    def test_read_only_cli_reuses_the_fixed_receipt_without_disclosure(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        path = root / ("p4rd495-" + "c" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare-fixed", str(path)])
        original = path.read_bytes()
        self.responses = {p: holds.replies(p, 10) for p in (A, B)}
        probe.run(["--verify-fixed-holds", str(path)])
        self.stage()
        probe.run(["--verify-fixed-ow", str(path)])
        self.assertEqual(path.read_bytes(), original)
        self.assertIn("B's single free Fire Overwatch decline", output.getvalue())
        self.assertIn("A's unanswered Shooting choice", output.getvalue())
        for secret in ("synthetic", first.SESSION, "view-request-", "view-window-", DEEP, SCOUT, VEHICLE):
            self.assertNotIn(secret, output.getvalue())


if __name__ == "__main__":
    unittest.main()
