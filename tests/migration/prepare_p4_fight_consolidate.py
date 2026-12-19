"""Prepare B's objective-only Consolidate after A's destruction. Verify one Stay, leaving the next decision unanswered."""

import argparse
import http.client
import json
import math
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

damage = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_melee_damage.py"))))
A, B, core, pile = damage.A, damage.B, damage.core, damage.pile
models, units, digest, roll = damage.models, damage.units, damage.digest, damage.roll
MOVE, SUBMIT, STAY = pile.MOVE, pile.SUBMIT, "consolidate"
NEXT = "select_faction_rule_battle_round_option"
ORDER = "resolve_sequencing_order"
BLESSINGS = "world_eaters_blessings_of_khorne"
CHECKPOINT = "primary_scoring_commit_checkpoint_recorded"
KINDS = ["decision_recorded", "fight_movement_completed", "consolidate_step_completed",
         "end_boundary_objective_control_determined", "timing_window_opened", "fight_phase_completed",
         "timing_window_resolved", "end_boundary_objective_control_determined", "timing_window_opened",
         "timing_window_resolved", "timing_window_opened", "timing_window_resolved",
         "primary_turn_start_evidence_recorded", "battle_phase_completed", "timing_window_opened",
         "dice_rolled", "decision_requested", "battle_round_start_faction_rule_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Consolidate failed — {reason}")


def check_board(view):
    board = view["battlefield_view"]["authoritative"]
    rows, objectives = board["models_by_id"], board["objectives_by_id"]
    health = damage.display(view)
    require(set(rows) == set(models.values()) and len(objectives) == 5 and health[A][1] == 0 and health[B][1] > 0,
            "expected B alone and five objectives")
    for p in (A, B):
        row = rows[models[p]]
        require(row["entity_kind"] == "model" and row["owner_player_id"] == p and row["model_instance_id"] == models[p]
                and row["unit_instance_id"] == row["rules_unit_instance_id"] == units[p]
                and row["state_context"] == dict(reserve_kind=None, transport_unit_instance_id=None)
                and "split_origin" not in row, "wrong model binding")
    a, b = rows[models[A]], rows[models[B]]
    expected = dict(position=dict(x_inches=29.25, y_inches=57.46, z_inches=0), facing_degrees=180)
    require(a["state"] == "destroyed" and a["pose"] is None and b["state"] == "placed"
            and pile.matches_path(b["pose"], expected), "wrong placed or destroyed model")
    return dict(rows=digest(rows), objectives=digest(objectives), health=digest(health),
                ledgers=digest(roll.ledger_map(view)))


def check_markers(markers, objectives):
    require(isinstance(markers, list) and len(markers) == 5 and len({m["objective_marker_id"] for m in markers}) == 5
            and len({m["source_id"] for m in markers}) == 5 and len({m["name"] for m in markers}) == 5
            and len({(m["x_inches"], m["y_inches"]) for m in markers}) == 5, "missing or duplicate objective")
    for marker in markers:
        key = marker["objective_marker_id"]
        x, y = marker["x_inches"], marker["y_inches"]
        point = dict(x_inches=x, y_inches=y, z_inches=0.0)
        expected = dict(point, objective_marker_id=key, source_id=marker["source_id"], name=marker["name"],
                        is_flat=True, blocks_movement=False, blocks_placement=False, measurement_anchor="center",
                        marker_diameter_mm=40.0, control_horizontal_inches=3.0, control_vertical_inches=5.0)
        require(key.strip() and marker["source_id"].strip() and marker["name"].strip()
                and type(x) in (int, float) and type(y) in (int, float) and 0 <= x <= 44 and 0 <= y <= 60
                and digest(marker) == digest(expected), "wrong objective geometry")
        if objectives is not None:
            require(key in objectives, "unknown objective")
            row = objectives[key]
            require(row["entity_kind"] == "objective" and row["objective_id"] == key
                    and row["source_id"] == marker["source_id"] and row["measurement_anchor"] == "center"
                    and pile.matches_path(row["position"], point)
                    and type(row["marker_diameter_inches"]) in (int, float)
                    and math.isclose(row["marker_diameter_inches"], 40 / 25.4), "objective differs from the board")


