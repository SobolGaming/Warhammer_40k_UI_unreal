"""Prepare the ordinary round-two Ordered Retreat choice. Never submit a movement path."""

import argparse
import http.client
import json
import os
import re
import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

helper = Path(__file__).with_name("prepare_engaged_sweep.py")
sweep = SimpleNamespace(**runpy.run_path(str(helper)))
fight = sweep.fight
A, B, units, models = fight.A, fight.B, fight.units, fight.models
core, pile, roll, digest = fight.core, fight.pile, fight.roll, fight.digest
rect, consolidate = pile.rect, fight.consolidate
BLESS, UNIT, ACTION, MOVE = consolidate.NEXT, "select_movement_unit", "select_movement_action", fight.MOVE
RETREAT, FALL = "fall_back:ordered_retreat", "fall_back"
RULE = "gw-11e-core-rules:movement-phase:move-units-step"
TRAIL, DECLINE = "use_stratagem", "decline_stratagem_window"
TRIGGER = "just_after_friendly_unit_selected_to_move"
SHARED = ("rows", "objectives", "health", "ledgers")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 Ordered Retreat failed — {reason}")


def same(actual, expected, reason):
    require(digest(actual) == digest(expected), reason)


def submit(session, snapshot, actor, choice):
    row, view, request = snapshot
    require(view["viewer_player_id"] == request["actor_id"] == actor and row["request"] == request["request_id"]
            and row["decision"] == digest(roll.decision_fields(request)), "wrong actor or stale decision")
    require(request["is_parameterized"] is False and request["decision_type"] in (BLESS, UNIT, TRAIL, ACTION),
            "unexpected preparation decision")
    option = rect.flow.choose(request, (choice,))
    body = dict(submission_kind="finite_option", option_id=option["option_id"])
    core.command(session, actor, row["revision"], body, row["request"])


def movement_scope(game):
    return dict(game_id=game, active_player_id=A, battle_round=2, phase="movement")


def check_action(issued, game, selected=RETREAT):
    require(issued["actor_id"] == A and issued["decision_type"] == ACTION and issued["request_id"].strip(),
            "wrong Movement action owner")
    same(issued["payload"], dict(movement_scope(game), unit_instance_id=units[A], source_rule_id=RULE),
         "wrong Movement action scope")
    stationary = dict(unit_instance_id=units[A], movement_phase_action="remain_stationary",
                      movement_inches=0, model_movements=[], witness=None)
    options = []
    for mode, label in (("desperate_escape", "Desperate Escape"), ("ordered_retreat", "Ordered Retreat")):
        payload = dict(unit_instance_id=units[A], movement_phase_action=FALL, movement_mode=FALL, fall_back_mode=mode)
        options.append(dict(option_id="fall_back:" + mode, label="Fall Back - " + label, payload=payload))
    options.append(dict(option_id="remain_stationary", label="Remain Stationary", payload=stationary))
    same(issued["options"], options, "wrong Fall Back choices")
    return next(item["payload"] for item in issued["options"] if item["option_id"] == selected)


def check_trail(request, game, option):
    ctx = request["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    window = ctx["timing_window_id"]
    selection = trigger["selection_request_id"], trigger["selection_result_id"]
    require(window.strip() and fight.distinct([request["request_id"], *selection]), "wrong Trail selection identity")
    expected = dict(movement_scope(game), player_id=A, timing_window_id=window, trigger_kind=TRIGGER,
                    trigger_payload=dict(selected_to_move_unit_instance_id=units[A], selection_request_id=selection[0],
                                         selection_result_id=selection[1]))
    same(request["payload"], dict(finite=True, stratagem_context=expected), "wrong Trail context")
    same(option, dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE)),
         "unexpected Trail decline")
    use = rect.flow.choose(request, ("use-stratagem:trail-of-destruction:target:" + units[A],))
    payload = use["payload"]
    catalog = payload["catalog_record"]
    definition = catalog["definition"]
    require(catalog["disabled"] is False and use["label"] == definition["name"] == "Trail of Destruction"
            and definition["stratagem_id"] == "trail-of-destruction"
            and definition["source_id"] == "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:trail-of-destruction"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["timing"] == dict(phase="movement", trigger_kind=TRIGGER, timing_window_id=None)
            and definition["target_spec"]["target_policy_id"] == "selected_to_move_unit"
            and payload["submission_kind"] == TRAIL and payload["effect_selection"] is None
            and digest(payload["context"]) == digest(expected)
            and payload["target_binding"] == dict(target_kind="friendly_unit", target_player_id=A,
                                                  target_unit_instance_id=units[A]), "wrong Trail of Destruction offer")


