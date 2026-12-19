"""Prepare B's Pile In on Core 49.3.0. Verify B's move and A's stay through both public histories."""

import argparse
import http.client
import json
import os
import re
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

fight = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_fight_start.py"))))
A, B, units, core = fight.A, fight.B, fight.units, fight.core
impact, roll, digest, multi = fight.impact, fight.roll, fight.digest, fight.multi
rect, matches_path = impact.rect, impact.movement.matches_path
START, END = impact.movement.END, (29.25, 57.46, 180)
MOVE, SUBMIT = impact.target.MOVE, "submit_parameterized_payload"
DECLINE_KINDS = ["decision_recorded", "catalog_selected_target_effect_selected", "timing_window_resolved",
                 "fight_phase_started", "decision_requested", "fight_movement_requested"]
KINDS = ["decision_recorded", "fight_movement_completed", "decision_requested", "fight_movement_requested",
         "decision_recorded", "fight_movement_completed", "pile_in_step_completed", "decision_requested",
         "active_fight_phase_stratagem_window_opened"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Pile In failed — {reason}")


def history(events, original, kinds):
    require([e["event_type"] for e in events] == kinds and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected viewer history")
    issued = events[0]["payload"]["request"]
    require(issued["request_id"] == original["request"] and digest(issued) == original["decision"],
            "recorded request differs from the viewer's receipt")
    return [e["payload"] for e in events]


def check_request(issued, game, actor):
    p = issued["payload"]["proposal_request"]
    enemy = A if actor == B else B
    request_id = issued["request_id"]
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    context = dict(active_player_id=B, eligible_unit_ids=[units[actor]], legal_target_unit_instance_ids=[units[enemy]],
                   fight_movement_step="pile_in", maximum_distance_inches=3.0, movement_mode="pile_in")
    sources = (p["source_decision_request_id"], p["source_decision_result_id"])
    expected = dict(game_id=game, battle_round=1, phase="fight", request_id=request_id, actor_id=actor,
                    decision_type=MOVE, proposal_kind="pile_in", movement_phase_action="pile_in", placement_kinds=[],
                    unit_instance_id=units[actor], context=context, spatial_context_hash=p["spatial_context_hash"],
                    source_decision_request_id=sources[0], source_decision_result_id=sources[1])
    require(request_id.strip() and all(s.strip() for s in sources) and len({*sources, request_id}) == 3
            and re.fullmatch(r"[a-f0-9]{64}", p["spatial_context_hash"]) and type(p["battle_round"]) is int
            and matches_path(issued, dict(actor_id=actor, decision_type=MOVE, request_id=request_id,
                                          options=[option], payload=dict(proposal_request=expected))),
            "wrong Pile In request, actor, unit, limit or target")
    return p


def check_opened(opened, proposal):
    expected = {k: proposal[k] for k in ("game_id", "battle_round", "phase", "proposal_kind", "unit_instance_id", "request_id")}
    context = {k: v for k, v in proposal["context"].items() if k != "active_player_id"}
    expected.update(player_id=proposal["actor_id"], phase_body_status="fight_pile_in_required", context=context)
    require(digest(opened) == digest(expected), "movement opening differs from issued proposal")


def check_step(event, game, completed):
    impact.check_phase(event, game, "fight")
    state = event["fight_phase_state"]
    players = [A, B] if completed else []
    expected = dict(step="pile_in", next_player_id=B, completed_player_ids=players,
                    completed_unit_ids=[units[p] for p in players])
    require(event["phase_body_status"] == ("pile_in_step_completed" if completed else "fight_phase_started")
            and state["active_player_id"] == B and type(state["battle_round"]) is int and state["battle_round"] == 1
            and state["current_step"] == ("fight" if completed else "pile_in") and state["phase_complete"] is False
            and state["pile_in_state"] == expected, "wrong Fight step or completed units")


def decline_option(request, game, actor=A):
    fight.ability(request, game, actor)
    decline, = (o for o in request["options"] if o["payload"]["use_ability"] is False)
    return decline


def check_nonuse(record, selected, game, original, actor):
    issued, result = record["request"], record["result"]
    option = decline_option(issued, game, actor)
    expected = dict(actor_id=actor, decision_type=impact.FIGHT, request_id=original["request"],
                    result_id=result["result_id"], selected_option_id=option["option_id"], payload=option["payload"])
    require(record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "wrong recorded Fight start decline")
    keys = ("active_player_id", "battle_round", "catalog_record_id", "game_id", "hook_id", "phase", "player_id",
            "selection_clause_id", "source_model_instance_id", "source_rule_id", "source_unit_instance_id")
    effect = {k: issued["payload"][k] for k in keys}
    effect.update(attack_sequence_id=None, persisting_effects=[], request_id=original["request"],
                  result_id=result["result_id"], selected_option_id=option["option_id"],
                  target_unit_instance_id=None, use_ability=False)
    require(digest(selected) == digest(effect), "unexpected effects after declining")


def check_decline(events, game, original, request):
    record, selected, resolved, started, asked, opened = history(events, original, DECLINE_KINDS)
    check_nonuse(record, selected, game, original, A)
    window = resolved["timing_window"]
    impact.check_phase(window, game, "fight")
    require(resolved["resolution_order"] == [] and window["window_id"].strip()
            and window["descriptor"]["phase"] == "fight" and window["descriptor"]["trigger_kind"] == "start_phase",
            "unexpected reciprocal effect or Fight start window")
    check_step(started, game, False)
    require(request["is_parameterized"] is True and asked["request_id"] != original["request"]
            and digest(asked) == digest(roll.decision_fields(request)), "wrong first Pile In offer")
    check_opened(opened, check_request(asked, game, B))


def pose(point):
    x, y, facing = point
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing))


