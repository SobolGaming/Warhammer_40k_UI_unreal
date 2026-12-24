"""Synthetic 49.5.0 Scout histories and an independent terminal-only pair of player GETs."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

turn = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_turn495.py"))))
game, end, first, probe, A, B = turn.game, turn.end, turn.first, turn.probe, turn.A, turn.B
SCOUT_FIRST = "--verify-pair-scout-finish-scout-first"
DEEP_FIRST = "--verify-pair-scout-finish-deep-first"
SHORT = "--verify-pair-scout-finish-v1"
SNAPSHOT = "--verify-pair-scout-terminal-snapshot"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
SQUADS = ((5, end.volley(0)), (5, turn.arrival.prior.WOUNDED), (4, end.last.DEFAULT), (3, end.volley(2)))


@cache
def pages(viewer, deep, specs, broken=False):
    history = turn.pages(viewer, deep, specs, broken)
    if len(history) != 16:
        return history
    history = history.copy()
    # Continue exactly where B's second Movement choice was issued. Borrow
    # the stationary game's later windows, retaining the rifle board and losses.
    for index, (status, projection, stream) in enumerate(game.Game(viewer, deep).pages[3:]):
        meta, data, delta = deepcopy(history[-1])
        view, template = data["projection"], projection["projection"]
        snapshots = view["primary_rules_unit_turn_start_snapshots"]
        survivors = turn.component(snapshots[-1], end.TARGET)["evaluated_model_instance_ids"]
        events = stream["events"]
        if index == 0:
            start = next(i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected")
            events = events[start - 1:]
        for record in game.payloads(events, end.EVIDENCE):
            snapshot = record["primary_rules_unit_turn_start_snapshot"]
            snapshot.update(rules_unit_memberships=deepcopy(snapshots[-1]["rules_unit_memberships"]))
            snapshots.append(deepcopy(snapshot))
        for shock in game.payloads(events, "battle_shock_step_snapshot_created"):
            if shock["active_player_id"] == B:
                candidate, = shock["battle_shock_candidate_inventory"]
                candidate["below_half_strength_context"].update(current_model_count=len(survivors),
                                                                is_below_starting_strength=len(survivors) < 5)
        for request in game.payloads(events, "decision_requested"):
            if request["decision_type"] == end.UNIT and request["actor_id"] == B:
                request["options"][0]["payload"]["model_instance_ids"] = deepcopy(survivors)
        for record in game.payloads(events, "decision_recorded"):
            request = record["request"]
            if request["decision_type"] == end.UNIT and request["actor_id"] == B:
                request["options"][0]["payload"]["model_instance_ids"] = deepcopy(survivors)
                record["result"]["payload"]["model_instance_ids"] = deepcopy(survivors)
        for key in ("session_state", "terminal_reason", "lifecycle_status"):
            meta[key] = status[key]
        for key in ("active_player_id", "battle_round", "stage", "current_battle_phase", "pending_decision",
                    "pending_proposal", "public_command_point_ledgers"):
            view[key] = template[key]
        view["battlefield_view"]["interaction"] = template["battlefield_view"]["interaction"]
        delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
        history.append(end.finish(meta, data, delta))
    return history


class PairScoutFinish495(unittest.TestCase):
    setUp = turn.PairScoutTurn495.setUp
    get = turn.PairScoutTurn495.get

    def stage(self, deep=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 24)
        self.assertEqual(self.calls, turn.READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_finish(self.saved, mode)
        expected = 17 if mode == SHORT else 24
        self.assertEqual((len(shots), self.index, self.calls), (5, expected, turn.READS * (expected + 1)))
        return stop

    def test_both_orders_all_squad_sizes_and_exact_viewer_pages(self):
        for deep, mode in ORDERS:
            for survivors, specs in SQUADS:
                with self.subTest(mode=mode, specs=specs):
                    self.stage(deep, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(kind="terminal", actor=None, owner=None, phase=None,
                                                            battle_round=5, cp=10, survivors=survivors))
                    self.assertEqual((self.saved, self.pages), before)
                    for viewer, history in self.pages.items():
                        pages = [page[2]["events"] for page in history[16:]]
                        self.assertEqual([len(p) for p in pages], [10, 88, 72, 88, 72, 88, 72 if viewer == A else 71,
                                                                   9, 31 if viewer == A else 33])
                        events = [e for page in pages for e in page]
                        self.assertEqual(len(game.payloads(events, "decision_recorded")), 40)
                        self.assertEqual(len(game.payloads(events, "stratagem_window_declined")), 7)
                        self.assertEqual(len(game.payloads(events, "shooting_phase_completed")), 7)
                        self.assertEqual(len(game.payloads(events, "movement_activation_completed")), 13)
                        self.assertEqual(len(game.payloads(pages[-3], game.CHECKPOINT)), int(viewer == A))
                        self.assertEqual(len(game.payloads(pages[-1], game.CHECKPOINT)), 2 if viewer == B else 0)
                        self.assertEqual(pages[-1][0]["payload"]["request"], pages[-2][-1]["payload"])

    def test_terminal_snapshot_reads_no_history_and_needs_no_receipt(self):
        for survivors, specs in SQUADS:
            self.stage(True, specs)
            self.index = 24
            self.assertEqual(probe.verify_pair_scout_terminal_snapshot(), survivors)
            self.assertEqual(self.calls, [A, A, B, B])

        # Both projections can be individually valid but describe different rules or data.
        meta, data, _ = self.pages[B][-1]
        for key in ("ruleset_descriptor_hash", "source_hash"):
            changed = "f" * 64 if meta[key] != "f" * 64 else "e" * 64
            catalog_change = dict(source_hash=changed) if key == "source_hash" else {}
            with self.subTest(key=key), patch.dict(meta, {key: changed}), \
                    patch.dict(data["projection"]["rules_catalog"], catalog_change), \
                    self.assertRaisesRegex(SystemExit, "players disagree on the final Scout board"):
                probe.verify_pair_scout_terminal_snapshot()

    def test_short_mode_stops_at_b_reaction_and_requires_both_movement_pages(self):
        self.stage(specs=end.volley(2))
        with self.assertRaisesRegex(SystemExit, "Scout finish mode"):
            self.verify(turn.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Scout turn mode"):
            probe.verify_pair_scout_turn(self.saved, SHORT)
        self.assertFalse(self.calls)
        self.assertEqual(self.verify(SHORT), dict(kind=probe.REACTION, actor=B, owner=A, phase="movement",
                                                 battle_round=3, cp=5, survivors=3))
        for history in self.pages.values():
            for index, actor in ((15, A), (16, B), (17, A)):
                pending = history[index][1]["projection"]["pending_decision"]
                with patch.dict(pending, actor_id=actor), self.assertRaises(SystemExit):
                    self.verify(SHORT)
                self.assertEqual(self.index, index)
        self.stage(True)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(SHORT)
        for losses, broken in ((2, True), (3, False), (5, False)):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, "P5-SCOUT-FINISH495 incomplete.*unanswered"):
                self.verify()
            self.assertEqual(self.index, 7)

    def test_issued_survivors_stationary_actions_declines_and_skips_are_bound_to_each_viewer(self):
        self.stage()
        for viewer, foreign in ((A, B), (B, A)):
            history = self.pages[viewer]
            movements = history[16][2]["events"]
            handoff = history[17][2]["events"]
            decline, skip, *holds = game.payloads(handoff, "decision_recorded")
            other = self.pages[foreign][16][2]["events"][-1]["payload"]
            self.assertEqual([record["result"]["selected_option_id"] for record in holds],
                             [first.SCOUT, probe.HOLD, first.DEEP, probe.HOLD, first.VEHICLE, probe.HOLD])
            b_turn = history[18][2]["events"]
            shock, = game.payloads(b_turn, "battle_shock_step_snapshot_created")
            select = game.payloads(b_turn, "decision_requested")[1]
            evidence, = game.payloads(b_turn, end.EVIDENCE)
            snapshot = evidence["primary_rules_unit_turn_start_snapshot"]
            for target, change in (
                (movements[0]["payload"]["result"], dict(request_id=other["request_id"])),
                (movements[3]["payload"]["result"], dict(selected_option_id="advance")),
                (decline, dict(request=other)), (decline["result"], dict(payload=dict(submission_kind="pay"))),
                (skip["result"]["payload"], dict(skipped_unit_ids=[])),
                (holds[2]["result"], dict(selected_option_id=first.VEHICLE)),
                (holds[5]["result"]["payload"], dict(movement_inches=1)),
                (game.payloads(b_turn, "shooting_phase_completed")[0], dict(skipped_unit_ids=turn.SHOOTERS[:2])),
                (shock["battle_shock_candidate_inventory"][0]["below_half_strength_context"],
                 dict(current_model_count=5)),
                (select["options"][0]["payload"], dict(model_instance_ids=end.MODELS)),
                (turn.component(snapshot, game.VEHICLE), dict(evaluated_model_instance_ids=[])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_keep_casualty_id_health_and_vehicle_position_through_the_last_page(self):
        self.stage(True)
        for history in self.pages.values():
            for index in (16, 19, 23, 24):
                view = history[index][1]["projection"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                cards = view["model_display_by_id"]
                wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
                dead, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
                for row, change in (
                    (cards[wounded], dict(wounds_remaining=2)), (models[dead], dict(pose=models[wounded]["pose"])),
                    (cards[dead], dict(keywords=[])), (models[game.MODEL]["pose"]["position"], dict(y_inches=55)),
                    (models[game.MODEL], dict(state="reserves", pose=None)),
                    (view["public_secondary_mission_card_states"][2], dict(status="discarded")),
                    (view["public_command_point_ledgers"][0]["transactions"][0], dict(amount=2)),
                ):
                    with patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify(DEEP_FIRST)

    def test_final_offer_cursor_scoring_and_terminal_event_are_indispensable(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            offer, data, firing = history[23]
            final, _, last = history[24]
            foreign = self.pages[other][23][0]["event_cursor"]
            previous_id = history[0][2]["events"][0]["event_id"]
            for row, change in (
                (offer, dict(session_state="terminal")), (data["projection"]["pending_decision"], dict(actor_id=A)),
                (firing, dict(resync_required=True)), (firing["events"][-1], dict(event_id=previous_id)),
                (last, dict(supplied_cursor=foreign)), (last, dict(supplied_cursor=history[22][0]["event_cursor"])),
                (last["events"][0]["payload"]["result"]["payload"], dict(skipped_unit_ids=[])),
                (last["events"][-1]["payload"], dict(result_id="view-result-" + "a" * 64)),
                (final["lifecycle_status"]["payload"], dict(is_draw=False)),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for i in (16, 17, 22, 23, 24):
                changed = deepcopy(history[i])
                changed[2]["events"].pop()
                bad = history.copy()
                bad[i] = end.finish(*changed)
                with patch.dict(self.pages, {viewer: bad}), self.assertRaises(SystemExit):
                    self.verify()
        ordinary, closing = game.payloads(self.pages[B][24][2]["events"], game.CHECKPOINT)
        for row, change in ((ordinary, dict(scoring_player_id=A)), (closing, dict(scoring_boundary_kind="ordinary"))):
            with patch.dict(row, change), self.assertRaises(SystemExit):
                self.verify()

    def test_snapshot_rejects_wrong_scope_aliases_ledgers_board_and_unconfirmed_results(self):
        self.stage()
        self.index = 24
        # Matching snapshots still cannot show two partially wounded Scouts.
        for viewer in (A, B):
            cards = self.pages[viewer][-1][1]["projection"]["model_display_by_id"]
            healthy = next(model for model in end.MODELS if cards[model]["wounds_remaining"] == 2)
            cards[healthy]["wounds_remaining"] = 1
        with self.assertRaisesRegex(SystemExit, "multiple wounded Scouts"):
            probe.verify_pair_scout_terminal_snapshot()
        self.stage()
        self.index = 24
        for viewer, other in ((A, B), (B, A)):
            meta, data, _ = self.pages[viewer][-1]
            view = data["projection"]
            result = meta["lifecycle_status"]["payload"]
            windows = result["scoring_audit"]["scoring_windows"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            cards = view["model_display_by_id"]
            wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            dead, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (view, dict(viewer_player_id=other)),
                (meta, dict(session_state="active")), (meta, dict(server_contract_version="49.3.0")),
                (meta["terminal_reason"], dict(code="session_closed")), (data, dict(session_revision=1)),
                (view, dict(pending_decision={})), (view, dict(pending_proposal={})), (view, dict(battle_round=4)),
                (view["public_command_point_ledgers"][1], dict(command_points=9)),
                (view["public_command_point_ledgers"][0]["transactions"][2], dict(amount=3)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (result, dict(result_id="wrong")), (windows[1], dict(window_id=windows[0]["window_id"])),
                (result, dict(is_draw=False)), (result["final_scores"][0], dict(victory_points=1)),
                (models[game.MODEL]["pose"]["position"], dict(x_inches=10)),
                (cards[wounded], dict(wounds_remaining=2)), (models[dead], dict(state="placed")),
                (turn.component(view["primary_rules_unit_turn_start_snapshots"][-1], end.TARGET),
                 dict(evaluated_model_instance_ids=end.MODELS)),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    probe.verify_pair_scout_terminal_snapshot()

    def test_cli_prompts_privacy_and_no_writes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in (*ORDERS, (False, SHORT)):
            self.stage(deep)
            probe.run([mode, str(receipt)])
            self.assertEqual(self.index, 17 if mode == SHORT else 24)
        self.index = 24
        self.calls.clear()
        for identity in (first.GAME, first.SESSION):
            with patch.object(probe.getpass, "getpass", return_value=identity) as prompt:
                probe.run([SNAPSHOT])
                prompt.assert_called_once_with("Completed disposable Unreal game ID (hidden) ")
        self.assertEqual(self.calls, [A, A, B, B] * 2)
        self.calls.clear()
        for args in ([SNAPSHOT, str(receipt)], [SNAPSHOT, first.GAME], [SCOUT_FIRST], [SNAPSHOT]):
            with patch.object(probe.getpass, "getpass", return_value="../invalid"), self.assertRaises(SystemExit):
                probe.run(args)
        with patch.dict(os.environ, {}, clear=True), self.assertRaisesRegex(SystemExit, "credentials"):
            probe.run([SNAPSHOT])
        self.assertFalse(self.calls)
        self.assertEqual(receipt.read_bytes(), before)
        self.assertEqual(list(root.iterdir()), [receipt])
        report = output.getvalue()
        self.assertEqual(report.count("Press Enter"), 65)
        self.assertEqual(report.count("before B ends Shooting."), 2)
        self.assertEqual(report.count("after B ends Shooting and the game is complete."), 2)
        self.assertEqual(report.count("B's round-three Fire Overwatch unanswered."), 1)
        self.assertEqual(report.count("PASS - both histories"), 3)
        self.assertEqual(report.count("PASS - terminal snapshots only."), 2)
        self.assertEqual(report.count("0-0 draw"), 4)
        for private in ("synthetic", "view-", first.GAME, first.SCOUT, first.VEHICLE, end.TARGET, str(root)):
            self.assertNotIn(private, report)