def check_finite(request, game, actor, kind):
    ui = request["interaction"]
    choices = [item["option_id"] for item in request["options"]]
    require(request["actor_id"] == actor and request["decision_type"] == kind and request["is_parameterized"] is False
            and ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["interaction_kind"] == {
                BLESS: "opportunity_window", TRAIL: "opportunity_window",
                UNIT: "entity_selection", ACTION: "finite_option_list"}[kind]
            and ui["constraints"]["candidate_option_ids"] == choices and fight.distinct(choices),
            "wrong finite decision or choices")
    data = request["payload"]
    option = rect.flow.choose(request, (RETREAT if kind == ACTION else rect.CHOICES[kind],))
    if kind == BLESS:
        require(data["game_id"] == game and type(data["battle_round"]) is int and data["battle_round"] == 2
                and data["phase"] == "command" and data["effect_kind"] == consolidate.BLESSINGS
                and data["target_unit_instance_ids"] == [units[actor]] and data["idol_source_model_ids"] == [models[actor]],
                "wrong round-start faction offer")
        common = {k: data[k] for k in ("battle_round", "hook_id", "faction_id", "source_rule_id", "effect_kind",
                                       "dice_values", "bloodshed_points_spent", "rules_update_sources")}
        same(option["payload"], dict(common, player_id=actor, submission_kind="select_world_eaters_blessings",
                                     selected_blessing_ids=[], selected_blessing_labels=[], consumed_dice_by_blessing_id={}),
             "wrong No Blessing selection")
    elif kind == UNIT:
        require(actor == A and choices == [units[A]] and ui["constraints"]["entity_kinds"] == ["unit"]
                and ui["required_inputs"] == ["selected_entities"], "unexpected Movement units")
        same(data, dict(movement_scope(game), source_rule_id=RULE), "wrong Movement unit scope")
        same(option["payload"], dict(unit_instance_id=units[A], component_unit_instance_ids=[units[A]],
                                     model_instance_ids=[models[A]], unit_location="battlefield"), "wrong Movement unit")
    elif kind == TRAIL:
        require(actor == A and len(choices) == 2 and ui["selected_entity_ids"] == []
                and ui["required_inputs"] == ["selected_option"], "wrong selected-to-move offer")
        check_trail(request, game, option)
    else:
        require(ui["selected_entity_ids"] == [units[A]] and ui["required_inputs"] == ["selected_option"],
                "wrong selected Movement unit")
        check_action(roll.decision_fields(request), game)
    return option


def check_proposal(issued, game, source, result, mode="ordered_retreat"):
    prop = issued["payload"]["proposal_request"]
    key = issued["request_id"]
    require(fight.distinct([source, result, key]) and re.fullmatch(r"[a-f0-9]{64}", prop["spatial_context_hash"]),
            "invalid movement proposal identity")
    common = dict(request_id=key, game_id=game, battle_round=2, phase="movement", unit_instance_id=units[A],
                  movement_phase_action=FALL, proposal_kind=FALL,
                  source_decision_request_id=source, source_decision_result_id=result)
    ctx = dict(movement_mode=FALL, fall_back_mode=mode, source_selected_option_id=f"fall_back:{mode}")
    expected = dict(common, actor_id=A, decision_type=MOVE, context=ctx, placement_kinds=[],
                    spatial_context_hash=prop["spatial_context_hash"])
    fixed = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(issued, dict(actor_id=A, decision_type=MOVE, request_id=key, options=[fixed],
                      payload=dict(proposal_request=expected)), "wrong proposal source, unit or retreat mode")
    return dict(common, active_player_id=A, phase_body_status="movement_proposal_required")


