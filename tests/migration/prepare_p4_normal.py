"""Prepare the first Movement unit choice on dedicated Core 49.3.0 at 127.0.0.1:19159.

Create a disposable game. Never retry or resume a command. After A moves the
placed unit four inches along +X, --verify reads both views without mutation.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from types import SimpleNamespace

# Isolated Python (-I) excludes the script directory from sys.path.
scout = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_scout.py"))))
core, check_board = scout.core, scout.check_board
A, B = core.A, core.B
STEPS = (
    *scout.STEPS,
    (A, "select_prebattle_action", "complete_prebattle_actions"),
    (B, "select_prebattle_action", "complete_prebattle_actions"),
)
RESERVES = ("army-alpha:deep-strike-unit", "army-alpha:strategic-reserve-unit")


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Normal Move failed — {message}")


def check_views(saved, after=False, picked=False):
    session = saved["session_id"]
    require(re.fullmatch(r"session-p4n-[0-9a-f]{32}", session), "invalid session")
    expected = RESERVES if after else (*RESERVES, scout.setup.UNITS[A])
    baseline = {}
    points = []
    for viewer in (A, B):
        metadata = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(metadata, session, viewer)
        revision, view = core.projection(session, viewer)
        require(metadata["session_state"] == "active" and metadata["session_revision"] == revision
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and metadata["game_id"] == view["game_id"], "inconsistent projection")
        require(view["stage"] == "battle" and view["battle_round"] == 1 and view["current_setup_step"] is None
                and view["current_battle_phase"] == "movement" and view["active_player_id"] == A,
                "expected A's first Movement phase")
        # Both projections carry the public decision. Only A can act on it.
        scout.setup.check_offer(view, A, "select_movement_unit", expected[0])
        actual = [item["option_id"] for item in view["pending_decision"]["options"]]
        require(sorted(actual) == sorted(expected), "unexpected remaining units")
        first, digest = check_board(view, saved["scouts"], after, picked)
        points.append(first)
        baseline[viewer] = digest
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
        require(re.fullmatch(r"p4n-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Normal Move receipt")
        check_views(json.loads(path.read_bytes()), after=True, picked=args.picked_first)
        print("PASS — both views show A moved, B and reserves unchanged and only A's two reserve choices remain")
        return
    saved = scout.setup.prepare(prefix="p4n-", steps=STEPS)
    saved["baseline"] = check_views(saved)
    path = local / f"p4n-{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Normal Move failed — {type(error).__name__}") from None
