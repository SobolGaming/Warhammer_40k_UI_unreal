"""Offline controls for the disposable Tactical Disembark verifier."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_disembark.py"))))
A, B = game.A, game.B
GAME = "p4ds-" + "0" * 32
SESSION = "session-" + GAME


def pose(x, y, facing=0):
    return {"position": {"x_inches": x, "y_inches": y, "z_inches": 0}, "facing_degrees": facing}


def model(key, owner, unit, position):
    return {
        "entity_kind": "model", "model_instance_id": key, "owner_player_id": owner,
        "unit_instance_id": unit, "rules_unit_instance_id": unit,
        "geometry": {"support_shape": {"kind": "circle"}},
        "state": "placed" if position else "embarked", "pose": position,
        "state_context": {"reserve_kind": None, "transport_unit_instance_id": None if position else game.CARRIER},
    }


class DisembarkVerification(unittest.TestCase):
    def setUp(self):
        self.rows = {
            "passenger": model("passenger", A, game.PASSENGER, None),
            "carrier": model("carrier", A, game.CARRIER, pose(7, 57)),
        }
        for i, (x, y) in enumerate(((3, 3), (3, 4.8), (3, 6.6), (4.8, 3), (4.8, 4.8))):
            key = f"scout-{i}"
            self.rows[key] = model(key, B, game.setup.UNITS[B], pose(x, y, 180))
        self.proposal = {
            "actor_id": A, "game_id": GAME, "request_id": "placement", "battle_round": 1,
            "decision_type": "submit_placement_proposal", "phase": "movement",
            "unit_instance_id": game.PASSENGER, "proposal_kind": "disembark_placement",
            "placement_kinds": ["disembark"],
            "context": {
                "model_instance_ids": ["passenger"], "component_unit_instance_ids": [game.PASSENGER],
                "transport_unit_instance_id": game.CARRIER, "transport_movement_status": "not_moved",
                "disembark_mode": "tactical_disembark", "restriction_overrides": [],
                "allowed_disembark_modes": ["tactical_disembark", "combat_disembark"],
            },
        }
        self.view = {
            "viewer_player_id": B, "game_id": GAME, "stage": "battle", "current_setup_step": None,
            "active_player_id": A, "battle_round": 1, "current_battle_phase": "movement",
            "battlefield_view": {"authoritative": {"models_by_id": self.rows}},
            "pending_proposal": self.proposal,
            "pending_decision": {
                "actor_id": A, "request_id": "placement", "decision_type": "submit_placement_proposal",
                "is_parameterized": True, "payload": {"proposal_request": deepcopy(self.proposal)},
            },
        }

    def place(self):
        before = game.board_digest(self.view, False)
        self.rows["passenger"] = model("passenger", A, game.PASSENGER, pose(10.5, 57))
        self.view.update(pending_proposal=None, pending_decision={
            "actor_id": A, "request_id": "next", "decision_type": "select_movement_action",
            "is_parameterized": False, "payload": {
                "unit_instance_id": game.PASSENGER, "game_id": GAME, "active_player_id": A,
                "battle_round": 1, "phase": "movement",
            },
            "options": [
                {"option_id": action, "payload": {
                    "unit_instance_id": game.PASSENGER, "movement_phase_action": action, "movement_mode": mode,
                }} for action, mode in (("normal_move", "normal"), ("advance", "advance"))
            ],
        })
        self.assertEqual(before, game.board_digest(self.view, True))
        return before

    def test_offer_requires_matching_copies_and_ordinary_context(self):
        self.proposal["context"]["model_instance_ids"] = ["other"]
        with self.assertRaisesRegex(SystemExit, "wrong placement offer"):
            game.board_digest(self.view, False)
        for key, value in (
            ("model_instance_ids", ["other"]), ("transport_unit_instance_id", game.PASSENGER),
            ("component_unit_instance_ids", [game.PASSENGER, game.CARRIER]),
            ("transport_movement_status", "normal_move"), ("disembark_mode", "combat_disembark"),
            ("allowed_disembark_modes", ["tactical_disembark"]), ("restriction_overrides", ["special"]),
        ):
            with self.subTest(key=key), self.assertRaisesRegex(SystemExit, "wrong Tactical Disembark context"):
                view = deepcopy(self.view)
                p = view["pending_proposal"]
                p["context"].update(model_instance_ids=["passenger"])
                p["context"][key] = value
                view["pending_decision"]["payload"]["proposal_request"] = deepcopy(p)
                game.board_digest(view, False)

    def test_requires_unplaced_passenger_aboard_the_one_placed_carrier(self):
        for key, changes in (
            ("passenger", {"state_context": {"reserve_kind": None, "transport_unit_instance_id": "other"}}),
            ("passenger", {"pose": pose(7, 57)}), ("passenger", {"state": "reserves"}),
            ("passenger", {"owner_player_id": B}), ("carrier", {"rules_unit_instance_id": game.PASSENGER}),
            ("carrier", {"pose": pose(8, 57)}), ("carrier", {"pose": pose(7, 57, 90)}),
            ("carrier", {"state": "destroyed"}), ("scout-0", {"pose": pose(4, 3, 180)}),
        ):
            with self.subTest(model=key, changes=changes), self.assertRaises(SystemExit):
                view = deepcopy(self.view)
                view["battlefield_view"]["authoritative"]["models_by_id"][key].update(changes)
                game.board_digest(view, False)

    def test_detects_changes_to_each_other_row_and_passenger_substitution(self):
        before = self.place()
        for key, row in self.rows.items():
            with self.subTest(key=key):
                row["geometry"]["changed"] = True
                self.assertNotEqual(before, game.board_digest(self.view, True))
                del row["geometry"]["changed"]
        self.rows["other"] = self.rows.pop("passenger")
        self.rows["other"]["model_instance_id"] = "other"
        self.assertNotEqual(before, game.board_digest(self.view, True))

    def test_requires_exact_ground_placement_and_cleared_cargo(self):
        self.place()
        passenger = self.rows["passenger"]
        for position in (None, pose(15, 57), pose(10.5, 56), pose(10.5, 57, 1), pose(10.5, 57, False)):
            with self.subTest(position=position), self.assertRaises(SystemExit):
                passenger["pose"] = position
                game.board_digest(self.view, True)
        passenger["pose"] = pose(10.5, 57)
        passenger["state_context"]["transport_unit_instance_id"] = game.CARRIER
        with self.assertRaisesRegex(SystemExit, "cargo"):
            game.board_digest(self.view, True)

    def test_both_choices_must_belong_to_the_same_passenger(self):
        self.place()
        request = self.view["pending_decision"]
        for target in (request, *request["options"]):
            with self.subTest(target=target), self.assertRaises(SystemExit):
                with patch.dict(target["payload"], unit_instance_id=game.CARRIER):
                    game.board_digest(self.view, True)
        options = request["options"]
        for invalid in (options[:1], options + [options[1]], options + [{"option_id": "remain_stationary"}]):
            with patch.dict(request, options=invalid), self.assertRaises(SystemExit):
                game.board_digest(self.view, True)
        options[1]["payload"]["movement_phase_action"] = "normal_move"
        with self.assertRaisesRegex(SystemExit, "wrong passenger movement choices"):
            game.board_digest(self.view, True)

    def test_reads_each_view_independently_and_rejects_stale_metadata(self):
        before = self.place()
        views = {actor: dict(deepcopy(self.view), viewer_player_id=actor, projection_state_hash=digit * 64)
                 for actor, digit in ((A, "1"), (B, "2"))}
        revisions = {A: 3, B: 17}

        def read(actor, path):
            self.assertEqual(path, f"/sessions/{SESSION}")
            return {
                "schema_version": "session-metadata-v47-contract", "session_id": SESSION, "game_id": GAME,
                "engine_build_id": game.core.BUILD, "server_contract_version": "49.3.0",
                "visibility": {"role": "player", "player_id": actor}, "session_state": "active",
                "session_revision": revisions[actor], "projection_state_hash": views[actor]["projection_state_hash"],
            }

        def projection(session, actor):
            self.assertEqual(session, SESSION)
            return revisions[actor], views[actor]

        with patch.object(game.core, "request", read), patch.object(game.core, "projection", projection):
            self.assertEqual(game.snapshot(SESSION, True), {A: before, B: before})
            views[B]["battlefield_view"]["authoritative"]["models_by_id"]["scout-0"]["changed"] = True
            result = game.snapshot(SESSION, True)
            self.assertEqual(result[A], before)
            self.assertNotEqual(result[B], before)
            with patch.object(game.core, "projection", return_value=(4, views[A])):
                with self.assertRaisesRegex(SystemExit, "inconsistent projection"):
                    game.snapshot(SESSION, True)