def check_selection(events, before, game, mode="ordered_retreat"):
    """Check just the opening sequence, also usable on the prefix before an accepted path."""
    record, issued, notice = pile.history(events, before, [
        "decision_recorded", "decision_requested", "movement_proposal_requested"])
    require(mode in ("ordered_retreat", "desperate_escape"), "unexpected Fall Back mode")
    selected = f"fall_back:{mode}"
    payload = check_action(record["request"], game, selected)
    fight.choose(record, A, selected, payload)
    expected = check_proposal(issued, game, before["request"], record["result"]["result_id"], mode)
    same(notice, expected, "wrong movement proposal notice")
    return issued


def movement_snapshot(session, viewer, kind):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    request = view["pending_decision"]
    game = view["game_id"]
    require(type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["session_state"] == "active"
            and meta["event_cursor"].strip() and meta["game_id"] == game == session.removeprefix("session-")
            and view["viewer_player_id"] == viewer and meta["projection_state_hash"] == view["projection_state_hash"]
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["active_player_id"] == A
            and type(view["battle_round"]) is int and view["battle_round"] == 2 and view["current_battle_phase"] == "movement"
            and request["schema_version"] == "decision-request-view-v6-viewer-identities" and request["request_id"].strip()
            and request["actor_id"] == A and request["decision_type"] == kind
            and request["is_parameterized"] is (kind == MOVE)
            and (view["pending_proposal"] is not None) is (kind == MOVE)
            and digest(view["pending_proposal"]) == digest(request["payload"].get("proposal_request")),
            "wrong Movement projection")
    if kind == MOVE:
        ui = request["interaction"]
        limits = ui["constraints"]
        require(ui["interaction_kind"] == "path_editor" and ui["submission_kind"] == "parameterized"
                and ui["proposal_kind"] == FALL and ui["selected_entity_ids"] == [units[A]]
                and ui["required_inputs"] == ["model_paths", "final_poses"]
                and limits["candidate_option_ids"] == [pile.SUBMIT] and limits["entity_kinds"] == ["unit", "model"]
                and limits["must_preserve_coherency"] is True and limits["may_enter_engagement_range"] is False
                and limits["proposal_schema_ref"] == "proposal-payload.schema.json#/$defs/movement"
                and limits["submission_schema_ref"] == "parameterized-submission.schema.json",
                "wrong Fall Back interaction")
    else:
        check_finite(request, game, A, kind)
    health = fight.damage.display(view)
    board = view["battlefield_view"]["authoritative"]
    require(all(top == 24 and left > 12 for top, left in health.values())
            and len(board["objectives_by_id"]) == 5, "wrong vehicle health or objectives")
    rect.POSES.update(fight.POSES)
    rect.check_models(view)
    row = dict(revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               decision=digest(roll.decision_fields(request)), health=health, ledgers=digest(roll.ledger_map(view)),
               rows=digest(board["models_by_id"]), objectives=digest(board["objectives_by_id"]))
    return row, view, request


def check_command_points(events, game, before, view, active=A):
    # This interval starts in Command and ends at the first Movement request.
    # No credits or debits can be inserted on either side of the step.
    ordered = ["command_points_gained", "command_points_gained", "command_step_started", "battle_phase_completed"]
    tracked = set(ordered) | {"command_points_spent"}
    require([e["event_type"] for e in events if e["event_type"] in tracked] == ordered,
            "expected both CP credits before the Command step and phase completion")
    gains = [e["payload"] for e in events if e["event_type"] == "command_points_gained"]
    step, = (e["payload"] for e in events if e["event_type"] == "command_step_started")
    completed, = (e["payload"] for e in events if e["event_type"] == "battle_phase_completed")
    same(step, dict(game_id=game, active_player_id=active, phase="command", battle_round=2, command_point_gains=gains),
         "wrong Command step")
    same(completed, dict(game_id=game, active_player_id=active, battle_round=2, completed_phase="command",
                         next_phase="movement", phase_body_status="command_phase_complete"), "wrong Command transition")
    source = f"gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-{active}"
    ledgers = roll.ledger_map(view)
    previous = {}
    for actor, gain in zip((A, B), gains, strict=True):
        ledger = ledgers[actor]
        key = gain["transaction"]["transaction_id"]
        tx = dict(transaction_id=key, player_id=actor, battle_round=2, amount=1,
                  source_id=source, source_kind="command_phase_start", cap_exempt=True)
        same(gain, dict(player_id=actor, battle_round=2, requested_amount=1, applied_amount=1, status="applied",
                        source_id=source, source_kind="command_phase_start", transaction=tx, capped_reason=None),
             "wrong Command Point gain")
        same(ledger["transactions"][-1], tx, "unrecorded Command Point gain")
        previous[actor] = dict(ledger, command_points=ledger["command_points"] - 1, transactions=ledger["transactions"][:-1])
        require(key.strip() and all(t["transaction_id"] != key for t in previous[actor]["transactions"]), "reused CP credit")
    require(digest(previous) == before["ledgers"], "unexpected CP change")