def check_request(issued, game, objectives=None):
    proposal = issued["payload"]["proposal_request"]
    key = issued["request_id"]
    markers = proposal["context"]["objective_markers"]
    check_markers(markers, objectives)
    context = dict(active_player_id=B, eligible_unit_ids=[units[B]], fight_movement_step=STAY,
                   legal_consolidation_modes=["objective"], maximum_distance_inches=3.0, movement_mode=STAY,
                   objective_markers=markers)
    source = proposal["source_decision_request_id"], proposal["source_decision_result_id"]
    expected = dict(game_id=game, battle_round=1, phase="fight", request_id=key, actor_id=B, decision_type=MOVE,
                    placement_kinds=[], proposal_kind=STAY, movement_phase_action=STAY, unit_instance_id=units[B],
                    spatial_context_hash=proposal["spatial_context_hash"], context=context,
                    source_decision_request_id=source[0], source_decision_result_id=source[1])
    option = dict(option_id=SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    request = dict(actor_id=B, decision_type=MOVE, request_id=key, options=[option],
                   payload=dict(proposal_request=expected))
    require(key.strip() and all(s.strip() for s in source) and len({key, *source}) == 3
            and re.fullmatch(r"[a-f0-9]{64}", proposal["spatial_context_hash"])
            and digest(issued) == digest(request), "wrong Consolidate request, unit, mode or limit")
    return proposal


def check_opening(events, request, view):
    ui = request["interaction"]
    limits = ui["constraints"]
    require(ui["interaction_kind"] == "path_editor" and ui["submission_kind"] == "parameterized"
            and ui["proposal_kind"] == STAY and ui["selected_entity_ids"] == [units[B]]
            and limits["candidate_option_ids"] == [SUBMIT] and limits["entity_kinds"] == ["unit", "model"]
            and limits["proposal_schema_ref"] == "proposal-payload.schema.json#/$defs/fight_movement"
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json", "wrong interaction")
    require([e["event_type"] for e in events[-2:]] == ["decision_requested", "fight_movement_requested"]
            and digest(events[-2]["payload"]) == digest(roll.decision_fields(request)), "missing B movement offer")
    proposal = check_request(events[-2]["payload"], view["game_id"],
                             view["battlefield_view"]["authoritative"]["objectives_by_id"])
    fields = ("game_id", "phase", "battle_round", "proposal_kind", "unit_instance_id", "request_id")
    expected = {k: proposal[k] for k in fields}
    expected.update(player_id=B, phase_body_status="fight_consolidate_required",
                    context={k: v for k, v in proposal["context"].items() if k != "active_player_id"})
    require(digest(events[-1]["payload"]) == digest(expected), "opening does not match the issued movement")
    return digest([proposal["context"], proposal["spatial_context_hash"]])


def snapshot(session, viewer, *, after):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["event_cursor"].strip()
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and meta["projection_state_hash"] == view["projection_state_hash"] and view["viewer_player_id"] == viewer
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (not after) and request["request_id"].strip(), "wrong player projection")
    if after and request["decision_type"] == ORDER:
        pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, view["game_id"], "fight")
        require(view["pending_proposal"] is None, "unexpected proposal during scoring")
    elif after:
        require(type(view["battle_round"]) is int and view["battle_round"] == 2 and view["active_player_id"] == A
                and view["current_battle_phase"] == "command" and view["pending_proposal"] is None,
                "wrong round two projection")
    else:
        pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, view["game_id"], "fight")
        require(digest(view["pending_proposal"]) == digest(request["payload"]["proposal_request"]),
                "wrong pending proposal")
    row = dict(check_board(view), revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(roll.decision_fields(request)))
    return row, view, request


def prepare():
    saved = damage.prepare()
    session, baseline = saved["session_id"], saved["baseline"]
    current, view, offer = pile.snapshot(session, A, True, actors=(A,))
    require(all(digest(current[k]) == digest(baseline[A][k]) for k in (
        "revision", "request", "decision", "rows", "ledgers")) and damage.display(view) == baseline[A]["health"],
        "stale last save opportunity")
    damage.submit(session, A, current, offer, damage.melee.DECLINE)
    outcome = damage.verify(saved)
    if outcome["remaining"][A] > 0:
        raise SystemExit("UNTESTED — A survived, stopping at Core's next decision")
    require(outcome["actor"] == B and outcome["decision"] == MOVE, "missing B movement after A's destruction")
    openings = {}
    for viewer in (A, B):
        before = baseline[viewer]
        row, view, request = snapshot(session, viewer, after=False)
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        checked = damage.check_events(events, view["game_id"], before, request)
        health = damage.display(view)
        require(row["rows"] == before["removed"] and row["ledgers"] == before["ledgers"]
                and checked["remaining"] == outcome["remaining"]
                and all(health[p] == [before["health"][p][0], outcome["remaining"][p]] for p in (A, B)),
                "board, wounds or CP changed at Consolidate")
        openings[viewer] = check_opening(events, request, view)
        baseline[viewer] = dict(row, summary=before["summary"])
    require(openings[A] == openings[B] and all(baseline[A][k] == baseline[B][k]
            for k in ("rows", "objectives", "health", "ledgers")), "players disagree on the Consolidate offer")
    return saved


