"""Prepare Tactical or Rapid Disembark on Core 49.3.0 at 127.0.0.1:19159.

Stop at A's placement and print only the private receipt path. After the
client places the passenger at (10.5,57) for Tactical or (8.5,57) for Rapid
facing zero, use --verify for player reads only. Never retry or resume a command.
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
ingress = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_ingress.py"))))
core, setup = ingress.core, ingress.setup
A, B = core.A, core.B
PASSENGER = "army-alpha:passenger-unit"
CARRIER = "army-alpha:transport-unit"
TACTICAL = "tactical_disembark"
RAPID = "rapid_disembark"
SETUP_OPTIONS = {
    "select_secondary_missions": core.FIXED,
    "select_reserve_declaration": "complete_reserve_declarations",
    "select_redeploy_unit": "complete_redeploys",
    "select_prebattle_action": "complete_prebattle_actions",
}


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Disembark failed — {message}")


def transport(rapid):
    return {
        "transport_unit_instance_id": CARRIER,
        "disembark_mode": RAPID if rapid else TACTICAL,
        "transport_movement_status": "normal_move" if rapid else "not_moved",
    }


def unit(selection, datasheet):
    return {
        "unit_selection_id": selection, "datasheet_id": datasheet,
        "model_profile_selections": [{"model_profile_id": datasheet, "model_count": 1}],
        "mustering_option_selections": [], "wargear_selections": [],
    }


def create(rapid=False):
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    payload = json.loads(raw)
    a, b = payload["config"]["army_muster_requests"]
    require(a["player_id"] == A and b["player_id"] == B and len(b["unit_selections"]) == 1,
            "unexpected armies")
    # Test-only starting cargo in the reference server's non-strict profile.
    selections = [
        unit("passenger-unit", "core-character-leader"), unit("transport-unit", "core-transport"),
    ]
    if rapid:
        deep, = (u for u in a["unit_selections"] if u["datasheet_id"] == "core-deep-strike-unit")
        selections.insert(0, deep)
    a["unit_selections"] = selections
    a["dedicated_transport_manifests"] = [{
        "transport_unit_selection_id": "transport-unit", "embarked_unit_selection_ids": ["passenger-unit"],
        "source_id": "manifest:transport-unit",
        "capacity_profile": {
            "transport_datasheet_id": "core-transport", "max_model_count": 6,
            "allowed_keywords": ["Infantry"], "excluded_keywords": [],
            "source_id": "transport-capacity:core-transport:6",
        },
    }]
    game = ("p4rp-" if rapid else "p4ds-") + secrets.token_hex(16)
    payload["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32), reserve_unit_points=[])
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    session = "session-" + game
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and created["session_revision"] == 0, "unexpected creation response")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    return session


def deployment(actor, view, request):
    p = view["pending_proposal"]
    require(request["is_parameterized"] is True and p == request["payload"]["proposal_request"]
            and p["request_id"] == request["request_id"] and p["game_id"] == view["game_id"],
            "mismatched deployment")
    if actor == B:
        return setup.placement(actor, p)
    require(p["proposal_kind"] == "deployment_placement" and p["player_id"] == A
            and p["unit_instance_id"] == CARRIER and len(p["model_instance_ids"]) == 1,
            "unexpected transport deployment")
    payload = {key: p[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
        "player_id", "unit_instance_id", "placement_kind", "context",
    )}
    payload["proposal_request_id"] = p["request_id"]
    payload["model_placements"] = [{
        "army_id": "army-alpha", "player_id": A, "unit_instance_id": p["unit_instance_id"],
        "model_instance_id": p["model_instance_ids"][0],
        "pose": {"position": {"x": 7, "y": 57, "z": 0}, "facing": {"degrees": 0}},
    }]
    return {"submission_kind": "parameterized_payload", "payload": payload}


def check_turn(view):
    require(view["stage"] == "battle" and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_setup_step"] is None and view["active_player_id"] == A
            and view["current_battle_phase"] == "movement", "expected A's first Movement phase")


def carrier_move(view, request):
    p = view["pending_proposal"]
    require(request["is_parameterized"] is True and p == request["payload"]["proposal_request"]
            and p["request_id"] == request["request_id"] and p["decision_type"] == "submit_movement_proposal"
            and p["actor_id"] == A and p["game_id"] == view["game_id"] and p["phase"] == "movement"
            and type(p["battle_round"]) is int and p["battle_round"] == 1 and p["unit_instance_id"] == CARRIER
            and p["proposal_kind"] == p["movement_phase_action"] == "normal_move"
            and p["context"]["movement_mode"] == "normal"
            and p["context"]["source_selected_option_id"] == "normal_move", "wrong carrier move")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    carriers = [(key, row) for key, row in rows.items() if row["unit_instance_id"] == CARRIER]
    require(len(carriers) == 1, "expected one carrier")
    key, row = carriers[0]
    require(row["owner_player_id"] == A and row["rules_unit_instance_id"] == CARRIER
            and row["model_instance_id"] == key and ground_pose(row) == (7, 57, 0), "wrong carrier start")
    payload = {k: p[k] for k in ("proposal_kind", "unit_instance_id", "movement_phase_action")}
    payload.update(proposal_request_id=p["request_id"], movement_mode=p["context"]["movement_mode"])
    payload["witness"] = {"model_paths": [{"model_id": key, "poses": [
        {"position": {"x": x, "y": 57, "z": 0}, "facing": {"degrees": 0}} for x in (7, 5)
    ]}]}
    return {"submission_kind": "parameterized_payload", "payload": payload}


def prepare(rapid=False):
    session = create(rapid)
    target = CARRIER if rapid else PASSENGER
    selected = action_chosen = False
    for _ in range(26):
        actor, revision, view, request = ingress.current(session)
        kind = request["decision_type"]
        require(view["game_id"] == session.removeprefix("session-"), "wrong setup game")
        if view["stage"] == "setup":
            if kind == "submit_deployment_placement":
                core.command(session, actor, revision, deployment(actor, view, request), request["request_id"])
                continue
            if kind == "select_deployment_unit":
                choice = "deploy:" + (CARRIER if actor == A else setup.UNITS[B])
            elif rapid and actor == A and kind == "select_reserve_declaration":
                choice = "declare_deep_strike:" + ingress.DEEP
            else:
                require(kind in SETUP_OPTIONS, "unexpected setup decision")
                choice = SETUP_OPTIONS[kind]
            option = ingress.choose(request, (choice,))
        else:
            check_turn(view)
            require(actor == A, "unexpected movement actor")
            if not selected and kind == "select_movement_unit":
                option = ingress.choose(request, (target,))
                selected = True
            elif selected and not action_chosen and kind == "select_movement_action":
                action = "normal_move" if target == CARRIER else "disembark"
                option = ingress.choose(request, (action,))
                details = {"movement_mode": "normal"} if target == CARRIER else {
                    **transport(rapid), "unit_location": "embarked",
                }
                require(request["payload"]["unit_instance_id"] == target and option["payload"] == {
                    **details, "unit_instance_id": target, "movement_phase_action": action,
                }, "wrong movement action")
                action_chosen = True
            elif action_chosen and target == CARRIER and kind == "submit_movement_proposal":
                core.command(session, actor, revision, carrier_move(view, request), request["request_id"])
                target = PASSENGER
                selected = action_chosen = False
                continue
            else:
                require(action_chosen and target == PASSENGER and kind == "submit_placement_proposal",
                        "unexpected movement decision")
                return session
        submission = {"submission_kind": "finite_option", "option_id": option["option_id"]}
        core.command(session, actor, revision, submission, request["request_id"])
    raise SystemExit("P4 Disembark failed — decision limit reached")


def check_offer(view, passenger, rapid):
    request_id = setup.check_offer(view, A, "submit_placement_proposal", None)
    p = view["pending_proposal"]
    require(p == view["pending_decision"]["payload"]["proposal_request"] and p["request_id"] == request_id
            and p["actor_id"] == A and p["decision_type"] == "submit_placement_proposal"
            and p["game_id"] == view["game_id"] and type(p["battle_round"]) is int and p["battle_round"] == 1
            and p["phase"] == "movement" and p["unit_instance_id"] == PASSENGER
            and p["proposal_kind"] == "disembark_placement" and p["placement_kinds"] == ["disembark"],
            "wrong placement offer")
    # Core advertises Combat as an alternate mode on the ordinary Tactical request.
    require(p["context"] == {
        **transport(rapid), "component_unit_instance_ids": [PASSENGER], "model_instance_ids": [passenger],
        "allowed_disembark_modes": [RAPID] if rapid else [TACTICAL, "combat_disembark"],
        "restriction_overrides": [],
    }, "wrong Rapid Disembark context" if rapid else "wrong Tactical Disembark context")


def check_follow_up(view, reserves):
    if reserves:
        setup.check_offer(view, A, "select_movement_unit", ingress.DEEP)
    else:
        setup.check_offer(view, A, "select_movement_action", "normal_move")
    request = view["pending_decision"]
    payload = request["payload"]
    require(view["pending_proposal"] is None
            and payload["active_player_id"] == A and payload["game_id"] == view["game_id"]
            and type(payload["battle_round"]) is int and payload["battle_round"] == 1
            and payload["phase"] == "movement", "wrong follow-up activation")
    if reserves:
        require(len(request["options"]) == 1, "expected only the reserve unit")
        choice = request["options"][0]["payload"]
        require(choice["unit_instance_id"] == ingress.DEEP and choice["unit_location"] == "strategic_reserves"
                and choice["component_unit_instance_ids"] == [ingress.DEEP]
                and sorted(choice["model_instance_ids"]) == sorted(row["model_instance_id"] for row in reserves),
                "wrong reserve unit choice")
        return
    require(payload["unit_instance_id"] == PASSENGER, "wrong follow-up passenger")
    modes = {"normal_move": "normal", "advance": "advance"}
    require(sorted(item["option_id"] for item in request["options"]) == sorted(modes)
            and all(item["payload"] == {
                "unit_instance_id": PASSENGER, "movement_phase_action": item["option_id"],
                "movement_mode": modes[item["option_id"]],
            } for item in request["options"]), "wrong passenger movement choices")


def ground_pose(row):
    require(row["state"] == "placed" and row["pose"] is not None, "expected placed model")
    pose = row["pose"]
    point = pose["position"]
    values = point["x_inches"], point["y_inches"], point["z_inches"], pose["facing_degrees"]
    require(all(type(n) in (int, float) for n in values) and values[2] == 0, "wrong ground pose")
    return values[0], values[1], values[3]


def board_digest(view, after, rapid=False):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == (10 if rapid else 7) and all(
        isinstance(key, str) and key.strip() and row["entity_kind"] == "model" and row["model_instance_id"] == key
        and row["rules_unit_instance_id"] == row["unit_instance_id"] and "split_origin" not in row
        and row["geometry"]["support_shape"]["kind"] == "circle"
        and row["state_context"] == {
            "transport_unit_instance_id": CARRIER if not after and row["unit_instance_id"] == PASSENGER else None,
            "reserve_kind": "deep_strike" if row["unit_instance_id"] == ingress.DEEP else None,
        } for key, row in rows.items()), "wrong model inventory or cargo")
    passengers = [r for r in rows.values() if r["owner_player_id"] == A and r["unit_instance_id"] == PASSENGER]
    carriers = [r for r in rows.values() if r["owner_player_id"] == A and r["unit_instance_id"] == CARRIER]
    scouts = [r for r in rows.values() if r["owner_player_id"] == B and r["unit_instance_id"] == setup.UNITS[B]]
    require(len(passengers) == len(carriers) == 1 and len(scouts) == 5, "unexpected unit membership")
    reserves = [r for r in rows.values() if r["owner_player_id"] == A and r["unit_instance_id"] == ingress.DEEP]
    require(len(reserves) == (3 if rapid else 0) and all(
        r["state"] == "reserves" and r["pose"] is None for r in reserves), "wrong Deep Strike reserves")
    require(ground_pose(carriers[0]) == (5 if rapid else 7, 57, 0), "wrong transport pose")
    require({ground_pose(s) for s in scouts} == {(3 + 1.8 * (i // 3), 3 + 1.8 * (i % 3), 180) for i in range(5)},
            "wrong infantry positions")
    passenger = passengers[0]
    if after:
        require(ground_pose(passenger) == (8.5 if rapid else 10.5, 57, 0), "wrong passenger pose")
        check_follow_up(view, reserves)
    else:
        require(passenger["state"] == "embarked" and passenger["pose"] is None, "expected embarked passenger")
        check_offer(view, passenger["model_instance_id"], rapid)
    # Bind the passenger's identity and geometry and every other row within this viewer.
    stable = dict(rows)
    stable[passenger["model_instance_id"]] = {
        key: value for key, value in passenger.items() if key not in ("state", "pose", "state_context")
    }
    return hashlib.sha256(json.dumps(stable, sort_keys=True, allow_nan=False).encode()).hexdigest()


def snapshot(session, after=False):
    require(re.fullmatch(r"session-p4(?:ds|rp)-[0-9a-f]{32}", session), "invalid session")
    rapid = session.startswith("session-p4rp-")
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
        check_turn(view)
        baseline[actor] = board_digest(view, after, rapid)
    return baseline


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--rapid", action="store_true", help="Move the transport and prepare Rapid Disembark")
    mode.add_argument("--verify", type=Path, help="Read-only check against a private preparation receipt")
    args = parser.parse_args()
    path = args.verify
    for actor in ((A, B) if path else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    local = core.LOCAL
    require(local.resolve() == local and local.is_dir(), "unexpected private output directory")
    if path:
        match = re.fullmatch(r"(p4ds-|p4rp-)[0-9a-f]{32}\.json", path.name)
        require(match
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Disembark receipt")
        saved = json.loads(path.read_bytes())
        require(saved["session_id"].startswith("session-" + match[1]), "receipt and session modes disagree")
        require(snapshot(saved["session_id"], after=True) == saved["baseline"],
                "passenger identity, geometry or other models changed")
        if match[1] == "p4rp-":
            print("PASS — both views show the passenger placed, nine unchanged models and only A's reserve unit")
        else:
            print("PASS — both views show the passenger placed, six unchanged models and Normal Move and Advance")
        return
    session = prepare(args.rapid)
    saved = {"session_id": session, "baseline": snapshot(session)}
    prefix = "p4rp-" if args.rapid else "p4ds-"
    path = local / f"{prefix}{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Disembark failed — {type(error).__name__}") from None