def check_result(result, issued, actor):
    request_id = issued["request_id"]
    payload = dict(proposal_request_id=request_id, proposal_kind="pile_in", movement_phase_action="pile_in",
                   unit_instance_id=units[actor], movement_mode="pile_in")
    if actor == B:
        path = dict(model_id=rect.MODELS[B], poses=[pose(START), pose(END)])
        payload.update(pile_in_target_unit_instance_ids=[units[A]], witness=dict(model_paths=[path]))
    expected = dict(request_id=request_id, result_id=result["result_id"], actor_id=actor, decision_type=MOVE,
                    selected_option_id=SUBMIT, payload=payload)
    require(result["result_id"].strip() and matches_path(result, expected), "wrong recorded Pile In path or stay")


def check_path(resolution):
    model = rect.MODELS[B]
    paths, terrain = resolution["path_validation_results"], resolution["terrain_path_legality_results"]
    for checks in (paths, terrain):
        require(len(checks) == 1 and checks[0]["is_valid"] is True and checks[0]["violations"] == []
                and type(checks[0]["sampled_pose_count"]) is int and checks[0]["sampled_pose_count"] == 2,
                "missing or invalid path check")
    segment = dict(model_id=model, segment_index=0, start_pose=pose(START), end_pose=pose(END),
                   distance_inches=0.25, measurement_point="pose_anchor")
    budget = dict(max_distance_inches=3, straight_line_distance_inches=0.25, total_distance_inches=0.25,
                  remaining_distance_inches=2.75, exceeded_by_inches=0)
    distance = dict(model_id=model, segments=[segment], budget=budget, rotation_events=[])
    coherent = resolution["coherency_result"]
    require(matches_path(paths[0]["movement_distance_witness"], distance) and terrain[0]["segments"] == []
            and coherent["status"] == "coherent" and coherent["unit_instance_id"] == units[B]
            and coherent["model_instance_ids"] == [model] and coherent["offending_model_instance_ids"] == []
            and coherent["violations"] == [], "wrong measured path or coherency")


