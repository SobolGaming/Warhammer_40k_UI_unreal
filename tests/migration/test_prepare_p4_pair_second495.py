"""Synthetic player GETs through round-two vehicle selection on a moved 49.5.0 board."""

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

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_normal_round495.py"))))
pair, first, probe, A, B = prior.pair, prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST = "--verify-pair-second-scout-first"
DEEP_FIRST = "--verify-pair-second-deep-first"
payloads = prior.moved.payloads


def replies(viewer, deep=False, *, reverse=False, vehicle_second=False):
    meta, data, delta = prior.replies(viewer, deep, reverse=reverse)
    view = data["projection"]
    events = delta["events"]
    # The second turn for A always uses Scouts, Deep Strike, vehicle. Reuse the
    # corresponding finite GET fixture with fresh aliases in this viewer's stream.
    with patch.dict(first.BASE, {viewer: first.BASE[viewer] + 300}):
        latest, final, stream = pair.holds.replies(viewer, 9, vehicle_second, deep)
    tail = stream["events"][-16:]
    # Keep the round-two opening request. The five answers must follow it.
    opening = events[-1]["payload"]
    tail[1]["payload"]["request"] = deepcopy(opening)
    tail[1]["payload"]["result"]["request_id"] = opening["request_id"]
    tail[2]["payload"]["request_id"] = opening["request_id"]
    for event in tail[1:]:
        payload = event["payload"]
        if event["event_type"] == "decision_requested":
            payload["payload"]["battle_round"] = 2
        elif event["event_type"] == "decision_recorded":
            payload["request"]["payload"]["battle_round"] = 2
        else:
            payload["battle_round"] = 2
        events.append(event)

    meta["lifecycle_status"] = latest["lifecycle_status"]
    view["pending_decision"] = final["projection"]["pending_decision"]
    view["pending_decision"]["payload"]["battle_round"] = 2
    view["battlefield_view"]["interaction"].update(final["projection"]["battlefield_view"]["interaction"])
    return pair.skip.finish(meta, data, delta)


