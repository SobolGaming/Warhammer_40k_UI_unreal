"""Flitting Shadows Normal Move on disposable Core 49.3.0 at 127.0.0.1:19159.

--prepare chooses the issued Ranger grant and stops at A's path editor.
--verify reads both histories after the client moves each Ranger +0.25 in X
and separately declines A's Outcast Ambush window.
Keep the receipt private. Never retry a command or answer the Shooting choice.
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
focus = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_focus.py")))
matches = runpy.run_path(str(helpers / "prepare_p4_charge_move.py"))["matches_path"]
core, digest, ranger = focus.core, focus.digest, focus.ranger
A, B = PLAYERS = focus.PLAYERS
UNIT, MOVE, SHOOT = focus.UNITS[A], focus.MOVE, focus.rect.END
NORMAL, SUBMIT = "normal_move", "submit_parameterized_payload"
STRATAGEM, DECLINE = "use_stratagem", "decline_stratagem_window"
AMBUSH = "aeldari:corsair-coterie:outcast-ambush"
USE = f"use-stratagem:{AMBUSH}:target:{UNIT}"
EVENTS = ["decision_recorded", "movement_activation_completed", "move_units_completed",
          "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
          "battle_phase_completed", "objective_marker_phase_start_proximity_snapshot", "timing_window_opened",
          "timing_window_resolved", "decision_requested", "active_shooting_phase_stratagem_window_opened",
          "decision_recorded", "stratagem_window_declined", "decision_requested"]


def require(ok, message):
    if not ok:
        raise SystemExit(f"P4 Flitting Shadows move failed - {message}")


def prepare():
    # Retain the fresh p4focus game identity and select only the option validated by BF1.
    offer = focus.prepare()
    session, choice = offer["session_id"], offer["baseline"][A]
    require(re.fullmatch(focus.SESSION, session) and choice["viewer"] == A and choice["option"] == focus.GRANT,
            "unexpected game or grant")
    core.command(session, A, choice["revision"], dict(submission_kind="finite_option", option_id=choice["option"]),
                 choice["request"])
    baseline = {}
    for viewer in PLAYERS:
        old = offer["baseline"][viewer]
        row, view, request = focus.snapshot(session, viewer, MOVE)
        require(row["revision"] > old["revision"] and row["rows"] == old["rows"]
                and row["ledgers"] == old["ledgers"], "grant did not advance or changed placements or CP")
        events = ranger.multi.viewer_events(session, viewer, old, row, view)
        focus.check_events(events, old, view, request)
        proposal, editor = view["pending_proposal"], request["interaction"]
        require(re.fullmatch(focus.SHA, proposal["spatial_context_hash"])
                and editor["submission_kind"] == "parameterized" and editor["proposal_kind"] == NORMAL
                and editor["selected_entity_ids"] == [UNIT] and editor["required_inputs"] == ["model_paths", "final_poses"]
                and request["options"][0]["payload"] == {"submission_kind": "parameterized"}, "wrong path editor")
        # BF1 validated every starting row. Bind the exact expected six rows, including B's unchanged model.
        rows = deepcopy(view["battlefield_view"]["authoritative"]["models_by_id"])
        starts = []
        for model, data in rows.items():
            if data["owner_player_id"] == A:
                point = data["pose"]["position"]
                starts.append([model, point["x_inches"], point["y_inches"], data["pose"]["facing_degrees"]])
                point["x_inches"] += 0.25
        baseline[viewer] = dict(row, rows=digest(rows), starts=starts)
    return dict(session_id=session, baseline=baseline)


def shooting(session, viewer, before):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision > before["revision"] and meta["event_cursor"].strip()
            and re.fullmatch(focus.SHA, view["projection_state_hash"]) and meta["projection_state_hash"] == view["projection_state_hash"]
            and view["viewer_player_id"] == viewer and view["stage"] == status["stage"] == "battle"
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["current_setup_step"] is None
            and view["current_battle_phase"] == "shooting" and view["nested_interaction_requests"] == []
            and view["pending_proposal"] is None and status["status_kind"] == "waiting_for_decision"
            and view["active_player_id"] == request["actor_id"] == status["actor_id"] == A
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["decision_type"] == status["decision_type"] == SHOOT and request["is_parameterized"] is False
            and request["request_id"].strip() and status["pending_request_id"] == request["request_id"] != before["request"],
            "expected A's next Shooting choice")
    ctx, options = request["payload"], {o["option_id"]: o["payload"] for o in request["options"]}
    require(ctx["game_id"] == view["game_id"] and ctx["active_player_id"] == A and ctx["phase"] == "shooting"
            and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1 and len(request["options"]) == 2
            and set(options) == {UNIT, "complete_shooting_phase"} and options[UNIT] == dict(unit_instance_id=UNIT)
            and options["complete_shooting_phase"]["skipped_unit_ids"] == [UNIT], "wrong shooter")
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(digest(rows) == before["rows"] and digest(view["public_command_point_ledgers"]) == before["ledgers"],
            "incorrect model row, pose or CP")
    return revision, view


def check_move(record, activation, before, turn):
    issued, result = record["request"], record["result"]
    p = issued["payload"]["proposal_request"]
    key = before["request"]
    require(digest(issued) == before["decision"] and record["record_id"].strip()
            and issued["request_id"] == result["request_id"] == p["request_id"] == key
            and issued["actor_id"] == result["actor_id"] == A and issued["decision_type"] == result["decision_type"] == MOVE
            and result["result_id"].strip() and result["result_id"] != p["source_decision_result_id"]
            and result["selected_option_id"] == SUBMIT, "wrong recorded path decision")
    # Use the original map traversal order even if the new projection presents a different order.
    paths = [dict(model_id=model, poses=[ranger.pose(x, y, angle), ranger.pose(x + 0.25, y, angle)])
             for model, x, y, angle in before["starts"]]
    move = dict(proposal_request_id=key, unit_instance_id=UNIT, movement_phase_action=NORMAL, movement_mode="normal",
                witness=dict(model_paths=paths))
    require(matches(result["payload"], dict(move, proposal_kind=NORMAL)), "wrong ordered Normal Move witness")
    # The activation points to the original action choice, independently of the grant and path request IDs.
    scope = dict(turn, **move, phase="movement", phase_body_status="activation_complete",
                 request_id=p["source_decision_request_id"], result_id=p["source_decision_result_id"],
                 component_unit_instance_ids=[UNIT], displacement_kind=NORMAL)
    require(matches({k: activation[k] for k in scope}, scope), "wrong activation, source action or witness")
    batch = activation["transition_batch"]
    require(batch["placements"] == batch["removals"] == [], "unexpected placements or removals")
    by_model = {path["model_id"]: path for path in paths}
    for group in (batch["displacements"], activation["model_movements"]):
        require(len(group) == 5 and {m["model_instance_id"] for m in group} == set(by_model), "incomplete move")
        for model in group:
            path = by_model[model["model_instance_id"]]
            require(matches([model["start_pose"], model["end_pose"]], path["poses"]), "wrong model endpoints")
    for d in batch["displacements"]:
        require(d["source_phase"] == "movement" and d["source_step"] == "move_units"
                and d["displacement_kind"] == NORMAL
                and matches(d["path_witness"], {"model_paths": [by_model[d["model_instance_id"]]]}), "wrong displacement")
    for moved in activation["model_movements"]:
        require(moved["movement_mode"] == "normal" and moved["path_validation_result"] in activation["path_validation_results"]
                and moved["terrain_path_legality_result"] in activation["terrain_path_legality_results"], "wrong model checks")
    for checks in (activation["path_validation_results"], activation["terrain_path_legality_results"]):
        require(len(checks) == 5 and all(c["is_valid"] is True and c["violations"] == [] for c in checks), "invalid path")
    coherent = activation["coherency_result"]
    require(coherent["status"] == "coherent" and coherent["unit_instance_id"] == UNIT
            and sorted(coherent["model_instance_ids"]) == sorted(by_model) and coherent["violations"] == [],
            "missing Core coherency result")


def check_ambush(request, game):
    """Identify the issued decline in A's first finite Shooting window, before selecting a unit."""
    require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False, "expected finite Shooting stratagem view")
    return ambush_option(ranger.decision(request), game)


