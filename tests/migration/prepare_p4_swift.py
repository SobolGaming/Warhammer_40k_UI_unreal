"""Swift as the Wind on disposable Core 49.3.0 at 127.0.0.1:19159.

--prepare stops at A's Battle Focus choice. The client selects Swift and moves.
--verify reads both players' public histories through B's unanswered Fire
Overwatch offer. Keep the receipt private and never retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
rifle = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_rifle.py")))
overwatch = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_overwatch.py")))
core, focus, digest = rifle.core, rifle.focus, rifle.digest
A, B = PLAYERS = focus.PLAYERS
PREFIX = "p4swift-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
MOVEMENT = ["decision_recorded", "movement_activation_completed", "move_units_completed",
            "end_boundary_objective_control_determined", "timing_window_opened",
            "reaction_window_opened", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Swift as the Wind failed - {reason}")


def balances(view):
    for kind, expected in (("command", 1), ("victory", 0)):
        ledger = view[f"public_{kind}_point_ledgers"]
        require(len(ledger) == 2 and {row["player_id"] for row in ledger} == set(PLAYERS)
                and all(type(row[kind + "_points"]) is int and row[kind + "_points"] == expected
                        for row in ledger), "unexpected player balances")
    return digest([view["public_command_point_ledgers"], view["public_victory_point_ledgers"]])


def prepare():
    session, revision, request_id = focus.start(prefix=PREFIX, points=rifle.POINTS)
    require(re.fullmatch(SESSION, session), "wrong setup session")
    baseline = {}
    for viewer in PLAYERS:
        row, view, request = focus.snapshot(session, viewer, focus.SELECT, points=rifle.POINTS)
        choice = focus.offer(request, view["game_id"], hook=focus.SWIFT)
        if viewer == A:
            require((row["revision"], row["request"]) == (revision, request_id), "stale grant")
        # Preserve each model's identity, orientation and all non-position fields.
        rows = deepcopy(view["battlefield_view"]["authoritative"]["models_by_id"])
        starts = []
        for model, data in rows.items():
            if data["owner_player_id"] == A:
                pose = data["pose"]
                point = pose["position"]
                starts.append([model, point["x_inches"], point["y_inches"], pose["facing_degrees"]])
                point["x_inches"] += 0.25
        require(len(starts) == 5 and len(rows) == 6, "wrong unit sizes")
        baseline[viewer] = dict(row, option=choice["option_id"], starts=starts, rows=digest(rows),
                                ledgers=balances(view), display=digest(view["model_display_by_id"]))
    return dict(session_id=session, baseline=baseline)


def check_history(events, before, view):
    require(len(events) == 4 + len(MOVEMENT) and [e["event_type"] for e in events[4:]] == MOVEMENT
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events),
            "unexpected Swift or movement history")
    game = view["game_id"]
    issued = focus.check_grant_history(events[:4], before, game, hook=focus.SWIFT)
    path = issued["payload"]["proposal_request"]
    record, activation, done, control, end, opened, asked = (e["payload"] for e in events[4:])
    require(re.fullmatch(focus.SHA, path["spatial_context_hash"])
            and issued["options"][0]["payload"] == dict(submission_kind="parameterized")
            and events[0]["payload"]["record_id"].strip()
            and events[0]["payload"]["result"]["result_id"] != record["result"]["result_id"],
            "wrong path offer or decisions")
    turn = dict(game_id=game, battle_round=1, active_player_id=A)
    move = dict(before, request=issued["request_id"], decision=digest(issued))
    rifle.flitting.check_move(record, activation, move, turn)
    step = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=0)
    require(digest(done) == digest(step) and control["game_id"] == game and control["phase"] == "movement"
            and type(control["battle_round"]) is int and control["battle_round"] == 1
            and len(control["record_ids"]) == 1 and control["record_ids"][0].strip(), "wrong end of movement")

    # The phase-end window and the nested reaction have different window IDs.
    request, proposal = view["pending_decision"], view["pending_proposal"]
    payload = request["payload"]
    reaction = payload["reaction_window"]
    parent = dict(phase="movement", step="end_movement_phase_reactions")
    require(digest(asked) == digest(rifle.ranger.decision(request))
            and opened["request_id"] == request["request_id"] not in (before["request"], issued["request_id"])
            and opened["parent_phase"] == parent["phase"] and opened["parent_step"] == parent["step"]
            and payload["parent"] == parent and payload["interrupts_parent"] is True
            and digest(opened["reaction_window"]) == digest(reaction)
            and reaction["blocks_parent"] is True and reaction["eligible_player_ids"] == [B]
            and digest(payload["handler_payload"]) == digest(dict(declinable=True, proposal_request=proposal)),
            "wrong unanswered reaction")
    for window in (end["timing_window"], reaction["timing_window"]):
        require(window["window_id"].strip() and digest({k: window[k] for k in turn}) == digest(turn)
                and window["phase"] == window["descriptor"]["phase"] == "movement"
                and window["descriptor"]["trigger_kind"] == "end_phase", "wrong movement window")
    catalog = proposal["catalog_record"]
    cost = catalog["definition"]["command_point_cost"]
    require(proposal["context"]["timing_window_id"] == reaction["timing_window"]["window_id"]
            != end["timing_window"]["window_id"] and catalog["disabled"] is False
            and type(cost) is int and cost == 1, "wrong Fire Overwatch offer")


def verify_view(session, viewer, before):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision > before["revision"] and meta["event_cursor"].strip()
            and re.fullmatch(focus.SHA, view["projection_state_hash"]) and meta["projection_state_hash"] == view["projection_state_hash"]
            and view["viewer_player_id"] == viewer and view["viewer_role"] == "player"
            and type(view["battle_round"]) is int and view["nested_interaction_requests"] == []
            and status["stage"] == "battle" and status["status_kind"] == "waiting_for_decision"
            and status["actor_id"] == B and status["decision_type"] == request["decision_type"]
            and status["pending_request_id"] == request["request_id"]
            and request["schema_version"] == "decision-request-view-v6-viewer-identities", "stale or wrong successor")
    overwatch.check_reaction(view, require_offer=True)
    require(focus.board(view, points=rifle.MOVED) == before["rows"] and balances(view) == before["ledgers"]
            and digest(view["model_display_by_id"]) == before["display"], "model or balance drift")
    events = rifle.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
    check_history(events, before, view)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS), "wrong session")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(row["viewer"] == viewer and row["option"] == focus.SWIFT and row["request"].strip()
                and type(row["revision"]) is int and row["revision"] > 0 and row["cursor"].strip()
                and all(re.fullmatch(focus.SHA, row[k]) for k in ("rows", "decision", "display", "ledgers"))
                and len(row["starts"]) == len({start[0] for start in row["starts"]}) == 5, "invalid receipt")
    for viewer in PLAYERS:
        verify_view(session, viewer, baseline[viewer])


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            saved = prepare()
            json.dump(saved, stream, allow_nan=False)
        print("Choose Swift as the Wind as A. Move all five Rangers +0.25 inches in X. Leave Fire Overwatch unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        require(os.environ.get("WH_P4SWIFT_DISPOSABLE_SESSION", saved["session_id"]) == saved["session_id"],
                "wrong client session")
        verify(saved)
        print("PASS - both histories confirm one Swift token, five Ranger paths and B's unanswered Fire Overwatch.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Swift as the Wind failed - {type(error).__name__}") from None
