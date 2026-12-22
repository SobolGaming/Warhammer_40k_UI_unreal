"""Observe a separate Two Warlords game on Layout C, Core 49.4.0 at 127.0.0.1:19159.

Use --prepare before A's first choice and --verify at B's first unit selection.
Keep the absolute .local/p2fields494-<32 lowercase hex>.json receipt private.
Use WH_P2FIELDS494_DISPOSABLE_SESSION or enter the ID at the private prompt.
Only player GETs are issued. The native test checks creation and cancellation.
"""

import hashlib
import json
import runpy
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
warlords = SimpleNamespace(**runpy.run_path(str(here / "prepare_p2_warlord494.py")))
A, B = warlords.PLAYERS
require, matches, fields = warlords.require, warlords.matches, warlords.fields
LAYOUT = "purge-the-foe-vs-disruption-layout-3"
REVISION = "743670faed17002c2dfbb846c682e4aa34f8c23e"
TEMPLATE = here.parents[1] / "Content/RuntimeData/Core" / REVISION / "warlord-c-template.json"
SHA256 = "d0851df8f8f6f29b2ed2192ffae1bdf64dd8ebecdf2f4e32ccf2dfd07307b5e2"


def battlefield(view, expected):
    mission, board = view["mission_setup"], view["battlefield_view"]
    require(mission["terrain_layout_id"] == LAYOUT and matches(mission, expected)
            and board["coordinate_space"] == "battlefield_inches_right_handed_z_up"
            and matches(board["bounds"], dict(min_x_inches=0, min_y_inches=0, min_z_inches=0,
                                              max_x_inches=44, max_y_inches=60)), "wrong Layout C mission or bounds")
    entities = board["authoritative"]
    terrain, objectives = entities["terrain_features_by_id"], entities["objectives_by_id"]
    require(len(terrain) == 30 and len(objectives) == 6, "unexpected Layout C board inventory")
    for feature in expected["terrain_features"]:
        key, points = feature["feature_id"], feature["rules_footprint_polygon"]
        item = terrain[key]
        footprint = item["footprint"]
        # Core normalizes the winding in its public battlefield projection.
        vertices = footprint["vertices"]
        require(item["terrain_feature_id"] == key and item["terrain_feature_kind"] == feature["feature_kind"]
                and footprint["kind"] == "polygon" and (matches(vertices, points) or matches(vertices, points[::-1])),
                "wrong terrain on Layout C")
    for marker in expected["objective_markers"]:
        key = marker["objective_marker_id"]
        item = objectives[key]
        require(item["objective_id"] == key and item["objective_role"] == marker["objective_role"]
                and matches(item["position"], {k: marker[k] for k in ("x_inches", "y_inches", "z_inches")}),
                "wrong objective on Layout C")


def rosters(view, armies, revealed):
    rows = view["public_army_rosters"]
    require(len(rows) == 2 and {row["player_id"] for row in rows} == {A, B}, "wrong public armies")
    expected = {army["player_id"]: army for army in armies}
    for row in rows:
        player = row["player_id"]
        army = expected[player]
        public = ("army_id", "force_disposition_id", "detachment_selection", "unit_selections", "unit_points",
                  "warlord_selection", "enhancement_assignments")
        fields(row, {k: army[k] for k in public}, "wrong Fulgrim roster, points or detachments")
        visible = [] if revealed or player == view["viewer_player_id"] else None
        require(row["attachment_declarations"] == row["dedicated_transport_manifests"] == visible,
                "wrong formation disclosure")


def first_deployment(view, status):
    req, mission = view["pending_decision"], view["mission_setup"]
    require(status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "setup"
            and view["current_setup_step"] == warlords.DEPLOY and view["current_battle_phase"] is None
            and view["active_player_id"] is view["pending_proposal"] is None
            and req["schema_version"] == "decision-request-view-v6-viewer-identities"
            and req["is_parameterized"] is False and req["request_id"].strip() and req["request_id"] != "hidden-request"
            and req["actor_id"] == status["actor_id"] == B and status["pending_request_id"] == req["request_id"]
            and req["decision_type"] == status["decision_type"] == warlords.SELECT,
            "expected B's unanswered first deployment selection")
    zone, = (zone for zone in mission["deployment_zones"] if zone["player_id"] == B)
    common = dict(game_id=view["game_id"], setup_step=warlords.DEPLOY, player_id=B,
                  ruleset_descriptor_hash=warlords.RULESET, terrain_layout_id=LAYOUT,
                  deployment_map_id=mission["deployment_map_id"], mission_pack_id=mission["mission_pack_id"],
                  deployment_zone_ids=[zone["deployment_zone_id"]])
    unit, model = warlords.pledge.UNITS[B], warlords.pledge.MODELS[B]
    selection = dict(common, submission_kind=warlords.SELECT, unit_instance_id=unit, model_instance_ids=[model],
                     component_unit_instance_ids=[unit], is_attached_rules_unit=False)
    expected = dict(common, deployment_zones=[zone], deployment_order_policy="defender_first_alternating")
    require(matches(req["payload"], expected)
            and matches(req["options"], [dict(option_id="deploy:" + unit, label="Deploy " + unit, payload=selection)]),
            "wrong issued Layout C selection or deployment zone")


def snapshot(session, viewer, *, after):
    """Check Layout C before A chooses missions or at B's unanswered first deployment choice."""
    raw = TEMPLATE.read_bytes()
    require(hashlib.sha256(raw).hexdigest() == SHA256, "changed Layout C reference")
    config = json.loads(raw)["config"]
    meta, view = warlords.projection(session, viewer, battle_round=0)
    battlefield(view, config["mission_setup"])
    rosters(view, config["army_muster_requests"], revealed=after)
    warlords.board(view, placed=False, revealed=after)
    choices = [dict(choice, selected=True, hidden=False) for choice in warlords.REVEAL] if after else []
    require(matches(view["public_secondary_mission_choices"], choices), "wrong public Fixed missions")
    if after:
        first_deployment(view, meta["lifecycle_status"])
    else:
        warlords.opening(view, meta["lifecycle_status"])
    return warlords.checkpoint(meta, view), view


def run(argv=None):
    warlords.run(argv, fields_reader=snapshot)


if __name__ == "__main__":
    run()
