"""Prepare A's first Shooting unit choice on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare writes a fresh private receipt. After choosing the scouts and Normal
Shooting, --verify uses player reads only. --submit-test exercises those two
choices on its own new game. Never resume or retry a command.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

helpers = Path(__file__).resolve().parents[2] / "tests/migration"
ingress = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_ingress.py")))
core, setup = ingress.core, ingress.setup
A, B = core.A, core.B
SCOUTS = setup.UNITS[A]
UNIT, TYPE = "select_shooting_unit", "select_shooting_type"
NEXT = "select_movement_unit"
PREFIX = "p5sh-"


def require(condition, message):
    if not condition:
        raise SystemExit(f"P5 Shooting failed — {message}")


def prepare():
    session = ingress.create(ingress.DEEP_STRIKE._replace(prefix=PREFIX))
    declarations = {A: ["declare_strategic_reserves:" + ingress.VEHICLE, "declare_deep_strike:" + ingress.DEEP],
                    B: ["declare_deep_strike:" + ingress.B_DEEP]}
    allowed = {"select_secondary_missions", "select_deployment_unit", "select_redeploy_unit",
               "select_prebattle_action", "select_movement_action", "use_stratagem", "start_mission_action"}
    for _ in range(28):
        actor, revision, view, request = ingress.current(session)
        kind = request["decision_type"]
        require(view["stage"] == "setup" or (
            view["stage"] == "battle" and actor == view["active_player_id"] == A
            and view["battle_round"] == 1 and view["current_battle_phase"] in {"movement", "shooting"}
        ), "unexpected preparation turn")
        if kind == UNIT:
            return session
        if kind == "submit_deployment_placement":
            proposal = view["pending_proposal"]
            require(actor == A and not any(declarations.values()) and request["is_parameterized"] is True
                    and proposal == request["payload"]["proposal_request"]
                    and proposal["request_id"] == request["request_id"], "unexpected deployment")
            submission = setup.placement(actor, proposal)
        else:
            if kind == "select_reserve_declaration":
                remaining = declarations[actor]
                option = ingress.choose(request, remaining or ("complete_reserve_declarations",))
                if remaining:
                    remaining.remove(option["option_id"])
            elif kind == "select_movement_unit":
                option = ingress.choose(request, (SCOUTS, ingress.DEEP, ingress.VEHICLE))
            else:
                require(kind in allowed, "unexpected preparation decision")
                option = ingress.choose(request, (ingress.OPTIONS[kind],))
            submission = {"submission_kind": "finite_option", "option_id": option["option_id"]}
        core.command(session, actor, revision, submission, request["request_id"])
    raise SystemExit("P5 Shooting failed — decision limit reached")


def board_digest(view):
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(rows) == 12 and all(row["entity_kind"] == "model" and row["model_instance_id"] == key
                                    for key, row in rows.items()), "unexpected model inventory")
    for actor, unit, count, reserve in ((A, SCOUTS, 5, None), (A, ingress.DEEP, 3, "deep_strike"),
                                        (A, ingress.VEHICLE, 1, "strategic_reserves"),
                                        (B, ingress.B_DEEP, 3, "deep_strike")):
        members = [row for row in rows.values() if row["owner_player_id"] == actor and row["unit_instance_id"] == unit]
        require(len(members) == count, "wrong unit membership")
        if reserve:
            require(all(row["state"] == "reserves" and row["pose"] is None
                        and row["state_context"]["reserve_kind"] == reserve for row in members), "wrong reserve")
        else:
            positions = set()
            for row in members:
                require(row["state"] == "placed" and row["rules_unit_instance_id"] == SCOUTS, "wrong scout")
                pose = row["pose"]
                point = pose["position"]
                x, y, z, facing = point["x_inches"], point["y_inches"], point["z_inches"], pose["facing_degrees"]
                require(all(type(n) in (int, float) for n in (x, y, z, facing)) and z == facing == 0,
                        "wrong scout pose")
                positions.add((x, y))
            require(positions == {(2, 50), (2, 51.8), (2, 53.6), (3.8, 50), (3.8, 51.8)}, "wrong positions")
    return hashlib.sha256(json.dumps(rows, allow_nan=False, sort_keys=True).encode()).hexdigest()


def check_offer(view, kind):
    actor, phase, ids = {
        UNIT: (A, "shooting", [SCOUTS, "complete_shooting_phase"]),
        TYPE: (A, "shooting", ["normal"]),
        NEXT: (B, "movement", [ingress.B_DEEP]),
    }[kind]
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == phase and view["active_player_id"] == actor
            and view["pending_proposal"] is None, "unexpected phase or proposal")
    req = view["pending_decision"]
    require(req["schema_version"] == "decision-request-view-v6-viewer-identities"
            and req["actor_id"] == actor and req["decision_type"] == kind and req["is_parameterized"] is False
            and isinstance(req["request_id"], str) and req["request_id"].strip()
            and sorted(o["option_id"] for o in req["options"]) == sorted(ids), "wrong finite offer")
    context = req["payload"]
    require(context["game_id"] == view["game_id"] and context["active_player_id"] == actor
            and context["phase"] == phase and type(context["battle_round"]) is int and context["battle_round"] == 1,
            "wrong finite context")
    selected = ingress.choose(req, (ids[0],))
    if kind == UNIT:
        require(selected["payload"] == {"unit_instance_id": SCOUTS}, "wrong offered unit")
    elif kind == TYPE:
        require(context["unit_instance_id"] == selected["payload"]["unit_instance_id"] == SCOUTS
                and context["legal_shooting_types"] == ["normal"] and selected["payload"]["shooting_type"] == "normal",
                "wrong shooting type")
    return selected["option_id"]


def check_events(events, game, first, last):
    timeline = [e["event_type"] for e in events
                if e["event_type"] in {"decision_requested", "decision_recorded", "shooting_without_attacks_completed"}]
    require(timeline == ["decision_recorded", "decision_requested", "decision_recorded",
                         "shooting_without_attacks_completed", "decision_requested"], "unexpected decision sequence")
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    require(len(records) == 2 and not any(e["event_type"].startswith(("attack_", "shooting_declaration"))
                                         for e in events), "unexpected decision count or attack")
    for record, kind, choice in zip(records, (UNIT, TYPE), (SCOUTS, "normal"), strict=True):
        request, result = record["request"], record["result"]
        require(request["actor_id"] == result["actor_id"] == A and request["request_id"] == result["request_id"]
                and request["decision_type"] == result["decision_type"] == kind
                and result["selected_option_id"] == choice, "unexpected recorded choice")
    unit, normal = (record["result"] for record in records)
    offered = [e["payload"]["request_id"] for e in events if e["event_type"] == "decision_requested"]
    require(len({first, last, normal["request_id"]}) == 3 and first == unit["request_id"]
            and offered == [normal["request_id"], last], "wrong request chain")
    completed, = (e["payload"] for e in events if e["event_type"] == "shooting_without_attacks_completed")
    require(completed["game_id"] == game and completed["active_player_id"] == completed["player_id"] == A
            and completed["battle_round"] == 1 and completed["phase"] == "shooting"
            and completed["unit_instance_id"] == SCOUTS and completed["shooting_type"] == "normal"
            and completed["out_of_phase"] is False and completed["firing_deck_embarked_unit_instance_ids"] == []
            and completed["source_decision_request_id"] == first and completed["type_request_id"] == normal["request_id"]
            and completed["source_decision_result_id"] == unit["result_id"]
            and completed["type_result_id"] == normal["result_id"], "wrong no-attack completion")


def snapshot(session, before=None):
    require(re.fullmatch(r"session-p5sh-[0-9a-f]{32}", session), "invalid session")
    game = session.removeprefix("session-")
    result = {}
    for actor in (A, B):
        metadata = core.request(actor, f"/sessions/{session}")
        core.check_metadata(metadata, session, actor)
        revision, view = core.projection(session, actor)
        require(metadata["session_state"] == "active" and type(revision) is int and revision >= 0
                and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
                and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and metadata["game_id"] == view["game_id"] == game, "inconsistent projection")
        check_offer(view, UNIT if before is None else NEXT)
        request = view["pending_decision"]["request_id"]
        digest = board_digest(view)
        result[actor] = {"request": request, "revision": revision, "cursor": metadata["event_cursor"], "rows": digest}
        if before is not None:
            original = before[actor]
            require(original["rows"] == digest and revision > original["revision"], "board changed or no progress")
            query = urlencode({"cursor": original["cursor"], "limit": 500})
            delta = core.request(actor, f"/sessions/{session}/events?{query}")
            require(delta["schema_version"] == "event-delta-v6-viewer-identities"
                    and delta["visibility_role"] == "player" and delta["session_id"] == session and delta["game_id"] == game
                    and delta["supplied_cursor"] == original["cursor"] and delta["from_revision"] == original["revision"]
                    and delta["to_revision"] == revision and delta["projection_state_hash"] == view["projection_state_hash"]
                    and delta["has_more"] is False and delta["resync_required"] is False, "incomplete player events")
            check_events(delta["events"], game, original["request"], request)
    require(result[A]["revision"] == result[B]["revision"], "player snapshots at different revisions")
    return result


def submit_test(session, before):
    for kind in (UNIT, TYPE):
        revision, view = core.projection(session, A)
        choice = check_offer(view, kind)
        request = view["pending_decision"]
        require((revision == before[A]["revision"] if kind == UNIT else revision > before[A]["revision"])
                and view["game_id"] == session.removeprefix("session-") and board_digest(view) == before[A]["rows"]
                and (request["request_id"] if kind == UNIT else request["payload"]["source_decision_request_id"])
                == before[A]["request"], "stale shooting choice")
        core.command(session, A, revision, {"submission_kind": "finite_option", "option_id": choice}, request["request_id"])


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
        require(re.fullmatch(r"p5sh-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == core.LOCAL / path.name, "expected private Shooting receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
    else:
        require(not path or not path.exists(), "receipt already exists")
        session = prepare()
        saved = {"session_id": session, "baseline": snapshot(session)}
        if args.prepare:
            with path.open("x", encoding="utf-8") as stream:
                json.dump(saved, stream)
            print("Prepared A's Shooting choice")
            return
        submit_test(session, saved["baseline"])
    snapshot(saved["session_id"], saved["baseline"])
    print("PASS — both players saw two choices, no attacks, twelve unchanged models and B's Movement selection")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Shooting failed — {type(error).__name__}") from None
