"""Verify one ground Charge Move against the selected target. Use a dedicated 49.3.0 host."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

target = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_charge_target.py"))))
A, B, core, rect, units = target.A, target.B, target.core, target.rect, target.units
roll, multi, digest = target.charge.roll, target.charge.multi, target.digest
END = (29.5, 57.46, 180)


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Charge Move failed — {reason}")


def prepare():
    saved = target.prepare()
    session = saved["session_id"]
    original = saved["baseline"][B]
    core.command(session, B, original["revision"], {"submission_kind": "finite_option", "option_id": original["option"]},
                 original["request"])
    target.verify(saved)
    baseline = {}
    for viewer in (A, B):
        row, view, request = target.snapshot(session, viewer, target.MOVE)
        context = view["pending_proposal"]["context"]
        summary = saved["baseline"][viewer]["summary"]
        require(context["target_selection"]["target_ids"] == [units[A]]
                and context["target_selection"]["request_id"] == saved["baseline"][viewer]["request"]
                and context["charge_move_required_target_unit_instance_ids"] == []
                and context["charge_roll"]["request"]["take_to_the_skies"] is False
                and context["maximum_distance_inches"] == summary["limit"], "wrong committed ground Charge")
        row.update(summary=summary)
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    rect.POSES[A], rect.POSES[B] = target.A_END, END
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(meta, session, viewer)
        request = view["pending_decision"]
        require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
                and type(revision) is int and revision > original["revision"] and type(meta["session_revision"]) is int
                and revision == meta["session_revision"] and view["viewer_player_id"] == viewer
                and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
                and meta["projection_state_hash"] == view["projection_state_hash"] and view["stage"] == "battle"
                and view["current_setup_step"] is None and view["battle_round"] == 1
                and view["current_battle_phase"] == "charge" and view["active_player_id"] == B
                and view["pending_proposal"] is None and request["is_parameterized"] is False
                and sorted(o["label"] for o in request["options"]) == ["Crushing Impact", "Decline Stratagem Window"]
                and request["request_id"].strip() and request["request_id"] != original["request"]
                and digest(roll.ledger_map(view)) == original["ledgers"], "wrong view or unexpected CP change")
        rect.check_models(view)
        events = multi.viewer_events(session, viewer, original, dict(revision=revision), view)
        check_events(events, view["game_id"], original, request)


KINDS = ["decision_recorded", "charge_move_completed", "decision_requested", "move_completed_stratagem_window_opened"]


def matches_path(actual, expected):
    # JSON booleans compare equal to 0 or 1 in Python, but cannot represent coordinates.
    if isinstance(expected, dict):
        return (isinstance(actual, dict) and actual.keys() == expected.keys()
                and all(matches_path(actual[key], value) for key, value in expected.items()))
    if isinstance(expected, list):
        return (isinstance(actual, list) and len(actual) == len(expected)
                and all(matches_path(value, goal) for value, goal in zip(actual, expected)))
    if type(expected) in (int, float):
        return type(actual) in (int, float) and actual == expected
    return actual == expected


def check_events(events, game, original, request):
    require([e["event_type"] for e in events] == KINDS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "wrong Charge Move history")
    record = events[0]["payload"]
    issued, result = record["request"], record["result"]
    proposal = issued["payload"]["proposal_request"]
    context = proposal["context"]
    require(digest(issued) == original["decision"] and issued["actor_id"] == result["actor_id"] == B
            and issued["request_id"] == result["request_id"] == original["request"] == proposal["request_id"]
            and issued["decision_type"] == result["decision_type"] == target.MOVE and result["result_id"].strip()
            and result["selected_option_id"] == "submit_parameterized_payload"
            and context["target_selection"]["target_ids"] == [units[A]]
            and context["maximum_distance_inches"] == original["summary"]["limit"], "wrong Charge Move source")
    poses = [dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=angle))
             for x, y, angle in (target.END, END)]
    witness = dict(model_paths=[dict(model_id=rect.MODELS[B], poses=poses)])
    expected = dict(proposal_kind="charge_move", movement_phase_action="charge_move", movement_mode="charge",
                    proposal_request_id=original["request"], unit_instance_id=units[B],
                    charge_target_unit_instance_ids=[units[A]], witness=witness)
    require(matches_path(result["payload"], expected), "wrong recorded path or committed target")
    completed, asked, opened = [event["payload"] for event in events[1:]]
    for item in (completed, opened):
        require(item["game_id"] == game and item["phase"] == "charge" and item["active_player_id"] == B
                and type(item["battle_round"]) is int and item["battle_round"] == 1, "wrong phase or actor")
    validation = completed["proposal_validation"]
    require(completed["request_id"] == completed["proposal_request_id"] == original["request"]
            and completed["result_id"] == result["result_id"] and completed["unit_instance_id"] == units[B]
            and completed["maximum_distance_inches"] == original["summary"]["limit"]
            and completed["phase_body_status"] == "charge_move_completed" and completed["movement_mode"] == "charge"
            and completed["selected_target_unit_instance_ids"] == [units[A]] and validation["is_valid"] is True
            and validation["status"] == "valid" and validation["proposal_kind"] == "charge_move"
            and validation["proposal_request_id"] == original["request"] and validation["violations"] == [],
            "wrong Charge completion or validation")
    batch, endpoint = completed["transition_batch"], completed["endpoint_witness"]
    require(batch["placements"] == batch["removals"] == [] and len(batch["displacements"]) == 1
            and endpoint["engaged_target_unit_instance_ids"] == endpoint["selected_target_unit_instance_ids"] == [units[A]]
            and endpoint["non_target_engaged_unit_instance_ids"] == [], "wrong target engagement or transition")
    moved = batch["displacements"][0]
    movements = completed["model_movements"]
    require(len(movements) == 1 and movements[0]["model_instance_id"] == rect.MODELS[B]
            and movements[0]["movement_mode"] == "charge" and movements[0]["maximum_distance_inches"] == original["summary"]["limit"]
            and matches_path(movements[0]["start_pose"], poses[0]) and matches_path(movements[0]["end_pose"], poses[1]), "wrong model movement")
    require(moved["source_phase"] == "charge" and moved["source_step"] == moved["displacement_kind"] == "charge_move"
            and moved["model_instance_id"] == rect.MODELS[B] and matches_path(moved["start_pose"], poses[0])
            and matches_path(moved["end_pose"], poses[1]) and matches_path(moved["path_witness"], witness), "wrong vehicle displacement")
    effect = completed["persisting_effect"]
    detail = effect["effect_payload"]
    require(effect["owner_player_id"] == B and effect["target_unit_instance_ids"] == [units[B]]
            and detail["effect_kind"] == "charge_grants_fights_first"
            and detail["proposal_request_id"] == original["request"] and detail["decision_result_id"] == result["result_id"],
            "missing Charge effect")
    trigger = asked["payload"]["stratagem_context"]
    event = trigger["trigger_payload"]
    require(digest(asked) == digest(roll.decision_fields(request)) and asked["decision_type"] == "use_stratagem"
            and asked["request_id"] == opened["request_id"] and asked["request_id"] != original["request"]
            and asked["actor_id"] == opened["player_id"] == trigger["player_id"] == B
            and digest(trigger) == digest(opened["stratagem_context"])
            and trigger["trigger_kind"] == "after_unit_ends_charge_move"
            and event["triggering_unit_instance_id"] == units[B] and event["trigger_event_id"] == events[1]["event_id"],
            "wrong post-move window")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p4chmove-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Charge receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one completed Charge Move, both viewer histories and pending stratagem")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Charge Move")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Charge Move failed — {type(error).__name__}") from None