def check_completed(completed, game, result, actor):
    impact.check_phase(completed, game, "fight")
    moved = actor == B
    enemy = A if moved else B
    model = rect.MODELS[actor]
    end = pose(END if moved else impact.target.A_END)
    unit = dict(army_id=rect.ARMIES[actor], player_id=actor, unit_instance_id=units[actor])
    placement = dict(unit, model_placements=[dict(unit, model_instance_id=model, pose=end)])
    require(completed["phase_body_status"] == "fight_movement_completed" and completed["proposal_kind"] == "pile_in"
            and completed["request_id"] == completed["proposal_request_id"] == result["request_id"]
            and completed["result_id"] == result["result_id"] and completed["unit_instance_id"] == units[actor]
            and matches_path(completed["movement_endpoint_placement"], placement), "wrong completed movement or endpoint")

    authority, displacements = [], []
    if moved:
        authority.append(dict(target_unit_instance_id=units[A], present_model_instance_ids=[rect.MODELS[A]]))
        displacements.append(dict(displacement_kind="pile_in", model_instance_id=model, start_pose=pose(START),
                                  end_pose=end, source_phase="fight", source_step="pile_in", source_rule_id=None,
                                  source_event_id=None, path_witness=result["payload"]["witness"]))
    batch = dict(placements=[], removals=[], displacements=displacements)
    endpoint = dict(engaged_before_unit_ids=[units[enemy]], engaged_after_unit_ids=[units[enemy]], objective_id=None,
                    moved_model_instance_ids=[model] if moved else [], target_unit_instance_ids=[units[A]] if moved else [])
    resolution = completed["resolution"]
    require(completed["target_authority_witness"] == authority and matches_path(completed["transition_batch"], batch)
            and resolution["endpoint_witness"] == endpoint and resolution["maximum_distance_inches"] == 3
            and resolution["movement_mode"] == resolution["movement_phase_action"] == "pile_in"
            and resolution["rollback_record"] is None, "wrong target, transition or resolution")
    if moved:
        check_path(resolution)
    else:
        require(resolution["path_validation_results"] == resolution["terrain_path_legality_results"] == []
                and resolution["coherency_result"] is None, "unexpected movement when staying")


def check_window(asked, opened, request, game):
    ctx = asked["payload"]["stratagem_context"]
    impact.check_phase(ctx, game, "fight")
    impact.check_phase(opened, game, "fight")
    trigger = dict(eligible_unit_instance_ids=[units[B]], next_player_id=B, ordering_band="fights_first",
                   selected_to_fight_unit_instance_ids=[])
    require(request["is_parameterized"] is False and digest(asked) == digest(roll.decision_fields(request))
            and asked["decision_type"] == impact.USE and asked["request_id"] == opened["request_id"]
            and asked["request_id"].strip() and asked["actor_id"] == opened["player_id"] == ctx["player_id"] == B
            and opened["phase_body_status"] == "active_fight_phase_stratagem_pending"
            and asked["payload"]["finite"] is True and digest(ctx) == digest(opened["stratagem_context"])
            and ctx["timing_window_id"].strip() and ctx["trigger_kind"] == "during_phase"
            and ctx["trigger_payload"] == trigger, "wrong pending stratagem window")
    decline = dict(option_id=impact.DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=impact.DECLINE))
    options = asked["options"]
    require(len(options) == 2 and decline in options and len({o["option_id"] for o in options}) == 2,
            "wrong stratagem choices")
    use, = (o for o in options if o != decline)
    value = use["payload"]
    catalog = value["catalog_record"]
    definition = catalog["definition"]
    require(use["option_id"].strip() and use["label"] == definition["name"] == "Hack and Slash"
            and value["submission_kind"] == impact.USE and digest(value["context"]) == digest(ctx)
            and value["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B,
                                                target_unit_instance_id=units[B])
            and value["effect_selection"] is None and catalog["availability_kind"] == "detachment"
            and catalog["disabled"] is False and definition["timing"]["trigger_kind"] == "during_phase"
            and definition["timing"]["phase"] == "fight" and type(definition["command_point_cost"]) is int
            and definition["command_point_cost"] == 1, "wrong Hack and Slash binding")


def check_events(events, game, original, request):
    first, move, asked, offered, second, stay, done, pending, opened = history(events, original, KINDS)
    source = check_request(first["request"], game, B)
    follow = check_request(asked, game, A)
    check_opened(offered, follow)
    # Core issues both requests for the same Fight step, with a new board after B moves.
    require(digest(asked) == digest(second["request"]) and source["spatial_context_hash"] != follow["spatial_context_hash"]
            and all(source[k] == follow[k] for k in ("source_decision_request_id", "source_decision_result_id"))
            and len({original["request"], asked["request_id"], pending["request_id"]}) == 3
            and first["record_id"] != second["record_id"]
            and first["result"]["result_id"] != second["result"]["result_id"], "stale or mismatched Pile In handoff")
    for actor, record, completed in ((B, first, move), (A, second, stay)):
        require(record["record_id"].strip(), "missing decision record")
        check_result(record["result"], record["request"], actor)
        check_completed(completed, game, record["result"], actor)
    check_step(done, game, True)
    check_window(pending, opened, request, game)


