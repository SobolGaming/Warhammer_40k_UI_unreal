"""Offline controls for the rectangular inspection helper. No Core process."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p3_rect.py"))))
A, B = game.A, game.B
GAME = "p3rect-" + "0" * 32
SESSION = "session-" + GAME
SCHEMA = "decision-request-view-v6-viewer-identities"
UNITS = {A: "vehicles-a:khorne-lord-of-skulls", B: "vehicles-b:khorne-lord-of-skulls"}
MODELS = {owner: unit + ":000002642:khorne-lord-of-skulls:001" for owner, unit in UNITS.items()}


def vehicle(owner):
    x, facing = (6.6, 0) if owner == A else (40, 180)
    shape = {"kind": "rectangle", "center": {"x_inches": 0, "y_inches": 0}, "rotation_degrees": 0,
             "radius_inches": None, "vertices": [], "length_inches": 7.5, "width_inches": 5.0}
    return {
        "owner_player_id": owner, "entity_kind": "model", "model_instance_id": MODELS[owner],
        "unit_instance_id": UNITS[owner], "rules_unit_instance_id": UNITS[owner],
        "state": "placed", "state_context": {"reserve_kind": None, "transport_unit_instance_id": None},
        "pose": {"position": {"x_inches": x, "y_inches": 57.4, "z_inches": 0}, "facing_degrees": facing},
        "geometry": {"support_shape": shape, "measurement_shapes": [deepcopy(shape)]},
    }


def shooting(viewer):
    context = {"game_id": GAME, "battle_round": 1, "active_player_id": A, "phase": "shooting"}
    return {
        "stage": "battle", "game_id": GAME, "viewer_player_id": viewer,
        "projection_state_hash": ("1" if viewer == A else "2") * 64,
        "current_setup_step": None, "current_battle_phase": "shooting", "battle_round": 1, "active_player_id": A,
        "battlefield_view": {"authoritative": {"models_by_id": {MODELS[p]: vehicle(p) for p in (A, B)}}},
        "pending_proposal": None,
        "pending_decision": {
            "actor_id": A, "decision_type": "select_shooting_unit", "request_id": "shooter-" + viewer,
            "schema_version": SCHEMA, "is_parameterized": False, "payload": context,
            "options": [
                {"option_id": UNITS[A], "payload": {"unit_instance_id": UNITS[A]}},
                {"option_id": "complete_shooting_phase", "payload": {
                    **context, "submission_kind": "complete_shooting_phase",
                    "phase_body_status": "shooting_phase_complete", "skipped_unit_ids": [UNITS[A]],
                }},
            ],
        },
    }


def placement(actor):
    proposal = {
        "proposal_kind": "deployment_placement", "game_id": GAME, "ruleset_descriptor_hash": "descriptor",
        "setup_step": "deploy_armies", "player_id": actor, "unit_instance_id": UNITS[actor],
        "placement_kind": "deployment", "context": {}, "request_id": "deployment-" + actor,
        "model_instance_ids": [MODELS[actor]],
    }
    request = {
        "actor_id": actor, "decision_type": "submit_deployment_placement", "request_id": proposal["request_id"],
        "schema_version": SCHEMA, "is_parameterized": True, "payload": {"proposal_request": deepcopy(proposal)},
    }
    return {"stage": "setup", "game_id": GAME, "pending_decision": request, "pending_proposal": proposal}


class RectangularInspection(unittest.TestCase):
    def setUp(self):
        self.views = {v: shooting(v) for v in (A, B)}
        self.rows = self.views[B]["battlefield_view"]["authoritative"]["models_by_id"]
        self.revisions = {A: 79, B: 45}

    def read(self, saved=None, drift=None):
        metadata = {}
        for player, view in self.views.items():
            metadata[player] = {
                "session_id": SESSION, "game_id": GAME, "session_state": "active",
                "session_revision": self.revisions[player], "projection_state_hash": view["projection_state_hash"],
                "engine_build_id": game.core.BUILD, "server_contract_version": "49.3.0",
                "schema_version": "session-metadata-v47-contract", "visibility": {"role": "player", "player_id": player},
            }
        if drift:
            metadata[B].update(drift)
        with patch.object(game.core, "request", side_effect=lambda v, path: metadata[v]) as get, \
                patch.object(game.core, "projection", side_effect=lambda s, v: (self.revisions[v], self.views[v])) as read, \
                patch.object(game.core, "command") as command:
            if saved is None:
                saved = {"session_id": SESSION, "baseline": game.snapshot(SESSION)}
            else:
                game.verify(saved)
        self.assertEqual(get.call_args_list, [call(v, f"/sessions/{SESSION}") for v in (A, B)])
        self.assertEqual(read.call_args_list, [call(SESSION, v) for v in (A, B)])
        command.assert_not_called()
        return saved

    def test_distinct_viewer_revisions_and_requests_are_preserved_without_commands(self):
        saved = self.read()
        for viewer in (A, B):
            entry = saved["baseline"][viewer]
            self.assertEqual(entry["revision"], self.revisions[viewer])
            self.assertEqual(entry["request"], "shooter-" + viewer)
            self.assertEqual(entry["hash"], self.views[viewer]["projection_state_hash"])
        self.read(saved)

    def test_prepare_submits_only_deployments_then_stops_before_shooter_selection(self):
        steps = [(B, 17, placement(B)), (A, 23, placement(A)), (A, 79, self.views[A])]
        offers = [(p, rev, view, view["pending_decision"]) for p, rev, view in steps]
        with patch.dict(game.prepare.__globals__, create=lambda **kwargs: SESSION), \
                patch.object(game.flow, "current", side_effect=offers), patch.object(game.core, "command") as command:
            self.assertEqual(game.prepare(), SESSION)
        self.assertEqual(command.call_count, 2)
        for issued, (actor, revision, view) in zip(command.call_args_list, steps[:2], strict=True):
            session, player, rev, submission, request = issued.args
            self.assertEqual((session, player, rev, request), (SESSION, actor, revision, "deployment-" + actor))
            self.assertEqual(submission["submission_kind"], "parameterized_payload")
            payload = submission["payload"]
            self.assertEqual(payload["proposal_request_id"], request)
            self.assertEqual(payload["unit_instance_id"], UNITS[actor])
            self.assertEqual(payload["model_placements"], [{
                "army_id": "vehicles-a" if actor == A else "vehicles-b", "player_id": actor,
                "unit_instance_id": UNITS[actor], "model_instance_id": MODELS[actor],
                "pose": {"position": {"x": 6.6 if actor == A else 40, "y": 57.4, "z": 0},
                         "facing": {"degrees": 0 if actor == A else 180}},
            }])

    def test_mismatched_or_repeated_deployment_cannot_be_retried(self):
        view = placement(A)
        request = view["pending_decision"]
        with patch.dict(game.prepare.__globals__, create=lambda **kwargs: SESSION), \
                patch.object(game.flow, "current", return_value=(A, 17, view, request)), \
                patch.object(game.core, "command") as command, self.assertRaises(SystemExit):
            game.prepare()
        self.assertEqual(command.call_count, 1)
        view["pending_proposal"]["model_instance_ids"] = [MODELS[B]]
        with self.assertRaises(SystemExit):
            game.deployment(A, view, request)
        request["payload"]["proposal_request"] = deepcopy(view["pending_proposal"])
        with self.assertRaises(SystemExit):
            game.deployment(A, view, request)

    def test_rejects_wrong_stage_actor_proposal_or_unit(self):
        for change in ({"current_battle_phase": "movement"}, {"active_player_id": B},
                       {"battle_round": True}, {"pending_proposal": {}}):
            with self.subTest(change=change), self.assertRaises(SystemExit):
                game.check_offer({**self.views[A], **change})
        for change in ({"actor_id": B}, {"request_id": " "}, {"decision_type": "select_shooting_type"},
                       {"is_parameterized": True}, {"options": []}):
            with self.subTest(change=change), self.assertRaises(SystemExit):
                view = deepcopy(self.views[B])
                view["pending_decision"].update(change)
                game.check_offer(view)
        for index, field, value in ((0, "unit_instance_id", UNITS[B]), (1, "skipped_unit_ids", [])):
            with self.subTest(field=field), self.assertRaises(SystemExit):
                view = deepcopy(self.views[B])
                view["pending_decision"]["options"][index]["payload"][field] = value
                game.check_offer(view)

    def test_rejects_swapped_or_additional_models(self):
        for changes in ({"model_instance_id": MODELS[A]}, {"unit_instance_id": UNITS[A]},
                        {"rules_unit_instance_id": UNITS[A]}, {"owner_player_id": A},
                        {"state": "reserves"}, {"split_origin": {}}, {"pose": None}):
            with self.subTest(changes=changes), self.assertRaises(SystemExit):
                self.rows[MODELS[B]] = {**vehicle(B), **changes}
                game.check_models(self.views[B])
        self.rows[MODELS[B]] = vehicle(B)
        self.rows["extra"] = vehicle(A)
        with self.assertRaises(SystemExit):
            game.check_models(self.views[B])

    def test_rejects_wrong_position_height_or_facing_for_either_owner(self):
        for actor in (A, B):
            for field, value in (("facing_degrees", 180 if actor == A else 0), ("facing_degrees", False),
                                 ("x_inches", 6.5), ("y_inches", 57), ("z_inches", False), ("z_inches", 1)):
                with self.subTest(actor=actor, field=field), self.assertRaises(SystemExit):
                    self.rows[MODELS[actor]] = row = vehicle(actor)
                    pose = row["pose"]
                    (pose if field == "facing_degrees" else pose["position"])[field] = value
                    game.check_models(self.views[B])
            self.rows[MODELS[actor]] = vehicle(actor)

    def test_rejects_non_centered_or_wrong_rectangles_in_either_shape(self):
        for support in (True, False):
            for field, value in (
                ("kind", "circle"), ("radius_inches", 1), ("vertices", [{"x_inches": 0, "y_inches": 0}]),
                ("length_inches", 5), ("width_inches", 7.5), ("rotation_degrees", 180), ("rotation_degrees", False),
                ("center", {"x_inches": 0.1, "y_inches": 0}), ("center", {"x_inches": 0, "y_inches": False}),
            ):
                with self.subTest(support=support, field=field), self.assertRaises(SystemExit):
                    self.rows[MODELS[A]] = row = vehicle(A)
                    geometry = row["geometry"]
                    shape = geometry["support_shape"] if support else geometry["measurement_shapes"][0]
                    shape[field] = value
                    game.check_models(self.views[B])

    def test_rejects_inconsistent_metadata_in_second_view(self):
        for change in ({"visibility": {"role": "player", "player_id": A}}, {"engine_build_id": "wrong"},
                       {"session_revision": 46}, {"projection_state_hash": "3" * 64}, {"session_state": "closed"}):
            with self.subTest(change=change), self.assertRaises(SystemExit):
                self.read(drift=change)

    def test_rejects_same_board_with_changed_request_hash_or_revision(self):
        saved = self.read()
        for viewer in (A, B):
            for key, value in (("request", "old"), ("hash", "f" * 64), ("revision", 80), ("revision", True)):
                with self.subTest(viewer=viewer, key=key), self.assertRaises(SystemExit):
                    changed = deepcopy(saved)
                    changed["baseline"][viewer][key] = value
                    self.read(changed)

    def test_unchanged_reported_hash_cannot_hide_other_view_changes(self):
        saved = self.read()
        for viewer in (A, B):
            for actor in (A, B):
                row = self.views[viewer]["battlefield_view"]["authoritative"]["models_by_id"][MODELS[actor]]
                row["geometry"]["height_inches"] = 8
                with self.subTest(viewer=viewer, actor=actor), self.assertRaises(SystemExit):
                    self.read(saved)
                del row["geometry"]["height_inches"]
        self.views[B]["pending_decision"]["options"][0]["label"] = "changed"
        with self.assertRaises(SystemExit):
            self.read(saved)

    def test_bad_session_and_missing_viewer_stop_before_http(self):
        with patch.object(game.core, "request") as get:
            with self.assertRaises(SystemExit):
                game.snapshot("session-p5sh-" + "0" * 32)
            with self.assertRaises(SystemExit):
                game.verify({"session_id": SESSION, "baseline": {A: {}}})
            get.assert_not_called()


if __name__ == "__main__":
    unittest.main()
