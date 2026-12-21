"""Skip one Scout unit at Shooting on dedicated Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5skip494-<32 lowercase hex>.json
receipt. Preparation declines B's Fire Overwatch and leaves A's shooter selection
unanswered. In Unreal complete Shooting once and leave B's Movement unanswered.
Verification only reads the two player histories. Never retry or share the receipt.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import deque
from pathlib import Path
from types import SimpleNamespace

volley = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_volley494.py"))))
ow, core, digest = volley.ow, volley.core, volley.digest
A, B = PLAYERS = ow.PLAYERS
UNIT = ow.p4.setup.UNITS[A]
COMPLETE = "complete_shooting_phase"
PREFIX = "p5skip494-"
VARIABLE = "WH_P5SKIP494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Shooting completion failed - {reason}")


def scouts(view, old):
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(digest(models) == old["models"], "changed board or reserves")
    placed = {p: [key for key, row in models.items() if row["owner_player_id"] == p and row["state"] == "placed"]
              for p in PLAYERS}
    require(all(len(ids) == 5 for ids in placed.values()), "wrong Scout count")
    wounds = dict.fromkeys(placed[B], 2)
    volley.health(view, placed, wounds)
    return wounds


def completion(game):
    return dict(game_id=game, battle_round=1, active_player_id=A, phase="shooting",
                phase_body_status="shooting_phase_complete", skipped_unit_ids=[UNIT])


def shooting_offer(view):
    ow.shoot.check_offer(view, ow.shoot.UNIT)
    request = view["pending_decision"]
    ui = request["interaction"]
    limits = ui["constraints"]
    options = request["options"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["interaction_kind"] == "entity_selection" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and limits["entity_kinds"] == ["unit"]
            and limits["candidate_option_ids"] == [o["option_id"] for o in options],
            "wrong shooter interaction or order")
    choice, = (o for o in options if o["option_id"] == COMPLETE)
    expected = dict(completion(view["game_id"]), submission_kind=COMPLETE)
    require(digest(choice["payload"]) == digest(expected), "wrong skipped unit or phase")


def prepare():
    # The stationary fixture uses the unmodified roster and leaves B at Overwatch.
    saved = ow.prepare()
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(ow.SESSION, session) and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(before) == set(PLAYERS), "wrong setup")
    decline = dict(submission_kind="parameterized_payload", payload=dict(submission_kind="decline_stratagem_window"))
    ow.command(session, B, before[B]["revision"], decline, before[B]["request"], prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        old = before[viewer]
        row, view = ow.snapshot(session, viewer)
        require(row["revision"] > old["revision"] and row["ledgers"] == old["ledgers"], "stale decline or CP change")
        ow.check_history(ow.multi.viewer_events(session, viewer, old, row, view), old, view)
        shooting_offer(view)
        scouts(view, old)
        vp = view["public_victory_point_ledgers"]
        require(len(vp) == 2 and {p["player_id"] for p in vp} == set(PLAYERS)
                and all(type(p["victory_points"]) is int and p["victory_points"] == 0 for p in vp), "wrong VP")
        baseline[viewer] = dict(row, vp=digest(vp))
    return dict(saved, baseline=baseline)


def check_history(events, old, view):
    ids = [e["event_id"] for e in events]
    require(all(key.strip() for key in ids) and len(ids) == len(set(ids)), "missing or repeated event ID")
    queue = deque(events)
    record = volley.take(queue, "decision_recorded")["payload"]
    request, result = record["request"], record["result"]
    require(digest(request) == old["decision"] and request["request_id"] == old["request"]
            and request["actor_id"] == A and request["decision_type"] == ow.shoot.UNIT
            and record["record_id"].strip() and result["result_id"].strip(), "wrong recorded decision")
    done = completion(view["game_id"])
    payload = dict(done, submission_kind=COMPLETE)
    offered, = (o for o in request["options"] if o["option_id"] == COMPLETE)
    expected = dict(actor_id=A, decision_type=ow.shoot.UNIT, request_id=old["request"],
                    selected_option_id=COMPLETE, result_id=result["result_id"], payload=payload)
    require(digest(offered["payload"]) == digest(payload) and digest(result) == digest(expected),
            "wrong selection or skipped unit")
    # Explicit completion has two events. Automatic exhaustion has only one.
    for kind, body in (("shooting_phase_completion_declared", done),
                       ("shooting_phase_completed", dict(done, phase_body_status="complete"))):
        require(digest(volley.take(queue, kind)["payload"]) == digest(body), "wrong Shooting completion")
    # The same no-combat turn transition checks all windows, public ledgers,
    # private checkpoint ownership and the exact surviving B unit and models.
    volley.movement(queue, view, old, scouts(view, old))


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(ow.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("models", "ledgers", "decision", "vp")
    for viewer, old in baseline.items():
        require(set(old) == {"viewer", "request", "revision", "cursor", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "wrong player receipt")
    for viewer, old in baseline.items():
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        ow.metadata(meta, session, viewer)
        status, request = meta["lifecycle_status"], view["pending_decision"]
        require(type(revision) is int and revision == meta["session_revision"] and 0 < revision - old["revision"] <= 500
                and view["viewer_role"] == "player" and view["viewer_player_id"] == viewer
                and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
                and meta["terminal_reason"] is None and view["stage"] == status["stage"] == "battle"
                and view["current_setup_step"] is None and view["nested_interaction_requests"] == []
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and view["active_player_id"] == B and view["current_battle_phase"] == "movement"
                and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"] == B
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and request["request_id"].strip() and status["pending_request_id"] == request["request_id"] != old["request"]
                and status["decision_type"] == request["decision_type"] == "select_movement_unit",
                "wrong player checkpoint or next choice")
        events = ow.multi.viewer_events(session, viewer, old, dict(revision=revision), view)
        check_history(events, old, view)


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = volley.squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Complete Shooting once as A, skipping the Scout unit. Leave B's Movement unanswered.")
    else:
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one skipped Scout unit, no attacks, unchanged models and VP, "
              "2 CP each and B's unanswered Movement selection.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Shooting completion failed - {type(error).__name__}") from None