def check_transition(events, before, snapshot, actor, kind, option):
    row, view, request = snapshot
    game = view["game_id"]
    tail = fight.history(events, before, row)
    kinds = [e["event_type"] for e in events]
    require(kinds.count("decision_recorded") == kinds.count("decision_requested") == 1
            and all(row[k] == before[k] for k in ("health", "rows", "objectives")), "unexpected command or board change")
    record = fight.take(tail, "decision_recorded")
    fight.choose(record, actor, option["option_id"], option["payload"])
    issued, = (e["payload"] for e in tail if e["event_type"] == "decision_requested")
    same(issued, roll.decision_fields(request), "next decision differs from projection")
    if kind == UNIT:
        require(kinds == ["decision_recorded", "movement_unit_selected", "decision_requested"]
                and row["ledgers"] == before["ledgers"], "unexpected movement unit transition")
        same(tail[0]["payload"], dict(movement_scope(game), unit_instance_id=units[A], unit_location="battlefield",
                                      request_id=before["request"], result_id=record["result"]["result_id"],
                                      source_rule_id=RULE, phase_body_status="unit_selected"), "wrong selected unit")
        trigger = issued["payload"]["stratagem_context"]["trigger_payload"]
        same(trigger, dict(selected_to_move_unit_instance_id=units[A], selection_request_id=before["request"],
                           selection_result_id=record["result"]["result_id"]), "Trail refers to another unit selection")
        return
    if kind == TRAIL:
        require(kinds == ["decision_recorded", "stratagem_window_declined", "decision_requested"]
                and row["ledgers"] == before["ledgers"], "unexpected Trail decline or CP change")
        ctx = record["request"]["payload"]["stratagem_context"]
        expected = dict(movement_scope(game), player_id=A, decision_type=TRAIL, trigger_kind=TRIGGER,
                        timing_window_id=ctx["timing_window_id"], request_id=before["request"],
                        result_id=record["result"]["result_id"])
        same(tail[0]["payload"], expected, "wrong Trail decline window")
        return
    selected, = (e["payload"] for e in tail if e["event_type"] == "world_eaters_blessings_of_khorne_selected")
    data = option["payload"]
    require(selected["game_id"] == game and selected["phase"] == "command" and selected["player_id"] == actor
            and selected["selected_blessing_ids"] == []
            and all(digest(selected[k]) == digest(data[k]) for k in (
                "battle_round", "source_rule_id", "hook_id", "bloodshed_points_spent")), "wrong Blessings result")
    if actor == A:
        require(kinds[-3:] == ["dice_rolled", "decision_requested", "battle_round_start_faction_rule_requested"]
                and row["ledgers"] == before["ledgers"], "missing B's round-start roll or unexpected CP change")
        consolidate.check_next(tail[-3]["payload"], issued, tail[-1]["payload"], request, game, before["request"])
    else:
        check_command_points(events, game, before, view)


