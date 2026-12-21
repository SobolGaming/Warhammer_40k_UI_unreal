"""Prepare a first-turn charging unit. Check one selection and stop at the Charge roll."""

import argparse
import http.client
import json
import math
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

multi = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_multi.py"))))
roll = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_reroll.py"))))
core, rect, A, B, UNITS = multi.core, multi.rect, multi.A, multi.B, multi.UNITS
digest = multi.digest
START = (10.0, 57.4, 0)
END = (21.5, 57.4, 0)
CHARGE = "select_charging_unit"
SKIP = "complete_charge_phase"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Charge failed — {reason}")


def move(rect, view, request, start_pose=START, end_pose=END):
    proposal = view["pending_proposal"]
    unit = rect.UNITS[rect.A]
    rect.check_models(view)
    require(request["is_parameterized"] is True and request["actor_id"] == rect.A
            and proposal == request["payload"]["proposal_request"]
            and proposal["request_id"] == request["request_id"]
            and proposal["decision_type"] == "submit_movement_proposal"
            and proposal["actor_id"] == rect.A and proposal["game_id"] == view["game_id"]
            and proposal["phase"] == "movement" and proposal["battle_round"] == 1
            and proposal["unit_instance_id"] == unit
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "normal_move"
            and proposal["context"]["movement_mode"] == "normal"
            and proposal["context"]["source_selected_option_id"] == "normal_move",
            "unexpected movement proposal")
    payload = {key: proposal[key] for key in ("proposal_kind", "unit_instance_id", "movement_phase_action")}
    payload.update(proposal_request_id=proposal["request_id"], movement_mode=proposal["context"]["movement_mode"])
    path = [{"position": {"x": x, "y": y, "z": 0}, "facing": {"degrees": angle}} for x, y, angle in (start_pose, end_pose)]
    payload["witness"] = {"model_paths": [{"model_id": rect.MODELS[rect.A], "poses": path}]}
    return {"submission_kind": "parameterized_payload", "payload": payload}


def offer(rect, view, request):
    unit, enemy = rect.UNITS[rect.A], rect.UNITS[rect.B]
    rect.check_models(view)
    context = {"game_id": view["game_id"], "phase": "charge", "battle_round": 1, "active_player_id": rect.A}
    require(view["current_battle_phase"] == "charge" and view["active_player_id"] == rect.A
            and view["pending_proposal"] is None and request["actor_id"] == rect.A
            and request["decision_type"] == CHARGE and request["payload"] == context
            and len(request["options"]) == 2, "unexpected Charge request")
    selected = rect.flow.choose(request, (unit,))
    skipped = rect.flow.choose(request, (SKIP,))["payload"]
    detail = selected["payload"]
    eligibility = detail["eligibility_context"]
    candidate, = eligibility["target_candidates"]
    require(detail["submission_kind"] == CHARGE and skipped["submission_kind"] == SKIP
            and all(detail[key] == skipped[key] == value for key, value in context.items())
            and detail["unit_instance_id"] == eligibility["unit_instance_id"] == unit
            and eligibility["player_id"] == rect.A and eligibility["battle_round"] == 1
            and eligibility["ineligible_reason"] is None and skipped["skipped_unit_ids"] == [unit]
            and candidate["target_unit_instance_id"] == enemy and candidate["is_legal"] is True
            and candidate["violation_code"] is None
            and math.isclose(candidate["closest_distance_inches"], 11.0, abs_tol=1e-6),
            "unexpected charging unit, authority or target distance")
    return selected["option_id"]


