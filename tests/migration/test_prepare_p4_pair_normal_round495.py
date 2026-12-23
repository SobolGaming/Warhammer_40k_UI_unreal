"""Synthetic player GETs through the first 49.5.0 round after A's Scout Normal Move."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import ExitStack, redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

moved = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_normal_holds495.py"))))
stationary = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_round495.py"))))
pair, first, probe, A, B = moved.pair, moved.first, moved.probe, moved.A, moved.B
SCOUT_FIRST = "--verify-pair-normal-round-scout-first"
DEEP_FIRST = "--verify-pair-normal-round-deep-first"
TERRAIN = probe.LAYOUT + "-terrain-area-01"
HOME = probe.LAYOUT + "-attacker-home-01"
SCOUTS = first.prior.UNITS[first.SCOUT]


def components(reply, unit, *indices):
    # Match changes in the projection and the separately delivered events.
    snapshots = reply[1]["projection"]["primary_rules_unit_turn_start_snapshots"]
    evidence = moved.payloads(reply[2]["events"], "primary_turn_start_evidence_recorded")
    for index in indices:
        for snapshot in (snapshots[index], evidence[index]["primary_rules_unit_turn_start_snapshot"]):
            row, = [r for r in snapshot["rules_unit_memberships"] if r["rules_unit_instance_id"] == unit]
            yield row["component_memberships"][0]


def replies(viewer, deep=False, *, reverse=False):
    reply = stationary.replies(viewer, deep=deep, vehicle_second=deep == reverse)
    meta, data, delta = reply
    _, board, move = moved.move_replies(viewer, deep)
    data["projection"]["battlefield_view"]["authoritative"] = board["projection"]["battlefield_view"]["authoritative"]
    events = delta["events"]
    at = next(i for i, e in enumerate(events) if e["event_type"] == "movement_activation_completed")
    # Use the full-round opening and the Normal Move from action through
    # the next issued choice. Give the combined stream fresh event aliases.
    events[at - 1:at + 2] = move["events"][at - 1:]
    for i, event in enumerate(events):
        event["event_id"] = f"view-event-{first.BASE[viewer] + i:064x}"
    if not deep:
        for row in components(reply, first.SCOUT, 1, 2):
            row.update(logical_terrain_area_ids=[TERRAIN], objective_marker_witnesses=[
                dict(objective_marker_id=HOME, model_instance_ids=SCOUTS[2:])])
    return pair.skip.finish(meta, data, delta)


class PairNormalRound495(unittest.TestCase):
    get = pair.Pair495.get
    prepare = moved.PairNormalHolds495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def stage(self, deep=False, *, reverse=False):
        self.responses = {p: replies(p, deep, reverse=reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 16, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_layouts_require_exact_order_and_full_history_after_the_move(self):
        for deep, mode, other, sizes, count in ((False, SCOUT_FIRST, DEEP_FIRST, [210, 208], 18),
                                                (True, DEEP_FIRST, SCOUT_FIRST, [206, 204], 17)):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], sizes)
            for reply in self.responses.values():
                self.assertEqual(len(moved.payloads(reply[2]["events"], "decision_recorded")), count)
            before = deepcopy(self.responses)
            self.verify(mode)
            self.assertEqual(self.responses, before)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)
            self.stage(deep, reverse=True)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(mode)
            self.responses[A] = replies(A, deep)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)

    def test_previous_modes_and_profile_cannot_substitute_for_a_moved_round(self):
        self.calls.clear()
        for count, mode in ((6, SCOUT_FIRST), (10, DEEP_FIRST), (16, moved.SCOUT_FIRST)):
            with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile="old"), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaises(SystemExit):
            self.verify(stationary.SCOUT_FIRST)
        for source in (stationary.replies, moved.replies):
            self.responses = {p: source(p) for p in (A, B)}
            with self.assertRaises(SystemExit):
                self.verify()
        self.responses = {p: stationary.replies(p) for p in (A, B)}
        for reply in self.responses.values():
            for row in components(reply, first.SCOUT, 1, 2):
                row.update(logical_terrain_area_ids=[TERRAIN])
        with self.assertRaisesRegex(SystemExit, "changed turn-start units"):
            self.verify(stationary.SCOUT_FIRST)

    def test_only_movers_position_fields_can_change_once(self):
        for viewer in (A, B):
            for unit, turns, change in (
                (first.SCOUT, (2,), dict(logical_terrain_area_ids=[])),
                (first.SCOUT, (1,), dict(objective_marker_witnesses=[])),
                (first.SCOUT, (1, 2), dict(evaluated_model_instance_ids=SCOUTS[1:])),
                (first.SCOUT, (1, 2), dict(unit_instance_id=first.DEEP)),
                (first.SCOUT, (1, 2), dict(other="unexpected")),
                (first.SCOUT, (1, 2), dict(logical_terrain_area_ids=[])),  # viewers disagree
                (first.DEEP, (1, 2), dict(logical_terrain_area_ids=[TERRAIN])),
                (first.VEHICLE, (1, 2), dict(logical_terrain_area_ids=[TERRAIN])),
                (probe.SCOUT[B], (1, 2), dict(logical_terrain_area_ids=[TERRAIN])),
            ):
                with self.subTest(viewer=viewer, unit=unit, turns=turns, change=change), ExitStack() as stack:
                    for row in components(self.responses[viewer], unit, *turns):
                        stack.enter_context(patch.dict(row, change))
                    with self.assertRaises(SystemExit):
                        self.verify()
            row = next(components(self.responses[viewer], first.SCOUT, 1))
            with patch.dict(row, logical_terrain_area_ids=[]), self.assertRaisesRegex(SystemExit, "turn-start evidence"):
                self.verify()

    def test_reject_consistent_invalid_public_evidence_in_both_views(self):
        witness = dict(objective_marker_id=HOME, model_instance_ids=SCOUTS)
        for change in (
            dict(logical_terrain_area_ids=[TERRAIN, TERRAIN]),
            dict(logical_terrain_area_ids=["unknown"]),
            dict(objective_marker_witnesses=[witness, witness]),
            dict(objective_marker_witnesses=[dict(witness, objective_marker_id="unknown")]),
            dict(objective_marker_witnesses=[dict(witness, model_instance_ids=[])]),
            dict(objective_marker_witnesses=[dict(witness, model_instance_ids=[SCOUTS[0]] * 2)]),
            dict(objective_marker_witnesses=[dict(witness, model_instance_ids=first.prior.UNITS[first.DEEP])]),
            dict(objective_marker_witnesses=[dict(witness, extra="unexpected")]),
        ):
            with self.subTest(change=change), ExitStack() as stack:
                for reply in self.responses.values():
                    for row in components(reply, first.SCOUT, 1, 2):
                        stack.enter_context(patch.dict(row, change))
                with self.assertRaisesRegex(SystemExit, "wrong turn-start"):
                    self.verify()
        for reply in self.responses.values():
            for row in components(reply, first.VEHICLE, 0, 1, 2):
                row.update(logical_terrain_area_ids=[TERRAIN])
        with self.assertRaisesRegex(SystemExit, "wrong turn-start position"):
            self.verify()

    def test_one_stream_links_path_and_holds_to_both_declines_and_unanswered_choice(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            rows = view["battlefield_view"]["authoritative"]["models_by_id"]
            events = delta["events"]
            records = moved.payloads(events, "decision_recorded")
            activation = moved.payloads(events, "movement_activation_completed")
            for row, change in (
                (records[6]["result"]["payload"]["witness"]["model_paths"][0]["poses"][1]["position"], dict(x=9)),
                (activation[0], dict(proposal_request_id=records[6]["request"]["request_id"])),
                (activation[1], dict(unit_location="battlefield")), (activation[3], dict(movement_inches=4)),
                (records[12]["result"], dict(actor_id=A)), (records[16]["result"], dict(actor_id=B)),
                (moved.payloads(events, "shooting_phase_completed")[1], dict(skipped_unit_ids=[])),
                (view["battlefield_view"]["bounds"], dict(max_x_inches=45)),
                (view["battlefield_view"]["bounds"], dict(min_z_inches=False)),
                (view["battlefield_view"], dict(bounds=None)),
                (rows[SCOUTS[0]]["pose"]["position"], dict(x_inches=2)),
                (rows[first.prior.UNITS[first.DEEP][0]]["pose"]["position"], dict(x_inches=6)),
                (rows[first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["pending_decision"]["payload"], dict(battle_round=1)),
                (view["pending_decision"]["interaction"]["constraints"], dict(candidate_option_ids=[first.SCOUT])),
                (meta["lifecycle_status"], dict(actor_id=B)), (events[-1]["payload"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            key = records[7]["request"]["request_id"]
            for obj in (view["pending_decision"], view["battlefield_view"]["interaction"], events[-1]["payload"]):
                obj["request_id"] = key
            meta["lifecycle_status"]["pending_request_id"] = key
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.stage()

    def test_cli_reuses_private_receipt_at_overwatch_and_round_two(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, start, stop in ((False, moved.SCOUT_FIRST, SCOUT_FIRST), (True, moved.DEEP_FIRST, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            self.responses = {p: moved.replies(p, deep) for p in (A, B)}
            probe.run([start, str(path)])
            self.stage(deep)
            with ExitStack() as stack:
                _, enter = stationary.PairRound495.watch(self, probe, stack)
                probe.run([stop, str(path)])
                self.assertEqual(enter.call_count, 2)
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("A's unanswered round-two Movement choice"), 2)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, first.VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