def check_stay(record, completed, game):
    request, result = record["request"], record["result"]
    proposal = check_request(request, game)
    key = proposal["request_id"]
    payload = dict(proposal_request_id=key, proposal_kind=STAY, movement_phase_action=STAY, movement_mode=STAY,
                   unit_instance_id=units[B])
    expected = dict(request_id=key, result_id=result["result_id"], actor_id=B, decision_type=MOVE,
                    selected_option_id=SUBMIT, payload=payload)
    require(record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "expected only the five Stay fields")
    unit = dict(army_id=pile.rect.ARMIES[B], player_id=B, unit_instance_id=units[B])
    model = dict(unit, model_instance_id=models[B], pose=pile.pose(pile.END))
    endpoint = dict(target_unit_instance_ids=[], objective_id=None, moved_model_instance_ids=[],
                    engaged_before_unit_ids=[], engaged_after_unit_ids=[])
    resolution = dict(movement_mode=STAY, movement_phase_action=STAY, maximum_distance_inches=3.0,
                      endpoint_witness=endpoint, path_validation_results=[], terrain_path_legality_results=[],
                      coherency_result=None, rollback_record=None)
    expected = dict(game_id=game, battle_round=1, active_player_id=B, phase="fight",
                    phase_body_status="fight_movement_completed", request_id=key, proposal_request_id=key,
                    result_id=result["result_id"], proposal_kind=STAY, unit_instance_id=units[B],
                    target_authority_witness=[], transition_batch=dict(displacements=[], placements=[], removals=[]),
                    resolution=resolution, movement_endpoint_placement=dict(unit, model_placements=[model]))
    require(type(completed["battle_round"]) is int and pile.matches_path(completed, expected),
            "movement, target, path or endpoint drift on Stay")


def check_step(event, game, done):
    pile.impact.check_phase(event, game, "fight")
    state = event["fight_phase_state"]
    movement = dict(step=STAY, completed_player_ids=[A, B], completed_unit_ids=[units[B]], next_player_id=B)
    steps = [dict(step=k, status="complete") for k in ("start", "pile_in", "fight", STAY)]
    steps.append(dict(step="end", status="complete" if done else "active"))
    require(event["phase_body_status"] == ("fight_phase_complete" if done else "consolidate_step_completed")
            and state["current_step"] == "end" and state["phase_complete"] is done and state["step_states"] == steps
            and state["active_player_id"] == B and type(state["battle_round"]) is int and state["battle_round"] == 1
            and state["active_activation"] is None and state["attack_sequence"] is None
            and state["consolidate_state"] == movement, "wrong Consolidate or Fight completion")


def check_windows(payloads, game, *, scoring=False):
    seen = set()
    windows = [(4, 6, "end_phase", B, 1, "fight"), (8, 9, "end_turn", B, 1, None)]
    if not scoring:
        windows.extend([(10, 11, "end_battle_round", A, 1, None), (14, None, "start_battle_round", A, 2, None)])
    for opened, closed, trigger, active, battle_round, phase in windows:
        event = payloads[opened]
        window, order = event["timing_window"], event["resolution_order"]
        if scoring and trigger == "end_turn":
            require(order == ["non_mission_rules", "mission_rules"], "wrong pending turn-end window")
        elif closed is None:
            require(order == [], "unexpected round-start order")
        else:
            require(digest(event) == digest(payloads[closed]), "unmatched timing window")
        require(window["game_id"] == game and window["active_player_id"] == active
                and type(window["battle_round"]) is int and window["battle_round"] == battle_round
                and window["phase"] == window["descriptor"]["phase"] == phase
                and window["descriptor"]["trigger_kind"] == trigger and window["window_id"].strip()
                and window["window_id"] not in seen and isinstance(order, list) and len(order) == len(set(order)),
                "wrong end or start timing window")
        seen.add(window["window_id"])


