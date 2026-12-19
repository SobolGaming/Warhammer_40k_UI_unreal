"""Path of the Outcast on a dedicated Core 49.3.0 host at 127.0.0.1:19159.

--prepare selects B's Rangers and stops at their path request.
--prepare-recovery also records one invalid path and verifies the new request.
--verify checks both histories after one +0.25 inch X translation in the client.
Never resume setup, retry a mutation or answer A's next unit selection.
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

helpers = Path(__file__).resolve().parent
surge = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p4_surge.py")))
matches = runpy.run_path(str(helpers / "prepare_p4_charge_move.py"))["matches_path"]
core, digest, A, B, RANGERS = surge.core, surge.digest, surge.A, surge.B, surge.REACTOR
UNIT, SUBMIT = "select_movement_unit", "submit_parameterized_payload"


def require(ok, message):
    if not ok:
        raise SystemExit(f"P4 Ranger path failed — {message}")


def poses(view, *, shift=False):
    """Scope the comparison to the exact model identity, physical membership and pose."""
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    result = {}
    for model, row in rows.items():
        unit, owner = row["unit_instance_id"], row["owner_player_id"]
        point = row["pose"]["position"]
        x, y, z, facing = point["x_inches"], point["y_inches"], point["z_inches"], row["pose"]["facing_degrees"]
        require(model.strip() and row["model_instance_id"] == model and row["entity_kind"] == "model"
                and row["state"] == "placed" and row["rules_unit_instance_id"] == unit
                and unit in (surge.MOVER, surge.NEXT, RANGERS) and owner == (B if unit == RANGERS else A)
                and all(type(v) in (int, float) for v in (x, y, z, facing)) and z == 0, "unexpected placed model")
        if shift and unit == RANGERS:
            x += 0.25
        result[model] = [unit, owner, float(x), float(y), float(z), float(facing)]
    require(len(result) == 15 and all(sum(r[0] == unit for r in result.values()) == 5
            for unit in (surge.MOVER, surge.NEXT, RANGERS)), "missing Ranger models")
    return result


def witness(models):
    require(len(models) == len(set(models)) == 5 and all(model.strip() for model in models), "wrong path membership")
    paths = []
    for model, (x, y, facing) in zip(models, surge.points(RANGERS, True), strict=True):
        paths.append(dict(model_id=model, poses=[surge.pose(x, y, facing), surge.pose(x + 0.25, y, facing)]))
    return {"model_paths": sorted(paths, key=lambda item: item["model_id"])}


def answer(proposal, models):
    # The mode belongs to the nested descriptor. This request has no context.movement_mode.
    require(proposal["proposal_kind"] == proposal["movement_phase_action"] == "surge_move"
            and proposal["unit_instance_id"] == RANGERS and proposal["actor_id"] == B
            and "movement_mode" not in proposal["context"]
            and proposal["context"]["descriptor"]["movement_mode"] == "normal", "unexpected reaction mode")
    return dict(proposal_request_id=proposal["request_id"], proposal_kind=proposal["proposal_kind"],
                movement_phase_action=proposal["movement_phase_action"], unit_instance_id=proposal["unit_instance_id"],
                witness=witness(models))


def prepare():
    offered = surge.prepare()
    session = offered["session_id"]
    choice = offered["baseline"][B]
    core.command(session, B, choice["revision"], {"submission_kind": "finite_option", "option_id": choice["option"]},
                 choice["request"])
    baseline = {}
    for viewer in (B, A):
        old = offered["baseline"][viewer]
        row, view, request = surge.snapshot(session, viewer, surge.MOVE)
        require(row["rows"] == old["rows"] and row["ledgers"] == old["ledgers"], "selection changed board or CP")
        surge.check_events(surge.multi.viewer_events(session, viewer, old, row, view), old, view, request)
        group = surge.board(view, True)[RANGERS]
        row.update(models=[group[point] for point in surge.points(RANGERS, True)], limit=old["limit"],
                   expected=digest(poses(view, shift=True)))
        baseline[viewer] = row
    require(baseline[A]["expected"] == baseline[B]["expected"], "inconsistent public membership or poses")
    return dict(session_id=session, baseline=baseline)


def read_after(session, viewer, before):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision > before["revision"] and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"], "no new authoritative player view")
    events = surge.multi.viewer_events(session, viewer, before, {"revision": revision}, view)
    return view, events


def check_next(view, before):
    request = view["pending_decision"]
    require(view["stage"] == "battle" and view["current_setup_step"] is None and view["battle_round"] == 1
            and view["active_player_id"] == A and view["current_battle_phase"] == "movement"
            and view["pending_proposal"] is None and request["actor_id"] == A and request["decision_type"] == UNIT
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["request_id"].strip() and request["request_id"] != before["request"]
            and request["is_parameterized"] is False, "expected A's next movement selection")
    public = poses(view)
    require(digest(public) == before["expected"] and digest(view["public_command_point_ledgers"]) == before["ledgers"],
            "incorrect displacement, changed membership or CP")
    option, = request["options"]
    row = option["payload"]
    remaining = sorted(model for model, data in public.items() if data[0] == surge.NEXT)
    require(option["option_id"] == row["unit_instance_id"] == surge.NEXT and row["unit_location"] == "battlefield"
            and row["component_unit_instance_ids"] == [surge.NEXT] and sorted(row["model_instance_ids"]) == remaining,
            "expected only A's untouched squad")
    return request


def check_move(resolved, proposal, result, expected, before):
    descriptor = proposal["context"]["descriptor"]
    timing = descriptor["trigger_timing"]
    require(resolved["game_id"] == proposal["game_id"] and resolved["battle_round"] == 1
            and resolved["active_player_id"] == A and resolved["phase"] == "movement"
            and resolved["unit_instance_id"] == RANGERS and resolved["request_id"] == before["request"]
            and resolved["result_id"] == result["result_id"] and resolved["phase_body_status"] == "triggered_movement_resolved"
            and resolved["source_rule_id"] == descriptor["source_rule_id"] == surge.SOURCE
            and resolved["trigger_timing"] == timing and resolved["triggered_movement_kind"] == "triggered"
            and resolved["displacement_kind"] == "triggered_move" and resolved["movement_mode"] == "normal"
            and resolved["movement_phase_action"] is None and type(resolved["movement_inches"]) in (int, float)
            and resolved["movement_inches"] == before["limit"] == descriptor["max_distance_inches"],
            "wrong Ranger movement resolution")
    batch = resolved["transition_batch"]
    require(batch["placements"] == batch["removals"] == [], "unexpected additions or removals")
    paths = {p["model_id"]: p for p in expected["witness"]["model_paths"]}
    for group in (batch["displacements"], resolved["model_movements"]):
        require(len(group) == 5 and {m["model_instance_id"] for m in group} == set(paths), "incomplete movement")
        for model in group:
            path = paths[model["model_instance_id"]]
            require(matches([model["start_pose"], model["end_pose"]], path["poses"]), "wrong model endpoints")
    for moved in resolved["model_movements"]:
        require(type(moved["movement_inches"]) in (int, float) and moved["movement_inches"] == before["limit"]
                and moved["path_validation_result"] in resolved["path_validation_results"]
                and moved["terrain_path_legality_result"] in resolved["terrain_path_legality_results"],
                "inconsistent per-model move checks")
    for moved in batch["displacements"]:
        require(moved["source_phase"] == "movement" and moved["source_step"] == timing["source_step"]
                and moved["source_rule_id"] == surge.SOURCE and moved["source_event_id"] == timing["source_event_id"]
                and moved["displacement_kind"] == "triggered_move"
                and matches(moved["path_witness"], {"model_paths": [paths[moved["model_instance_id"]]]}),
                "wrong displacement source or per-model path")
    for group in (resolved["path_validation_results"], resolved["terrain_path_legality_results"]):
        require(len(group) == 5 and all(item["is_valid"] is True and item["violations"] == [] for item in group),
                "missing or invalid Core path checks")
    coherent = resolved["coherency_result"]
    require(coherent["status"] == "coherent" and coherent["unit_instance_id"] == RANGERS
            and sorted(coherent["model_instance_ids"]) == sorted(paths) and coherent["violations"] == [],
            "missing Core coherency check")


def check_events(events, before, request):
    require([e["event_type"] for e in events] == [
        "decision_recorded", "triggered_movement_resolved", "decision_requested",
    ] and all(e["event_id"].strip() for e in events) and len({e["event_id"] for e in events}) == len(events),
            "unexpected path history")
    record, resolved, issued = (e["payload"] for e in events)
    old, result = record["request"], record["result"]
    proposal = old["payload"]["proposal_request"]
    require(digest(old) == before["decision"] and old["request_id"] == before["request"]
            and old["actor_id"] == result["actor_id"] == B and old["decision_type"] == result["decision_type"] == surge.MOVE
            and proposal["request_id"] == result["request_id"] == before["request"] and result["result_id"].strip()
            and result["selected_option_id"] == SUBMIT and digest(issued) == digest(surge.decision(request)),
            "stale path, wrong viewer or unlinked decision")
    expected = answer(proposal, before["models"])
    require(matches(result["payload"], expected), "wrong submitted PathWitness")
    check_move(resolved, proposal, result, expected, before)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p4surge-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid game")
    latest = {}
    for viewer in (B, A):
        before = baseline[viewer]
        require(before["viewer"] == viewer and type(before["revision"]) is int and before["revision"] >= 0
                and before["cursor"].strip() and before["request"].strip()
                and all(re.fullmatch(r"[a-f0-9]{64}", before[key]) for key in ("decision", "expected", "ledgers"))
                and type(before["limit"]) in (int, float) and before["limit"] in range(1, 7), "invalid receipt")
        view, events = read_after(session, viewer, before)
        latest[viewer] = view, events
    for viewer, (view, events) in latest.items():
        request = check_next(view, baseline[viewer])
        check_events(events, baseline[viewer], request)


def recovery_game():
    """Record one well-formed but overlong path before opening the editor."""
    saved = prepare()
    session = saved["session_id"]
    before = saved["baseline"][B]
    cid = "ranger-invalid-" + secrets.token_hex(16)
    payload = dict(proposal_request_id=before["request"], proposal_kind="surge_move",
                   movement_phase_action="surge_move", unit_instance_id=RANGERS, witness=witness(before["models"]))
    for path in payload["witness"]["model_paths"]:
        path["poses"][1]["position"]["x"] = path["poses"][0]["position"]["x"] - 7
    result = core.request(B, f"/sessions/{session}/commands", dict(
        schema_version="session-command-envelope-v3-viewer-identities", session_id=session, command_id=cid,
        expected_session_revision=before["revision"], request_id=before["request"], result_id=cid + "-result",
        submission=dict(submission_kind="parameterized_payload", payload=payload)), expected=422)
    core.check_metadata(result["session"], session, B)
    require(result["schema_version"] == "session-command-outcome-v47-contract" and result["command_id"] == cid
            and result["committed"] is True and result["accepted"] is False, "expected one recorded rejection")
    for viewer in (B, A):
        old = saved["baseline"][viewer]
        row, view, request = surge.snapshot(session, viewer, surge.MOVE)
        events = surge.multi.viewer_events(session, viewer, old, row, view)
        require(row["rows"] == old["rows"] and row["ledgers"] == old["ledgers"]
                and row["request"] != old["request"] and [e["event_type"] for e in events] == [
                    "decision_recorded", "triggered_movement_invalid", "decision_requested",
                ], "changed board or unexpected rejection history")
        record, invalid, issued = (e["payload"] for e in events)
        previous = record["request"]["payload"]["proposal_request"]
        replacement = view["pending_proposal"]
        failed = record["result"]
        require(digest(record["request"]) == old["decision"] and digest(issued) == digest(surge.decision(request))
                and failed["actor_id"] == B and failed["request_id"] == invalid["request_id"] == old["request"]
                and failed["result_id"] == invalid["result_id"] == replacement["source_decision_result_id"]
                and invalid["unit_instance_id"] == RANGERS and invalid["violation_code"].strip()
                and replacement == request["payload"]["proposal_request"] and replacement["request_id"] == row["request"]
                and replacement["source_decision_result_id"] != previous["source_decision_result_id"]
                and replacement["context"]["selection_result_id"] == previous["source_decision_result_id"]
                and replacement == dict(previous, request_id=row["request"], source_decision_result_id=failed["result_id"],
                                        spatial_context_hash=replacement["spatial_context_hash"]),
                "incorrect rejection or replacement links")
        row.update(expected=old["expected"], limit=old["limit"], models=old["models"])
        saved["baseline"][viewer] = row
    return saved


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--prepare-recovery", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare or args.prepare_recovery
    prefix = "p4rpath-"
    require(path.is_absolute() and re.fullmatch(prefix + r"[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected a private receipt under .local")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — both views confirm five Ranger paths, ten unchanged models and A's next unit selection.")
        return
    require(not path.exists(), "receipt already exists")
    saved = recovery_game() if args.prepare_recovery else prepare()
    if args.prepare_recovery:
        print("Verified one recorded HTTP 422 and both replacement aliases.")
    private = json.dumps(saved, allow_nan=False)
    require(len(private.encode()) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    print("Prepared B's Ranger path. Move all five +0.25 inches in X, no rotation. Stop after submitting once.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Ranger path failed — {type(error).__name__}") from None
