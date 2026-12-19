"""Prepare B's first rectangular deployment on dedicated Core 49.3.0 at 127.0.0.1:19159.

Only the client submits the placement. --verify uses player reads only and
stops at A's unit selection. Never resume or retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

complete = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_complete.py"))))
move = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_charge_move.py"))))
core, rect, digest = complete.core, complete.rect, complete.digest
A, B = PLAYERS = complete.PLAYERS
SELECT, PLACE = "select_deployment_unit", "submit_deployment_placement"
STEP, POLICY = "deploy_armies", "defender_first_alternating"
CONTEXT = dict(is_attached_rules_unit=False, source_rule_id="core_rules_deploy_armies")
UNIT, MODEL = rect.UNITS[B], rect.MODELS[B]
POSE = dict(position=dict(x=40, y=57.4, z=0), facing=dict(degrees=180))
PLACEMENT = dict(army_id=rect.ARMIES[B], player_id=B, unit_instance_id=UNIT, model_instance_id=MODEL, pose=POSE)


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 rectangular deployment failed - {reason}")


def models(view, placed):
    board, state = view["battlefield_view"], view["battlefield_state"]
    rows = board["authoritative"]["models_by_id"]
    unit = dict(army_id=rect.ARMIES[B], player_id=B, unit_instance_id=UNIT, model_placements=[PLACEMENT])
    armies = [dict(army_id=rect.ARMIES[B], player_id=B, unit_placements=[unit])] if placed else []
    require(set(rows) == set(rect.MODELS.values()) and board["battlefield_id"] == state["battlefield_id"]
            and state["removed_model_ids"] == [] and move.matches_path(state["placed_armies"], armies),
            "wrong battlefield inventory")
    for actor, model in rect.MODELS.items():
        row = rows[model]
        require(row["entity_kind"] == "model" and row["model_instance_id"] == model
                and row["owner_player_id"] == actor and "split_origin" not in row
                and row["rules_unit_instance_id"] == row["unit_instance_id"] == rect.UNITS[actor]
                and row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None),
                "wrong physical model")
        shape = row["geometry"]["support_shape"]
        require(shape["kind"] == "rectangle" and shape["vertices"] == [] and shape["radius_inches"] is None
                and rect.numbers((shape["center"]["x_inches"], shape["center"]["y_inches"], shape["rotation_degrees"],
                                  shape["length_inches"], shape["width_inches"]), (0, 0, 0, 7.5, 5)),
                "expected centered 7.5 by 5 inch support")
        if placed and actor == B:
            pose = dict(position=dict(x_inches=40, y_inches=57.4, z_inches=0), facing_degrees=180)
            require(row["state"] == "placed" and move.matches_path(row["pose"], pose), "wrong vehicle pose")
        else:
            require(row["state"] == "undeployed" and row["pose"] is None, "unexpected placed model")
    # Only B's state and pose can change. Keep its geometry and the whole A row.
    return digest({**rows, MODEL: dict(rows[MODEL], state="undeployed", pose=None)})


def snapshot(session, viewer, actor, kind):
    revision, view = core.projection(session, viewer)
    meta = complete.metadata(session, viewer, revision, view)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "setup"
            and view["current_setup_step"] == STEP and view["current_battle_phase"] is view["active_player_id"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 0 and view["nested_interaction_requests"] == []
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["actor_id"] == request["actor_id"] == actor and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["is_parameterized"] is (kind == PLACE) and len(request["options"]) == 1,
            "wrong deployment decision or lifecycle")
    option, proposal = request["options"][0], view["pending_proposal"]
    if kind == PLACE:
        require(digest(request["payload"]) == digest(dict(proposal_request=proposal))
                and proposal["request_id"] == request["request_id"] and proposal["decision_type"] == PLACE
                and proposal["actor_id"] == B and proposal["proposal_kind"] == "deployment_placement"
                and proposal["placement_kind"] == "deployment" and digest(proposal["context"]) == digest(CONTEXT)
                and digest(proposal["mission_setup"]) == digest(view["mission_setup"])
                and option["option_id"] == complete.multi.PARAMETERIZED
                and option["payload"] == dict(submission_kind="parameterized"), "wrong placement proposal")
        source = proposal
    else:
        source = option["payload"]
        require(proposal is None and option["option_id"] == "deploy:" + rect.UNITS[actor]
                and source["submission_kind"] == SELECT and source["is_attached_rules_unit"] is False
                and request["payload"]["deployment_order_policy"] == POLICY
                and all(source[k] == request["payload"][k] for k in (
                    "game_id", "player_id", "setup_step", "ruleset_descriptor_hash", "terrain_layout_id")),
                "wrong unit choice")
    require(source["game_id"] == view["game_id"] and source["setup_step"] == STEP and source["player_id"] == actor
            and source["unit_instance_id"] == rect.UNITS[actor] and source["component_unit_instance_ids"] == [rect.UNITS[actor]]
            and source["model_instance_ids"] == [rect.MODELS[actor]] and source["terrain_layout_id"] == rect.LAYOUT
            and source["ruleset_descriptor_hash"].strip(), "wrong deployment membership or mission")
    return dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
                decision=digest(move.roll.decision_fields(request)), rows=models(view, actor == A),
                mission=digest([view["battlefield_view"]["battlefield_id"], view["mission_setup"],
                                source["ruleset_descriptor_hash"]])), view


def check_events(session, viewer, before, after, view, kind):
    events = complete.multi.viewer_events(session, viewer, before, after, view)
    middle = ["deployment_unit_selected"] if kind == SELECT else ["deployment_unit_placed", "battlefield_models_placed"]
    require([e["event_type"] for e in events] == ["decision_recorded", *middle, "decision_requested"]
            and len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events)
            and before["request"] != after["request"] and before["rows"] == after["rows"]
            and before["mission"] == after["mission"] and digest(events[-1]["payload"]) == after["decision"],
            "wrong deployment history, models or next request")
    record, effect = events[0]["payload"], events[1]["payload"]
    issued, result = record["request"], record["result"]
    require(digest(issued) == before["decision"] and issued["actor_id"] == result["actor_id"] == B
            and issued["decision_type"] == result["decision_type"] == kind
            and issued["request_id"] == result["request_id"] == before["request"]
            and result["result_id"].strip() and result["selected_option_id"] == issued["options"][0]["option_id"]
            and effect["source_decision_record_id"] == record["record_id"] and record["record_id"].strip()
            and effect["game_id"] == view["game_id"] and effect["setup_step"] == STEP
            and effect["player_id"] == B and effect["unit_instance_id"] == UNIT
            and effect["deployment_order_policy"] == POLICY, "wrong recorded deployment")
    if kind == SELECT:
        option = issued["options"][0]
        proposal = view["pending_proposal"]
        require(digest(result["payload"]) == digest(option["payload"])
                and effect["selected_option_id"] == option["option_id"] and effect["placement_request_id"] == after["request"]
                and effect["source_decision_request_id"] == proposal["source_decision_request_id"] == before["request"]
                and effect["source_decision_result_id"] == proposal["source_decision_result_id"] == result["result_id"],
                "wrong selection source")
        return
    proposal = issued["payload"]["proposal_request"]
    expected = {k: proposal[k] for k in ("game_id", "setup_step", "player_id", "unit_instance_id", "proposal_kind",
                                        "ruleset_descriptor_hash", "placement_kind", "context")}
    expected.update(proposal_request_id=before["request"], model_placements=[PLACEMENT])
    resolved, placed = effect["resolution"], events[2]["payload"]
    require(all(move.matches_path(payload, expected) and digest(payload["context"]) == digest(CONTEXT)
                for payload in (result["payload"], resolved["proposal"]))
            and resolved["is_valid"] is True and resolved["violations"] == []
            and resolved["coherency_result"]["status"] == "coherent", "wrong submitted or resolved placement")
    for payload in (effect, placed):
        require(payload["game_id"] == view["game_id"] and payload["setup_step"] == STEP
                and payload["battlefield_id"] == view["battlefield_view"]["battlefield_id"]
                and payload["placement_kind"] == "deployment" and type(payload["placed_model_count"]) is int
                and payload["placed_model_count"] == 1, "wrong placement count or board")
    batch = placed["transition_batch"]
    require(digest(batch) == digest(resolved["transition_batch"]) and batch["displacements"] == batch["removals"] == []
            and len(batch["placements"]) == 1, "wrong placement batch")
    entry = batch["placements"][0]
    require(entry["model_instance_id"] == MODEL and entry["placement_kind"] == "deployment"
            and entry["source_step"] == STEP and entry["source_phase"] is None and entry["source_event_id"].strip()
            and entry["source_rule_id"] == CONTEXT["source_rule_id"] and move.matches_path(entry["pose"], POSE),
            "wrong placement transition")


def prepare():
    session = rect.create()
    require(re.fullmatch(complete.SESSION, session), "unexpected game")
    seen, requests, last = set(), set(), {p: -1 for p in PLAYERS}
    for _ in range(5):  # Two mission choices, at most two reserve completions, then B selects.
        actor, revision, view, request = rect.flow.current(session)
        kind, request_id = request["decision_type"], request["request_id"]
        require(view["stage"] == "setup" and view["game_id"] == session.removeprefix("session-")
                and type(revision) is int and revision > last[actor] and view["pending_proposal"] is None
                and (actor, kind) not in seen and (actor, request_id) not in requests, "stale or unexpected setup decision")
        if kind == SELECT:
            require(actor == B and all((p, "select_secondary_missions") in seen for p in PLAYERS), "wrong first deployment")
            before = {p: snapshot(session, p, B, SELECT)[0] for p in PLAYERS}
            require(before[B]["revision"] == revision and before[B]["decision"] == digest(move.roll.decision_fields(request)),
                    "selection changed")
            choice = "deploy:" + UNIT
        else:
            require(kind in ("select_secondary_missions", "select_reserve_declaration"), "unexpected setup choice")
            choice = rect.CHOICES[kind]
        option = rect.flow.choose(request, (choice,))
        seen.add((actor, kind))
        requests.add((actor, request_id))
        last[actor] = revision
        core.command(session, actor, revision, dict(submission_kind="finite_option", option_id=option["option_id"]), request_id)
        if kind == SELECT:
            baseline = {}
            for viewer in PLAYERS:
                baseline[viewer], pending = snapshot(session, viewer, B, PLACE)
                check_events(session, viewer, before[viewer], baseline[viewer], pending, SELECT)
            return dict(session_id=session, baseline=baseline)
    raise SystemExit("P4 rectangular deployment failed - decision limit")


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(complete.SESSION, session)
            and set(baseline) == set(PLAYERS) and all(set(row) == {"revision", "cursor", "request", "decision", "rows", "mission"}
            and type(row["revision"]) is int and row["revision"] > 0 and row["request"].strip() and row["cursor"].strip()
            and all(re.fullmatch(complete.SHA, row[k]) for k in ("decision", "rows", "mission"))
            for row in baseline.values()), "invalid receipt")
    for viewer in PLAYERS:
        after, view = snapshot(session, viewer, A, SELECT)
        check_events(session, viewer, baseline[viewer], after, view, PLACE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(re.fullmatch(r"p4rectdeploy-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private rectangular deployment receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream)
        print("Prepared B's first rectangular deployment")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both players saw B's one vehicle placement and A's next unit choice")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 rectangular deployment failed - {type(error).__name__}") from None
