"""Offline controls for both disposable Ingress verifiers. No Core process."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_ingress.py"))))


class ArrivalVerification(unittest.TestCase):
    def setUp(self):
        self.rows = {}
        for owner, unit, kind, count in (
            (game.A, game.setup.UNITS[game.A], None, 5),
            (game.A, game.VEHICLE, "strategic_reserves", 1),
            (game.B, game.B_DEEP, "deep_strike", 3),
            (game.A, game.DEEP, "deep_strike", 3),
        ):
            for index in range(count):
                key = f"{unit}-{index}"
                self.rows[key] = {
                    "entity_kind": "model", "model_instance_id": key, "owner_player_id": owner,
                    "unit_instance_id": unit, "rules_unit_instance_id": unit,
                    "state": "reserves" if kind else "placed", "state_context": {"reserve_kind": kind},
                    "pose": None if kind else self.pose(index, 50),
                }
        self.view = {
            "viewer_player_id": game.B,
            "battlefield_view": {"authoritative": {"models_by_id": self.rows}},
            "pending_decision": {
                "actor_id": game.A, "request_id": "next", "decision_type": "select_movement_unit",
                "is_parameterized": False,
                "options": [{"option_id": game.VEHICLE}, {"option_id": game.setup.UNITS[game.A]}],
            },
        }
        self.order = [f"{game.DEEP}-{index}" for index in (2, 0, 1)]

    @staticmethod
    def pose(x, y):
        return {"position": {"x_inches": x, "y_inches": y, "z_inches": 0}, "facing_degrees": 0}

    def test_second_view_preserves_assignment(self):
        before = game.board_digest(self.view, False, self.order)
        for key, xy in zip(self.order, game.DEEP_STRIKE.points, strict=True):
            self.rows[key].update(state="placed", pose=self.pose(*xy))
        self.assertEqual(before, game.board_digest(self.view, True, None))
        first, second = (self.rows[key] for key in self.order[:2])
        first["pose"], second["pose"] = second["pose"], first["pose"]
        self.assertNotEqual(before, game.board_digest(self.view, True, None))

    def test_second_view_cannot_substitute_a_member(self):
        with self.assertRaisesRegex(SystemExit, "wrong arrival membership"):
            game.board_digest(self.view, False, [*self.order[:2], "other"])

    def place_vehicle(self):
        key = f"{game.VEHICLE}-0"
        before = game.board_digest(self.view, False, [key], game.STRATEGIC)
        self.rows[key].update(state="placed", pose=self.pose(7, 57))
        self.view["pending_decision"]["options"][0]["option_id"] = game.DEEP
        return key, before

    def test_strategic_arrival_keeps_the_issued_vehicle(self):
        with self.assertRaisesRegex(SystemExit, "wrong arrival membership"):
            game.board_digest(self.view, False, [self.order[0]], game.STRATEGIC)
        key, before = self.place_vehicle()
        self.assertEqual(before, game.board_digest(self.view, True, None, game.STRATEGIC))
        self.rows["other"] = self.rows.pop(key)
        self.rows["other"]["model_instance_id"] = "other"
        self.assertNotEqual(before, game.board_digest(self.view, True, None, game.STRATEGIC))

    def test_strategic_arrival_checks_position_and_facing(self):
        key, _ = self.place_vehicle()
        self.rows[key]["pose"] = self.pose(7, 55)
        with self.assertRaisesRegex(SystemExit, "wrong arrival positions"):
            game.board_digest(self.view, True, None, game.STRATEGIC)
        self.rows[key]["pose"] = {**self.pose(7, 57), "facing_degrees": 90}
        with self.assertRaisesRegex(SystemExit, "wrong arrival pose"):
            game.board_digest(self.view, True, None, game.STRATEGIC)

    def test_strategic_arrival_keeps_all_eleven_other_rows(self):
        key, before = self.place_vehicle()
        for model, row in self.rows.items():
            if model != key:
                with self.subTest(model=model):
                    row["changed"] = True
                    self.assertNotEqual(before, game.board_digest(self.view, True, None, game.STRATEGIC))
                    del row["changed"]

    def test_strategic_arrival_requires_infantry_and_deep_strike_choices(self):
        self.place_vehicle()
        self.view["pending_decision"]["options"][1]["option_id"] = game.VEHICLE
        with self.assertRaisesRegex(SystemExit, "wrong remaining movement choices"):
            game.board_digest(self.view, True, None, game.STRATEGIC)

    def test_strategic_offer_requires_matching_single_method(self):
        proposal = {
            "actor_id": game.A, "game_id": "test", "request_id": "arrival", "battle_round": 2,
            "decision_type": "submit_placement_proposal", "phase": "movement", "unit_instance_id": game.VEHICLE,
            "proposal_kind": "strategic_reserves_placement", "placement_kinds": ["strategic_reserves"],
            "context": {
                "step": "move_units", "component_unit_instance_ids": [game.VEHICLE],
                "model_instance_ids": [f"{game.VEHICLE}-0"],
                "reserve_state": {"player_id": game.A, "unit_instance_id": game.VEHICLE,
                                  "reserve_kind": "strategic_reserves"},
            },
        }
        self.view.update(viewer_player_id=game.A, game_id="test", pending_proposal=proposal, pending_decision={
            "actor_id": game.A, "request_id": "arrival", "decision_type": "submit_placement_proposal",
            "is_parameterized": True, "payload": {"proposal_request": deepcopy(proposal)},
        })
        self.assertEqual(proposal, game.offer(self.view, game.STRATEGIC))
        with self.assertRaisesRegex(SystemExit, "wrong placement offer"):
            game.offer(self.view, game.DEEP_STRIKE)
        proposal["placement_kinds"].append("deep_strike")
        self.view["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
        with self.assertRaisesRegex(SystemExit, "wrong placement offer"):
            game.offer(self.view, game.STRATEGIC)