def prepare():
    """Decline Trail of Destruction and leave A's Movement action unanswered."""
    session, baseline = sweep.prepare_rows()
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid game")
    views = {p: fight.snapshot(session, p) for p in (A, B)}
    for viewer in (A, B):
        same(views[viewer][0], baseline[viewer], "changed Sweep handoff")
    for key in SHARED:
        same(baseline[A][key], baseline[B][key], "Sweep boards, health or CP disagree")
    health = baseline[A]["health"]
    if any(top != 24 or left <= 12 for top, left in health.values()):
        raise SystemExit("UNTESTED — both vehicles must be above half strength")
    seen = {A: set(), B: set()}
    for actor, kind, following in ((A, BLESS, BLESS), (B, BLESS, UNIT), (A, UNIT, TRAIL), (A, TRAIL, ACTION)):
        choices = {}
        for viewer, (row, view, request) in views.items():
            require(view["battle_round"] == 2 and view["active_player_id"] == A
                    and view["current_battle_phase"] == ("command" if kind == BLESS else "movement")
                    and row["request"] not in seen[viewer] and row["health"] == health,
                    "wrong round-two step or changed health")
            seen[viewer].add(row["request"])
            choices[viewer] = check_finite(request, view["game_id"], actor, kind)
        submit(session, views[actor], actor, choices[actor]["option_id"])
        for viewer in (A, B):
            before = views[viewer][0]
            current = fight.snapshot(session, viewer) if following == BLESS else movement_snapshot(session, viewer, following)
            row, view, _ = current
            require(row["request"] not in seen[viewer], "repeated public request")
            events = pile.multi.viewer_events(session, viewer, before, row, view)
            check_transition(events, before, current, actor, kind, choices[viewer])
            views[viewer] = current
    baseline = {p: views[p][0] for p in (A, B)}
    for key in SHARED:
        same(baseline[A][key], baseline[B][key], "public boards, health or CP disagree")
    return dict(session_id=session, baseline=baseline)


def verify_selection(saved):
    """Read both public histories after one action choice, leaving the proposed path unanswered."""
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid game")
    snapshots = {}
    for viewer in (A, B):
        before = baseline[viewer]
        current = movement_snapshot(session, viewer, MOVE)
        row, view, request = current
        require(type(before["revision"]) is int and 0 <= before["revision"] < row["revision"]
                and before["cursor"].strip() and before["request"].strip()
                and all(row[k] == before[k] for k in SHARED), "wrong receipt, board or CP after Fall Back choice")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        issued = check_selection(events, before, view["game_id"])
        same(issued, roll.decision_fields(request), "proposal differs from this viewer's history")
        snapshots[viewer] = current
    return snapshots


def select_retreat(saved):
    """Optional probe step from the prepared action, separate from normal preparation."""
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid game")
    current = movement_snapshot(session, A, ACTION)
    for key in ("revision", "request", "decision", *SHARED):
        same(current[0][key], baseline[A][key], "stale Movement action")
    submit(session, current, A, RETREAT)
    return verify_selection(saved)


END = (19.5, 57.46, 0)
path_matches = runpy.run_path(str(Path(__file__).with_name("prepare_p4_charge_move.py")))["matches_path"]


def retreat_witness():
    poses = [dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=f)) for x, y, f in [fight.POSES[A], END]]
    return dict(model_paths=[dict(model_id=models[A], poses=poses)])


def check_submission(issued, record, mode):
    same(record["request"], issued, "movement request changed during review")
    result = record["result"]
    key = issued["request_id"]
    witness = retreat_witness()
    expected = dict(proposal_kind=FALL, movement_phase_action=FALL, movement_mode=FALL, fall_back_mode=mode,
                    proposal_request_id=key, unit_instance_id=units[A], witness=witness)
    require(result["request_id"] == key and result["actor_id"] == A and result["decision_type"] == MOVE
            and result["selected_option_id"] == pile.SUBMIT and result["result_id"].strip()
            and path_matches(result["payload"], expected), "wrong Fall Back submission")


def check_path(issued, record, completion, game):
    check_submission(issued, record, "ordered_retreat")
    proposal = issued["payload"]["proposal_request"]
    witness = retreat_witness()
    scope = dict(movement_scope(game), request_id=proposal["source_decision_request_id"],
                 result_id=proposal["source_decision_result_id"], unit_instance_id=units[A], displacement_kind=FALL,
                 movement_phase_action=FALL, movement_mode=FALL, fall_back_mode="ordered_retreat",
                 phase_body_status="activation_complete", witness=witness, destroyed_model_ids=[],
                 start_engaged_enemy_unit_instance_ids=[units[B]], desperate_escape_rolls=[])
    require(path_matches({k: completion[k] for k in scope}, scope), "wrong completed activation")
    check_displacement(completion, witness)


