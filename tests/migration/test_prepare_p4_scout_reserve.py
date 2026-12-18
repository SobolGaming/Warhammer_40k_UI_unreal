"""Offline checks of the public Scout Reserve Setup verifier. No Core process."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_scout_reserve.py"))))
A, B = game.A, game.B
GAME = "p4ss-" + "0" * 32
SESSION = "session-" + GAME
SCHEMA = "decision-request-view-v6-viewer-identities"
STEP = "resolve_prebattle_actions"
RULE = "core_rules:scouts"
ACTION = "scout_reserve_setup"
TARGETS = ((6, 50), (6, 51.8), (6, 53.6), (7.8, 50), (7.8, 51.8))


def pose(x, y, facing=0):
    return {"position": {"x_inches": x, "y_inches": y, "z_inches": 0}, "facing_degrees": facing}


def choices(actor, order):
    context = {"game_id": GAME, "setup_step": STEP, "player_id": actor, "ruleset_descriptor_hash": "hash"}
    common = {**context, "submission_kind": "select_prebattle_action"}
    options = [{"option_id": "complete_prebattle_actions", "payload": {
        **common, "action_kind": "complete_prebattle_actions",
    }}]
    units = [("scout_move", game.setup.UNITS[actor], [f"{actor}-{i}" for i in range(5)])]
    if actor == A:
        units.append((ACTION, game.RESERVE, list(order)))
    for action, unit, members in units:
        options.append({"option_id": action + ":" + unit, "payload": {
            **common, "action_kind": action, "proposal_kind": action, "unit_instance_id": unit,
            "component_unit_instance_ids": [unit], "model_instance_ids": members,
            "source_rule_id": RULE, "is_attached_rules_unit": False, "scout_distance_inches": 6,
        }})
    return {
        "schema_version": SCHEMA, "actor_id": actor, "request_id": "choice" if actor == A else "next",
        "decision_type": "select_prebattle_action", "is_parameterized": False, "payload": context, "options": options,
    }


class ScoutReserveVerification(unittest.TestCase):
    def setUp(self):
        self.order = ["r2", "r3", "r0", "r4", "r1"]
        self.rows = {}
        for owner, unit, prefix, count, reserve in (
            (A, game.setup.UNITS[A], A + "-", 5, None),
            (B, game.setup.UNITS[B], B + "-", 5, None),
            (A, game.DEEP, "d", 3, "deep_strike"),
            (A, game.RESERVE, "r", 5, "strategic_reserves"),
        ):
            x, y, facing = (2, 50, 0) if owner == A else (3, 3, 180)
            for i in range(count):
                key = prefix + str(i)
                self.rows[key] = {
                    "entity_kind": "model", "model_instance_id": key, "owner_player_id": owner,
                    "unit_instance_id": unit, "rules_unit_instance_id": unit,
                    "geometry": {"support_shape": {"kind": "circle"}},
                    "state": "reserves" if reserve else "placed",
                    "state_context": {"reserve_kind": reserve, "transport_unit_instance_id": None},
                    "pose": None if reserve else pose(x + 1.8 * (i // 3), y + 1.8 * (i % 3), facing),
                }
        self.view = {
            "game_id": GAME, "viewer_player_id": A, "stage": "setup", "current_setup_step": STEP,
            "current_battle_phase": None, "battlefield_view": {"authoritative": {"models_by_id": self.rows}},
            "pending_decision": choices(A, self.order), "pending_proposal": None,
            "public_army_rosters": [{"player_id": A, "army_id": "army-alpha"}],
        }
        self.before = game.board_digest(self.view, self.order)
        self.baseline = {A: {"revision": 41, "rows": self.before, "request": "choice"}}
        self.p = {
            "decision_type": "submit_scout_reserve_setup", "request_id": "placement",
            "source_decision_request_id": "choice", "actor_id": A, "game_id": GAME, "player_id": A,
            "unit_instance_id": game.RESERVE, "component_unit_instance_ids": [game.RESERVE],
            "model_instance_ids": list(self.order), "setup_step": STEP, "ruleset_descriptor_hash": "hash",
            "proposal_kind": ACTION, "action_kind": ACTION, "placement_kind": "strategic_reserves",
            "scout_distance_inches": None, "source_rule_id": RULE,
            "context": {"is_attached_rules_unit": False, "source_rule_id": RULE, "action_kind": ACTION},
        }
        self.selected = deepcopy(self.view)
        self.selected.update(pending_proposal=self.p, pending_decision={
            "schema_version": SCHEMA, "decision_type": "submit_scout_reserve_setup",
            "request_id": "placement", "actor_id": A, "is_parameterized": True,
            "payload": {"proposal_request": deepcopy(self.p)}, "options": [{"option_id": "submit_parameterized_payload"}],
        })

    def arrive(self):
        for key, point in zip(self.order, TARGETS, strict=True):
            self.rows[key].update(state="placed", pose=pose(*point))
        self.view["pending_decision"] = choices(B, self.order)
        self.assertEqual(self.before, game.board_digest(self.view))
        game.check_choices(self.view, True)

    def test_disposable_roster_preserves_the_reserve_id_and_original_squad(self):
        config = game.creation_payload()["config"]
        a, b = config["army_muster_requests"]
        first, reserve, deep = a["unit_selections"]
        self.assertEqual([first], b["unit_selections"])
        self.assertEqual(reserve, {**first, "unit_selection_id": "strategic-reserve-unit"})
        self.assertIsNot(first["model_profile_selections"], reserve["model_profile_selections"])
        self.assertEqual(deep["datasheet_id"], "core-deep-strike-unit")
        self.assertEqual(config["reserve_unit_points"][0]["unit_instance_id"], game.RESERVE)

    def test_uses_each_issued_request_once_and_stops(self):
        with patch.object(game.core, "projection", side_effect=[(41, self.view), (49, self.selected)]), \
                patch.object(game.core, "command") as command:
            game.submit_test(SESSION, self.baseline)
        payload = {key: self.p[key] for key in (
            "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step", "player_id", "unit_instance_id",
            "action_kind", "source_rule_id", "placement_kind", "context",
        )}
        payload.update(proposal_request_id="placement", model_placements=[
            {"army_id": "army-alpha", "player_id": A, "unit_instance_id": game.RESERVE, "model_instance_id": model,
             "pose": {"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": 0}}}
            for model, (x, y) in zip(self.order, TARGETS, strict=True)
        ])
        self.assertEqual(command.call_args_list, [
            call(SESSION, A, 41, {"submission_kind": "finite_option", "option_id": game.CHOICE}, "choice"),
            call(SESSION, A, 49, {"submission_kind": "parameterized_payload", "payload": payload}, "placement"),
        ])

    def test_wrong_actor_or_stale_revision_stops_before_selection(self):
        for actor, revision in ((B, 41), (A, 42)):
            self.view["pending_decision"]["actor_id"] = actor
            with patch.object(game.core, "projection", return_value=(revision, self.view)), \
                    patch.object(game.core, "command") as command, self.assertRaises(SystemExit):
                game.submit_test(SESSION, self.baseline)
            command.assert_not_called()

    def test_mismatched_proposal_copy_or_variant_never_places(self):
        self.p["source_rule_id"] = "drift"
        with self.assertRaises(SystemExit):
            game.placement(self.selected, "choice", self.order)
        self.p["source_rule_id"] = RULE
        for key, value in (("source_decision_request_id", "stale"), ("proposal_kind", "scout_move"),
                           ("placement_kind", "redeploy"), ("actor_id", B), ("scout_distance_inches", 6),
                           ("model_instance_ids", self.order[::-1]), ("context", {})):
            with self.subTest(field=key), self.assertRaises(SystemExit):
                view = deepcopy(self.selected)
                view["pending_proposal"][key] = value
                view["pending_decision"]["payload"]["proposal_request"] = deepcopy(view["pending_proposal"])
                game.placement(view, "choice", self.order)

    def test_no_unplaced_pose_or_wrong_reserve_allowed(self):
        for key, changes in (
            ("r1", {"pose": pose(6, 50)}), ("r2", {"state": "undeployed"}), ("r0", {"owner_player_id": B}),
            ("r3", {"rules_unit_instance_id": "other"}), ("r4", {"state_context": self.rows["d0"]["state_context"]}),
            ("d1", {"state": "placed"}), ("d0", {"pose": pose(1, 2)}),
        ):
            with self.subTest(model=key, changes=changes), self.assertRaises(SystemExit):
                view = deepcopy(self.view)
                view["battlefield_view"]["authoritative"]["models_by_id"][key].update(changes)
                game.board_digest(view, self.order)
        with self.assertRaises(SystemExit):
            game.board_digest(self.view, [*self.order[:-1], "d0"])

    def test_swapped_models_or_changed_geometry_do_not_match(self):
        self.arrive()
        for key, row in self.rows.items():
            with self.subTest(model=key):
                row["geometry"]["changed"] = True
                self.assertNotEqual(self.before, game.board_digest(self.view))
                del row["geometry"]["changed"]
        first, last = self.rows["r0"], self.rows["r4"]
        first["pose"], last["pose"] = last["pose"], first["pose"]
        self.assertNotEqual(self.before, game.board_digest(self.view))

    def test_wrong_destination_facing_height_or_state(self):
        self.arrive()
        for point in (pose(7, 50), pose(6, 50, 90), pose(6, 50, False), None):
            with self.subTest(point=point), self.assertRaises(SystemExit):
                self.rows[self.order[0]]["pose"] = point
                game.board_digest(self.view)
        self.rows[self.order[0]].update(state="reserves", pose=pose(6, 50))
        with self.assertRaises(SystemExit):
            game.board_digest(self.view)

    def test_both_viewers_require_bs_two_exact_remaining_options(self):
        self.arrive()
        for viewer in (A, B):
            for change in ({"actor_id": A}, {"options": []}, {"is_parameterized": True},
                           {"options": choices(A, self.order)["options"]}, {"decision_type": "select_movement_unit"}):
                with self.subTest(viewer=viewer, change=change), self.assertRaises(SystemExit):
                    view = deepcopy(self.view)
                    view["viewer_player_id"] = viewer
                    view["pending_decision"].update(change)
                    game.check_choices(view, True)

    def test_snapshot_reads_both_separately_and_checks_the_second_baseline(self):
        def read(before=None, drift=False):
            metadata, projections = [], []
            for viewer, revision in ((A, 79), (B, 43)):
                if before:
                    revision += 6
                view = deepcopy(self.view)
                view.update(viewer_player_id=viewer, projection_state_hash=("1" if viewer == A else "2") * 64)
                view["pending_decision"]["request_id"] += viewer
                if drift and viewer == B:
                    view["battlefield_view"]["authoritative"]["models_by_id"]["d1"]["changed"] = True
                metadata.append({
                    "session_id": SESSION, "game_id": GAME, "session_state": "active", "session_revision": revision,
                    "projection_state_hash": view["projection_state_hash"], "engine_build_id": game.core.BUILD,
                    "server_contract_version": "49.3.0", "schema_version": "session-metadata-v47-contract",
                    "visibility": {"role": "player", "player_id": viewer},
                })
                projections.append((revision, view))
            with patch.object(game.core, "request", side_effect=metadata) as request, \
                    patch.object(game.core, "projection", side_effect=projections) as projection, \
                    patch.object(game.core, "command") as command:
                result = game.snapshot(SESSION, before)
            self.assertEqual(request.call_args_list, [call(v, f"/sessions/{SESSION}") for v in (A, B)])
            self.assertEqual(projection.call_args_list, [call(SESSION, v) for v in (A, B)])
            command.assert_not_called()
            return result

        baseline = read()
        self.arrive()
        result = read(baseline)
        self.assertEqual([result[actor]["revision"] for actor in (A, B)], [85, 49])
        with self.assertRaisesRegex(SystemExit, "other models changed"):
            read(baseline, drift=True)

    def test_rejects_unrelated_game_before_any_read(self):
        with patch.object(game.core, "request") as request, self.assertRaises(SystemExit):
            game.snapshot("session-p4s-" + "0" * 32)
        request.assert_not_called()


if __name__ == "__main__":
    unittest.main()
