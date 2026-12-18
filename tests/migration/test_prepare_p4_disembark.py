"""Offline controls for the disposable Tactical and Rapid Disembark verifier."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import Mock, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_disembark.py"))))
A, B = game.A, game.B
GAME = "p4ds-" + "0" * 32
SESSION = "session-" + GAME
RAPID_GAME = "p4rp-" + "1" * 32
DEEP = game.ingress.DEEP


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
        self.check_views(before)

    def check_views(self, before):
        session_id = "session-" + self.view["game_id"]
        views = {actor: dict(deepcopy(self.view), viewer_player_id=actor, projection_state_hash=digit * 64)
                 for actor, digit in ((A, "1"), (B, "2"))}
        revisions = {A: 3, B: 17}

        def read(actor, path):
            self.assertEqual(path, f"/sessions/{session_id}")
            return {
                "schema_version": "session-metadata-v47-contract", "session_id": session_id,
                "game_id": self.view["game_id"],
                "engine_build_id": game.core.BUILD, "server_contract_version": "49.3.0",
                "visibility": {"role": "player", "player_id": actor}, "session_state": "active",
                "session_revision": revisions[actor], "projection_state_hash": views[actor]["projection_state_hash"],
            }

        def projection(session, actor):
            self.assertEqual(session, session_id)
            return revisions[actor], views[actor]

        with patch.object(game.core, "request", read), patch.object(game.core, "projection", projection):
            self.assertEqual(game.snapshot(session_id, True), {A: before, B: before})
            views[B]["battlefield_view"]["authoritative"]["models_by_id"]["scout-0"]["changed"] = True
            result = game.snapshot(session_id, True)
            self.assertEqual(result[A], before)
            self.assertNotEqual(result[B], before)
            with patch.object(game.core, "projection", return_value=(4, views[A])):
                with self.assertRaisesRegex(SystemExit, "inconsistent projection"):
                    game.snapshot(session_id, True)

    def rapid(self):
        self.view["game_id"] = self.proposal["game_id"] = RAPID_GAME
        self.rows["carrier"]["pose"] = pose(5, 57)
        for i in range(3):
            key = f"deep-{i}"
            row = model(key, A, DEEP, None)
            row.update(state="reserves", state_context={"reserve_kind": "deep_strike",
                                                        "transport_unit_instance_id": None})
            self.rows[key] = row
        self.proposal["context"].update(disembark_mode="rapid_disembark", transport_movement_status="normal_move",
                                        allowed_disembark_modes=["rapid_disembark"])
        self.view["pending_decision"]["payload"]["proposal_request"] = deepcopy(self.proposal)
        return game.board_digest(self.view, False, rapid=True)

    def place_rapid(self):
        before = self.rapid()
        self.rows["passenger"] = model("passenger", A, game.PASSENGER, pose(8.5, 57))
        self.view.update(pending_proposal=None, pending_decision={
            "actor_id": A, "request_id": "next", "decision_type": "select_movement_unit",
            "is_parameterized": False, "payload": {
                "game_id": RAPID_GAME, "active_player_id": A, "battle_round": 1, "phase": "movement",
            },
            "options": [{"option_id": DEEP, "payload": {
                "unit_instance_id": DEEP, "component_unit_instance_ids": [DEEP],
                "unit_location": "strategic_reserves", "model_instance_ids": ["deep-2", "deep-1", "deep-0"],
            }}],
        })
        self.assertEqual(before, game.board_digest(self.view, True, rapid=True))
        return before

    def test_rapid_checks_both_views_and_protects_all_nine_other_rows(self):
        before = self.place_rapid()
        self.check_views(before)
        for key, row in self.rows.items():
            with self.subTest(key=key), patch.dict(row["geometry"], changed=True):
                self.assertNotEqual(before, game.board_digest(self.view, True, rapid=True))
        for key, changes in (
            ("passenger", {"pose": pose(10.5, 57)}), ("passenger", {"pose": pose(8.5, 57, 1)}),
            ("carrier", {"pose": pose(7, 57)}), ("deep-0", {"state": "placed"}),
            ("deep-1", {"pose": pose(1, 1)}), ("deep-2", {"owner_player_id": B}),
        ):
            with self.subTest(key=key), patch.dict(self.rows[key], changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, True, rapid=True)

    def test_rapid_requires_exclusive_mode_on_moved_carrier_and_fresh_matching_copies(self):
        before = self.rapid()
        self.proposal["request_id"] = "reselected"
        with self.assertRaisesRegex(SystemExit, "wrong placement offer"):
            game.board_digest(self.view, False, rapid=True)
        pending = self.view["pending_decision"]
        pending["request_id"] = "reselected"
        pending["payload"]["proposal_request"] = deepcopy(self.proposal)
        self.assertEqual(before, game.board_digest(self.view, False, rapid=True))
        for key, value in (
            ("disembark_mode", "tactical_disembark"), ("transport_movement_status", "not_moved"),
            ("allowed_disembark_modes", ["rapid_disembark", "combat_disembark"]),
            ("allowed_disembark_modes", []), ("restriction_overrides", ["special"]),
        ):
            with self.subTest(key=key), self.assertRaisesRegex(SystemExit, "wrong Rapid Disembark context"):
                view = deepcopy(self.view)
                view["pending_proposal"]["context"][key] = value
                view["pending_decision"]["payload"]["proposal_request"] = deepcopy(view["pending_proposal"])
                game.board_digest(view, False, rapid=True)

    def test_rapid_must_return_to_player_a_with_only_the_reserve_unit(self):
        self.place_rapid()
        request = self.view["pending_decision"]
        options = request["options"]
        for changes in (
            {"decision_type": "select_movement_action"}, {"actor_id": B}, {"options": []},
            {"options": options + [{"option_id": game.PASSENGER}]},
        ):
            with patch.dict(request, changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, True, rapid=True)
        for changes in ({"unit_instance_id": game.PASSENGER}, {"model_instance_ids": ["deep-0"]},
                        {"unit_location": "embarked"}):
            with patch.dict(options[0]["payload"], changes), self.assertRaises(SystemExit):
                game.board_digest(self.view, True, rapid=True)

    def test_rapid_normal_move_uses_issued_carrier_start_and_request(self):
        proposal = {
            "actor_id": A, "game_id": RAPID_GAME, "request_id": "move", "battle_round": 1,
            "decision_type": "submit_movement_proposal", "phase": "movement",
            "unit_instance_id": game.CARRIER, "proposal_kind": "normal_move", "movement_phase_action": "normal_move",
            "context": {"movement_mode": "normal", "source_selected_option_id": "normal_move"},
        }
        request = {"request_id": "move", "is_parameterized": True, "payload": {"proposal_request": proposal}}
        self.view.update(game_id=RAPID_GAME, pending_proposal=deepcopy(proposal))
        move = game.carrier_move(self.view, request)["payload"]
        self.assertEqual(move["proposal_request_id"], "move")
        self.assertEqual(move["witness"], {"model_paths": [{"model_id": "carrier", "poses": [
            {"position": {"x": x, "y": 57, "z": 0}, "facing": {"degrees": 0}} for x in (7, 5)
        ]}]})
        with patch.dict(self.rows["carrier"], pose=pose(5, 57)), self.assertRaisesRegex(SystemExit, "carrier start"):
            game.carrier_move(self.view, request)
        proposal["request_id"] = "stale"
        with self.assertRaisesRegex(SystemExit, "carrier move"):
            game.carrier_move(self.view, request)

    def test_verify_infers_mode_from_receipt_and_rejects_mixed_prefixes_before_network(self):
        with TemporaryDirectory() as directory, patch.object(game.core, "LOCAL", Path(directory).resolve()):
            path = game.core.LOCAL / ("p4rp-" + "2" * 32 + ".json")
            saved = {"session_id": "session-" + RAPID_GAME, "baseline": {A: "a", B: "b"}}
            path.write_text(json.dumps(saved), encoding="utf-8")
            fake = SimpleNamespace(environ={game.core.TOKENS[actor]: "test" for actor in (A, B)})
            with (
                patch("sys.argv", ["prepare", "--verify", str(path)]),
                patch("builtins.print") as output,
                patch.dict(game.main.__globals__, os=fake),
                patch.object(game.core, "request", side_effect=AssertionError("unexpected network")),
            ):
                snapshot = Mock(return_value=saved["baseline"])
                with patch.dict(game.main.__globals__, snapshot=snapshot):
                    game.main()
                    snapshot.assert_called_once_with(saved["session_id"], after=True)
                    self.assertIn("nine unchanged", output.call_args.args[0])
                for invalid in (SESSION, "session-p4rp-short"):
                    path.write_text(json.dumps(dict(saved, session_id=invalid)), encoding="utf-8")
                    with self.assertRaises(SystemExit):
                        game.main()
