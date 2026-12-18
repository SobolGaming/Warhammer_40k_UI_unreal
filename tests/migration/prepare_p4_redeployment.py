"""Prepare B's finite redeploy choice on dedicated Core 49.3.0 at 127.0.0.1:19159.

Use --verify with the private receipt after one redeployment. Verification uses
only player reads. Never retry a command or resume preparation after failure.
"""

import argparse
import hashlib
import http.client
import json
import math
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

# Isolated Python (-I) excludes the script directory from sys.path.
core = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p3c_session.py"))))
A, B = core.A, core.B
UNITS = {A: "army-alpha:scout-redeploy-unit", B: "army-beta:scout-redeploy-unit"}
STEPS = (
    (A, "select_secondary_missions", core.FIXED),
    (B, "select_secondary_missions", core.FIXED),
    (A, "select_reserve_declaration", "declare_strategic_reserves:army-alpha:strategic-reserve-unit"),
    (A, "select_reserve_declaration", "declare_deep_strike:army-alpha:deep-strike-unit"),
    (B, "select_deployment_unit", "deploy:army-beta:scout-redeploy-unit"),
    (B, "submit_deployment_placement", None),
    (A, "select_deployment_unit", "deploy:army-alpha:scout-redeploy-unit"),
    (A, "submit_deployment_placement", None),
    (A, "select_redeploy_unit", "complete_redeploys"),
)


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 redeployment failed — {message}")


def check_offer(view, actor, decision, option):
    pending = view["pending_decision"]
    require(pending["actor_id"] == actor and pending["decision_type"] == decision
            and pending["is_parameterized"] is (option is None), f"expected {decision} for {actor}")
    if option is not None:
        require([item["option_id"] for item in pending["options"]].count(option) == 1,
                f"missing fixture option for {decision}")
    return pending["request_id"]