def check_displacement(completion, witness):
    batch = completion["transition_batch"]
    require(batch["placements"] == batch["removals"] == [] and len(batch["displacements"]) == 1
            and len(completion["model_movements"]) == 1, "unexpected battlefield transition")
    moved, model = batch["displacements"][0], completion["model_movements"][0]
    start, end = witness["model_paths"][0]["poses"]
    require(model["movement_mode"] == moved["displacement_kind"] == FALL and moved["source_phase"] == "movement"
            and moved["source_step"] == "move_units" and path_matches(moved["path_witness"], witness)
            and all(obj["model_instance_id"] == models[A] and path_matches(obj["start_pose"], start)
                    and path_matches(obj["end_pose"], end) for obj in (model, moved)), "wrong retreat path or model")



def check_outcome(events, before, view, request):
    """Bind one Ordered Retreat to the verified history and turn handoff."""
    game = view["game_id"]
    issued = check_selection(events[:3], before, game)
    require(len(events) > 5 and [e["event_type"] for e in events[3:6]] ==
            ["decision_recorded", "movement_activation_completed", "move_units_completed"],
            "unexpected Ordered Retreat sequence")
    check_path(issued, events[3]["payload"], events[4]["payload"], game)
    activated = events[4]["payload"]
    require(activated["battle_shocked_after_move"] is False and activated["fall_back_eligibility_grants"] == []
            and activated["component_unit_instance_ids"] == [units[A]], "unexpected retreat consequence")
    same(fight.damage.display(view), before["health"], "wounds changed during Ordered Retreat")
    return {}


def check_handoff(events, before, view, request):
    """Common single-vehicle turn progression after Core completes either Fall Back."""
    game, viewer = view["game_id"], view["viewer_player_id"]
    require(request["actor_id"] == B and request["decision_type"] == UNIT
            and request["is_parameterized"] is False and view["pending_proposal"] is None
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and view["current_battle_phase"] == "movement", "missing B's new movement decision")
    names = [e["event_type"] for e in events[3:]]
    require(names[0] == "decision_recorded" and names[-2:] == ["movement_phase_entered", "decision_requested"]
            and names.count("decision_recorded") == names.count("decision_requested") == 1
            and names.count("movement_activation_completed") == names.count("move_units_completed") == 1,
            "unexpected command or movement")
    end = names.index("movement_activation_completed") + 4
    require(events[end]["event_type"] == "move_units_completed", "movement did not complete after the activation")
    same(events[end]["payload"], dict(movement_scope(game), phase_body_status="move_units_complete",
                                    step="move_units", unarrived_reserve_count=0), "unexpected movement completion")
    phase_events = [i for i, e in enumerate(events) if e["event_type"] == "battle_phase_completed"]
    routes = [(A, "movement", "shooting", "move_units_complete"), (A, "shooting", "charge", "shooting_phase_complete"),
              (A, "charge", "fight", "charge_phase_complete"), (B, "fight", "command", "fight_phase_complete"),
              (B, "command", "movement", "command_phase_complete")]
    require(len(phase_events) == len(routes), "wrong phase count")
    for index, (active, start, end, status) in zip(phase_events, routes, strict=True):
        same(events[index]["payload"], dict(game_id=game, battle_round=2, active_player_id=active,
                                             completed_phase=start, next_phase=end, phase_body_status=status),
             "wrong phase handoff")
    # Only the scoring player receives their checkpoint. B gains the next turn,
    # so both command ledgers must now include the new Command step credits.
    keys = [i for i, e in enumerate(events) if e["event_type"] == consolidate.CHECKPOINT]
    require(len(keys) == 1, "missing or duplicate scoring checkpoint")
    index, = keys
    commit = events[index]["payload"]
    checkpoint = commit["checkpoint"]
    phase = "fight" if viewer == A else "command"
    leg = 3 if viewer == A else 4
    boundaries = [e["payload"] for e in events[phase_events[leg - 1] + 1:index]
                  if e["event_type"] == "end_boundary_objective_control_determined"]
    require(index < phase_events[leg] and boundaries and boundaries[-1]["game_id"] == game
            and boundaries[-1]["phase"] == phase and [commit["objective_control_record_id"]] == boundaries[-1]["record_ids"]
            and commit["scoring_player_id"] == checkpoint["player_id"] == checkpoint["active_player_id"] == viewer
            and checkpoint["game_id"] == game and type(checkpoint["battle_round"]) is int
            and checkpoint["battle_round"] == 2 and checkpoint["phase"] == phase
            and checkpoint["boundary_kind"] == "primary_scoring_commit" and commit["scoring_boundary_kind"] == "ordinary",
            "wrong viewer checkpoint or timing")
    require(not any(e["event_type"] in ("command_points_gained", "command_points_spent", "command_step_started")
                    for e in events[:phase_events[3]]), "CP changed before B's turn")
    check_command_points(events[phase_events[3] + 1:], game, before, view, active=B)
    same(events[-2]["payload"], dict(movement_scope(game), active_player_id=B), "wrong new Movement phase")
    asked = events[-1]["payload"]
    same(asked, roll.decision_fields(request), "history and current request disagree")
    same(asked["payload"], dict(movement_scope(game), active_player_id=B, source_rule_id=RULE), "wrong Movement scope")
    choice, = request["options"]
    same(choice["payload"], dict(unit_instance_id=units[B], component_unit_instance_ids=[units[B]],
                                 model_instance_ids=[models[B]], unit_location="battlefield"), "wrong offered unit")
    require(choice["option_id"] == units[B] and request["interaction"]["constraints"]["candidate_option_ids"] == [units[B]]
            and request["interaction"]["interaction_kind"] == "entity_selection", "B's Movement controls disagree")