def start(rect, start_pose=START, end_pose=END, *, stop_at_move=False, stop_at_action=False):
    """P4 can stop before choosing the action or before entering the Normal Move path."""
    require(not (stop_at_action and stop_at_move), "ambiguous stopping point")
    # This copy of the helper is loaded by run_path. Only its in-memory pose
    # expectation changes. All placement and movement goes through public POSTs.
    rect.POSES[rect.A] = start_pose
    session = rect.create()
    selected = moved = skipped = False
    action_id = None
    seen = set()
    for _ in range(44):
        actor, revision, view, request = rect.flow.current(session)
        key = actor, request["request_id"]
        require(key not in seen and view["game_id"] == session.removeprefix("session-")
                and (view["stage"] == "setup" or (view["stage"] == "battle" and view["battle_round"] == 1
                    and view["active_player_id"] in (None, rect.A)
                    and view["current_battle_phase"] in (None, "command", "movement", "shooting", "charge"))),
                "stale request or outside first turn")
        seen.add(key)
        kind = request["decision_type"]
        if kind == CHARGE:
            require(skipped and actor == rect.A, "unexpected Charge actor or order")
            return session, revision, request["request_id"], offer(rect, view, request)
        if kind == "submit_deployment_placement":
            answer = rect.deployment(actor, view, request)
        elif kind == "submit_movement_proposal":
            require(actor == rect.A and action_id and not moved, "unexpected movement actor or repeated move")
            if stop_at_move:
                require(view["pending_proposal"]["source_decision_request_id"] == action_id,
                        "wrong Normal Move action source")
                return session, revision, view
            answer = move(rect, view, request, start_pose, end_pose)
        else:
            if kind == "resolve_sequencing_order":
                choice = request["options"][0]["option_id"]
            elif kind == "select_deployment_unit":
                choice = "deploy:" + rect.UNITS[actor]
            elif kind == "select_movement_unit":
                require(actor == rect.A and not selected, "unexpected movement unit")
                choice, selected = rect.UNITS[rect.A], True
            elif kind == "select_movement_action":
                require(actor == rect.A and selected and not action_id
                        and request["payload"]["unit_instance_id"] == rect.UNITS[rect.A], "unexpected move action")
                if stop_at_action:
                    return session, revision, view
                choice, action_id = "normal_move", request["request_id"]
            elif kind == "select_shooting_unit":
                require(actor == rect.A and moved and not skipped, "unexpected Shooting request")
                rect.check_models(view)
                rect.check_offer(view)
                choice, skipped = "complete_shooting_phase", True
            else:
                require(kind != "submit_stratagem_target_proposal", "unexpected reaction target proposal")
                require(kind in rect.CHOICES, "unrecognized preparation decision")
                choice = rect.CHOICES[kind]
            option = rect.flow.choose(request, (choice,))
            answer = {"submission_kind": "finite_option", "option_id": option["option_id"]}
        rect.core.command(session, actor, revision, answer, request["request_id"])
        if kind == "submit_movement_proposal":
            rect.POSES[rect.A], moved = end_pose, True
            print("Normal Move accepted")
        elif kind == "select_shooting_unit":
            print("Shooting skipped")
    raise SystemExit("Charge setup stopped — preparation limit")


def snapshot(session, viewer, kind):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
            and view["current_battle_phase"] == "charge" and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["active_player_id"] == request["actor_id"] == A and request["decision_type"] == kind
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is False and request["request_id"].strip(), "wrong Charge view")
    rect.POSES[A] = END
    rect.check_models(view)
    row = dict(revision=revision, request=request["request_id"], cursor=meta["event_cursor"],
               decision=digest(roll.decision_fields(request)), ledgers=digest(roll.ledger_map(view)),
               rows=digest(view["battlefield_view"]["authoritative"]["models_by_id"]))
    return row, view, request


def prepare():
    session, revision, request_id, unit = start(rect)
    baseline = {}
    for viewer in (A, B):
        row, view, request = snapshot(session, viewer, CHARGE)
        require(offer(rect, view, request) == unit, "different unit offered")
        if viewer == A:
            require(row["revision"] == revision and row["request"] == request_id, "stale charger")
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def recorded_option(decision, option_id):
    matches = [item for item in decision["options"] if item["option_id"] == option_id]
    require(len(matches) == 1, "expected one recorded option")
    return matches[0]