class PairSecond495(unittest.TestCase):
    get = pair.Pair495.get
    prepare = prior.PairNormalRound495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.prepare()
        self.stage()

    def stage(self, deep=False, *, reverse=False):
        self.responses = {p: replies(p, deep, reverse=reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 21, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_layouts_require_both_rounds_in_order(self):
        for deep, mode, other, sizes, count in ((False, SCOUT_FIRST, DEEP_FIRST, [225, 223], 23),
                                                (True, DEEP_FIRST, SCOUT_FIRST, [221, 219], 22)):
            self.prepare(deep)
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], sizes)
            for reply in self.responses.values():
                records = payloads(reply[2]["events"], "decision_recorded")
                self.assertEqual(len(records), count)
                self.assertEqual([r["result"]["selected_option_id"] for r in records[-5:]],
                                 [first.SCOUT, "remain_stationary", first.DEEP, "remain_stationary", first.VEHICLE])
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

    def test_earlier_and_later_checkpoints_cannot_substitute(self):
        self.calls.clear()
        for count, mode in ((16, SCOUT_FIRST), (21, prior.SCOUT_FIRST), (21, prior.stationary.DEEP_FIRST)):
            with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile="old"), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 16, pair_stop=prior.SCOUT_FIRST)
        for viewer in (A, B):
            self.responses[viewer] = prior.replies(viewer)
            with self.assertRaises(SystemExit):
                self.verify()
            self.stage()
            reply = self.responses[viewer]
            events = reply[2]["events"]
            events.append(dict(event_id="view-event-" + "e" * 64, event_type="decision_recorded",
                               payload=events[-3]["payload"]))
            pair.skip.finish(*reply)
            with self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                self.verify()
            self.stage()

    def test_fresh_issued_units_holds_and_effects_on_both_views(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = payloads(events, "decision_recorded")[-5:]
            requests = payloads(events, "decision_requested")[-6:]
            for i, (request, record) in enumerate(zip(requests[:-1], records, strict=True)):
                effect = events[-14 + 3 * i]["payload"]
                for obj, change in (
                    (request["payload"], dict(battle_round=1)),
                    (request, dict(actor_id=B)),
                    (request, dict(options=request["options"][:-1])),
                    (record["result"], dict(selected_option_id="advance" if i % 2 else probe.SCOUT[B])),
                    (record["result"], dict(actor_id=B)),
                    (effect, dict(battle_round=1)), (effect, dict(active_player_id=B)),
                    (effect, dict(unit_instance_id=probe.SCOUT[B])),
                    (effect, dict(result_id=records[i - 1]["result"]["result_id"])),
                ):
                    with self.subTest(viewer=viewer, step=i, change=change), patch.dict(obj, change):
                        with self.assertRaises(SystemExit):
                            self.verify()
            # Consistent issued and echoed data cannot remove an unselected unit.
            for i in (0, 2):
                options = requests[i]["options"][:-1]
                with patch.dict(requests[i], options=options), patch.dict(records[i]["request"], options=options):
                    with self.assertRaisesRegex(SystemExit, "wrong Movement offer"):
                        self.verify()

            # Even valid records for vehicle then Deep Strike must not be followed by
            # our expected vehicle action. Bind the last selection to that request.
            alternate = replies(viewer, vehicle_second=True)[2]["events"]
            events[-15:-1] = alternate[-15:-1]
            with self.assertRaisesRegex(SystemExit, "wrong round-two Movement order"):
                self.verify()
            self.stage()

    def test_reusing_first_round_aliases_even_consistently_is_rejected(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            events = delta["events"]
            records = payloads(events, "decision_recorded")
            old = records[4]
            last = records[-1]
            reused = old["result"]["result_id"]
            with patch.dict(last["result"], result_id=reused), patch.dict(events[-2]["payload"], result_id=reused):
                with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
            view = data["projection"]
            issued = old["request"]["request_id"]
            for obj in (events[-1]["payload"], view["pending_decision"], view["battlefield_view"]["interaction"]):
                obj["request_id"] = issued
            meta["lifecycle_status"]["pending_request_id"] = issued
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            self.stage()

    def test_pending_vehicle_scope_and_moved_board_are_bound_on_both_views(self):
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            board = view["battlefield_view"]
            models = board["authoritative"]["models_by_id"]
            for obj, change in (
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(battle_round=1)),
                (view, dict(active_player_id=B)), (view, dict(pending_proposal={})),
                (pending["payload"], dict(battle_round=1)), (pending["payload"], dict(unit_instance_id=first.SCOUT)),
                (pending["options"][0]["payload"], dict(reserve_origin="other")),
                (pending["options"][1]["payload"], dict(unit_location="battlefield")),
                (pending["interaction"], dict(selected_entity_ids=[first.DEEP])),
                (board["interaction"], dict(selected_or_acting_entity_ids=[])),
                (view["public_secondary_mission_card_states"][3], dict(battle_round=2)),
                (view["public_command_point_ledgers"][0], dict(command_points=2)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (models[prior.SCOUTS[0]]["pose"]["position"], dict(x_inches=2)),
                (models[first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                (delta["events"][-1]["payload"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()
            for component in prior.components(self.responses[viewer], first.SCOUT, 1, 2):
                component.update(logical_terrain_area_ids=[])
            with self.assertRaisesRegex(SystemExit, "players disagree on turn-start positions"):
                self.verify()
            self.stage()

    def test_cli_reuses_the_private_receipt_without_printing_identifiers(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, start, stop in ((False, prior.SCOUT_FIRST, SCOUT_FIRST), (True, prior.DEEP_FIRST, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {p: pair.replies(p, deep_first=deep) for p in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            self.responses = {p: prior.replies(p, deep) for p in (A, B)}
            with ExitStack() as stack:
                _, enter = prior.stationary.PairRound495.watch(self, probe, stack)
                probe.run([start, str(path)])
                self.assertEqual(enter.call_count, 2)
            self.stage(deep)
            with ExitStack() as stack:
                _, enter = prior.stationary.PairRound495.watch(self, probe, stack)
                probe.run([stop, str(path)])
                self.assertEqual(enter.call_count, 2)
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("A's reserve vehicle action is unanswered"), 2)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, first.VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
