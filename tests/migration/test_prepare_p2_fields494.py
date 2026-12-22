"""Synthetic player views and scoped histories against the checked Layout C reference. No host."""

import io
import json
import os
import runpy
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p2_fields494.py")))
base = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p2_warlord494.py")))
A, B = PLAYERS = base.PLAYERS
VARIABLE = "WH_P2FIELDS494_DISPOSABLE_SESSION"


def fixture(viewer):
    # The two secret decisions in each viewer's history are unchanged. Replace
    # the first public deployment offer and remove every later event.
    data = base.fixture(viewer)
    last = next(i for i, event in enumerate(data.events)
                if event["event_type"] == "decision_requested" and event["payload"]["decision_type"] == "select_deployment_unit")
    del data.events[last + 1:]
    config = json.loads(check.TEMPLATE.read_bytes())["config"]
    mission = config["mission_setup"]
    opening = data.before[1]["projection"]
    opening["mission_setup"] = mission
    opening["public_army_rosters"] = config["army_muster_requests"]
    board = opening["battlefield_view"]
    board.update(coordinate_space="battlefield_inches_right_handed_z_up",
                 bounds=dict(min_x_inches=0, min_y_inches=0, min_z_inches=0, max_x_inches=44, max_y_inches=60))
    terrain, objectives = {}, {}
    for row in mission["terrain_features"]:
        key = row["feature_id"]
        terrain[key] = dict(terrain_feature_id=key, terrain_feature_kind=row["feature_kind"],
                            footprint=dict(kind="polygon", vertices=deepcopy(row["rules_footprint_polygon"][::-1])))
    for row in mission["objective_markers"]:
        key = row["objective_marker_id"]
        objectives[key] = dict(objective_id=key, objective_role=row["objective_role"],
                               position={k: row[k] for k in ("x_inches", "y_inches", "z_inches")})
    board["authoritative"].update(terrain_features_by_id=terrain, objectives_by_id=objectives)
    data.after = deepcopy(data.before)
    for row in opening["public_army_rosters"]:
        if row["player_id"] != viewer:
            row.update(attachment_declarations=None, dedicated_transport_manifests=None)
    meta, envelope = data.after
    data.view = view = envelope["projection"]
    for player, model in base.MODELS.items():
        view["battlefield_view"]["authoritative"]["models_by_id"][model]["rules_unit_instance_id"] = base.UNITS[player]
    unit = base.UNITS[B]
    zone, = (row for row in mission["deployment_zones"] if row["player_id"] == B)
    common = dict(game_id=base.GAME, player_id=B, setup_step="deploy_armies", ruleset_descriptor_hash=base.check.RULESET,
                  terrain_layout_id=mission["terrain_layout_id"], deployment_map_id=mission["deployment_map_id"],
                  mission_pack_id=mission["mission_pack_id"], deployment_zone_ids=[zone["deployment_zone_id"]])
    payload = dict(common, submission_kind="select_deployment_unit", unit_instance_id=unit,
                   component_unit_instance_ids=[unit], model_instance_ids=[base.MODELS[B]], is_attached_rules_unit=False)
    req = data.events[-1]["payload"]
    req.update(payload=dict(common, deployment_order_policy="defender_first_alternating", deployment_zones=[zone]),
               options=[dict(option_id="deploy:" + unit, label="Deploy " + unit, payload=payload)])
    revision = data.events[-1]["sequence_number"]
    data.delta.update(to_revision=revision, next_cursor=f"end-{viewer}")
    for row in data.after:
        row.update(session_revision=revision, event_cursor=data.delta["next_cursor"],
                   projection_state_hash=data.delta["projection_state_hash"])
    meta["lifecycle_status"].update(actor_id=B, decision_type="select_deployment_unit", pending_request_id=req["request_id"])
    view.update(projection_state_hash=meta["projection_state_hash"], current_setup_step="deploy_armies",
                pending_decision=dict(deepcopy(req), schema_version="decision-request-view-v6-viewer-identities",
                                      is_parameterized=False, interaction={}),
                public_secondary_mission_choices=[dict(c, selected=True, hidden=False) for c in base.fresh.CHOICES])
    return data


