"""Synthetic player histories through round two after B's Scout Normal Move."""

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

moved = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_b_normal495.py"))))
first, pair, probe = moved.first, moved.pair, moved.probe
A, B, SCOUT, UNITS = moved.A, moved.B, moved.SCOUT, moved.UNITS
stationary, payloads = moved.stationary, moved.stationary.payloads
SCOUT_FIRST = "--verify-pair-b-normal-end-scout-first"
DEEP_FIRST = "--verify-pair-b-normal-end-deep-first"
TERRAIN = probe.LAYOUT + "-terrain-area-01"


def components(reply, unit, turn):
    snapshots = reply[1]["projection"]["primary_rules_unit_turn_start_snapshots"]
    evidence = payloads(reply[2]["events"], "primary_turn_start_evidence_recorded")
    for snapshot in (snapshots[turn], evidence[turn]["primary_rules_unit_turn_start_snapshot"]):
        row, = [r for r in snapshot["rules_unit_memberships"] if r["rules_unit_instance_id"] == unit]
        yield row["component_memberships"][0]


def replies(viewer, deep=False, reverse=False):
    # Join the existing move through A's pending reaction to the end of
    # the stationary game. Only B's five starting positions have changed.
    reply = stationary.replies(viewer, deep=deep, vehicle_second=deep == reverse)
    meta, data, delta = reply
    _, after_move, history = moved.replies(viewer, deep, reverse)
    view = data["projection"]
    view["battlefield_view"]["authoritative"] = after_move["projection"]["battlefield_view"]["authoritative"]
    view["model_display_by_id"] = after_move["projection"]["model_display_by_id"]
    events = delta["events"]
    reaction = history["events"][-1]["payload"]
    at = next(i for i, event in enumerate(events) if event["event_type"] == "decision_requested"
              and event["payload"] == reaction)
    events[:at + 1] = history["events"]
    for index, event in enumerate(events, 1):
        event["event_id"] = f"view-event-{first.BASE[viewer] + index:064x}"
    if not deep:
        for row in components(reply, SCOUT, 2):
            row.update(logical_terrain_area_ids=[TERRAIN])
    return pair.skip.finish(meta, data, delta)


