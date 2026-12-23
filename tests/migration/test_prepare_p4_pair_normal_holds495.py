"""Synthetic 49.5.0 player GETs from redeployment through A's Scout move and two holds."""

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

normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_normal495.py"))))
pair, first, probe, A, B = normal.pair, normal.first, normal.probe, normal.A, normal.B
SCOUT_FIRST = "--verify-pair-normal-holds-scout-first"
DEEP_FIRST = "--verify-pair-normal-holds-deep-first"


def move_replies(viewer, deep):
    # Give the extra proposal records separate aliases from the later finite choices.
    with patch.object(first, "BASE", {viewer: first.BASE[viewer] + 100}):
        return normal.replies(viewer, deep)


def replies(viewer, deep=False, *, reverse=False):
    meta, data, delta = pair.replies(viewer, final=True, deep_first=deep, vehicle_second=deep == reverse)
    _, moved, start = move_replies(viewer, deep)
    board = data["projection"]["battlefield_view"]
    board["authoritative"] = moved["projection"]["battlefield_view"]["authoritative"]
    events = delta["events"]
    scout = next(i for i, e in enumerate(events) if e["event_type"] == "movement_activation_completed")
    # Include the offer that follows the Scout move. The next answer must match it.
    events[:scout + 2] = start["events"]
    return pair.skip.finish(meta, data, delta)


def payloads(events, kind):
    return [e["payload"] for e in events if e["event_type"] == kind]


class PairNormalHolds495(unittest.TestCase):
    get = pair.Pair495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def prepare(self, deep=False):
        self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
        self.saved = probe.prepare(pair=True)

    def stage(self, deep=False, *, reverse=False):
        self.responses = {p: replies(p, deep, reverse=reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 10, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_each_layout_requires_its_path_history_and_two_holds_in_order(self):
        for deep, mode, other, lengths in ((False, SCOUT_FIRST, DEEP_FIRST, [72, 71]),
                                            (True, DEEP_FIRST, SCOUT_FIRST, [68, 67])):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], lengths)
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

    def test_modes_are_distinct_from_stationary_and_normal_move_only_stops(self):
        self.calls.clear()
        for count, mode in ((6, SCOUT_FIRST), (16, DEEP_FIRST), (10, normal.SCOUT_FIRST)):
            with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile="other"), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaises(SystemExit):
            self.verify(pair.SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 6, pair_stop=normal.SCOUT_FIRST)
        for source in (lambda p: pair.replies(p, final=True), lambda p: normal.replies(p, False)):
            self.responses = {p: source(p) for p in (A, B)}
            with self.assertRaises(SystemExit):
                self.verify()

    def test_rejection_correction_and_holds_share_one_issued_history(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")
            self.assertEqual(len(records), 12)
            attempt, corrected, vehicle, hold, deep, last = records[6:]
            moved, parked, stopped = payloads(events, "movement_activation_completed")
            retry = payloads(events, "movement_proposal_requested")[1]
            for row, change in (
                (attempt["result"]["payload"]["witness"]["model_paths"][0]["poses"][1]["position"], dict(x=11)),
                (retry, dict(rejected_result_id=corrected["result"]["result_id"])),
                (moved, dict(proposal_request_id=attempt["request"]["request_id"])),
                (corrected["result"]["payload"]["witness"]["model_paths"][1]["poses"][1]["position"], dict(x=2)),
                (vehicle["request"]["options"][1]["payload"], dict(unit_location="battlefield")),
                (hold["result"], dict(selected_option_id="ingress")), (parked, dict(unit_location="battlefield")),
                (deep["request"], dict(options=vehicle["request"]["options"])),
                (deep["result"], dict(selected_option_id=first.VEHICLE)),
                (last["result"], dict(selected_option_id="normal_move")),
                (stopped, dict(movement_inches=1)), (stopped, dict(result_id=moved["result_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            # Consistent reuse of a successful proposal's result on a subsequent hold is still stale.
            for row in (hold["result"], parked):
                row["result_id"] = corrected["result"]["result_id"]
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.stage()

    def test_reject_missing_detour_skipped_selection_or_accepted_reaction(self):
        for viewer in (A, B):
            for case in ("detour", "selection", "reaction"):
                self.stage()
                reply = self.responses[viewer]
                events = reply[2]["events"]
                if case == "detour":
                    at = next(i for i, e in enumerate(events) if e["event_type"] == "movement_proposal_invalid")
                    del events[at - 3:at + 1]
                elif case == "selection":
                    at = max(i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected")
                    del events[at - 2:at + 1]
                else:
                    decline = pair.skip.ow.replies(viewer, vehicle_first=True)[2]["events"]
                    events.append(next(e for e in reversed(decline) if e["event_type"] == "decision_recorded"))
                pair.skip.finish(*reply)
                with self.subTest(viewer=viewer, case=case), self.assertRaisesRegex(SystemExit, "incomplete or stale"):
                    self.verify()

    def test_direct_move_endpoints_ledgers_cards_and_unanswered_overwatch(self):
        self.prepare(True)
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            board = view["battlefield_view"]
            rows = board["authoritative"]["models_by_id"]
            scout, deep, vehicle = (first.prior.UNITS[u][-1] for u in (first.SCOUT, first.DEEP, first.VEHICLE))
            for row, change in (
                (rows[scout]["pose"]["position"], dict(x_inches=3.8)), (rows[scout], dict(extra="geometry")),
                (rows[deep]["pose"], dict(facing_degrees=90)), (rows[vehicle], dict(state="placed")),
                (board["interaction"], dict(path_overlays=[{}])), (view, dict(public_stratagem_use_records=[{}])),
                (view["public_secondary_mission_choices"][1], dict(mode="tactical", fixed_mission_ids=[])),
                (view["public_secondary_mission_card_states"][1], dict(status="discarded")),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (meta["lifecycle_status"], dict(actor_id=A)), (view["pending_proposal"], dict(target_binding={})),
                (view["pending_decision"]["payload"]["handler_payload"], dict(declinable=False)),
                (delta["events"][-2]["payload"], dict(parent_step="move_units")),
                (delta["events"][-1]["payload"], dict(actor_id=A)),
                (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)

    def test_cli_reuses_original_receipt_through_both_stops_without_disclosure(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, start, stop in ((False, normal.SCOUT_FIRST, SCOUT_FIRST), (True, normal.DEEP_FIRST, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            saved = path.read_bytes()
            self.responses = {p: move_replies(p, deep) for p in (A, B)}
            probe.run([start, str(path)])
            self.stage(deep)
            probe.run([stop, str(path)])
            self.assertEqual(path.read_bytes(), saved)
        result = output.getvalue()
        self.assertEqual(result.count("B's unanswered Fire Overwatch"), 2)
        for order in ("vehicle then Deep Strike", "Deep Strike then vehicle"):
            self.assertIn(order, result)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, first.VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