class FieldsTests(unittest.TestCase):
    def setUp(self):
        self.games = {p: fixture(p) for p in PLAYERS}
        directory = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = directory / ("p2fields494-" + "a" * 32 + ".json")
        self.enterContext(patch.dict(check.warlords.main.__globals__, LOCAL=directory))
        env = {check.warlords.fresh.TOKENS[p]: "test-" + p for p in PLAYERS}
        env[VARIABLE] = base.SESSION
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.http = self.enterContext(patch.object(check.warlords.http.client, "HTTPConnection"))
        self.output = self.enterContext(redirect_stdout(io.StringIO()))

    def mode(self, flag):
        expected, replies = [], []
        for player, game in self.games.items():
            path = "/sessions/" + base.SESSION
            replies.extend(game.before if flag == "--prepare" else game.after)
            expected.extend([(player, path), (player, path + "/projection")])
            if flag == "--verify":
                replies.append(game.delta)
                expected.append((player, path + "/events?cursor=" + game.before[0]["event_cursor"] + "&limit=500"))
        self.http.reset_mock()
        connection = self.http.return_value
        response = connection.getresponse.return_value
        response.status = 200
        response.read.side_effect = [json.dumps(reply).encode() for reply in replies]
        check.run([flag, str(self.path)])
        for opened, sent, (player, path) in zip(self.http.call_args_list, connection.request.call_args_list,
                                               expected, strict=True):
            self.assertEqual(opened.args, ("127.0.0.1", 19159))
            self.assertEqual(sent.args, ("GET", path))
            self.assertEqual(sent.kwargs, dict(headers={"Authorization": "Bearer test-" + player}))

    def test_get_only_roundtrip_with_private_receipt(self):
        self.mode("--prepare")
        saved = self.path.read_text()
        self.assertEqual(json.loads(saved)["session_id"], base.SESSION)
        del os.environ[VARIABLE]
        self.mode("--verify")
        self.assertEqual(saved, self.path.read_text())
        self.assertNotIn(base.SESSION, self.output.getvalue())
        for value in ("test-player", "fulgrim", "seed", "decision_recorded"):
            self.assertNotIn(value, saved + self.output.getvalue())

    def test_mismatched_receipt_and_session_rejected_before_get(self):
        with self.assertRaises(SystemExit):
            check.run(["--prepare", str(self.path.with_name("p2warlord494-" + "a" * 32 + ".json"))])
        self.http.assert_not_called()
        self.mode("--prepare")
        os.environ[VARIABLE] = "session-unreal-live-" + "a" * 32
        with self.assertRaises(SystemExit):
            self.mode("--verify")
        self.http.assert_not_called()

    def test_opening_must_be_layout_c_and_hide_secret_choices(self):
        for viewer, game in self.games.items():
            view = game.before[1]["projection"]
            board = view["battlefield_view"]["authoritative"]
            other = next(r for r in view["public_army_rosters"] if r["player_id"] != viewer)
            marker = next(iter(board["objectives_by_id"].values()))
            feature = next(iter(board["terrain_features_by_id"].values()))
            for row, key, bad in (
                (view["mission_setup"], "terrain_layout_id", base.MISSION["terrain_layout_id"]),
                (view["mission_setup"], "defender_battlefield_edge", "south"),
                (marker["position"], "x_inches", 0), (feature["footprint"], "vertices", []),
                (other, "attachment_declarations", []), (other["unit_points"][0], "points", 314),
                (view["pending_decision"], "options", [dict(option_id="wrong")]),
            ):
                with self.subTest(player=viewer, field=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                    self.mode("--prepare")
                self.assertFalse(self.path.exists())

    def test_stop_before_selecting_or_placing_any_model(self):
        self.mode("--prepare")
        for viewer, game in self.games.items():
            req = game.view["pending_decision"]
            option = req["options"][0]
            model = game.view["battlefield_view"]["authoritative"]["models_by_id"][base.MODELS[B]]
            missions, reserve = (e["payload"] for e in game.events if e["event_type"] == "decision_recorded")
            automatic = next(e for e in game.events if e["event_type"] == "setup_step_completed")
            for row, key, bad in (
                (req, "actor_id", A), (req, "decision_type", "submit_deployment_placement"),
                (req["payload"], "terrain_layout_id", base.MISSION["terrain_layout_id"]),
                (option["payload"], "model_instance_ids", [base.MODELS[A]]),
                (model, "pose", {}), (model, "state", "placed"),
                (game.view["public_secondary_mission_choices"][1], "mode", "tactical"),
                (game.view["public_army_rosters"][0], "attachment_declarations", None),
                (missions["result"], "selected_option_id", "tactical"),
                (reserve["result"]["payload"], "reserve_kind", "deep_strike"),
                (game.delta, "has_more", True), (game.delta, "supplied_cursor", "wrong"),
                (game.events[-1]["payload"], "request_id", "wrong"),
                (automatic, "event_type", "deployment_unit_selected"), (automatic, "event_type", "deployment_unit_placed"),
            ):
                with self.subTest(player=viewer, field=key), patch.dict(row, {key: bad}), self.assertRaises(SystemExit):
                    self.mode("--verify")


if __name__ == "__main__":
    unittest.main()
