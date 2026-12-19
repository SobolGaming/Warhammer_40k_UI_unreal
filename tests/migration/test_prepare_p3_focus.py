"""Offline controls for the disposable first Movement choice and follow-up."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import call, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p3_focus.py"))))
A, B = game.A, game.B
GAME = "p3focus-" + "0" * 32
SESSION = "session-" + GAME


class FocusVerification(unittest.TestCase):
    def setUp(self):
        self.rows = {}
        self.scouts = {}
        options = []
        for owner, unit, count, reserve in (
            (A, game.SQUAD, 5, None), (B, game.setup.UNITS[B], 5, None),
            (A, game.DEEP, 3, "deep_strike"), (A, game.VEHICLE, 1, "strategic_reserves"),
        ):
            ids = []
            for i in range(count):
                key = f"model-{len(self.rows):02d}"
                ids.append(key)
                x, y, facing = (2, 50, 0) if owner == A else (3, 3, 180)
                self.rows[key] = {
                    "entity_kind": "model", "model_instance_id": key, "owner_player_id": owner,
                    "unit_instance_id": unit, "rules_unit_instance_id": unit,
                    "state": "reserves" if reserve else "placed",
                    "state_context": {"reserve_kind": reserve, "transport_unit_instance_id": None},
                    "pose": None if reserve else {
                        "position": {"x_inches": x + 1.8 * (i // 3), "y_inches": y + 1.8 * (i % 3), "z_inches": 0},
                        "facing_degrees": facing,
                    },
                    "geometry": {"support_shape": {"kind": "circle"}},
                }
            if not reserve:
                self.scouts[owner] = ids
            if owner == A:
                options.append({"option_id": unit, "label": "Unit", "payload": {
                    "unit_instance_id": unit, "component_unit_instance_ids": [unit],
                    "model_instance_ids": ids.copy(), "unit_location": "strategic_reserves" if reserve else "battlefield",
                }})
        self.request = {
            "request_id": "unit", "actor_id": A, "decision_type": "select_movement_unit",
            "is_parameterized": False, "options": options,
            "payload": {"phase": "movement", "game_id": GAME, "active_player_id": A, "battle_round": 1,
                        "source_rule_id": "gw-11e-core-rules:movement-phase:move-units-step"},
        }
        source = Path(__file__).with_name("fixtures") / game.core.PIN / "contracts/examples/projections"
        fixture = json.loads((source / "initial_setup_view_player1.json").read_bytes())
        self.zones = fixture["battlefield_view"]["authoritative"]["deployment_zones_by_id"]
        self.view = {
            "stage": "battle", "game_id": GAME, "active_player_id": A, "battle_round": 1,
            "current_battle_phase": "movement", "current_setup_step": None, "pending_proposal": None,
            "battlefield_view": {"authoritative": {"models_by_id": self.rows, "deployment_zones_by_id": self.zones}},
            "pending_decision": self.request,
        }

    def select(self):
        self.request["payload"]["unit_instance_id"] = game.SQUAD
        self.request.update(request_id="action", decision_type="select_movement_action", options=[
            {"option_id": action, "label": action, "payload": {
                "unit_instance_id": game.SQUAD, "movement_phase_action": action, **details,
            }} for action, details in (
                ("advance", {"movement_mode": "advance"}), ("normal_move", {"movement_mode": "normal"}),
                ("remain_stationary", {"movement_inches": 0, "model_movements": [], "witness": None}),
            )
        ])

    def test_only_three_exact_unit_choices_with_matching_members(self):
        options = self.request["options"]
        for changes in ({"actor_id": B}, {"is_parameterized": True}, {"options": options[:2]},
                        {"options": options + options[:1]}, {"request_id": ""}):
            with patch.dict(self.request, changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, self.scouts)
        for index, changes in (
            (0, {"unit_instance_id": game.DEEP}), (0, {"component_unit_instance_ids": [game.SQUAD, game.DEEP]}),
            (0, {"model_instance_ids": self.scouts[B]}), (0, {"model_instance_ids": ["model-00"] * 5}),
            (1, {"unit_location": "deep_strike"}), (2, {"unit_location": "battlefield"}),
            (2, {"transport_unit_instance_id": game.SQUAD}),
        ):
            with patch.dict(options[index]["payload"], changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, self.scouts)

    def test_canonical_inventory_requires_exact_owners_poses_and_reserves(self):
        for key, changes in (
            ("model-00", {"pose": self.rows["model-05"]["pose"]}), ("model-05", {"owner_player_id": A}),
            ("model-10", {"split_origin": {}}), ("model-11", {"rules_unit_instance_id": game.SQUAD}),
            ("model-12", {"pose": self.rows["model-00"]["pose"]}), ("model-13", {"state": "embarked"}),
        ):
            with patch.dict(self.rows[key], changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, self.scouts)

    def test_only_squad_follow_up_with_three_exact_actions(self):
        self.select()
        options = self.request["options"]
        for target, changes in (
            (self.view, {"pending_proposal": {}}), (self.view, {"battle_round": True}),
            (self.request, {"actor_id": B}), (self.request, {"options": options[1:]}),
            (self.request["payload"], {"unit_instance_id": game.DEEP}),
            (options[0]["payload"], {"unit_instance_id": game.VEHICLE}),
            (options[1]["payload"], {"movement_mode": "advance"}),
            (options[2]["payload"], {"movement_inches": False}),
        ):
            with patch.dict(target, changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, None)

    def test_zone_membership_and_boundaries_in_both_steps(self):
        first, second = self.zones.values()
        shape = first["shape"]
        for scouts in (self.scouts, None):
            if scouts is None:
                self.select()
            game.board_digest(self.view, scouts)
            for row, changes in (
                (self.view["battlefield_view"]["authoritative"], {"deployment_zones_by_id": {}}),
                (first, {"owner_player_id": second["owner_player_id"]}),
                (second, {"deployment_zone_id": first["deployment_zone_id"]}),
                (shape, {"circle_cutouts": [{}]}), (shape, {"polygon_cutouts": [[]]}),
                (shape["polygons"][0][0], {"x_inches": False}),
                (second["shape"]["polygons"][0][2], {"y_inches": 17.5}),
            ):
                with patch.dict(row, changes), self.assertRaisesRegex(SystemExit, "deployment zone"):
                    game.board_digest(self.view, scouts)

    def test_each_model_is_bound_across_the_choice(self):
        before = game.board_digest(self.view, self.scouts)
        self.select()
        self.assertEqual(before, game.board_digest(self.view, None))
        for row in self.rows.values():
            with patch.dict(row, geometry={}):
                self.assertNotEqual(before, game.board_digest(self.view, None))

    def test_receipt_is_private_and_verification_reads_only_each_viewer(self):
        def metadata(actor, path):
            return {
                "schema_version": "session-metadata-v47-contract", "server_contract_version": "49.3.0",
                "engine_build_id": game.core.BUILD, "visibility": {"role": "player", "player_id": actor},
                "session_state": "active", "game_id": GAME, "session_id": SESSION,
                "session_revision": 39 if actor == A else 23, "projection_state_hash": "a" * 64,
            }

        def projection(session, actor):
            view = deepcopy(self.view)
            view["projection_state_hash"] = "a" * 64
            if actor == B:
                view["battlefield_view"]["authoritative"]["models_by_id"]["model-00"]["geometry"]["other"] = True
            return (39 if actor == A else 23), view

        fake = SimpleNamespace(environ={key: "test" for key in game.core.TOKENS.values()})
        with (
            TemporaryDirectory() as directory,
            patch.object(game.core, "LOCAL", Path(directory).resolve()),
            patch.dict(game.main.__globals__, os=fake),
            patch.object(game.setup, "prepare", return_value={"session_id": SESSION, "scouts": self.scouts}) as prepare,
            patch.object(game.core, "request", side_effect=metadata) as read,
            patch.object(game.core, "projection", side_effect=projection) as project,
            patch("builtins.print") as output,
        ):
            with patch("sys.argv", ["prepare"]):
                game.main()
            prepare.assert_called_once_with(prefix="p3focus-", steps=game.normal.STEPS)
            path = output.call_args.args[0]
            saved = json.loads(path.read_bytes())
            self.assertEqual(set(saved), {"session_id", "baseline"})
            self.assertNotEqual(saved["baseline"][A], saved["baseline"][B])
            del fake.environ[game.core.TOKENS[game.core.ADMIN]]
            self.select()
            with patch("sys.argv", ["prepare", "--verify", str(path)]):
                game.main()
                prepare.assert_called_once()
                self.assertEqual(read.call_args_list, [call(actor, f"/sessions/{SESSION}") for actor in (A, B)] * 2)
                self.assertEqual(project.call_args_list, [call(SESSION, actor) for actor in (A, B)] * 2)
                saved["baseline"][B] = saved["baseline"][A]
                path.write_text(json.dumps(saved), encoding="utf-8")
                with self.assertRaisesRegex(SystemExit, "model changed"):
                    game.main()
                saved["session_id"] = "session-p4n-" + "0" * 32
                path.write_text(json.dumps(saved), encoding="utf-8")
                read.reset_mock()
                with self.assertRaisesRegex(SystemExit, "invalid session"):
                    game.main()
                read.assert_not_called()