def verify(saved):
    return verify_fall_back(saved, check_outcome)


def verify_fall_back(saved, outcome):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid game")
    public = {}
    for viewer in (A, B):
        before = baseline[viewer]
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(meta, session, viewer)
        game, request = view["game_id"], view["pending_decision"]
        board = view["battlefield_view"]["authoritative"]
        health = fight.damage.display(view)
        require(meta["game_id"] == game == session.removeprefix("session-") and meta["session_state"] == "active"
                and view["viewer_player_id"] == viewer and type(revision) is int and type(meta["session_revision"]) is int
                and before["cursor"].strip() and before["request"].strip() and type(before["revision"]) is int and meta["session_revision"] == revision > before["revision"] >= 0
                and meta["projection_state_hash"] == view["projection_state_hash"]
                and re.fullmatch("[a-f0-9]{64}", view["projection_state_hash"]) and view["stage"] == "battle"
                and view["current_setup_step"] is None and view["active_player_id"] == B and type(view["battle_round"]) is int and view["battle_round"] == 2
                and re.fullmatch(r"[a-f0-9]{64}", before["ledgers"])
                and before["objectives"] == digest(board["objectives_by_id"]), "wrong session, health, ledgers or board")
        rect.POSES.update(fight.POSES)
        rect.POSES[A] = END
        rect.check_models(view)
        restored = deepcopy(board["models_by_id"])
        restored[models[A]]["pose"]["position"]["x_inches"] = fight.POSES[A][0]
        require(digest(restored) == before["rows"], "model changes beyond one retreat")
        events = pile.multi.viewer_events(session, viewer, before, dict(revision=revision), view)
        fight.history(events, before, dict(revision=revision, request=request["request_id"]))
        require(len(set(e["event_id"] for e in events)) == len(events), "duplicate event")
        result = outcome(events, before, view, request)
        check_handoff(events, before, view, request)
        public[viewer] = dict(result, health=health, poses=digest(board["models_by_id"]), ledgers=digest(roll.ledger_map(view)),
                              actor=request["actor_id"], decision=request["decision_type"], phase=view["current_battle_phase"])
    same(public[A], public[B], "players disagree on post-retreat board or next choice")
    return public[A]


def run_cli(description, prefix, verify_result):
    parser = argparse.ArgumentParser(description=description)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(prefix + r"-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private retreat receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        result = verify_result(json.loads(path.read_bytes()))
        return result
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    health = saved["baseline"][A]["health"]
    print(f"Prepared A's round two Movement action. A has {health[A][1]} wounds and B has {health[B][1]}.")


if __name__ == "__main__":
    try:
        summary = run_cli(__doc__, "p4retreat", verify)
        if summary:
            print(f"PASS — A moved from X 21.5 to 19.5. B stayed at X 29.25. Next {summary['actor']} {summary['decision']}.")
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P4 Ordered Retreat failed — {type(error).__name__}") from None
