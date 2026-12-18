"""Prepare A's round-two Ingress on dedicated Core 49.3.0 at 127.0.0.1:19159.

This disposable variant replaces B's scouts with a Deep Strike unit. Stop at
placement and print a private receipt path. Use (2,56), (4,56), (6,56) in
request order for Deep Strike or (7,57) for --strategic, all at zero facing.
Use --verify for player reads only. --submit-test exercises the public HTTP
path on a separate fresh game.
Never retry or resume a command.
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
from typing import NamedTuple

# Isolated Python (-I) excludes the script directory from sys.path.
normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_normal.py"))))
core, setup = normal.core, normal.scout.setup
A, B = core.A, core.B
DEEP, VEHICLE = normal.RESERVES
B_DEEP = "army-beta:deep-strike-unit"


class Arrival(NamedTuple):
    prefix: str
    unit: str
    kind: str
    actions: tuple[str, ...]
    points: tuple[tuple[int, int], ...]


DEEP_STRIKE = Arrival("p4in-", DEEP, "deep_strike", ("ingress:deep_strike", "ingress"),
                      ((2, 56), (4, 56), (6, 56)))
STRATEGIC = Arrival("p4sr-", VEHICLE, "strategic_reserves", ("ingress",), ((7, 57),))
OPTIONS = {
    "select_secondary_missions": core.FIXED,
    "select_deployment_unit": "deploy:" + setup.UNITS[A],
    "select_redeploy_unit": "complete_redeploys",
    "select_prebattle_action": "complete_prebattle_actions",
    "select_movement_action": "remain_stationary",
    "use_stratagem": "decline_stratagem_window",
    "start_mission_action": "continue_to_shooting",
    "select_shooting_unit": "complete_shooting_phase",
    "select_charging_unit": "complete_charge_phase",
    "select_fight_activation": "eligible_to_fight_pass",
}


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Ingress failed — {message}")


def create(arrival):
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    payload = json.loads(raw)
    a, b = payload["config"]["army_muster_requests"]
    require(a["player_id"] == A and b["player_id"] == B and len(b["unit_selections"]) == 1,
            "unexpected armies")
    deep, = (u for u in a["unit_selections"] if u["datasheet_id"] == "core-deep-strike-unit")
    b["unit_selections"] = [deepcopy(deep)]
    game = arrival.prefix + secrets.token_hex(16)
    payload["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    session = "session-" + game
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and created["session_revision"] == 0, "unexpected creation response")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    return session


def current(session):
    for actor in (A, B):
        revision, view = core.projection(session, actor)
        request = view["pending_decision"]
        if request and request.get("actor_id") == actor:
            require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
                    and isinstance(request["request_id"], str) and request["request_id"].strip(),
                    "invalid player request")
            return actor, revision, view, request
    raise SystemExit("P4 Ingress failed — no actionable player request")


def choose(request, choices):
    require(request["is_parameterized"] is False, "expected a finite choice")
    options = {item["option_id"]: item for item in request["options"]}
    require(len(options) == len(request["options"]), "duplicate options")
    for choice in choices:
        if choice in options:
            return options[choice]
    raise SystemExit("P4 Ingress failed — required choice unavailable")


def prepare(arrival=DEEP_STRIKE):
    session = create(arrival)
    declarations = {A: ["declare_strategic_reserves:" + VEHICLE, "declare_deep_strike:" + DEEP],
                    B: ["declare_deep_strike:" + B_DEEP]}
    selected = ingressed = False
    for _ in range(48):
        actor, revision, view, request = current(session)
        kind = request["decision_type"]
        if kind == "submit_deployment_placement":
            proposal = view["pending_proposal"]
            require(actor == A and not any(declarations.values()) and request["is_parameterized"] is True
                    and proposal == request["payload"]["proposal_request"]
                    and proposal["request_id"] == request["request_id"], "unexpected deployment")
            core.command(session, actor, revision, setup.placement(actor, proposal), request["request_id"])
            continue
        if view["stage"] == "battle" and view["battle_round"] == 2:
            require(actor == view["active_player_id"] == A and view["current_battle_phase"] == "movement",
                    "unexpected second-round turn")
            if not selected and kind == "select_movement_unit":
                option = choose(request, (arrival.unit,))
                selected = True
            elif selected and not ingressed and kind == "select_movement_action":
                option = choose(request, arrival.actions)
                action = option["payload"]
                require(action["movement_phase_action"] == "ingress" and action["reserve_kind"] == arrival.kind
                        and action["unit_instance_id"] == request["payload"]["unit_instance_id"] == arrival.unit
                        and action["unit_location"] == "strategic_reserves"
                        and ("ingress_placement_kind" not in action or action["ingress_placement_kind"] == arrival.kind),
                        "wrong ingress option")
                ingressed = True
            elif ingressed and kind == "submit_placement_proposal":
                return session
            else:
                require(arrival == DEEP_STRIKE and ingressed and kind == "use_stratagem",
                        "unexpected second-round decision")
                option = choose(request, (OPTIONS[kind],))
        elif kind == "select_reserve_declaration":
            remaining = declarations[actor]
            option = choose(request, remaining or ("complete_reserve_declarations",))
            if remaining:
                remaining.remove(option["option_id"])
        else:
            require(view["stage"] == "setup" or (view["stage"] == "battle" and view["battle_round"] == 1),
                    "unexpected stage")
            if kind == "select_movement_unit":
                option = choose(request, (setup.UNITS[A], DEEP, VEHICLE) if actor == A else (B_DEEP,))
            else:
                require(kind in OPTIONS, "unexpected setup or first-round decision")
                option = choose(request, (OPTIONS[kind],))
        submission = {"submission_kind": "finite_option", "option_id": option["option_id"]}
        core.command(session, actor, revision, submission, request["request_id"])
    raise SystemExit("P4 Ingress failed — decision limit reached")


def offer(view, arrival):
    request_id = setup.check_offer(view, A, "submit_placement_proposal", None)
    p = view["pending_proposal"]
    require(p == view["pending_decision"]["payload"]["proposal_request"] and p["request_id"] == request_id
            and p["actor_id"] == A and p["decision_type"] == "submit_placement_proposal"
            and p["game_id"] == view["game_id"] and p["battle_round"] == 2 and p["phase"] == "movement"
            and p["unit_instance_id"] == arrival.unit and p["proposal_kind"] == arrival.kind + "_placement"
            and p["placement_kinds"] == [arrival.kind], "wrong placement offer")
    context = p["context"]
    reserve = context["reserve_state"]
    require(context["step"] == "move_units" and context["component_unit_instance_ids"] == [arrival.unit]
            and ("ingress_placement_kind" not in context or context["ingress_placement_kind"] == arrival.kind)
            and reserve["player_id"] == A and reserve["unit_instance_id"] == arrival.unit
            and reserve["reserve_kind"] == arrival.kind, "wrong reserve context")
    return p


def board_digest(view, after, issued_order, arrival=DEEP_STRIKE):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 12 and all(r["entity_kind"] == "model" and r["model_instance_id"] == key
                                    for key, r in rows.items()), "unexpected model inventory")
    arrivals = {key: r for key, r in rows.items()
                if r["owner_player_id"] == A and r["unit_instance_id"] == arrival.unit}
    others = {key: r for key, r in rows.items() if key not in arrivals}
    require(len(arrivals) == len(arrival.points)
            and all(r["rules_unit_instance_id"] == arrival.unit for r in arrivals.values()),
            "wrong arrival inventory")
    remaining = DEEP_STRIKE if arrival == STRATEGIC else STRATEGIC
    for owner, unit, reserve, count in ((A, setup.UNITS[A], None, 5),
                                        (A, remaining.unit, remaining.kind, len(remaining.points)),
                                        (B, B_DEEP, "deep_strike", 3)):
        group = [r for r in others.values() if r["owner_player_id"] == owner and r["unit_instance_id"] == unit]
        require(len(group) == count and all(
            (r["state"] == "placed" and r["pose"] is not None) if reserve is None else
            (r["state"] == "reserves" and r["pose"] is None and r["state_context"]["reserve_kind"] == reserve)
            for r in group), "wrong scouts or reserves")
    if after:
        points = {}
        for key, row in arrivals.items():
            require(row["state"] == "placed" and row["pose"] is not None, "missing arrival")
            pose = row["pose"]
            point = pose["position"]
            xy = point["x_inches"], point["y_inches"]
            require(all(type(n) in (int, float) for n in (*xy, point["z_inches"], pose["facing_degrees"]))
                    and point["z_inches"] == pose["facing_degrees"] == 0, "wrong arrival pose")
            points[xy] = key
        require(set(points) == set(arrival.points), "wrong arrival positions")
        ordered = [points[xy] for xy in arrival.points]
        setup.check_offer(view, A, "select_movement_unit", remaining.unit)
        require(sorted(item["option_id"] for item in view["pending_decision"]["options"])
                == sorted((remaining.unit, setup.UNITS[A])), "wrong remaining movement choices")
    else:
        require(all(r["state"] == "reserves" and r["pose"] is None and r["state_context"]["reserve_kind"] == arrival.kind
                    for r in arrivals.values()), "expected unplaced arrivals")
        require(isinstance(issued_order, list) and sorted(issued_order) == sorted(arrivals), "wrong arrival membership")
        ordered = issued_order
    # Only stable model identities cross views. Hash each viewer's other rows independently.
    return hashlib.sha256(json.dumps([ordered, others], sort_keys=True, allow_nan=False).encode()).hexdigest()


def snapshot(session, arrival, after=False):
    require(re.fullmatch("session-" + arrival.prefix + r"[0-9a-f]{32}", session), "invalid session")
    result = {}
    issued_order = None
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
        require(view["stage"] == "battle" and view["battle_round"] == 2 and view["current_setup_step"] is None
                and view["active_player_id"] == A and view["current_battle_phase"] == "movement",
                "expected A's second Movement phase")
        if not after and actor == A:
            issued_order = offer(view, arrival)["context"]["model_instance_ids"]
        result[actor] = board_digest(view, after, issued_order, arrival)
    return result


def submit_test(session, arrival):
    revision, view = core.projection(session, A)
    p = offer(view, arrival)
    army, = (r["army_id"] for r in view["public_army_rosters"] if r["player_id"] == A)
    owner = {"army_id": army, "player_id": p["actor_id"], "unit_instance_id": p["unit_instance_id"]}
    members = [
        {**owner, "model_instance_id": key,
         "pose": {"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": 0}}}
        for key, (x, y) in zip(p["context"]["model_instance_ids"], arrival.points, strict=True)
    ]
    payload = {"proposal_request_id": p["request_id"], "proposal_kind": p["proposal_kind"],
               "unit_instance_id": p["unit_instance_id"], "placement_kind": p["placement_kinds"][0],
               "attempted_placement": {**owner, "model_placements": members}}
    core.command(session, A, revision, {"submission_kind": "parameterized_payload", "payload": payload}, p["request_id"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strategic", action="store_true", help="Prepare Strategic Reserves instead of Deep Strike")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--verify", type=Path, help="Read-only check against a private preparation receipt")
    mode.add_argument("--submit-test", action="store_true", help="Submit and verify in a new disposable game")
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    local = core.LOCAL
    require(local.resolve() == local and local.is_dir(), "unexpected private output directory")
    if args.verify:
        path = args.verify
        arrival = STRATEGIC if path.name.startswith(STRATEGIC.prefix) else DEEP_STRIKE
        require((not args.strategic or arrival == STRATEGIC)
                and re.fullmatch(arrival.prefix + r"[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Ingress receipt")
        saved = json.loads(path.read_bytes())
    else:
        arrival = STRATEGIC if args.strategic else DEEP_STRIKE
        session = prepare(arrival)
        saved = {"session_id": session, "baseline": snapshot(session, arrival)}
        if not args.submit_test:
            path = local / f"{arrival.prefix}{secrets.token_hex(16)}.json"
            with path.open("x", encoding="utf-8") as stream:
                json.dump(saved, stream)
            print(path)
            return
        submit_test(session, arrival)
    require(snapshot(saved["session_id"], arrival, after=True) == saved["baseline"],
            "model identities, order or other rows changed")
    summary = "one vehicle arrival, eleven" if arrival == STRATEGIC else "all three arrivals, nine"
    print(f"PASS — both views show {summary} unchanged models and A's next unit choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Ingress failed — {type(error).__name__}") from None
