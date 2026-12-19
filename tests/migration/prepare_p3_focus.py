"""Prepare A's first Movement unit choice on dedicated Core 49.3.0 at 127.0.0.1:19159.

Print only a private receipt path. After A chooses the placed squad once,
--verify reads both players' projections without submitting an action.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

# Isolated Python (-I) excludes the script directory from sys.path.
normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_normal.py"))))
core, setup = normal.core, normal.scout.setup
A, B = core.A, core.B
SQUAD = setup.UNITS[A]
DEEP, VEHICLE = normal.RESERVES
ACTION_DETAILS = {
    "remain_stationary": {"movement_inches": 0, "model_movements": [], "witness": None},
    "normal_move": {"movement_mode": "normal"},
    "advance": {"movement_mode": "advance"},
}


def require(condition, message):
    if not condition:
        raise SystemExit(f"P3 Movement focus failed — {message}")


def unit_options(view, scouts):
    # Check all ten issued scout IDs and their exact initial poses, plus four unplaced reserves.
    normal.check_board(view, scouts, after=False, picked=False)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    kinds = {DEEP: "deep_strike", VEHICLE: "strategic_reserves"}
    require(all(
        isinstance(key, str) and key.strip() and row["entity_kind"] == "model"
        and row["rules_unit_instance_id"] == row["unit_instance_id"] and "split_origin" not in row
        and row["state_context"] == {
            "transport_unit_instance_id": None, "reserve_kind": kinds.get(row["unit_instance_id"]),
        } for key, row in rows.items()
    ), "unexpected unit or reserve context")
    options = {}
    for unit, count in ((SQUAD, 5), (DEEP, 3), (VEHICLE, 1)):
        models = sorted(key for key, row in rows.items()
                        if row["owner_player_id"] == A and row["unit_instance_id"] == unit)
        require(len(models) == count, "wrong unit membership")
        options[unit] = {
            "unit_instance_id": unit, "component_unit_instance_ids": [unit],
            "model_instance_ids": models,
            "unit_location": "battlefield" if unit == SQUAD else "strategic_reserves",
        }
    return options


def check_zones(zones):
    # The focus fixture uses the two ordinary full-width layout-3 zones.
    require(type(zones) is dict and len(zones) == 2, "expected both deployment zones")
    for owner, side, low, high in ((A, "attacker", 42, 60), (B, "defender", 0, 18)):
        key = "take-and-hold-vs-purge-the-foe-layout-3-" + side
        zone = zones.get(key)
        require(isinstance(zone, dict) and zone.get("deployment_zone_id") == key
                and zone.get("owner_player_id") == owner and zone.get("entity_kind") == "deployment_zone",
                "wrong deployment zone identity")
        shape = zone["shape"]
        require(shape["circle_cutouts"] == shape["polygon_cutouts"] == []
                and len(shape["polygons"]) == 1 and len(shape["polygons"][0]) == 4, "wrong deployment zone shape")
        corners = [(point["x_inches"], point["y_inches"]) for point in shape["polygons"][0]]
        require(all(type(v) in (int, float) for corner in corners for v in corner)
                and corners == [(0, low), (44, low), (44, high), (0, high)], "wrong deployment zone vertices")


def board_digest(view, scouts):
    require(view["stage"] == "battle" and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_setup_step"] is None and view["current_battle_phase"] == "movement"
            and view["active_player_id"] == A, "expected A's first Movement phase")
    payload = {
        "game_id": view["game_id"], "battle_round": 1, "phase": "movement", "active_player_id": A,
        "source_rule_id": "gw-11e-core-rules:movement-phase:move-units-step",
    }
    if scouts is None:
        decision = "select_movement_action"
        payload["unit_instance_id"] = SQUAD
        expected = {
            action: {"movement_phase_action": action, "unit_instance_id": SQUAD, **details}
            for action, details in ACTION_DETAILS.items()
        }
    else:
        decision = "select_movement_unit"
        expected = unit_options(view, scouts)
    request = view["pending_decision"]
    require(view["pending_proposal"] is None and request["decision_type"] == decision
            and request["actor_id"] == A and request["is_parameterized"] is False
            and isinstance(request["request_id"], str) and request["request_id"].strip()
            and type(request["payload"]["battle_round"]) is int and request["payload"] == payload,
            "wrong Movement request")
    options = request["options"]
    require(sorted(o["option_id"] for o in options) == sorted(expected)
            and all(isinstance(o["label"], str) and o["label"].strip()
                    and o["payload"] == expected[o["option_id"]] for o in options),
            "wrong Movement options")
    if scouts is None:
        stationary = next(o for o in options if o["option_id"] == "remain_stationary")
        require(type(stationary["payload"]["movement_inches"]) is int, "invalid stationary distance")
    board = view["battlefield_view"]["authoritative"]
    check_zones(board.get("deployment_zones_by_id"))
    inventory = {key: board[key] for key in ("models_by_id", "deployment_zones_by_id")}
    return hashlib.sha256(json.dumps(inventory, sort_keys=True, allow_nan=False).encode()).hexdigest()


def snapshot(session, scouts=None):
    require(re.fullmatch(r"session-p3focus-[0-9a-f]{32}", session), "invalid session")
    baseline = {}
    for actor in (A, B):
        metadata = core.request(actor, f"/sessions/{session}")
        core.check_metadata(metadata, session, actor)
        revision, view = core.projection(session, actor)
        require(metadata["session_state"] == "active" and type(revision) is int and revision >= 0
                and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
                and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and metadata["game_id"] == view["game_id"] == session.removeprefix("session-"),
                "inconsistent projection")
        baseline[actor] = board_digest(view, scouts)
    return baseline


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", type=Path, help="Read-only check against a private preparation receipt")
    path = parser.parse_args().verify
    for actor in ((A, B) if path else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    local = core.LOCAL
    require(local.resolve() == local and local.is_dir(), "unexpected private output directory")
    if path:
        require(re.fullmatch(r"p3focus-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Movement focus receipt")
        saved = json.loads(path.read_bytes())
        require(snapshot(saved["session_id"]) == saved["baseline"], "a projected model changed or deployment zones drifted")
        print("PASS — both views show the original zones, all fourteen models unchanged and A's three movement actions")
        return
    prepared = setup.prepare(prefix="p3focus-", steps=normal.STEPS)
    session = prepared["session_id"]
    saved = {"session_id": session, "baseline": snapshot(session, prepared["scouts"])}
    path = local / f"p3focus-{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P3 Movement focus failed — {type(error).__name__}") from None
