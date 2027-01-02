"""Shared player-only history readers and setup fixtures for fresh matches."""

import argparse
import hashlib
import http.client
import json
import os
from pathlib import Path
from urllib.parse import urlencode

LOCAL = Path(__file__).resolve().parents[2] / ".local"
SESSION = r"session-unreal-live-[a-fA-F0-9]{32}"
SHA = r"[0-9a-f]{64}"
A, B = PLAYERS = ("player-a", "player-b")
TOKENS = {A: "WH_CORE_PLAYER_TOKEN", B: "WH_CORE_PLAYER_B_TOKEN"}
ARMY = {A: "army-alpha", B: "army-beta"}
SCOUT = {p: ARMY[p] + ":scout-redeploy-unit" for p in PLAYERS}
DEEP, STRATEGIC = "army-alpha:deep-strike-unit", "army-alpha:strategic-reserve-unit"
RESERVES = {DEEP: "deep_strike", STRATEGIC: "strategic_reserves"}
FIXED = "fixed:assassination:bring_it_down"
MISSIONS = "select_secondary_missions"
SUBMIT = "submit_parameterized_payload"
PLACE = "submit_deployment_placement"
UNIT = "select_movement_unit"
MOVE = "submit_movement_proposal"
NORMAL = "normal_move"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 fresh match failed - {reason}")


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, allow_nan=False).encode()).hexdigest()


def matches(value, target):
    # JSON integer and floating-point poses are equivalent. Booleans are never coordinates.
    if isinstance(target, dict):
        return isinstance(value, dict) and value.keys() == target.keys() and all(
            matches(value[k], v) for k, v in target.items())
    if isinstance(target, list):
        return isinstance(value, list) and len(value) == len(target) and all(
            matches(a, b) for a, b in zip(value, target))
    if type(target) in (float, int):
        return type(value) in (int, float) and value == target
    return type(value) is type(target) and value == target


def get(player, path):
    connection = http.client.HTTPConnection("127.0.0.1", 19159, timeout=30)
    try:
        token = os.environ[TOKENS[player]]
        connection.request("GET", path, headers={"Authorization": "Bearer " + token})
        response = connection.getresponse()
        require(response.status == 200, f"HTTP {response.status}")
        body = response.read(8 * 1024 * 1024 + 1)
        require(len(body) <= 8 * 1024 * 1024, "oversized reply")
        return json.loads(body)
    finally:
        connection.close()


def pose(actor, i, moved=False, projected=False):
    x = (3 if actor == B else 6 if moved else 2) + 1.8 * (i // 3)
    y = (3 if actor == B else 50) + 1.8 * (i % 3)
    angle = 180 if actor == B else 0
    if projected:
        return dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=angle)
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle))


def initial_roster(view):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    units = {unit: [] for unit in (*SCOUT.values(), DEEP, STRATEGIC)}
    for model, row in rows.items():
        unit = row["unit_instance_id"]
        actor = B if unit == SCOUT[B] else A
        # Opposing formation membership stays private until Core reveals it.
        # The physical roster remains comparable across viewers and phases.
        expected_rules_unit = unit if actor == view["viewer_player_id"] else None
        require(model.strip() and row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["rules_unit_instance_id"] == expected_rules_unit and row["owner_player_id"] == actor
                and unit in units,
                "unexpected model identity")
        units[unit].append(model)
        require(row["state"] == "undeployed" and row["pose"] is None
                and row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None),
                "unexpected placement or reserve")
    require([len(ids) for ids in units.values()] == [5, 5, 3, 1], "wrong model inventory")
    for ids in units.values():
        ids.sort()
    return units


def decision(request):
    return {k: request[k] for k in ("actor_id", "decision_type", "request_id", "options", "payload")}


def history(session, viewer, old, current, view):
    query = urlencode(dict(cursor=old["cursor"], limit=500))
    delta = get(viewer, f"/sessions/{session}/events?{query}")
    events = delta["events"]
    require(delta["schema_version"] == "event-delta-v6-viewer-identities" and delta["session_id"] == session
            and delta["visibility_role"] == "player" and delta["game_id"] == view["game_id"]
            and delta["supplied_cursor"] == old["cursor"] and delta["next_cursor"].strip()
            and type(delta["from_revision"]) is int and delta["from_revision"] == old["revision"]
            and type(delta["to_revision"]) is int and delta["to_revision"] == current["revision"]
            and delta["projection_state_hash"] == view["projection_state_hash"]
            and delta["resync_required"] is delta["has_more"] is False and delta["resync_reason"] is None
            and isinstance(events, list) and len(events) == current["revision"] - old["revision"]
            and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, old["revision"] + 1)), "incomplete or stale player history")
    return events


def steps(viewer):
    # Neither player's history includes the other player's secret decisions.
    yield viewer, MISSIONS, FIXED
    if viewer == A:
        yield A, "select_reserve_declaration", "declare_strategic_reserves:" + STRATEGIC
        yield A, "select_reserve_declaration", "declare_deep_strike:" + DEEP
    for actor in (B, A):
        yield actor, "select_deployment_unit", "deploy:" + SCOUT[actor]
        yield actor, PLACE, SUBMIT
    for actor in PLAYERS:
        yield actor, "select_redeploy_unit", "complete_redeploys"
    for actor in PLAYERS:
        yield actor, "select_prebattle_action", "complete_prebattle_actions"
    yield A, UNIT, SCOUT[A]
    yield A, "select_movement_action", NORMAL
    yield A, MOVE, SUBMIT


class PrivateParser(argparse.ArgumentParser):
    def error(self, message):
        raise SystemExit("Expected --prepare or --verify and a private receipt path.")
