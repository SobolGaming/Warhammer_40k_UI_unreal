"""Prepare A's Scout choice on dedicated Core 49.3.0 at 127.0.0.1:19159.

Create one new disposable game. Never resume or retry a mutation. After the
client moves A's scouts four inches along +X, --verify reads both player views.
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
setup = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_redeployment.py"))))
core = setup.core
A, B = core.A, core.B
STEPS = (*setup.STEPS, (B, "select_redeploy_unit", "complete_redeploys"))


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Scout failed — {message}")


def check_board(view, scouts, after, picked):
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(len(models) == 14 and len(scouts[A]) == len(scouts[B]) == 5
            and len(set(scouts[A] + scouts[B])) == 10, "unexpected model inventory")
    first = None
    for owner in (A, B):
        for i, model in enumerate(scouts[owner]):
            row = models[model]
            require(row["model_instance_id"] == model and row["entity_kind"] == "model"
                    and row["owner_player_id"] == owner and row["state"] == "placed"
                    and row["unit_instance_id"] == row["rules_unit_instance_id"] == setup.UNITS[owner],
                    "wrong scout identity")
            pose = row["pose"]
            point = pose["position"]
            x, y, z = (point[key] for key in ("x_inches", "y_inches", "z_inches"))
            facing = pose["facing_degrees"]
            require(all(type(n) in (int, float) and math.isfinite(n) for n in (x, y, z, facing))
                    and z == 0 and facing == (0 if owner == A else 180), "wrong height or facing")
            dx, dy = 1.8 * (i // 3), 1.8 * (i % 3)
            if owner == B:
                require((x, y) == (3 + dx, 3 + dy), "B scout moved")
            elif not after:
                require((x, y) == (2 + dx, 50 + dy), "wrong initial A position")
            elif picked and i == 0:
                require(abs(x - 6) <= 0.3 and abs(y - 50) <= 0.3, "picked point outside test target")
                first = (x, y)
            else:
                require((x, y) == (6 + dx, 50 + dy), "wrong final A position")

    # Compare B and the unplaced reserves before and after within each viewer.
    reserves = {key: row for key, row in models.items() if key not in scouts[A] + scouts[B]}
    require(len(reserves) == 4 and all(row["model_instance_id"] == key and row["owner_player_id"] == A
            and row["state"] == "reserves" and row["pose"] is None for key, row in reserves.items()),
            "expected four unplaced models in reserve")
    kinds = sorted(row["state_context"]["reserve_kind"] for row in reserves.values())
    require(kinds == ["deep_strike"] * 3 + ["strategic_reserves"], "wrong reserve declarations")
    unchanged = {key: (row["state"], row["pose"], row["unit_instance_id"], row["state_context"]["reserve_kind"])
                 for key, row in models.items() if key not in scouts[A]}
    return first, hashlib.sha256(json.dumps(unchanged, sort_keys=True).encode()).hexdigest()


def check_views(saved, after=False, picked=False):
    session = saved["session_id"]
    require(re.fullmatch(r"session-p4s-[0-9a-f]{32}", session), "invalid session")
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
        if actor == (B if after else A):
            setup.check_offer(view, actor, "select_prebattle_action", "scout_move:" + setup.UNITS[actor])
            setup.check_offer(view, actor, "select_prebattle_action", "complete_prebattle_actions")
    require(points[0] == points[1], "viewers disagree on the picked point")
    if after:
        require(saved["baseline"] == baseline, "opposing scouts or reserves changed")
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
        require(re.fullmatch(r"p4s-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Scout receipt")
        check_views(json.loads(path.read_bytes()), after=True, picked=args.picked_first)
        print("PASS — both views show A moved, B and reserves unchanged and B has the next prebattle choice")
        return
    saved = setup.prepare(prefix="p4s-", steps=STEPS)
    saved["baseline"] = check_views(saved)
    path = local / f"p4s-{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Scout failed — {type(error).__name__}") from None