class BNormalEnd495(unittest.TestCase):
    get = pair.Pair495.get
    watch = stationary.PairRound495.watch

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.stage()

    def stage(self, deep=False, reverse=False):
        self.responses = {p: moved.baseline(p, deep) for p in (A, B)}
        self.saved = probe.prepare(pair=True)
        self.responses = {p: replies(p, deep, reverse) for p in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 16, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_ordered_two_viewer_streams_after_rejection_or_direct_move(self):
        for deep, mode, other, sizes, count in ((False, SCOUT_FIRST, DEEP_FIRST, [210, 208], 18),
                                                (True, DEEP_FIRST, SCOUT_FIRST, [206, 204], 17)):
            self.stage(deep)
            self.assertEqual([len(r[2]["events"]) for r in self.responses.values()], sizes)
            for _, _, delta in self.responses.values():
                self.assertEqual(len(payloads(delta["events"], "decision_recorded")), count)
            original = deepcopy(self.responses)
            self.verify(mode)
            self.assertEqual(original, self.responses)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)
            self.stage(deep, reverse=True)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(mode)
            self.responses[A] = replies(A, deep)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)

    def test_cannot_substitute_other_routes_or_receipts(self):
        self.calls.clear()
        for count, mode in ((14, SCOUT_FIRST), (10, DEEP_FIRST), (16, moved.SCOUT_FIRST)):
            with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                probe.verify(self.saved, count, pair_stop=mode)
        with patch.dict(self.saved, profile=probe.PAIR_RANGE), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        for mode in (stationary.SCOUT_FIRST, "--verify-pair-normal-round-scout-first"):
            with self.assertRaises(SystemExit):
                self.verify(mode)
        for source in (moved.replies, stationary.replies):
            self.responses = {viewer: source(viewer) for viewer in (A, B)}
            with self.assertRaises(SystemExit):
                self.verify()

    def test_only_bs_witnesses_may_change_at_round_two(self):
        for viewer in (A, B):
            for unit, turn, change in (
                (SCOUT, 1, dict(logical_terrain_area_ids=[TERRAIN])),
                (SCOUT, 2, dict(logical_terrain_area_ids=[])),  # other viewer still sees terrain
                (SCOUT, 2, dict(evaluated_model_instance_ids=UNITS[SCOUT][1:])),
                (first.SCOUT, 2, dict(logical_terrain_area_ids=[TERRAIN])),
                (first.DEEP, 2, dict(logical_terrain_area_ids=[TERRAIN])),
                (first.VEHICLE, 2, dict(logical_terrain_area_ids=[TERRAIN])),
            ):
                with self.subTest(viewer=viewer, unit=unit, turn=turn, change=change), ExitStack() as stack:
                    for row in components(self.responses[viewer], unit, turn):
                        stack.enter_context(patch.dict(row, change))
                    with self.assertRaises(SystemExit):
                        self.verify()
        for change in (dict(logical_terrain_area_ids=["unexpected"]),
                       dict(objective_marker_witnesses=[dict(objective_marker_id=probe.GUARD_OBJECTIVES[0],
                                                            model_instance_ids=UNITS[first.SCOUT])])):
            with self.subTest(change=change), ExitStack() as stack:
                for reply in self.responses.values():
                    for row in components(reply, SCOUT, 2):
                        stack.enter_context(patch.dict(row, change))
                with self.assertRaisesRegex(SystemExit, "wrong turn-start"):
                    self.verify()

    def test_both_viewers_require_exact_path_reaction_skip_and_round_transition(self):
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            rejected, accepted, decline, skip = payloads(events, "decision_recorded")[-4:]
            for row, change in (
                (rejected["result"]["payload"]["witness"]["model_paths"][0]["poses"][1]["position"], dict(x=9)),
                (accepted["result"], dict(result_id=rejected["result"]["result_id"])),
                (accepted["result"]["payload"]["witness"]["model_paths"][4]["poses"][1]["position"], dict(x=4)),
                (payloads(events, "movement_activation_completed")[-1]["transition_batch"], dict(displacements=[])),
                (decline["result"], dict(actor_id=B)),
                (decline["result"], dict(payload=dict(submission_kind="use_stratagem"))),
                (decline["result"], dict(request_id=accepted["request"]["request_id"])),
                (payloads(events, "stratagem_window_declined")[-1], dict(player_id=B)),
                (payloads(events, "reaction_parent_resumed")[-1], dict(parent_phase="shooting")),
                (skip["result"], dict(actor_id=A)),
                (skip["result"]["payload"], dict(skipped_unit_ids=[first.SCOUT])),
                (payloads(events, "shooting_phase_completed")[-1], dict(skipped_unit_ids=[])),
                (payloads(events, "charge_phase_completed")[-1], dict(skipped_unit_ids=[SCOUT])),
                (payloads(events, "fight_phase_completed")[-1], dict(battle_round=2)),
                (payloads(events, "command_points_gained")[-1], dict(applied_amount=2)),
                (payloads(events, "movement_phase_entered")[-1], dict(active_player_id=B)),
                (events[-1]["payload"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_board_balances_cards_and_fresh_unanswered_movement(self):
        self.stage(deep=True)
        for viewer in (A, B):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            board = view["battlefield_view"]
            models = board["authoritative"]["models_by_id"]
            for row, change in (
                (models[UNITS[SCOUT][0]]["pose"]["position"], dict(x_inches=3)),
                (models[UNITS[SCOUT][4]]["pose"], dict(facing_degrees=0)),
                (models[UNITS[first.SCOUT][2]]["pose"]["position"], dict(y_inches=50)),
                (models[UNITS[first.DEEP][0]]["pose"]["position"], dict(x_inches=1)),
                (models[UNITS[first.VEHICLE][0]], dict(state="placed")),
                (view["model_display_by_id"][UNITS[SCOUT][2]], dict(wounds_remaining=1)),
                (view["model_display_by_id"][UNITS[first.VEHICLE][0]], dict(wounds_remaining=11)),
                (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view, dict(public_stratagem_use_records=[{}])),
                (view, dict(pending_proposal={})),
                (view["pending_decision"]["payload"], dict(battle_round=1)),
                (view["pending_decision"]["interaction"]["constraints"], dict(candidate_option_ids=[first.DEEP])),
                (board["interaction"], dict(path_overlays=[{}])),
                (meta["lifecycle_status"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)
            events = delta["events"]
            key = payloads(events, "decision_recorded")[-3]["request"]["request_id"]
            with (patch.dict(view["pending_decision"], request_id=key),
                  patch.dict(board["interaction"], request_id=key),
                  patch.dict(events[-1]["payload"], request_id=key),
                  patch.dict(meta["lifecycle_status"], pending_request_id=key),
                  self.assertRaisesRegex(SystemExit, "repeated viewer alias")):
                self.verify(DEEP_FIRST)

    def test_no_missing_rejection_duplicate_completion_or_answered_movement(self):
        for viewer in (A, B):
            for kind in ("omit", "repeat", "answer"):
                reply = deepcopy(self.responses[viewer])
                events = reply[2]["events"]
                if kind == "omit":
                    at = next(i for i, event in enumerate(events) if event["event_type"] == "movement_proposal_invalid")
                    del events[at - 3:at + 1]
                elif kind == "repeat":
                    at = max(i for i, event in enumerate(events) if event["event_type"] == "shooting_phase_completed")
                    events.insert(at, deepcopy(events[at]))
                else:
                    events.append(deepcopy(next(e for e in events if e["event_type"] == "decision_recorded")))
                with (self.subTest(viewer=viewer, kind=kind),
                      patch.dict(self.responses, {viewer: pair.skip.finish(*reply)}),
                      self.assertRaisesRegex(SystemExit, "history")):
                    self.verify()

    def test_two_checkpoint_cursors_must_chain_across_the_move_and_decline(self):
        pages, enter = self.watch()
        for viewer in (A, B):
            start, move, final = (pages[viewer, index] for index in range(3))
            for row, change in (
                (start, dict(resync_required=True)), (move, dict(from_revision=0)),
                (move["events"][-1]["payload"], dict(actor_id=B)),
                (final, dict(has_more=True)), (final, dict(revision_retention_limit=40)),
                (final["events"][0], dict(event_id=move["events"][0]["event_id"])),
            ):
                enter.reset_mock()
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    probe.verify(self.saved, 16, pair_stop=SCOUT_FIRST, checkpoints=probe.collect_overwatch(self.saved))

    def test_cli_needs_two_pauses_preserves_receipt_and_keeps_identifiers_private(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            path = root / ("p4rd495-" + ("b" if deep else "a") * 32 + ".json")
            self.responses = {viewer: moved.baseline(viewer, deep) for viewer in (A, B)}
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            self.stage(deep)
            with ExitStack() as stack:
                _, enter = self.watch(stack=stack)
                probe.run([mode, str(path)])
                self.assertEqual(enter.call_count, 2)
                self.assertIn("A's unanswered Fire Overwatch", enter.call_args_list[0].args[0])
                self.assertIn("final verification stop", enter.call_args_list[1].args[0])
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("PASS - P5-B-NORMAL-END495 both histories confirm"), 2)
        self.assertEqual(result.count("A's unanswered round-two Movement choice"), 2)
        for private in (first.SESSION, "synthetic", "view-", first.SCOUT, SCOUT, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
