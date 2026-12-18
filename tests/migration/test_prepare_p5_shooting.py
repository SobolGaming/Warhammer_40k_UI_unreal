"""Offline controls for the disposable first-round Shooting verifier."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_shooting.py"))))
A, B = game.A, game.B
GAME = "p5sh-" + "0" * 32
SESSION = "session-" + GAME


def record(kind, request, option):
    issued = {"actor_id": A, "request_id": request, "decision_type": kind}
    result = {**issued, "result_id": request + "-result", "selected_option_id": option}
    return {"event_type": "decision_recorded", "payload": {"request": issued, "result": result}}


class ShootingVerification(unittest.TestCase):
    def setUp(self):
        self.rows = {}
        for actor, unit, kind, count in (
            (A, game.SCOUTS, None, 5), (A, game.ingress.DEEP, "deep_strike", 3),
            (A, game.ingress.VEHICLE, "strategic_reserves", 1), (B, game.ingress.B_DEEP, "deep_strike", 3),
        ):
            for i in range(count):
                key = f"{unit}-{i}"
                point = {"x_inches": 2 + 1.8 * (i // 3), "y_inches": 50 + 1.8 * (i % 3), "z_inches": 0}
                self.rows[key] = {
                    "entity_kind": "model", "model_instance_id": key, "owner_player_id": actor,
                    "unit_instance_id": unit, "rules_unit_instance_id": unit,
                    "state": "reserves" if kind else "placed", "state_context": {"reserve_kind": kind},
                    "pose": None if kind else {"position": point, "facing_degrees": 0},
                }
        context = {"game_id": GAME, "battle_round": 1, "active_player_id": A, "phase": "shooting"}
        req = {
            "actor_id": A, "schema_version": "decision-request-view-v6-viewer-identities",
            "request_id": "unit", "decision_type": game.UNIT, "is_parameterized": False, "payload": context,
            "options": [{"option_id": "complete_shooting_phase"},
                        {"option_id": game.SCOUTS, "payload": {"unit_instance_id": game.SCOUTS}}],
        }
        self.view = {
            "stage": "battle", "viewer_player_id": A, "game_id": GAME, "current_setup_step": None,
            "active_player_id": A, "battle_round": 1, "current_battle_phase": "shooting",
            "battlefield_view": {"authoritative": {"models_by_id": self.rows}},
            "pending_decision": req, "pending_proposal": None,
        }
        self.normal = deepcopy(self.view)
        self.normal["pending_decision"].update(
            decision_type=game.TYPE, request_id="type",
            payload={**context, "source_decision_request_id": "unit", "unit_instance_id": game.SCOUTS,
                     "legal_shooting_types": ["normal"]},
            options=[{"option_id": "normal", "payload": {"unit_instance_id": game.SCOUTS, "shooting_type": "normal"}}],
        )
        self.before = {A: {"revision": 29, "request": "unit", "rows": game.board_digest(self.view)}}
        self.events = [
            record(game.UNIT, "unit", game.SCOUTS),
            {"event_type": "decision_requested", "payload": {"request_id": "type"}},
            record(game.TYPE, "type", "normal"),
            {"event_type": "shooting_without_attacks_completed", "payload": {
                **context, "player_id": A, "unit_instance_id": game.SCOUTS, "shooting_type": "normal",
                "out_of_phase": False, "firing_deck_embarked_unit_instance_ids": [],
                "source_decision_request_id": "unit", "source_decision_result_id": "unit-result",
                "type_request_id": "type", "type_result_id": "type-result",
            }},
            {"event_type": "decision_requested", "payload": {"request_id": "next"}},
        ]

    def test_submits_two_choices_from_their_own_projections_and_stops(self):
        with patch.object(game.core, "projection", side_effect=[(29, self.view), (44, self.normal)]), \
                patch.object(game.core, "command") as command:
            game.submit_test(SESSION, self.before)
        self.assertEqual(command.call_args_list, [
            call(SESSION, A, 29, {"submission_kind": "finite_option", "option_id": game.SCOUTS}, "unit"),
            call(SESSION, A, 44, {"submission_kind": "finite_option", "option_id": "normal"}, "type"),
        ])

    def test_stale_source_stops_before_type_submission(self):
        self.normal["pending_decision"]["payload"]["source_decision_request_id"] = "stale"
        with patch.object(game.core, "projection", side_effect=[(29, self.view), (44, self.normal)]), \
                patch.object(game.core, "command") as command, self.assertRaises(SystemExit):
            game.submit_test(SESSION, self.before)
        self.assertEqual(command.call_count, 1)

    def test_requires_exact_finite_offer(self):
        for changes in ({"actor_id": B}, {"is_parameterized": True}, {"options": []},
                        {"decision_type": "submit_shooting_declaration"}, {"request_id": " "}):
            with self.subTest(changes=changes), self.assertRaises(SystemExit):
                view = deepcopy(self.view)
                view["pending_decision"].update(changes)
                game.check_offer(view, game.UNIT)
        self.view["pending_proposal"] = {}
        with self.assertRaises(SystemExit):
            game.check_offer(self.view, game.UNIT)

    def test_all_rows_are_checked_including_reserves(self):
        for key, row in self.rows.items():
            with self.subTest(key=key):
                row["changed"] = True
                self.assertNotEqual(game.board_digest(self.view), self.before[A]["rows"])
                del row["changed"]
        self.rows[game.ingress.B_DEEP + "-0"]["state"] = "placed"
        with self.assertRaises(SystemExit):
            game.board_digest(self.view)

    def test_no_attack_terminal_requires_both_exact_choices(self):
        game.check_events(self.events, GAME, "unit", "next")
        for extra in ("attack_sequence_step", "shooting_declaration_accepted", "decision_recorded"):
            with self.subTest(extra=extra), self.assertRaises(SystemExit):
                game.check_events([*self.events, {"event_type": extra, "payload": {}}], GAME, "unit", "next")
        for key, value in (("player_id", B), ("type_result_id", "other"), ("out_of_phase", True),
                           ("unit_instance_id", game.ingress.VEHICLE), ("shooting_type", "snap")):
            with self.subTest(key=key), self.assertRaises(SystemExit):
                events = deepcopy(self.events)
                events[3]["payload"][key] = value
                game.check_events(events, GAME, "unit", "next")
        self.events[0]["payload"]["result"]["selected_option_id"] = "complete_shooting_phase"
        with self.assertRaises(SystemExit):
            game.check_events(self.events, GAME, "unit", "next")

    def test_rejects_reordered_completion(self):
        self.events[3], self.events[4] = self.events[4], self.events[3]
        with self.assertRaises(SystemExit):
            game.check_events(self.events, GAME, "unit", "next")

    def test_changed_revision_blocks_initial_command(self):
        with patch.object(game.core, "projection", return_value=(30, self.view)), \
                patch.object(game.core, "command") as command, self.assertRaises(SystemExit):
            game.submit_test(SESSION, self.before)
        command.assert_not_called()

    def test_player_histories_have_independent_revisions_and_cursors(self):
        def metadata(actor, revision, cursor):
            return {
                "schema_version": "session-metadata-v47-contract", "session_id": SESSION, "game_id": GAME,
                "server_contract_version": "49.3.0", "engine_build_id": game.core.BUILD,
                "visibility": {"role": "player", "player_id": actor}, "session_state": "active",
                "session_revision": revision, "event_cursor": cursor, "projection_state_hash": "a" * 64,
            }

        for b_revision in (71, 72):
            reads = [metadata(A, 29, "a-cursor"), metadata(B, 71, "b-cursor")]
            views = [(29, dict(self.view, projection_state_hash="a" * 64)),
                     (b_revision, dict(self.view, viewer_player_id=B, projection_state_hash="a" * 64))]
            with patch.object(game.core, "request", side_effect=reads), \
                    patch.object(game.core, "projection", side_effect=views):
                if b_revision != 71:
                    with self.assertRaises(SystemExit):
                        game.snapshot(SESSION)
                    continue
                saved = game.snapshot(SESSION)
                self.assertEqual((saved[A]["revision"], saved[A]["cursor"]), (29, "a-cursor"))
                self.assertEqual((saved[B]["revision"], saved[B]["cursor"]), (71, "b-cursor"))

    def test_non_shooting_session_never_read(self):
        with patch.object(game.core, "request") as request, self.assertRaises(SystemExit):
            game.snapshot("session-p4in-" + "0" * 32)
        request.assert_not_called()