def check_round(payloads, game, viewer, *, scoring=False):
    # B alone sees the primary scoring checkpoint. Remove it only after binding it to B's end-turn evidence.
    if viewer == B and not scoring:
        commit = payloads.pop(9)
        checkpoint = commit["checkpoint"]
        pile.impact.check_phase(checkpoint, game, "fight")
        require(commit["scoring_player_id"] == checkpoint["player_id"] == B
                and commit["objective_control_record_id"] in payloads[7]["record_ids"], "wrong scoring checkpoint")
    check_step(payloads[2], game, False)
    check_step(payloads[5], game, True)
    check_windows(payloads, game, scoring=scoring)
    for index in (3, 7):
        boundary = payloads[index]
        require(boundary["game_id"] == game and boundary["phase"] == "fight" and boundary["source_rule_id"].strip()
                and type(boundary["battle_round"]) is int and boundary["battle_round"] == 1
                and len(boundary["record_ids"]) == 1 and boundary["record_ids"][0].strip(), "wrong objective boundary")
    require(payloads[3]["record_ids"] != payloads[7]["record_ids"], "reused scoring boundary")
    if scoring:
        return
    start, completed = payloads[12:14]
    expected = dict(game_id=game, active_player_id=A, battle_round=2, next_phase="command",
                    completed_phase="fight", phase_body_status="fight_phase_complete")
    require(start["game_id"] == game
            and start["active_player_id"] == A and type(start["battle_round"]) is int and start["battle_round"] == 2
            and digest(completed) == digest(expected), "wrong turn or round handoff")


def check_next(die, asked, notice, request, game, previous):
    payload, options = asked["payload"], asked["options"]
    key = asked["request_id"]
    ids = [option["option_id"] for option in options]
    ui = request["interaction"]
    expected = dict(request_id=key, actor_id=B, game_id=game, battle_round=2, decision_type=NEXT)
    require(key.strip() and key != previous and asked["actor_id"] == B and asked["decision_type"] == NEXT
            and digest(asked) == digest(roll.decision_fields(request)) and digest(notice) == digest(expected)
            and ui["interaction_kind"] == "opportunity_window" and ui["submission_kind"] == "finite"
            and ui["constraints"]["candidate_option_ids"] == ids and len(set(ids)) == len(ids)
            and all(i.strip() for i in ids) and pile.rect.CHOICES[NEXT] in ids, "wrong fresh round-two decision")
    values = die["values"]
    spec = dict(actor_id=B, roll_type=BLESSINGS, reason="Blessings of Khorne roll", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=len(values), sides=6, modifier=0))
    state = dict(original_result=die, current_total=die["total"], current_values=values,
                 rerolls=[], result_override=None)
    require(die["roll_id"].strip() and die["source"] == "rng" and digest(die["spec"]) == digest(spec)
            and values and all(type(v) is int and 1 <= v <= 6 for v in values) and type(die["total"]) is int
            and die["total"] == sum(values) and digest(payload["roll_state"]) == digest(state)
            and digest(payload["dice_values"]) == digest(values), "wrong round-two dice")
    require(payload["game_id"] == game and payload["phase"] == "command" and type(payload["battle_round"]) is int
            and payload["battle_round"] == 2 and payload["effect_kind"] == BLESSINGS
            and payload["target_unit_instance_ids"] == [units[B]] and payload["idol_source_model_ids"] == [models[B]]
            and type(payload["base_dice_count"]) is int and payload["base_dice_count"] > 0
            and type(payload["bloodshed_points_spent"]) is int and payload["bloodshed_points_spent"] >= 0,
            "wrong surviving unit or faction rule")
    for option in options:
        data = option["payload"]
        require(data["player_id"] == B and all(digest(data[k]) == digest(payload[k]) for k in (
            "battle_round", "dice_values", "hook_id", "effect_kind", "faction_id", "source_rule_id",
            "bloodshed_points_spent")), "faction rule option differs from the pending roll")
    return digest([dict(payload, roll_state=None), options])


