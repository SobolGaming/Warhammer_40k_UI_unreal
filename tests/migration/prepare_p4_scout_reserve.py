"""Prepare A's Scout Reserve Setup on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare writes a fresh private receipt at the first prebattle choice. Choose
Scout Reserve Setup, then place the five models at TARGETS in issued order,
facing zero. --verify reads both players only. --submit-test performs both
commands on a separate fresh game. Never retry or resume a mutation.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parents[2] / "tests/migration"
scout = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_scout.py")))
core, setup = scout.core, scout.setup
A, B = core.A, core.B
RESERVE = "army-alpha:strategic-reserve-unit"
DEEP = "army-alpha:deep-strike-unit"
STEP = "resolve_prebattle_actions"
ACTION = "scout_reserve_setup"
CHOICE = ACTION + ":" + RESERVE
RULE = "core_rules:scouts"
TARGETS = ((6, 50), (6, 51.8), (6, 53.6), (7.8, 50), (7.8, 51.8))


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Scout Reserve Setup failed — {message}")


def creation_payload():
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    payload = json.loads(raw)
    config = payload["config"]
    a, b = config["army_muster_requests"]
    infantry, vehicle, deep = a["unit_selections"]
    require(a["player_id"] == A and b["player_id"] == B
            and infantry["datasheet_id"] == "core-intercessor-like-infantry"
            and vehicle["datasheet_id"] == "core-vehicle-monster"
            and deep["datasheet_id"] == "core-deep-strike-unit"
            and a["army_id"] + ":" + vehicle["unit_selection_id"] == RESERVE
            and [item["unit_instance_id"] for item in config["reserve_unit_points"]] == [RESERVE],
            "unexpected roster or reserve points")
    # Disposable pre-session roster only. Keep the existing reserve selection ID and points.
    replacement = deepcopy(infantry)
    replacement["unit_selection_id"] = vehicle["unit_selection_id"]
    a["unit_selections"][1] = replacement
    config.update(game_id="p4ss-" + secrets.token_hex(16), private_rng_seed=secrets.token_hex(32))
    return payload


def prepare():
    payload = creation_payload()
    game = payload["config"]["game_id"]
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    session = "session-" + game
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and created["session_revision"] == 0, "unexpected creation response")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    for actor, decision, option in scout.STEPS:
        revision, view = core.projection(session, actor)
        require(view["stage"] == "setup" and view["game_id"] == game, "wrong setup game")
        request_id = setup.check_offer(view, actor, decision, option)
        if option is None:
            proposal = view["pending_proposal"]
            require(decision == "submit_deployment_placement" and proposal["request_id"] == request_id
                    and proposal == view["pending_decision"]["payload"]["proposal_request"],
                    "mismatched initial deployment")
            submission = setup.placement(actor, proposal)
        else:
            submission = {"submission_kind": "finite_option", "option_id": option}
        core.command(session, actor, revision, submission, request_id)
    return session


def check_step(view):
    require(view["stage"] == "setup" and view["current_setup_step"] == STEP
            and view["current_battle_phase"] is None, "wrong prebattle step")
    request = view["pending_decision"]
    require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and isinstance(request["request_id"], str) and request["request_id"].strip(),
            "invalid prebattle request")
    return request


def check_choices(view, after):
    request = check_step(view)
    actor = B if after else A
    move = "scout_move:" + setup.UNITS[actor]
    expected = {move: "scout_move", "complete_prebattle_actions": "complete_prebattle_actions"}
    if not after:
        expected[CHOICE] = ACTION
    options = {item["option_id"]: item["payload"] for item in request["options"]}
    context = request["payload"]
    require(view["pending_proposal"] is None and request["actor_id"] == actor
            and request["decision_type"] == "select_prebattle_action" and request["is_parameterized"] is False
            and context["player_id"] == actor and context["game_id"] == view["game_id"] and context["setup_step"] == STEP
            and len(request["options"]) == len(expected) and sorted(options) == sorted(expected),
            "wrong prebattle choices")
    for key, item in options.items():
        require(item["game_id"] == view["game_id"] and item["player_id"] == actor and item["setup_step"] == STEP
                and item["ruleset_descriptor_hash"] == context["ruleset_descriptor_hash"]
                and item["submission_kind"] == "select_prebattle_action"
                and item["action_kind"] == expected[key], "wrong action context")
        if key == "complete_prebattle_actions":
            continue
        unit = RESERVE if key == CHOICE else setup.UNITS[actor]
        rows = view["battlefield_view"]["authoritative"]["models_by_id"]
        members = [k for k, row in rows.items() if row["owner_player_id"] == actor and row["unit_instance_id"] == unit]
        require(item["proposal_kind"] == item["action_kind"] and item["source_rule_id"] == RULE
                and item["is_attached_rules_unit"] is False and item["unit_instance_id"] == unit
                and len(members) == 5 and isinstance(item["model_instance_ids"], list)
                and sorted(item["model_instance_ids"]) == sorted(members)
                and item["component_unit_instance_ids"] == [unit], "wrong offered unit")
    return options


def position(row, facing):
    require(row["state"] == "placed" and row["pose"] is not None, "expected placed scout")
    pose = row["pose"]
    point = pose["position"]
    values = point["x_inches"], point["y_inches"], point["z_inches"], pose["facing_degrees"]
    require(all(type(n) in (int, float) for n in values) and values[2:] == (0, facing), "wrong height or facing")
    return values[:2]


def board_digest(view, ordered=None):
    """Bind issued order to destinations and preserve every other field in this viewer."""
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 18 and all(
        isinstance(key, str) and key.strip() and row["model_instance_id"] == key and row["entity_kind"] == "model"
        and row["rules_unit_instance_id"] == row["unit_instance_id"] and "split_origin" not in row
        and row["geometry"]["support_shape"]["kind"] == "circle" for key, row in rows.items()),
        "unexpected model inventory")
    groups = {}
    for owner, unit, count, kind in (
        (A, setup.UNITS[A], 5, None), (B, setup.UNITS[B], 5, None),
        (A, RESERVE, 5, "strategic_reserves"), (A, DEEP, 3, "deep_strike"),
    ):
        group = {key: row for key, row in rows.items()
                 if row["owner_player_id"] == owner and row["unit_instance_id"] == unit}
        require(len(group) == count and all(row["state_context"] == {
            "reserve_kind": kind, "transport_unit_instance_id": None,
        } for row in group.values()), "wrong owner, reserve kind or membership")
        groups[unit] = group
        if kind is None:
            x, y, facing = (2, 50, 0) if owner == A else (3, 3, 180)
            require({position(row, facing) for row in group.values()}
                    == {(x + 1.8 * (i // 3), y + 1.8 * (i % 3)) for i in range(5)}, "wrong deployed scouts")
        elif unit == DEEP or ordered is not None:
            require(all(row["state"] == "reserves" and row["pose"] is None for row in group.values()),
                    "expected unplaced reserves")

    arrivals = groups[RESERVE]
    if ordered is None:
        at = {position(row, 0): key for key, row in arrivals.items()}
        require(set(at) == set(TARGETS), "wrong arrival positions")
        ordered = [at[point] for point in TARGETS]
    require(isinstance(ordered, list) and sorted(ordered) == sorted(arrivals), "wrong Scout Reserve membership")
    stable = dict(rows)
    for key, row in arrivals.items():
        stable[key] = {field: value for field, value in row.items() if field not in ("state", "pose")}
    return hashlib.sha256(json.dumps([ordered, stable], allow_nan=False, sort_keys=True).encode()).hexdigest()


def snapshot(session, before=None):
    require(re.fullmatch(r"session-p4ss-[0-9a-f]{32}", session), "invalid session")
    result = {}
    for viewer in (A, B):
        metadata = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(metadata, session, viewer)
        revision, view = core.projection(session, viewer)
        require(metadata["session_state"] == "active" and type(revision) is int and revision >= 0
                and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
                and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and metadata["game_id"] == view["game_id"] == session.removeprefix("session-"),
                "inconsistent projection")
        options = check_choices(view, before is not None)
        order = None if before is not None else options[CHOICE]["model_instance_ids"]
        digest = board_digest(view, order)
        request = view["pending_decision"]["request_id"]
        if before is not None:
            original = before[viewer]
            require(digest == original["rows"] and revision > original["revision"] and request != original["request"],
                    "issued order, geometry or other models changed, or no progress")
        result[viewer] = {"rows": digest, "request": request, "revision": revision}
    return result


def placement(view, source, ordered):
    request = check_step(view)
    p = view["pending_proposal"]
    require(request["actor_id"] == p["actor_id"] == p["player_id"] == A
            and request["decision_type"] == p["decision_type"] == "submit_scout_reserve_setup"
            and request["is_parameterized"] is True and request["payload"] == {"proposal_request": p}
            and [o["option_id"] for o in request["options"]] == ["submit_parameterized_payload"]
            and p["request_id"] == request["request_id"] != source and p["source_decision_request_id"] == source
            and p["game_id"] == view["game_id"] and p["setup_step"] == STEP
            and p["action_kind"] == p["proposal_kind"] == ACTION and p["source_rule_id"] == RULE
            and p["context"] == {"is_attached_rules_unit": False, "source_rule_id": RULE, "action_kind": ACTION}
            and p["unit_instance_id"] == RESERVE and p["component_unit_instance_ids"] == [RESERVE]
            and p["model_instance_ids"] == ordered and p["placement_kind"] == "strategic_reserves"
            and p["scout_distance_inches"] is None, "mismatched Scout Reserve proposal")
    army, = (r["army_id"] for r in view["public_army_rosters"] if r["player_id"] == A)
    payload = {key: p[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step", "player_id", "unit_instance_id",
        "action_kind", "source_rule_id", "placement_kind", "context",
    )}
    payload["proposal_request_id"] = p["request_id"]
    payload["model_placements"] = [
        {"army_id": army, "player_id": A, "unit_instance_id": p["unit_instance_id"], "model_instance_id": model,
         "pose": {"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": 0}}}
        for model, (x, y) in zip(ordered, TARGETS, strict=True)
    ]
    return {"submission_kind": "parameterized_payload", "payload": payload}


def submit_test(session, baseline):
    revision, view = core.projection(session, A)
    ordered = check_choices(view, False)[CHOICE]["model_instance_ids"]
    source = view["pending_decision"]["request_id"]
    game = session.removeprefix("session-")
    require(view["game_id"] == game and baseline[A] == {
        "rows": board_digest(view, ordered), "request": source, "revision": revision,
    }, "stale Scout choice")
    ruleset = view["pending_decision"]["payload"]["ruleset_descriptor_hash"]
    core.command(session, A, revision, {"submission_kind": "finite_option", "option_id": CHOICE}, source)
    revision, view = core.projection(session, A)
    require(view["game_id"] == game and view["pending_proposal"]["ruleset_descriptor_hash"] == ruleset
            and board_digest(view, ordered) == baseline[A]["rows"], "board or ruleset changed at selection")
    core.command(session, A, revision, placement(view, source, ordered), view["pending_decision"]["request_id"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    mode.add_argument("--submit-test", action="store_true")
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    if path:
        require(re.fullmatch(r"p4ss-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
                and path.resolve() == core.LOCAL / path.name, "expected private Scout Reserve receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 4096, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
    else:
        require(not path or not path.exists(), "receipt already exists")
        session = prepare()
        saved = {"session_id": session, "baseline": snapshot(session)}
        if args.prepare:
            with path.open("x", encoding="utf-8") as stream:
                json.dump(saved, stream)
            print("Prepared A's Scout Reserve Setup choice")
            return
        submit_test(session, saved["baseline"])
    require(isinstance(saved["baseline"], dict) and set(saved["baseline"]) == {A, B}, "invalid receipt baseline")
    snapshot(saved["session_id"], saved["baseline"])
    print("PASS — both players see five arrivals, thirteen unchanged models and B's prebattle choices")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Scout Reserve Setup failed — {type(error).__name__}") from None
