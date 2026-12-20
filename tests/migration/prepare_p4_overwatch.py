"""Prepare B's Fire Overwatch on dedicated Core 49.3.0 at 127.0.0.1:19159.

Create one disposable game and stop before the reaction. Never retry or
resume a command. After the client's diagnostic, --verify only reads views.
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
STEPS = normal.STEPS + tuple(
    step
    for unit in (setup.UNITS[A], *normal.RESERVES)
    for step in (
        (A, "select_movement_unit", unit),
        (A, "select_movement_action", "remain_stationary"),
    )
)


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Overwatch failed — {message}")


def check_reaction(view, *, require_offer=False):
    require(view["stage"] == "battle" and view["battle_round"] == 1 and view["current_setup_step"] is None
            and view["current_battle_phase"] == "movement" and view["active_player_id"] == A,
            "expected A's first Movement phase")
    pending = view["pending_decision"]
    request_id = setup.check_offer(view, B, "submit_stratagem_target_proposal", None)
    require(isinstance(request_id, str) and request_id.strip(), "missing reaction identity")
    if require_offer or view["viewer_player_id"] == B:
        options = pending["options"]
        require(pending["payload"]["declinable"] is True and len(options) == 1
                and options[0]["option_id"] == "submit_parameterized_payload"
                and options[0]["label"] == "Submit Parameterized Payload"
                and options[0]["payload"] == {"submission_kind": "parameterized"},
                "expected one declinable parameterized offer")
        proposal = view["pending_proposal"]
        require(proposal == pending["payload"]["proposal_request"] and proposal["request_id"] == request_id
                and proposal["actor_id"] == B and proposal["decision_type"] == pending["decision_type"]
                and proposal["proposal_kind"] == "stratagem_target_binding"
                and proposal["catalog_record"]["definition"]["stratagem_id"] == "fire-overwatch"
                and proposal["target_binding"] is None and proposal["effect_selection"] is None,
                "expected B's unbound Fire Overwatch proposal")
        target = proposal["catalog_record"]["definition"]["target_spec"]
        require(target["enumerable"] is False and target["target_kind"] == "friendly_unit"
                and target["target_policy_id"] == "out_of_phase_shooting_unit", "unexpected target kind")
        context = proposal["context"]
        window = context["timing_window_id"]
        require(context["game_id"] == view["game_id"] and context["player_id"] == B
                and context["active_player_id"] == A and context["battle_round"] == 1
                and context["phase"] == "movement" and context["trigger_kind"] == "end_phase"
                and isinstance(window, str) and window.strip() and context["trigger_payload"] == {
                    "timing_window_id": window, "trigger_window": "end_opponent_movement_phase",
                }, "wrong Fire Overwatch timing")
    # Compare the entire issued request only within its original viewer.
    issued = json.dumps([pending, view["pending_proposal"]], sort_keys=True, allow_nan=False)
    return hashlib.sha256(issued.encode()).hexdigest()


def snapshot(saved):
    session = saved["session_id"]
    require(re.fullmatch(r"session-p4rx-[0-9a-f]{32}", session), "invalid session")
    baseline = {}
    for viewer in (A, B):
        metadata = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(metadata, session, viewer)
        revision, view = core.projection(session, viewer)
        state_hash = view["projection_state_hash"]
        require(metadata["session_state"] == "active" and type(revision) is int and revision >= 0
                and type(metadata["session_revision"]) is int and metadata["session_revision"] == revision
                and re.fullmatch(r"[0-9a-f]{64}", state_hash) and metadata["projection_state_hash"] == state_hash
                and metadata["game_id"] == view["game_id"] == session.removeprefix("session-"),
                "inconsistent projection")
        _, board = normal.check_board(view, saved["scouts"], after=False, picked=False)
        baseline[viewer] = {"revision": revision, "hash": state_hash, "board": board, "request": check_reaction(view)}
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
        require(re.fullmatch(r"p4rx-[0-9a-f]{32}\.json", path.name)
                and path.resolve() == local / path.name and path.is_file() and path.stat().st_size <= 4096,
                "expected a private Overwatch receipt")
        saved = json.loads(path.read_bytes())
        require(snapshot(saved) == saved["baseline"], "viewer revision, projection, board or request changed")
        print("PASS — both views unchanged and B's Fire Overwatch remains pending")
        return
    saved = setup.prepare(prefix="p4rx-", steps=STEPS)
    saved["baseline"] = snapshot(saved)
    path = local / f"p4rx-{secrets.token_hex(16)}.json"
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(path)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Overwatch failed — {type(error).__name__}") from None
