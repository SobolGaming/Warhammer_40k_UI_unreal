"""Goaded to Fury Surge on dedicated Core 49.3.0 at 127.0.0.1:19159.

--prepare pays 1 CP and stops before B selects the Rangers as the target.
The client alone selects and moves. --verify reads each player's public
history up to the next unanswered decision. Never retry a mutation.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

fury = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fury.py"))))
core, focus, rifle, digest = fury.core, fury.focus, fury.rifle, fury.digest
A, B = PLAYERS = fury.PLAYERS
RANGERS, VEHICLE, MODEL = fury.UNITS[A], fury.UNITS[B], rifle.FORGE
PREFIX = "p4surgepath-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
TARGET = f"surge:{VEHICLE}:target:{RANGERS}"
SUBMIT, MOVE = "submit_parameterized_payload", focus.MOVE
matches, decision = rifle.flitting.matches, rifle.ranger.decision
EVENTS = ["decision_recorded", "decision_requested", "triggered_movement_unit_selected",
          "decision_recorded", "triggered_movement_resolved"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Surge path failed - {reason}")


def static_rows(view):
    # focus.board checks all poses. Retain every other field, including Ranger identities at each pose.
    rows = view["battlefield_view"]["authoritative"]["models_by_id"].copy()
    geometry = rows[MODEL]["geometry"]
    shape = dict(kind="ellipse", center=dict(x_inches=0, y_inches=0), rotation_degrees=0,
                 length_inches=120 / 25.4, width_inches=92 / 25.4, vertices=[], radius_inches=None)
    require(matches(geometry["support_shape"], shape) and matches(geometry["measurement_shapes"], [shape]),
            "wrong Forgefiend geometry")
    rows[MODEL] = {k: v for k, v in rows[MODEL].items() if k != "pose"}
    return digest(rows)


def prepare():
    receipt = fury.prepare(prefix=PREFIX)
    session = receipt["session_id"]
    require(re.fullmatch(SESSION, session), "wrong setup session")
    row, view, request = fury.snapshot(session, B, fury.decl.STRATAGEM)
    require(row == receipt["baseline"][B], "payment offer changed")
    pay = fury.offer(request, view["game_id"])
    core.command(session, B, row["revision"], focus.finite(request, pay["option_id"]), row["request"])
    distance = fury.verify(receipt, prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        old = receipt["baseline"][viewer]
        row, view, request = fury.snapshot(session, viewer, fury.SELECT)
        events = rifle.multi.viewer_events(session, viewer, old, row, view)
        require([e["event_type"] for e in events] == fury.HISTORY and digest(events[-2]["payload"]) == row["decision"]
                and all(row[k] == old[k] for k in ("health", "rows", "vp"))
                and digest(events[0]["payload"]["request"]) == old["decision"], "payment or selection changed")
        take = fury.rect.flow.choose(request, (TARGET,))["payload"]
        require(take["closest_target_unit_instance_ids"] == [RANGERS] and take["surge_target_unit_instance_id"] == RANGERS
                and type(take["descriptor"]["max_distance_inches"]) in (int, float)
                and take["descriptor"]["max_distance_inches"] == distance, "target or allowance changed")
        baseline[viewer] = dict(row, rows=static_rows(view))
    return dict(session_id=session, distance=distance, baseline=baseline)


def recorded(record, key, kind, option):
    request, result = record["request"], record["result"]
    require(record["record_id"].strip() and request["actor_id"] == result["actor_id"] == B
            and request["request_id"] == result["request_id"] == key and result["result_id"].strip()
            and request["decision_type"] == result["decision_type"] == kind
            and result["selected_option_id"] == option, "wrong recorded answer")
    return request, result


def check_selection(record, issued, selected, before, game, distance):
    request, result = recorded(record, before["request"], fury.SELECT, TARGET)
    require(digest(request) == before["decision"], "selection differs from issued offer")
    take, = (o["payload"] for o in request["options"] if o["option_id"] == TARGET)
    desc, unit = take["descriptor"], take["eligible_unit"]
    require(digest(result["payload"]) == digest(take)
            and take["unit_instance_id"] == unit["unit_instance_id"] == VEHICLE and take["take_to_the_skies"] is False
            and take["surge_target_unit_instance_id"] == RANGERS and take["closest_target_unit_instance_ids"] == [RANGERS]
            and desc["movement_kind"] == "surge" and desc["movement_mode"] == "normal"
            and desc["source_rule_id"] == fury.SOURCE and type(desc["max_distance_inches"]) in (int, float)
            and desc["max_distance_inches"] == distance, "wrong target or allowance")
    p = issued["payload"]["proposal_request"]
    ctx = dict(context_kind="triggered_movement", descriptor=desc, selected_unit=unit, take_to_the_skies=False,
               selection_request_id=before["request"], selection_result_id=result["result_id"],
               selection_option_id=TARGET, surge_target_unit_instance_id=RANGERS)
    require(issued["actor_id"] == p["actor_id"] == B and issued["decision_type"] == p["decision_type"] == MOVE
            and issued["request_id"].strip() and issued["request_id"] == p["request_id"] != before["request"]
            and [o["option_id"] for o in issued["options"]] == [SUBMIT]
            and issued["options"][0]["payload"] == dict(submission_kind="parameterized")
            and p["game_id"] == game and type(p["battle_round"]) is int and p["battle_round"] == 1
            and p["phase"] == "shooting" and p["unit_instance_id"] == VEHICLE and p["placement_kinds"] == []
            and re.fullmatch(fury.SHA, p["spatial_context_hash"]) and digest(p["context"]) == digest(ctx)
            and p["source_decision_request_id"] == before["request"] and p["source_decision_result_id"] == result["result_id"]
            and p["proposal_kind"] == p["movement_phase_action"] == "surge_move", "wrong issued Surge proposal")
    source = dict(game_id=game, active_player_id=A, phase="shooting", battle_round=1, unit_instance_id=VEHICLE,
                  source_rule_id=fury.SOURCE, triggered_movement_kind="surge", trigger_timing=desc["trigger_timing"])
    expected = dict(source, request_id=before["request"], result_id=result["result_id"], eligible_unit=unit,
                    proposal_request_id=p["request_id"], phase_body_status="triggered_movement_proposal_pending")
    require(digest({k: selected[k] for k in expected}) == digest(expected), "selection event differs from proposal")
    return source


def check_path(record, issued, resolved, source, distance):
    request, result = recorded(record, issued["request_id"], MOVE, SUBMIT)
    # The normal movement mode is carried only by the descriptor on this contract.
    poses = [rifle.ranger.pose(x, 58, 180) for x in (41, 41 - distance)]
    witness = dict(model_paths=[dict(model_id=MODEL, poses=poses)])
    body = dict(proposal_request_id=issued["request_id"], proposal_kind="surge_move", unit_instance_id=VEHICLE,
                movement_phase_action="surge_move", witness=witness)
    require(digest(request) == digest(issued) and matches(result["payload"], body), "wrong Surge witness")
    scope = dict(source, request_id=issued["request_id"], result_id=result["result_id"],
                 phase_body_status="triggered_movement_resolved", movement_phase_action=None,
                 displacement_kind="surge_move", movement_mode="normal", surge_target_unit_instance_id=RANGERS)
    require(digest({k: resolved[k] for k in scope}) == digest(scope) and resolved["take_to_the_skies"] is False
            and type(resolved["movement_inches"]) in (int, float) and resolved["movement_inches"] == distance
            and "restriction_violations" not in resolved, "wrong Surge resolution")
    batch = resolved["transition_batch"]
    require(batch["placements"] == batch["removals"] == [] and len(batch["displacements"]) == 1
            and len(resolved["model_movements"]) == len(resolved["surge_model_endpoints"]) == 1,
            "unexpected model transitions")
    shift, moved, end = batch["displacements"][0], resolved["model_movements"][0], resolved["surge_model_endpoints"][0]
    timing = source["trigger_timing"]
    require(shift["source_phase"] == "shooting" and shift["source_step"] == timing["source_step"] == fury.STEP
            and shift["source_rule_id"] == fury.SOURCE and shift["source_event_id"] == timing["source_event_id"]
            and shift["displacement_kind"] == "surge_move" and matches(shift["path_witness"], witness)
            and type(moved["movement_inches"]) in (int, float) and moved["movement_inches"] == distance
            and all(item["model_instance_id"] == MODEL and matches([item["start_pose"], item["end_pose"]], poses)
                    for item in (shift, moved)), "wrong displacement or movement source")
    for key in ("path_validation_result", "terrain_path_legality_result"):
        check = moved[key]
        require(check["is_valid"] is True and check["violations"] == [] and digest(resolved[key + "s"]) == digest([check]),
                "wrong Core path validation")
    coherent = resolved["coherency_result"]
    require(coherent["status"] == "coherent" and coherent["unit_instance_id"] == VEHICLE
            and coherent["model_instance_ids"] == [MODEL] and coherent["violations"] == [], "wrong Core coherency")
    start, finish, bound = (end[k] for k in ("distance_before_inches", "distance_after_inches", "distance_lower_bound_inches"))
    require(end["source_rule_id"] == "gw-11e-core-surge:surge-move" and end["model_instance_id"] == MODEL
            and end["component_unit_instance_id"] == VEHICLE and end["target_unit_instance_id"] == RANGERS
            and end["engagement_status"] == "unreachable" and end["approach_status"] == "optimal_bound"
            and end["alternative_witness"] is None and all(type(v) in (int, float) and v > 0 for v in (start, finish, bound))
            and abs(finish - bound) <= 1e-8 and abs(start - finish - distance) <= 1e-8, "wrong Surge endpoint evidence")


def check_next(events, view, before):
    kinds = [e["event_type"] for e in events]
    tracked = ("decision_", "triggered_movement_", "stratagem_", "command_points_", "command_step_started", "dice_")
    require([k for k in kinds if k.startswith(tracked)] == [
                "command_points_gained", "command_points_gained", "command_step_started", "decision_requested"]
            and kinds[-1] == "decision_requested", "unexpected decisions or CP history")
    index = kinds.index("command_step_started")
    gains, step = [e["payload"] for e in events[index - 2:index]], events[index]["payload"]
    require(kinds[index - 2:index] == ["command_points_gained"] * 2 and step["game_id"] == view["game_id"]
            and step["active_player_id"] == B and step["phase"] == "command"
            and type(step["battle_round"]) is int and step["battle_round"] == 1
            and digest(step["command_point_gains"]) == digest(gains)
            and {g["player_id"] for g in gains} == set(PLAYERS), "wrong Command step gains")
    ledgers = {r["player_id"]: r for r in view["public_command_point_ledgers"]}
    require(len(view["public_command_point_ledgers"]) == 2 and set(ledgers) == set(PLAYERS), "wrong CP owners")
    for gain in gains:
        player, tx = gain["player_id"], gain["transaction"]
        ledger = ledgers[player]
        previous = 1 if player == A else 0
        require(gain["status"] == "applied" and gain["capped_reason"] is None and tx["player_id"] == player
                and gain["source_kind"] == tx["source_kind"] == "command_phase_start"
                and gain["source_id"] == tx["source_id"] == "gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b"
                and tx["cap_exempt"] is True and all(type(n) is int and n == 1 for n in (
                    gain["requested_amount"], gain["applied_amount"], tx["amount"], tx["battle_round"], gain["battle_round"]))
                and type(ledger["command_points"]) is int and ledger["command_points"] == previous + 1
                and ledger["transactions"] and digest(ledger["transactions"][-1]) == digest(tx), "wrong CP gain")
        ledgers[player] = dict(ledger, command_points=previous, transactions=ledger["transactions"][:-1])
    ids = [t["transaction_id"] for r in view["public_command_point_ledgers"] for t in r["transactions"]]
    require(all(i.strip() for i in ids) and len(set(ids)) == len(ids) and digest(ledgers) == before["ledgers"],
            "duplicate transaction or changed CP history")
    request = view["pending_decision"]
    ctx = request["payload"]
    require(digest(events[-1]["payload"]) == digest(decision(request))
            and view["current_battle_phase"] == ctx["phase"] == "movement"
            and view["active_player_id"] == request["actor_id"] == ctx["active_player_id"] == B
            and ctx["game_id"] == view["game_id"] and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1
            and request["decision_type"] == "select_movement_unit" and [o["option_id"] for o in request["options"]] == [VEHICLE]
            and request["options"][0]["payload"] == dict(unit_instance_id=VEHICLE, unit_location="battlefield",
                component_unit_instance_ids=[VEHICLE], model_instance_ids=[MODEL]), "wrong next Movement choice")


def verify_view(session, viewer, before, distance):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and view["viewer_player_id"] == viewer and type(revision) is type(meta["session_revision"]) is int
            and revision == meta["session_revision"] > before["revision"] and meta["event_cursor"].strip()
            and re.fullmatch(fury.SHA, view["projection_state_hash"]) and meta["projection_state_hash"] == view["projection_state_hash"]
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["current_setup_step"] is None
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities" and request["is_parameterized"] is False
            and request["actor_id"] == status["actor_id"] and request["decision_type"] == status["decision_type"]
            and request["request_id"].strip() and request["request_id"] == status["pending_request_id"],
            "missing or inconsistent successor")
    focus.board(view, points={A: rifle.MOVED[A], B: [(41 - distance, 58, 180)]})
    health = {model: item["wounds_remaining"] for model, item in view["model_display_by_id"].items()}
    require(static_rows(view) == before["rows"] and digest(health) == before["health"]
            and digest(view["public_victory_point_ledgers"]) == before["vp"], "changed board, wounds or VP")
    events = rifle.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
    require([e["event_type"] for e in events[:len(EVENTS)]] == EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected Surge history")
    selection, issued, selected, path, resolved = (e["payload"] for e in events[:len(EVENTS)])
    require(len({before["request"], issued["request_id"], request["request_id"]}) == 3
            and selection["record_id"] != path["record_id"]
            and selection["result"]["result_id"] != path["result"]["result_id"], "reused decision identity")
    source = check_selection(selection, issued, selected, before, view["game_id"], distance)
    check_path(path, issued, resolved, source, distance)
    check_next(events[len(EVENTS):], view, before)


def verify(saved):
    session, baseline, distance = saved["session_id"], saved["baseline"], saved["distance"]
    require(set(saved) == {"session_id", "baseline", "distance"} and re.fullmatch(SESSION, session)
            and set(baseline) == set(PLAYERS) and type(distance) is int and 1 <= distance <= 6, "wrong session or D6")
    for viewer in PLAYERS:
        before = baseline[viewer]
        require(set(before) == {"viewer", "revision", "cursor", "request", "decision", "rows", "ledgers", "vp", "health"}
                and before["viewer"] == viewer and type(before["revision"]) is int and before["revision"] > 0
                and before["cursor"].strip() and before["request"].strip() and all(re.fullmatch(fury.SHA, before[k])
                for k in ("decision", "rows", "ledgers", "vp", "health")), "invalid receipt")
    for viewer in PLAYERS:
        verify_view(session, viewer, baseline[viewer], distance)
    return distance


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
        print(f"Select the Rangers as B. Move the Forgefiend to ({41 - saved['distance']}, 58) facing 180. Stop after confirmation.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        saved = json.loads(path.read_bytes())
        require(os.environ.get("WH_P4SURGEPATH_DISPOSABLE_SESSION", saved["session_id"]) == saved["session_id"],
                "wrong client session")
        distance = verify(saved)
        print(f"PASS - both players confirm B's target, one {distance}-inch Surge and B's unanswered Movement choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Surge path failed - {type(error).__name__}") from None