def placement(actor, proposal):
    ids = proposal["model_instance_ids"]
    require(proposal["proposal_kind"] == "deployment_placement" and proposal["player_id"] == actor
            and proposal["unit_instance_id"] == UNITS[actor] and len(ids) == len(set(ids)) == 5,
            "unexpected initial scout deployment")
    if actor == B:
        return core.deployment(proposal)
    payload = {key: proposal[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
        "player_id", "unit_instance_id", "placement_kind", "context",
    )}
    payload["proposal_request_id"] = proposal["request_id"]
    payload["model_placements"] = [
        {
            "army_id": "army-alpha", "player_id": A,
            "unit_instance_id": proposal["unit_instance_id"], "model_instance_id": model,
            "pose": {
                "position": {"x": 2 + 1.8 * (i // 3), "y": 50 + 1.8 * (i % 3), "z": 0},
                "facing": {"degrees": 0},
            },
        }
        for i, model in enumerate(ids)
    ]
    return {"submission_kind": "parameterized_payload", "payload": payload}


def prepare(*, prefix="p4r-", steps=STEPS):
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    payload = json.loads(raw)
    game = prefix + secrets.token_hex(16)
    payload["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = core.request(core.ADMIN, "/sessions", payload, expected=201)
    session = "session-" + game
    core.check_metadata(created, session, core.ADMIN)
    require(created["game_id"] == game and created["session_state"] == "created"
            and created["session_revision"] == 0, "unexpected creation response")
    core.command(session, core.ADMIN, 0, {"submission_kind": "start_session"})
    scouts = {}
    for actor, decision, option in steps:
        revision, view = core.projection(session, actor)
        request_id = check_offer(view, actor, decision, option)
        if option is None:
            proposal = view["pending_proposal"]
            require(proposal["request_id"] == request_id
                    and proposal == view["pending_decision"]["payload"]["proposal_request"],
                    "mismatched initial placement")
            submission = placement(actor, proposal)
            scouts[actor] = proposal["model_instance_ids"]
        else:
            submission = {"submission_kind": "finite_option", "option_id": option}
        core.command(session, actor, revision, submission, request_id)
    return {"session_id": session, "scouts": scouts}


def check_board(view, scouts, after, picked):
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(models) == 14 and sum(row["state"] == "placed" for row in models.values()) == 10,
            "expected ten placed and four unplaced models")
    require(len(scouts[A]) == len(scouts[B]) == 5 and len(set(scouts[A] + scouts[B])) == 10,
            "expected ten distinct scout IDs")
    first = None
    for owner in (A, B):
        for i, model in enumerate(scouts[owner]):
            row = models[model]
            require(row["model_instance_id"] == model and row["entity_kind"] == "model"
                    and row["owner_player_id"] == owner and row["state"] == "placed"
                    and row["unit_instance_id"] == row["rules_unit_instance_id"] == UNITS[owner],
                    "wrong scout identity")
            pose = row["pose"]
            point = pose["position"]
            x, y, z = (point[key] for key in ("x_inches", "y_inches", "z_inches"))
            facing = pose["facing_degrees"]
            require(all(type(n) in (int, float) and math.isfinite(n) for n in (x, y, z, facing))
                    and z == 0 and facing == (0 if owner == A else 180), "wrong height or facing")
            dx, dy = 1.8 * (i // 3), 1.8 * (i % 3)
            if owner == A:
                require((x, y) == (2 + dx, 50 + dy), "A scout moved")
            elif not after:
                require((x, y) == (3 + dx, 3 + dy), "wrong initial B position")
            elif picked and i == 0:
                require(abs(x - 40) <= 0.3 and abs(y - 8) <= 0.3, "picked point outside test target")
                first = (x, y)
            else:
                require((x, y) == (40 - dx, 8 + dy), "wrong final B position")
    # Compare the remaining models within the same viewer, including reserve disclosure.
    rows = {key: row for key, row in models.items() if row["owner_player_id"] == A}
    require(len(rows) == 9, "unexpected A inventory")
    reserves = [row for key, row in rows.items() if key not in scouts[A]]
    require(len(reserves) == 4 and all(row["state"] == "reserves" and row["pose"] is None for row in reserves),
            "expected four unplaced models in reserve")
    kinds = sorted(row["state_context"]["reserve_kind"] for row in reserves)
    require(kinds == ["deep_strike"] * 3 + ["strategic_reserves"], "wrong reserve declarations")
    unchanged = {key: (row["state"], row["pose"], row["unit_instance_id"], row["state_context"]["reserve_kind"])
                 for key, row in rows.items()}
    return first, hashlib.sha256(json.dumps(unchanged, sort_keys=True).encode()).hexdigest()


def check_views(saved, after=False, picked=False):
    session = saved["session_id"]
    require(re.fullmatch(r"session-p4r-[0-9a-f]{32}", session), "invalid session")
    baseline = {}
    points = []
    for actor in (A, B):
        metadata = core.request(actor, f"/sessions/{session}")
        core.check_metadata(metadata, session, actor)
        revision, view = core.projection(session, actor)
        require(metadata["session_state"] == "active" and metadata["session_revision"] == revision
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and metadata["game_id"] == view["game_id"], "inconsistent projection")
        first, digest = check_board(view, saved["scouts"], after, picked)
        points.append(first)
        baseline[actor] = digest
        if after and actor == A:
            check_offer(view, A, "select_prebattle_action", "scout_move:army-alpha:scout-redeploy-unit")
        elif not after and actor == B:
            check_offer(view, B, "select_redeploy_unit", "redeploy:army-beta:scout-redeploy-unit")
    require(points[0] == points[1], "viewers disagree on the picked point")
    if after:
        require(saved["baseline"] == baseline, "A's original units changed")
    return baseline


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--picked-first", action="store_true", help="Allow ±0.3 inches for the first X/Y")
    args = parser.parse_args()
    require(not args.picked_first or args.verify, "--picked-first requires --verify")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    local = core.LOCAL
    require(local.resolve() == local, "unexpected private output directory")
    if args.verify:
        path = args.verify
        require(re.fullmatch(r"p4r-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private redeployment receipt")
        check_views(json.loads(path.read_bytes()), after=True, picked=args.picked_first)
        print("PASS — both views show B redeployed, A unchanged and A has the next prebattle choice")
        return
    saved = prepare()
    saved["baseline"] = check_views(saved)
    path = local / f"p4r-{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 redeployment failed — {type(error).__name__}") from None