def ambush_option(request, game):
    require(request["actor_id"] == A and request["decision_type"] == STRATAGEM and request["request_id"].strip()
            and len(request["options"]) == 2, "wrong Shooting stratagem request")
    options = {row["option_id"]: row for row in request["options"]}
    require(set(options) == {DECLINE, USE} and options[DECLINE]["payload"] == dict(submission_kind=DECLINE),
            "wrong Outcast Ambush choices")
    ctx = request["payload"]["stratagem_context"]
    trigger = dict(selected_unit_instance_ids=[], shot_unit_instance_ids=[], skipped_unit_instance_ids=[])
    expected = dict(game_id=game, battle_round=1, active_player_id=A, phase="shooting", player_id=A,
                    trigger_kind="during_phase", timing_window_id=ctx["timing_window_id"], trigger_payload=trigger)
    require(ctx["timing_window_id"].strip() and digest(request["payload"]) == digest(dict(finite=True, stratagem_context=expected)),
            "wrong Shooting stratagem context")
    use = options[USE]["payload"]
    catalog = use["catalog_record"]
    definition = catalog["definition"]
    require(use["submission_kind"] == STRATAGEM and digest(use["context"]) == digest(ctx)
            and use["target_binding"] == dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT)
            and use["effect_selection"] is None and catalog["disabled"] is False and definition["stratagem_id"] == AMBUSH
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["timing"] == dict(phase="shooting", trigger_kind="during_phase", timing_window_id=None),
            "wrong Outcast Ambush target or definition")
    return options[DECLINE]["option_id"]