def snapshot(session, viewer, after, *, following=impact.USE, actors=(B,)):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    impact.check_phase({**view, "phase": view["current_battle_phase"]}, session.removeprefix("session-"), "fight")
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"]
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and revision == meta["session_revision"] and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["actor_id"] in actors and request["request_id"].strip()
            and request["is_parameterized"] is (not after) and request["decision_type"] == (following if after else MOVE),
            "wrong player projection or pending decision")
    decision = roll.decision_fields(request)
    proposal = None if after else check_request(decision, view["game_id"], B)
    require(digest(view["pending_proposal"]) == digest(proposal), "wrong pending proposal")
    rect.POSES[A], rect.POSES[B] = impact.target.A_END, END if after else START
    rect.check_models(view)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    row = dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(decision), ledgers=digest(roll.ledger_map(view)), rows=digest(rows))
    if not after:
        # The only expected change to either public model row is B's X coordinate.
        expected = deepcopy(rows)
        expected[rect.MODELS[B]]["pose"]["position"]["x_inches"] = END[0]
        row["expected_rows"] = digest(expected)
    return row, view, request


def prepare(*, decline_terror=False):
    saved = fight.prepare()
    session, original = saved["session_id"], saved["baseline"][B]
    option = original["option"]
    if decline_terror:
        # Exercise save windows without giving B a chance to Battle-shock A out of using stratagems.
        current, view, offer = impact.snapshot(session, B, "fight")
        require(all(digest(current[k]) == digest(original[k]) for k in ("revision", "request", "decision", "rows", "ledgers")),
                "stale Fight start offer")
        option = decline_option(offer, view["game_id"], B)["option_id"]
    core.command(session, B, original["revision"], dict(submission_kind="finite_option", option_id=option),
                 original["request"])
    if not decline_terror:
        fight.verify(saved)

    # Rebind the verified reciprocal offer to each player's own cursor before A answers.
    reciprocal = {}
    for viewer in (A, B):
        previous = saved["baseline"][viewer]
        row, view, request = impact.snapshot(session, viewer, "fight", actor=A)
        require(row["rows"] == previous["rows"] and row["ledgers"] == previous["ledgers"],
                "unexpected model or CP change before A's choice")
        events = multi.viewer_events(session, viewer, previous, row, view)
        if decline_terror:
            record, selected, asked, opened = history(events, previous, [fight.KINDS[0], *fight.KINDS[-3:]])
            check_nonuse(record, selected, view["game_id"], previous, B)
            impact.check_fight(asked, opened, request, view["game_id"], previous["request"], actor=A)
        else:
            fight.check_events(events, view["game_id"], previous, request)
        row["option"] = decline_option(request, view["game_id"])["option_id"]
        reciprocal[viewer] = row
    original = reciprocal[A]
    core.command(session, A, original["revision"], dict(submission_kind="finite_option", option_id=original["option"]),
                 original["request"])
    baseline = {}
    for viewer in (A, B):
        previous = reciprocal[viewer]
        row, view, request = snapshot(session, viewer, False)
        require(row["rows"] == previous["rows"] and row["ledgers"] == previous["ledgers"],
                "unexpected model or CP change before Pile In")
        events = multi.viewer_events(session, viewer, previous, row, view)
        check_decline(events, view["game_id"], previous, request)
        row["summary"] = saved["baseline"][viewer]["summary"]
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = snapshot(session, viewer, True)
        require(row["rows"] == original["expected_rows"] and row["ledgers"] == original["ledgers"],
                "unexpected model or CP ledger change")
        events = multi.viewer_events(session, viewer, original, row, view)
        check_events(events, view["game_id"], original, request)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p4pile-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Pile In receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — B moved 0.25 inches, A stayed, both histories and CP ledgers checked, B's Hack and Slash pending")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Pile In")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Pile In failed — {type(error).__name__}") from None