def check_events(events, game, original, request):
    kinds = ["decision_recorded", "charging_unit_selected", "dice_rolled", "charge_roll_started", "decision_requested"]
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected Charge history")
    record, selected, dice, started, asked = [e["payload"] for e in events]
    issued, result = record["request"], record["result"]
    option = recorded_option(issued, UNITS[A])
    require(digest(issued) == original["decision"] and issued["actor_id"] == result["actor_id"] == A
            and issued["request_id"] == result["request_id"] == original["request"]
            and issued["decision_type"] == result["decision_type"] == CHARGE and result["result_id"].strip()
            and result["selected_option_id"] == option["option_id"] and digest(result["payload"]) == digest(option["payload"]),
            "unexpected recorded choice")
    source, state = started["charge_roll_request"], started["charge_roll_state"]
    for context in (selected, source):
        require(context["game_id"] == game and type(context["battle_round"]) is int and context["battle_round"] == 1
                and context["unit_instance_id"] == UNITS[A] and context["source_decision_request_id"] == original["request"]
                and context["source_decision_result_id"] == result["result_id"], "wrong Charge selection link")
    require(selected["active_player_id"] == source["player_id"] == A and selected["phase"] == "charge"
            and source["request_id"].strip() and source["roll_modifiers"] == [] and source["take_to_the_skies"] is False,
            "unexpected Charge source or modifiers")
    values, spec = dice["values"], dice["spec"]
    require(digest(spec) == digest(source["spec"]) and spec["actor_id"] == A and spec["roll_type"] == "charge_roll"
            and digest(spec["expression"]) == digest({"quantity": 2, "sides": 6, "modifier": 0})
            and dice["roll_id"].strip() and len(values) == 2 and all(type(v) is int and 1 <= v <= 6 for v in values)
            and all(type(v) is int and v == sum(values) for v in (dice["total"], state["current_total"]))
            and state["result_override"] is None and state["rerolls"] == []
            and digest(state["original_result"]) == digest(dice) and digest(state["current_values"]) == digest(values),
            "invalid original Charge roll")
    ctx = asked["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    require(digest(asked) == digest(roll.decision_fields(request)) and asked["decision_type"] == multi.decl.STRATAGEM
            and asked["request_id"] != original["request"] and asked["actor_id"] == ctx["player_id"] == ctx["active_player_id"] == A
            and ctx["game_id"] == game and ctx["phase"] == trigger["source_phase"] == "charge"
            and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1 and ctx["trigger_kind"] == "after_dice_roll"
            and trigger["affected_unit_instance_id"] == UNITS[A] and trigger["roll_type"] == "charge_roll"
            and trigger["charge_action_id"].strip() and trigger["roll_id"] == dice["roll_id"]
            and digest(trigger["dice_roll_state"]) == digest(state), "wrong Charge opportunity")
    require(len(asked["options"]) == 2, "unexpected Charge options")
    decline = recorded_option(asked, multi.decl.DECLINE)["payload"]
    use = recorded_option(asked, multi.decl.REROLL)["payload"]
    action = use["opportunity_submission"]["action"]
    actions = asked["payload"]["opportunity_window"]["legal_actions"]
    matches = [item for item in actions if item["action_id"] == multi.decl.REROLL]
    target = {key: trigger[key] for key in ("roll_type", "roll_id", "affected_unit_instance_id")}
    require(len(actions) == 2 and len(matches) == 1 and digest(matches[0]) == digest(action)
            and action["target_ids"] == [UNITS[A]] and digest(action["target_spec"]) == digest(target)
            and action["action_kind"] == "reroll" and action["source_id"] == "core:command-reroll"
            and action["payload"]["option_id"] == multi.decl.REROLL
            and digest(action["payload"]["roll_state"]) == digest(state), "wrong legal action or roll target")
    require(decline["submission_kind"] == multi.decl.DECLINE and digest(use["context"]) == digest(ctx)
            and action["controller_id"] == A and action["action_id"] == multi.decl.REROLL
            and digest(action["cost"]) == digest([{"resource": "cp", "amount": 1}]), "unexpected Command Re-roll")


def verify(saved):
    sources = {}
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, "use_stratagem")
        require(original["rows"] == row["rows"] and original["ledgers"] == row["ledgers"],
                "unexpected battlefield change or CP spend")
        events = multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)
        sources[viewer] = digest(events[3]["payload"]["charge_roll_request"])
    return sources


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
    require(re.fullmatch(r"p5charge-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Charge receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — one charging unit, pending 2D6 Charge roll and both viewer histories")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared A's pending Charge unit selection")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Charge failed — {type(error).__name__}") from None
