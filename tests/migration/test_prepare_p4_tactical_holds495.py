"""Synthetic 49.5.0 player GETs from A's Tactical draw to B's unanswered Fire Overwatch."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

keep = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p5_keep495.py"))))
holds = keep.draw.skip.ow.holds
probe, A, B, first = keep.probe, keep.A, keep.B, keep.first
UNIT, ACTION = "select_movement_unit", "select_movement_action"
MODE = "--verify-tactical-holds"


def replies(viewer, vehicle_first=False, deep=False, **choices):
    meta, data, delta = keep.replies(viewer, A, deep=deep, **choices)
    end_meta, end_data, end_delta = holds.replies(viewer, 10, vehicle_first, deep)
    # Reuse only the six Movement answers, effects and following requests.
    # The Fixed fixture's opening Movement alias already identifies A's draw.
    events = end_delta["events"]
    start = next(i for i, e in enumerate(events) if e["event_type"] == "decision_recorded"
                 and e["payload"]["request"]["decision_type"] == UNIT)
    suffix = events[start:]
    key = delta["events"][-1]["payload"]["request_id"]
    suffix[0]["payload"]["request"]["request_id"] = key
    suffix[0]["payload"]["result"]["request_id"] = key
    suffix[1]["payload"]["request_id"] = key
    delta["events"].extend(suffix)
    meta["lifecycle_status"] = end_meta["lifecycle_status"]
    view, end = data["projection"], end_data["projection"]
    for field in ("pending_decision", "pending_proposal"):
        view[field] = end[field]
    view["battlefield_view"]["interaction"].update(end["battlefield_view"]["interaction"])
    return keep.draw.skip.finish(meta, data, delta)


class TacticalHolds495(unittest.TestCase):
    get = keep.Keep495.get
    prepare = keep.Keep495.prepare

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=keep.SESSION))
        self.prepare(A)

    def stage(self, **options):
        self.responses = {p: replies(p, **options) for p in (A, B)}

    def verify(self):
        probe.verify_draw(self.saved, fixed=False, holds=True)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_both_orders_and_all_mission_choice_families(self):
        for deep in (False, True):
            self.prepare(A, deep)
            for vehicle_first in (False, True):
                for choices in (
                    dict(key="no-prisoners", other="outflank"),
                    dict(key="a-tempting-target", other="beacon", target=0),
                    dict(key="a-grievous-blow", other="behind-enemy-lines", shuffle=True, late=True,
                         keeps=("behind-enemy-lines", "a-grievous-blow")),
                    dict(key="beacon", other="burden-of-trust", guards=(0, 1, 1), shuffle=True),
                    dict(key="cleanse", other="plunder", keeps=("cleanse", "plunder")),
                ):
                    with self.subTest(deep=deep, vehicle_first=vehicle_first, cards=choices):
                        self.stage(deep=deep, vehicle_first=vehicle_first, **choices)
                        self.verify()

    def test_only_public_facts_must_agree_across_histories(self):
        self.stage(key="a-tempting-target", other="beacon", target=1)
        for changes in (dict(vehicle_first=True), dict(target=3), dict(other="outflank"),
                        dict(key="beacon", other="a-tempting-target")):
            options = dict(key="a-tempting-target", other="beacon", target=1)
            options.update(changes)
            self.responses[B] = replies(B, **options)
            with self.subTest(changes=changes), self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()

    def test_unchanged_hand_masking_and_separate_free_declines(self):
        self.stage(guards=(2,))
        own = keep.hand(self.responses[A])
        with patch.dict(own["beacon"]["selection_payload"], beacon_unit_instance_id=first.DEEP):
            with self.assertRaises(SystemExit):
                self.verify()
        with patch.dict(own["burden-of-trust"]["selection_payload"], guarded_objective_unit_ids=[]):
            with self.assertRaises(SystemExit):
                self.verify()
        for viewer, other in keep.PAIRS:
            reply = self.responses[viewer]
            for card, row in keep.hand(reply).items():
                foreign = keep.hand(self.responses[other])[card]
                for change in (dict(selection_payload=foreign["selection_payload"]),
                               dict(source_result_id=foreign["source_result_id"]), dict(status="discarded")):
                    with patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()
            for kind in (keep.draw.ORDERS, keep.REPLACE):
                record = keep.records(reply, kind)[0]
                paid = record["request"]["options"][1]
                with patch.dict(record["result"], selected_option_id=paid["option_id"], payload=paid["payload"]):
                    with self.assertRaises(SystemExit):
                        self.verify()

    def test_every_selection_activation_and_reserve_effect_is_bound(self):
        self.stage()
        for viewer in (A, B):
            reply = self.responses[viewer]
            units, actions = keep.records(reply, UNIT), keep.records(reply, ACTION)
            effects = [e["payload"] for e in reply[2]["events"] if e["event_type"] == "movement_activation_completed"]
            for obj, change in (
                (units[0]["request"]["options"][0]["payload"], dict(model_instance_ids=[])),
                (units[0]["result"], dict(selected_option_id=first.DEEP)),
                (actions[0]["result"], dict(selected_option_id="normal_move")),
                (units[1]["result"], dict(selected_option_id=first.SCOUT)),
                (actions[1]["request"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (units[2]["request"], dict(options=units[1]["request"]["options"])),
                (units[2]["result"]["payload"], dict(unit_location="battlefield")),
                (actions[2]["result"], dict(selected_option_id="ingress")),
                (actions[2]["result"]["payload"], dict(movement_inches=False)),
                (effects[0], dict(result_id=effects[1]["result_id"])),
                (effects[1], dict(movement_inches=1)), (effects[2], dict(witness={})),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_no_implicit_last_unit_or_answer_after_overwatch(self):
        for viewer in (A, B):
            for skip in (False, True):
                self.stage()
                reply = self.responses[viewer]
                events = reply[2]["events"]
                if skip:
                    last = keep.records(reply, UNIT)[-1]
                    n = next(i for i, e in enumerate(events) if e["payload"] is last)
                    del events[n-1:n+2]
                else:
                    events.append(dict(events[0], event_id="view-event-" + "e" * 64))
                keep.draw.skip.finish(*reply)
                with self.assertRaises(SystemExit):
                    self.verify()

    def test_no_request_reuse_between_command_and_movement(self):
        for viewer in (A, B):
            self.stage()
            reply = self.responses[viewer]
            events = reply[2]["events"]
            key = events[0]["payload"]["request"]["request_id"]
            first_unit = keep.records(reply, UNIT)[0]
            n = next(i for i, e in enumerate(events) if e["payload"] is first_unit)
            for row in (events[n-1]["payload"], first_unit["request"], first_unit["result"], events[n+1]["payload"]):
                row["request_id"] = key
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()

    def test_refreshed_overwatch_and_unchanged_standard_board_and_points(self):
        self.stage()
        for viewer, other in keep.PAIRS:
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            board = view["battlefield_view"]
            rows = board["authoritative"]["models_by_id"]
            pending = view["pending_decision"]
            for obj, change in (
                (meta["lifecycle_status"], dict(actor_id=A)), (view, dict(active_player_id=B)),
                (view["public_secondary_mission_card_states"][-1], dict(secondary_mission_id="outflank")),
                (view["public_command_point_ledgers"][1], dict(command_points=0)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_command_point_ledgers"][0]["transactions"][0], dict(source_id="other")),
                (rows[first.prior.UNITS[first.DEEP][0]]["pose"], dict(facing_degrees=180)),
                (rows[first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                (view, dict(public_stratagem_use_records=[{}])), (view["pending_proposal"], dict(target_binding={})),
                (pending["payload"]["handler_payload"], dict(declinable=False)),
                (pending["interaction"]["constraints"], dict(entity_kinds=["unit"])),
                (board["interaction"], dict(path_overlays=[{}])),
                (delta["events"][-1]["payload"], dict(actor_id=A)),
                (delta, dict(supplied_cursor=self.cursors[other])), (delta, dict(has_more=True)),
                (meta, dict(event_cursor=self.cursors[viewer])), (data, dict(session_revision=1)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_even_consistent_projection_copies_must_match_the_last_event(self):
        for viewer in (A, B):
            self.stage()
            meta, data, _ = self.responses[viewer]
            view = data["projection"]
            pending = view["pending_decision"]
            payload = pending["payload"]
            key = "view-request-" + "b" * 64
            meta["lifecycle_status"]["pending_request_id"] = key
            for part in (pending, view["pending_proposal"], payload["proposal_request"],
                         payload["handler_payload"]["proposal_request"], view["battlefield_view"]["interaction"]):
                part["request_id"] = key
            with self.assertRaisesRegex(SystemExit, "wrong or answered Movement request"):
                self.verify()

    def test_original_receipt_and_earlier_profile_stops(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for owner, _ in keep.PAIRS:
            self.prepare(owner)
            path = root / ("p4rd495-" + owner[-1] * 32 + ".json")
            fixed = "-fixed" if owner == B else ""
            probe.run(["--prepare" + fixed + "-draw", str(path)])
            original = path.read_bytes()
            self.responses = {p: keep.replies(p, owner) for p in (A, B)}
            probe.run(["--verify" + fixed + "-keep", str(path)])
            with self.assertRaises(SystemExit):
                probe.run([MODE, str(path)])
            self.stage(vehicle_first=True)
            if owner == A:
                probe.run([MODE, str(path)])
                self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])
            else:
                with self.assertRaisesRegex(SystemExit, "invalid receipt"):
                    probe.run([MODE, str(path)])
                with self.assertRaises(SystemExit):
                    probe.verify_draw(self.saved, fixed=True, holds=True)
            for mode in ("--verify-keep", "--verify-fixed-keep", "--verify-draw", "--verify-fixed-holds"):
                with self.assertRaises(SystemExit):
                    probe.run([mode, str(path)])
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("B's unanswered Fire Overwatch on A's turn"), 1)
        for private in (keep.SESSION, "synthetic", "view-", "beacon", "burden-of-trust", first.DEEP, first.VEHICLE):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