def check_scoring(payloads, game, request, previous):
    # Core retains the Fight phase until the mandatory mission order is resolved.
    # Bind opaque IDs only within one player's stream.
    asked = payloads[-1]
    payload = asked["payload"]
    conflict = payload["sequencing_conflict"]
    window = conflict["timing_window"]
    descriptor = window["descriptor"]
    ui = request["interaction"]
    require(asked["decision_type"] == ORDER and asked["actor_id"] == B
            and asked["request_id"].strip() and asked["request_id"] != previous
            and digest(asked) == digest(roll.decision_fields(request))
            and ui["interaction_kind"] == "ordered_sequencing" and ui["submission_kind"] == "finite"
            and ui["required_inputs"] == ["ordered_options"] and payload["secret"] is False
            and payload["sequencing_model"] == "select_next_participant"
            and payload["previously_selected_participant_ids"] == [], "wrong scoring request")
    require(conflict["game_id"] == window["game_id"] == game and conflict["player_ids"] == [A, B]
            and conflict["active_player_id"] == window["active_player_id"] == B
            and conflict["conflict_id"].strip() and window["window_id"].strip()
            and window["window_id"] != payloads[8]["timing_window"]["window_id"]
            and window["phase"] is descriptor["phase"] is None and type(window["battle_round"]) is int
            and window["battle_round"] == 1 and descriptor["trigger_kind"] == "end_turn"
            and descriptor["source_step"] == "mission_rules"
            and descriptor["source_rule_id"] == conflict["sequence_exception_source_id"], "wrong mission timing")
    players = payload["participants"]
    ids = [p["participant_id"] for p in players]
    options = asked["options"]
    require(len(ids) == len(set(ids)) == len(options) == 2 and all(i.strip() for i in ids)
            and ui["constraints"]["candidate_option_ids"] == [o["option_id"] for o in options],
            "missing scoring choices")
    record, = payloads[7]["record_ids"]
    missions = [dict(primary_mission_id="primary-outmaneuver"), dict(secondary_mission_id="bring-it-down", mode="fixed")]
    for participant, choice, mission in zip(players, options, missions, strict=True):
        key = participant["participant_id"]
        expected = dict(selected_participant_id=key, deciding_player_id=B, remaining_participant_ids=ids,
                        previously_selected_participant_ids=[], timing_window=window,
                        sequencing_conflict_id=conflict["conflict_id"])
        require(participant["player_id"] == B and participant["origin"] == "mission" and participant["secret"] is False
                and participant["requirement"] == "mandatory" and participant["source_rule_id"].strip()
                and digest(participant["payload"]) == digest(dict(mission, objective_control_record_id=record))
                and choice["option_id"] == "next:" + key and choice["label"] == key
                and digest(choice["payload"]) == digest(expected), "wrong participant or next choice")
    return digest([ORDER, missions, ids, [p["source_rule_id"] for p in players]])


def check_events(events, game, before, request, viewer):
    scoring = request["decision_type"] == ORDER
    kinds = KINDS[:9] + ["decision_requested"] if scoring else KINDS.copy()
    if viewer == B and not scoring:
        kinds.insert(9, CHECKPOINT)
    payloads = pile.history(events, before, kinds)
    check_stay(*payloads[:2], game)
    check_round(payloads, game, viewer, scoring=scoring)
    if scoring:
        return check_scoring(payloads, game, request, before["request"])
    return check_next(*payloads[-3:], request, game, before["request"])


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    outcomes = {}
    for viewer in (A, B):
        before = baseline[viewer]
        fields = ("rows", "health", "objectives", "ledgers")
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["cursor"].strip()
                and before["request"].strip() and all(re.fullmatch(r"[a-f0-9]{64}", before[k])
                                                      for k in (*fields, "decision")), "invalid receipt")
        row, view, request = snapshot(session, viewer, after=True)
        require(row["revision"] > before["revision"] and all(row[k] == before[k] for k in fields),
                "stale projection, movement, health, objectives or CP drift")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        outcomes[viewer] = check_events(events, view["game_id"], before, request, viewer)
    require(outcomes[A] == outcomes[B], "players disagree on the new request")
    return request["decision_type"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p4consolidate-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Consolidate receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        decision = verify(json.loads(path.read_bytes()))
        waiting = "B's end-turn mission order" if decision == ORDER else "round 2 Command pending B's Blessings"
        print("PASS — B stayed, both histories verified, " + waiting)
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    print("Prepared B's Consolidate Stay — 3 inches, five objective markers")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Consolidate failed — {type(error).__name__}") from None