def check_decline(offered, opened, record, declined, turn):
    option = ambush_option(offered, turn["game_id"])
    ctx, key = offered["payload"]["stratagem_context"], offered["request_id"]
    scope = dict(turn, phase="shooting", player_id=A, request_id=key)
    require(digest(opened) == digest(dict(scope, phase_body_status="active_shooting_phase_stratagem_pending",
                                          stratagem_context=ctx)), "wrong Shooting window")
    result = record["result"]
    require(record["record_id"].strip() and digest(record["request"]) == digest(offered) and result["result_id"].strip()
            and result["actor_id"] == A and result["decision_type"] == STRATAGEM and result["request_id"] == key
            and result["selected_option_id"] == option and result["payload"] == dict(submission_kind=DECLINE),
            "wrong recorded stratagem decline")
    require(digest(declined) == digest(dict(scope, decision_type=STRATAGEM, result_id=result["result_id"],
                                            timing_window_id=ctx["timing_window_id"], trigger_kind=ctx["trigger_kind"])),
            "wrong declined Shooting window")


def check_events(events, before, view):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected movement history")
    (record, activation, done, control, end, ended, phase, proximity, start, started,
     offered, ambush_window, choice, declined, asked) = (e["payload"] for e in events)
    turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
    check_move(record, activation, before, turn)
    step = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=0)
    next_phase = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(done) == digest(step) and digest(phase) == digest(next_phase)
            and control["game_id"] == view["game_id"] and control["phase"] == "movement"
            and type(control["battle_round"]) is int and control["battle_round"] == 1
            and len(control["record_ids"]) == 1 and control["record_ids"][0].strip(), "wrong phase transition")
    source = proximity["source_objective_control_record"]
    shooting_turn = dict(turn, phase="shooting")
    require(proximity["snapshot_id"].strip() and source["record_id"].strip() and source["timing"] == "phase_end"
            and all(digest({k: row[k] for k in shooting_turn}) == digest(shooting_turn) for row in (proximity, source))
            and proximity["removed_model_ids"] == [] and proximity["objective_ids_by_unit_instance_id"] == {},
            "wrong Shooting proximity snapshot")
    for opened, closed, name, trigger in ((end, ended, "movement", "end_phase"), (start, started, "shooting", "start_phase")):
        window = opened["timing_window"]
        require(digest(opened) == digest(closed) and window["window_id"].strip()
                and digest({k: window[k] for k in turn}) == digest(turn)
                and window["phase"] == window["descriptor"]["phase"] == name
                and window["descriptor"]["trigger_kind"] == trigger, "wrong phase window")
    check_decline(offered, ambush_window, choice, declined, turn)
    require(len({end["timing_window"]["window_id"], start["timing_window"]["window_id"], declined["timing_window_id"]}) == 3
            and len({before["request"], offered["request_id"], asked["request_id"]}) == 3
            and record["record_id"] != choice["record_id"] and record["result"]["result_id"] != declined["result_id"]
            and digest(asked) == digest(ranger.decision(view["pending_decision"])), "wrong next request")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(focus.SESSION, session)
            and set(baseline) == set(PLAYERS), "invalid session")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "request", "cursor", "decision", "rows", "ledgers", "starts"}
                and old["viewer"] == viewer and old["request"].strip() and old["cursor"].strip()
                and type(old["revision"]) is int and old["revision"] > 0
                and all(re.fullmatch(focus.SHA, old[k]) for k in ("decision", "rows", "ledgers")), "invalid receipt")
        starts = old["starts"]
        require(isinstance(starts, list) and len(starts) == 5
                and all(isinstance(item, list) and len(item) == 4 and item[0].strip() and item[0] != focus.FORGE
                        and all(type(value) in (int, float) for value in item[1:]) for item in starts)
                and len({item[0] for item in starts}) == 5 and {tuple(item[1:]) for item in starts} == set(focus.POINTS[A]),
                "invalid Ranger starts")
    for viewer in PLAYERS:
        old = baseline[viewer]
        revision, view = shooting(session, viewer, old)
        events = ranger.multi.viewer_events(session, viewer, old, dict(revision=revision), view)
        check_events(events, old, view)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(r"p4flitting-[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected a private Flitting Shadows receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Move five Rangers +0.25 inches in X without rotating. Decline Outcast Ambush. Stop at the Shooting unit choice.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - five Ranger moves, Outcast Ambush declined, unchanged Forgefiend and CP, and A's pending Shooting choice in both histories")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Flitting Shadows move failed - {type(error).__name__}") from None
