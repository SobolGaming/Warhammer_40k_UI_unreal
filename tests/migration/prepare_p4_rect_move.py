"""One vehicle Normal Move on a dedicated Core 49.3.0 host at 127.0.0.1:19159.

--prepare stops at A's pending path. --verify reads both player histories after
the client moves A from X 10 to 21.5. Never retry or answer the Shooting choice.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from collections.abc import Callable
from pathlib import Path
from types import SimpleNamespace
from typing import NamedTuple

helpers = Path(__file__).resolve().parent
complete = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_complete.py")))
charge = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_charge.py")))
matches = runpy.run_path(str(helpers / "prepare_p4_charge_move.py"))["matches_path"]
core, rect, digest, roll = complete.core, complete.rect, complete.digest, charge.roll
A, B = complete.PLAYERS
MOVE, NORMAL, SUBMIT = "submit_movement_proposal", "normal_move", "submit_parameterized_payload"
EVENTS = ["decision_recorded", "movement_activation_completed", "move_units_completed",
          "end_boundary_objective_control_determined", "timing_window_opened", "timing_window_resolved",
          "battle_phase_completed", "timing_window_opened", "timing_window_resolved", "decision_requested"]


class VehicleMove(NamedTuple):
    # Bind the expected roster, poses and scoped HTTP readers to one isolated fixture.
    fixture: SimpleNamespace
    check_models: Callable[[dict], None]
    session_pattern: str
    start: tuple[float, float, float]
    end: tuple[float, float, float]


RECTANGLE = VehicleMove(complete, rect.check_models, complete.SESSION, charge.START, charge.END)


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 vehicle movement failed - {reason}")


def check_offer(view, request, unit, *, advance_roll=None):
    proposal = view["pending_proposal"]
    source = proposal["source_decision_request_id"], proposal["source_decision_result_id"]
    context = dict(source_selected_option_id=NORMAL, movement_mode="normal",
                   selected_movement_action_grant_hook_ids=[], selected_movement_action_grants=[])
    if advance_roll is not None:
        context.update(source_selected_option_id="advance", movement_mode="advance", advance_roll=advance_roll)
    action = context["source_selected_option_id"]
    require(digest(proposal) == digest(request["payload"]["proposal_request"])
            and proposal["request_id"] == request["request_id"] and proposal["decision_type"] == MOVE
            and proposal["actor_id"] == A and proposal["game_id"] == view["game_id"]
            and type(proposal["battle_round"]) is int and proposal["battle_round"] == 1
            and proposal["phase"] == "movement" and proposal["unit_instance_id"] == unit
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == action
            and proposal["placement_kinds"] == [] and proposal["context"] == context
            and re.fullmatch(complete.SHA, proposal["spatial_context_hash"])
            and all(key.strip() for key in source) and len({*source, request["request_id"]}) == 3,
            "wrong movement proposal or source")
    ui = request["interaction"]
    limits = ui["constraints"]
    require([o["option_id"] for o in request["options"]] == limits["candidate_option_ids"] == [SUBMIT]
            and request["options"][0]["payload"] == {"submission_kind": "parameterized"}
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["interaction_kind"] == "path_editor" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == action and ui["selected_entity_ids"] == [unit]
            and ui["required_inputs"] == ["model_paths", "final_poses"] and limits["entity_kinds"] == ["unit", "model"]
            and limits["must_preserve_coherency"] is True and limits["may_enter_engagement_range"] is False
            and limits["proposal_schema_ref"] == "proposal-payload.schema.json#/$defs/movement"
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json", "wrong path editor")


def snapshot(session, player, revision, view, *, after, route):
    roster = route.fixture.rect
    meta = route.fixture.metadata(session, player, revision, view)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    require(meta["session_state"] == "active" and meta["terminal_reason"] is None
            and status["status_kind"] == "waiting_for_decision" and status["stage"] == view["stage"] == "battle"
            and status["actor_id"] == request["actor_id"] == view["active_player_id"] == A
            and status["decision_type"] == request["decision_type"] == (roster.END if after else MOVE)
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (not after) and view["nested_interaction_requests"] == []
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["current_setup_step"] is None
            and view["current_battle_phase"] == ("shooting" if after else "movement"), "wrong active player view")
    roster.POSES[A] = route.end if after else route.start
    route.check_models(view)
    if after:
        roster.check_offer(view)
    else:
        check_offer(view, request, roster.UNITS[A])
    # The pose is checked above. Hash every other field, including B's entire row.
    rows = view["battlefield_view"]["authoritative"]["models_by_id"].copy()
    model = roster.MODELS[A]
    rows[model] = {key: value for key, value in rows[model].items() if key != "pose"}
    return dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
                decision=digest(roll.decision_fields(request)), rows=digest(rows), ledgers=digest(roll.ledger_map(view)))


def prepare(route=RECTANGLE, *, equipment=None):
    source = route.fixture.rect

    def create():
        session = source.create() if equipment is None else source.create(equipment=equipment)
        require(re.fullmatch(route.session_pattern, session), "wrong preparation game")
        return session

    # Scope the no-argument creator to this call. Deployment still uses the original fixture's pose table.
    roster = SimpleNamespace(**vars(source))
    roster.create = create
    session, revision, view = charge.start(roster, route.start, route.end, stop_at_move=True)
    baseline = {A: snapshot(session, A, revision, view, after=False, route=route),
                B: snapshot(session, B, *roster.core.projection(session, B), after=False, route=route)}
    return dict(session_id=session, baseline=baseline)


def check_move(record, activation, original, turn, route, *, advance=False):
    action, mode = ("advance", "advance") if advance else (NORMAL, "normal")
    unit, model_id = route.fixture.rect.UNITS[A], route.fixture.rect.MODELS[A]
    issued, result = record["request"], record["result"]
    proposal = issued["payload"]["proposal_request"]
    key = original["request"]
    require(digest(issued) == original["decision"] and record["record_id"].strip()
            and issued["request_id"] == result["request_id"] == proposal["request_id"] == key
            and issued["actor_id"] == result["actor_id"] == A and issued["decision_type"] == result["decision_type"] == MOVE
            and result["result_id"].strip() and result["result_id"] != proposal["source_decision_result_id"]
            and result["selected_option_id"] == SUBMIT, "wrong recorded decision")
    poses = [dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=f)) for x, y, f in (route.start, route.end)]
    witness = dict(model_paths=[dict(model_id=model_id, poses=poses)])
    path = dict(proposal_request_id=key, unit_instance_id=unit, movement_phase_action=action,
                movement_mode=mode, witness=witness)
    require(matches(result["payload"], dict(path, proposal_kind=action)), "wrong reviewed path")
    # Core links the activation to the earlier action choice, and the proposal to the path.
    scope = dict(turn, **path, phase="movement", phase_body_status="activation_complete",
                 request_id=proposal["source_decision_request_id"], result_id=proposal["source_decision_result_id"],
                 component_unit_instance_ids=[unit], displacement_kind=action)
    require(matches({k: activation[k] for k in scope}, scope), "wrong activation or action links")
    batch = activation["transition_batch"]
    require(batch["placements"] == batch["removals"] == [] and len(batch["displacements"]) == 1
            and len(activation["model_movements"]) == 1, "unexpected transition batch")
    displacement, model = batch["displacements"][0], activation["model_movements"][0]
    require(displacement["source_phase"] == "movement" and displacement["source_step"] == "move_units"
            and displacement["displacement_kind"] == action and model["movement_mode"] == mode
            and matches(displacement["path_witness"], witness)
            and all(row["model_instance_id"] == model_id and matches(row["start_pose"], poses[0])
                    and matches(row["end_pose"], poses[1]) for row in (displacement, model)), "wrong displacement")


def check_events(events, original, view, route):
    require([e["event_type"] for e in events] == EVENTS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() for e in events), "unexpected vehicle move history")
    record, activation, done, control, end, ended, phase, start, started, asked = [e["payload"] for e in events]
    turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
    check_move(record, activation, original, turn, route)
    step = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=0)
    next_phase = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(done) == digest(step) and digest(phase) == digest(next_phase)
            and control["game_id"] == view["game_id"] and control["phase"] == "movement"
            and type(control["battle_round"]) is int and control["battle_round"] == 1
            and len(control["record_ids"]) == 1 and control["record_ids"][0].strip(), "wrong phase handoff")
    for opened, closed, name, trigger in ((end, ended, "movement", "end_phase"), (start, started, "shooting", "start_phase")):
        window = opened["timing_window"]
        require(digest(opened) == digest(closed) and window["window_id"].strip()
                and digest({k: window[k] for k in turn}) == digest(turn)
                and window["phase"] == window["descriptor"]["phase"] == name
                and window["descriptor"]["trigger_kind"] == trigger, "wrong phase window")
    require(end["timing_window"]["window_id"] != start["timing_window"]["window_id"]
            and digest(asked) == digest(roll.decision_fields(view["pending_decision"]))
            and asked["request_id"] != original["request"], "wrong next Shooting choice")


def verify(saved, route=RECTANGLE):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "baseline"} and re.fullmatch(route.session_pattern, session)
            and set(baseline) == {A, B} and all(
                set(row) == {"revision", "cursor", "request", "decision", "rows", "ledgers"}
                and type(row["revision"]) is int and row["revision"] > 0 and row["cursor"].strip()
                and row["request"].strip() and all(re.fullmatch(complete.SHA, row[k]) for k in ("rows", "ledgers", "decision"))
                for row in baseline.values()), "invalid receipt")
    for player in (A, B):
        original = baseline[player]
        revision, view = route.fixture.core.projection(session, player)
        row = snapshot(session, player, revision, view, after=True, route=route)
        require(revision > original["revision"] and row["rows"] == original["rows"]
                and row["ledgers"] == original["ledgers"], "stale view, changed model rows or CP")
        events = route.fixture.multi.viewer_events(session, player, original, row, view)
        check_events(events, original, view, route)


def run_cli(description, prefix, client, prepare, verify):
    parser = argparse.ArgumentParser(description=description)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(re.escape(prefix) + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == client.LOCAL == client.LOCAL.resolve() and path.resolve() == path,
            "expected private vehicle move receipt")
    for actor in ((A, B) if args.verify else (client.ADMIN, A, B)):
        token = os.environ.get(client.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Prepared A's pending vehicle Normal Move.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories show one vehicle Normal Move, B unchanged and A's Shooting choice pending.")


def main():
    run_cli(__doc__, "p4rectmove-", core, prepare, verify)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 vehicle Normal Move failed - {type(error).__name__}") from None
