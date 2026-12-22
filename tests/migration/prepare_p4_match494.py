"""Observe one Unreal-created Fixed game on Core 49.4.0 at 127.0.0.1:19159.

Every mode takes the same absolute private .local/p4match494-<32 lowercase hex>.json.
Run --prepare before missions, --checkpoint after A's Normal Move, --turn before B1
Movement and --a2 before A2 Movement. Continue with --b2 --a3 --b3 --a4 --b4
--a5 --b5 before each Movement selection, --shoot before B's last Shooting skip
and --verify at completion. Only GET player endpoints. Keep all sidecars private.
"""

import getpass
import http.client
import os
import re
import runpy
from collections import deque
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
opening = SimpleNamespace(**runpy.run_path(str(here / "prepare_p4_fresh_round494.py")))
complete = SimpleNamespace(**runpy.run_path(str(opening.helpers / "prepare_p5_complete.py")))
first, fresh, ow = opening.first, opening.fresh, opening.ow
digest, same, fields, take = opening.digest, opening.same, opening.fields, opening.take
LOCAL, TOKENS, VARIABLE = opening.LOCAL, opening.TOKENS, opening.VARIABLE
A, B = PLAYERS = opening.PLAYERS
SCOUT, DEEP, VEHICLE = opening.SCOUT, opening.DEEP, opening.STRATEGIC
POINTS = {VEHICLE: [(7, 57)], DEEP: [(2, 56), (2, 58), (4, 58)]}
UNITS = {A: [VEHICLE, DEEP, SCOUT[A]], B: [SCOUT[B]]}
PLACE = "submit_placement_proposal"
# Cumulative accepted decisions including the secret setup choices of both actors.
COUNTS = dict(turn=21, a2=25, b2=35, a3=39, b3=47, a4=51, b4=59, a5=63, b5=71, shoot=74, verify=75)
MODES = ["prepare", "checkpoint", *COUNTS]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P4 match failed - {reason}")


def turn(game, stage):
    if stage in ("shoot", "verify"):
        stage = "b5"
    return dict(game_id=game, active_player_id=A if stage[0] == "a" else B, battle_round=int(stage[1]))


def terminal(meta, view):
    # Reuse the terminal pairing checks only. The older game's creation and
    # command routines play no part in this observer.
    require(complete.terminal(meta, view) == (0, 0, "Draw"), "expected a scoreless draw")
    result = meta["lifecycle_status"]["payload"]
    assignments = [dict(player_id=A, force_disposition_id="take-and-hold", primary_mission_id="primary-immovable-object"),
                   dict(player_id=B, force_disposition_id="purge-the-foe", primary_mission_id="primary-unstoppable-force")]
    fields(result, dict(mission_pack_id="11e-warhammer-event-companion-2026-07", primary_mission_assignments=assignments),
           "wrong mission assignments")
    audit = result["scoring_audit"]
    fields(audit, dict(primary_vp_cap=45, secondary_vp_cap=45, battle_ready_vp_cap=10, total_vp_cap=100),
           "wrong score caps")
    for score in audit["player_scores"]:
        same(score, dict(player_id=score["player_id"], victory_points=0, raw_victory_points=0, cap_adjustment=0,
             raw_primary_vp=0, raw_secondary_vp=0, raw_battle_ready_vp=0, raw_other_vp=0, capped_primary_vp=0,
             capped_secondary_vp=0, capped_battle_ready_vp=0, capped_other_vp=0), "wrong score breakdown")
    policy = audit["policy_source_id"]
    windows = audit["scoring_windows"]
    require(policy.strip() and len(windows) == 3 and len({w["window_id"] for w in windows}) == 3,
            "missing final scoring evidence")
    expected = {("end_of_round", "battle_round_end"), ("end_of_game", "turn_end_round_five_going_second"),
                ("end_of_game", "end_of_battle")}
    for window in windows:
        kind, name = window["window_kind"], window["window"]
        require((kind, name) in expected and window["window_id"].strip(), "unexpected scoring window")
        expected.remove((kind, name))
        fields(window, dict(game_id=view["game_id"], battle_round=5, source_id=f"{policy}:window:{kind}:{name}"),
               "wrong scoring window")
    return result


def snapshot(session, viewer, old, stage):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer, "terminal" if stage == "verify" else "active")
    same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
         may_submit_decision=True, may_mutate_lifecycle=False), "wrong player permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, revision, cursor = data["projection"], meta["session_revision"], meta["event_cursor"]
    expected = turn(meta["game_id"], stage)
    require(0 < revision - old["revision"] <= 500 and cursor != old["cursor"] and len(cursor) <= 2048
            and data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision
            and data["event_cursor"] == cursor and view["projection_state_hash"] != old["projection"]
            and view["projection_state_hash"] == data["projection_state_hash"] == meta["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS)
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and view["current_setup_step"] is None and view["public_stratagem_use_records"] == []
            and digest(view["public_victory_point_ledgers"]) == old["vp"], "wrong scope, revision, VP or proposal")
    if stage == "verify":
        result = terminal(meta, view)
    else:
        result = None
        fields(view, expected, "wrong turn")
        status, request = meta["lifecycle_status"], view["pending_decision"]
        phase, kind = ("shooting", ow.shoot.UNIT) if stage == "shoot" else ("movement", first.UNIT)
        require(meta["terminal_reason"] is None and status["status_kind"] == "waiting_for_decision"
                and status["stage"] == view["stage"] == "battle" and view["current_battle_phase"] == phase
                and status["actor_id"] == request["actor_id"] == expected["active_player_id"]
                and status["decision_type"] == request["decision_type"] == kind
                and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and request["is_parameterized"] is False, "wrong pending decision")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=view["projection_state_hash"],
               decision=digest(fresh.decision(view["pending_decision"])) if result is None else None,
               roster=old["roster"], board=opening.board(view), vp=old["vp"], cp=digest(view["public_command_point_ledgers"]))
    events = fresh.history(session, viewer, old, row, view)
    used = old["used"] + opening.identities(events)
    extra = [digest(result["result_id"] if result else view["pending_decision"]["request_id"])]
    require(len(set(used + extra)) == len(used) + 1, "repeated event, record, request or result across checkpoints")
    return dict(row, used=used), view, events, result


def board(view, old, stage):
    if stage == "a2":
        units = first.final_roster(view)
        require(opening.board(view) == old["board"] and digest(units) == old["roster"], "round-two board changed")
        return units
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    original = rows.copy()
    units = {unit: [] for unit in (*UNITS[A], *UNITS[B])}
    for model, row in rows.items():
        unit = row["unit_instance_id"]
        require(unit in units and row["state"] == "placed" and row["pose"] is not None, "missing placed model")
        units[unit].append(model)
        wounds = 12 if unit == VEHICLE else 2
        fields(view["model_display_by_id"][model], dict(visible_status="visible", model_instance_id=model,
               unit_instance_id=unit, starting_wounds=wounds, wounds_remaining=wounds), "wrong model or wounds")
        # Only the four reserve poses and states may change on A2. The initial
        # board binds each Scout to its reviewed position and facing.
        if stage == "b2" and unit in POINTS:
            original[model] = dict(row, state="reserves", pose=None)
    for ids in units.values():
        ids.sort()
    require(digest(original) == old["board"] and digest(units) == old["roster"], "changed board or membership")
    return units


def movement_offer(request, move, remaining, units):
    same(request["payload"], dict(move, source_rule_id=first.RULE), "wrong Movement context")
    require(opening.volley.inventory([o["option_id"] for o in request["options"]], remaining), "wrong Movement units")
    for option in request["options"]:
        unit, payload = option["option_id"], option["payload"]
        reserve = move["battle_round"] == 2 and unit in POINTS
        same(dict(payload, model_instance_ids=sorted(payload["model_instance_ids"])), dict(unit_instance_id=unit,
             component_unit_instance_ids=[unit], model_instance_ids=units[unit],
             unit_location="strategic_reserves" if reserve else "battlefield"), "wrong Movement membership")


def ingress(queue, move, unit, action, members, models, points):
    kind = fresh.RESERVES[unit]
    selected = dict(movement_phase_action="ingress", unit_instance_id=unit, unit_location="strategic_reserves",
                    reserve_kind=kind, reserve_origin="declare_battle_formations")
    result = opening.answer(queue, action, A, first.ACTION, "ingress", selected)["result"]
    scope = dict(move, step="move_units", unit_instance_id=unit)
    same(take(queue, "reinforcement_unit_selected"), dict(scope, request_id=result["request_id"],
         result_id=result["result_id"], selected_move_type="ingress", phase_body_status="reinforcement_unit_selected"),
         "wrong Ingress selection")
    request = take(queue, "decision_requested")
    proposal = request["payload"]["proposal_request"]
    key = request["request_id"]
    source = dict(proposal_kind=kind + "_placement", placement_kinds=[kind], request_id=key,
                  source_decision_request_id=result["request_id"], source_decision_result_id=result["result_id"],
                  spatial_context_hash=proposal["spatial_context_hash"])
    require(re.fullmatch(fresh.SHA, source["spatial_context_hash"]) and request["actor_id"] == A
            and request["decision_type"] == PLACE and [o["option_id"] for o in request["options"]] == [ow.SUBMIT]
            and request["options"][0]["payload"] == dict(submission_kind="parameterized"), "wrong placement request")
    fields(proposal, dict(source, game_id=move["game_id"], phase="movement", battle_round=2, unit_instance_id=unit,
           actor_id=A, decision_type=PLACE, movement_phase_action=None), "wrong placement binding")
    ctx = proposal["context"]
    ids = ctx["model_instance_ids"]
    require(set(ctx) == {"step", "component_unit_instance_ids", "model_instance_ids", "reserve_state"}
            and ctx["step"] == "move_units" and ctx["component_unit_instance_ids"] == [unit]
            and sorted(ids) == members, "wrong placement members")
    fields(ctx["reserve_state"], dict(unit_instance_id=unit, player_id=A, reserve_kind=kind, status="in_reserves",
           reserve_origin="declare_battle_formations", source_rule_ids=[kind], arrived_battle_round=None,
           arrived_phase=None, embarked_unit_instance_ids=[], post_arrival_restrictions=[],
           large_model_exception_used=False, destroyed_at_end_of_battle=False), "wrong reserve context")
    same(take(queue, "placement_proposal_requested"), dict(scope, **source, phase_body_status="placement_proposal_required"),
         "wrong placement notice")

    owner = dict(player_id=A, army_id=fresh.ARMY[A], unit_instance_id=unit)
    placed, transitions = [], []
    for model, (x, y) in zip(ids, points[unit], strict=True):
        pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
        projected = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=0)
        require(fresh.matches(models[model]["pose"], projected), "wrong projected arrival pose")
        placed.append(dict(owner, model_instance_id=model, pose=pose))
        transitions.append(dict(model_instance_id=model, pose=pose, placement_kind=kind, source_phase="movement",
                                source_step="move_units", source_rule_id=kind, source_event_id=None))
    placement = dict(owner, model_placements=placed)
    record = take(queue, "decision_recorded")
    same(record["request"], request, "placement not issued")
    answer = record["result"]
    expected = dict(proposal_request_id=key, proposal_kind=kind + "_placement", unit_instance_id=unit,
                    placement_kind=kind, attempted_placement=placement)
    require(fresh.matches(answer, dict(actor_id=A, request_id=key, decision_type=PLACE, result_id=answer["result_id"],
            selected_option_id=ow.SUBMIT, payload=expected)), "wrong placement answer, method, order or pose")
    arrived = take(queue, "reinforcement_unit_arrived")
    identity = dict(scope, player_id=A, movement_phase_action="set_up", component_unit_instance_ids=[unit],
                    request_id=key, result_id=answer["result_id"], placement_kind=kind, post_arrival_restrictions=[],
                    phase_body_status="reinforcement_unit_arrived", large_model_exception_used=False)
    require(set(arrived) == {*identity, "rules_unit_placement", "transition_batch"}, "unexpected arrival fields")
    fields(arrived, identity, "wrong arrival")
    assigned = arrived["rules_unit_placement"]
    component, = assigned["component_unit_placements"]
    batch = arrived["transition_batch"]
    # Core may canonicalize effect rows. The submitted rows above must stay in issued order.
    def ordered(rows):
        return sorted(rows, key=lambda item: item["model_instance_id"])
    require(assigned["rules_unit_instance_id"] == unit
            and fresh.matches(dict(component, model_placements=ordered(component["model_placements"])),
                              dict(owner, model_placements=ordered(placed)))
            and batch["displacements"] == batch["removals"] == []
            and fresh.matches(ordered(batch["placements"]), ordered(transitions)), "wrong arrival effects")


def movement(queue, current, units, view, *, points=POINTS):
    move = dict(current, phase="movement")
    actor = current["active_player_id"]
    # The script lands the two reserves first in round two. Later turns
    # activate Scouts, Deep Strike and the vehicle, in that order.
    remaining = UNITS[actor].copy()
    if current["battle_round"] > 2:
        remaining.reverse()
    for index in range(len(remaining)):
        request = take(queue, "decision_requested") if index else queue[0]["payload"]["request"]
        movement_offer(request, move, remaining, units)
        unit = queue[0]["payload"]["result"]["selected_option_id"]
        require(unit == remaining.pop(0), "wrong unit order")
        payload, = (o["payload"] for o in request["options"] if o["option_id"] == unit)
        selected = opening.answer(queue, request, actor, first.UNIT, unit, payload)["result"]
        ctx = dict(move, source_rule_id=first.RULE, unit_instance_id=unit)
        same(take(queue, "movement_unit_selected"), dict(ctx, unit_location=payload["unit_location"],
             request_id=selected["request_id"], result_id=selected["result_id"], phase_body_status="unit_selected"),
             "wrong movement selection")
        action = take(queue, "decision_requested")
        same(action["payload"], ctx, "wrong movement action context")
        if payload["unit_location"] == "strategic_reserves":
            ingress(queue, move, unit, action, units[unit], view["battlefield_view"]["authoritative"]["models_by_id"], points)
            continue
        hold = dict(unit_instance_id=unit, movement_phase_action=first.HOLD, movement_inches=0, model_movements=[], witness=None)
        result = opening.answer(queue, action, actor, first.ACTION, first.HOLD, hold)["result"]
        same(take(queue, "movement_activation_completed"), dict(move, **hold, request_id=result["request_id"],
             result_id=result["result_id"], phase_body_status="activation_complete"), "wrong stationary activation")
    same(take(queue, "move_units_completed"), dict(move, step="move_units", unarrived_reserve_count=0,
         phase_body_status="move_units_complete"), "wrong Movement completion")


def decline(queue, current):
    actor = B if current["active_player_id"] == A else A
    opened = take(queue, "reaction_window_opened")
    request = take(queue, "decision_requested")
    proposal = request["payload"]["proposal_request"]
    context, catalog = proposal["context"], proposal["catalog_record"]
    key = context["timing_window_id"]
    require(key.strip() and catalog["disabled"] is False, "invalid Overwatch window")
    fields(proposal, dict(request_id=request["request_id"], actor_id=actor, decision_type=ow.REACTION,
           proposal_kind=ow.KIND, effect_selection=None, target_binding=None), "wrong Overwatch proposal")
    fields(catalog["definition"], dict(stratagem_id="fire-overwatch", handler_id="core:fire-overwatch",
           command_point_cost=1, timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None)),
           "wrong Overwatch rule")
    trigger = dict(timing_window_id=key, trigger_window="end_opponent_movement_phase")
    base = dict(current, phase="movement", player_id=actor, trigger_kind="end_phase", timing_window_id=key)
    fields(context, dict(base, trigger_payload=trigger), "wrong Overwatch context")
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      phase="movement", source_step=ow.STEP, trigger_kind="end_phase", metadata=trigger)
    timing = dict(current, phase="movement", window_id=key, trigger_event_id=None, descriptor=descriptor)
    reaction = dict(timing_window=timing, eligible_player_ids=[actor], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=proposal)
    same(request["payload"], dict(handler, handler_payload=handler, reaction_window=reaction, interrupts_parent=True,
         parent=dict(phase="movement", step=ow.STEP)), "wrong reaction copies")
    parent = dict(reaction_window=reaction, parent_phase="movement", parent_step=ow.STEP)
    fields(opened, dict(parent, request_id=request["request_id"]), "wrong reaction parent")
    record = opening.answer(queue, request, actor, ow.REACTION, ow.SUBMIT, dict(submission_kind="decline_stratagem_window"))
    same(take(queue, "stratagem_window_declined"), dict(base, request_id=request["request_id"],
         result_id=record["result"]["result_id"], decision_type=ow.REACTION), "wrong Overwatch decline")
    for kind in ("reaction_window_resolved", "reaction_parent_resumed"):
        same(take(queue, kind), dict(parent, decision_record=record), "wrong resumed reaction")


def shooting(request, current):
    actor = current["active_player_id"]
    phase = dict(current, phase="shooting")
    same(request["payload"], phase, "wrong Shooting context")
    options = {o["option_id"]: o["payload"] for o in request["options"]}
    choice = options.pop(opening.COMPLETE)
    skipped = choice["skipped_unit_ids"]
    # Check the entire issued inventory. Do not calculate shooting eligibility.
    require(len(request["options"]) == len(options) + 1 and skipped == list(options)
            and SCOUT[actor] in options and set(options) <= set(UNITS[actor])
            and options == {unit: dict(unit_instance_id=unit) for unit in skipped}, "wrong Shooting units")
    done = dict(phase, skipped_unit_ids=skipped, phase_body_status="shooting_phase_complete")
    same(choice, dict(done, submission_kind=opening.COMPLETE), "wrong Shooting completion option")
    return done, choice


def command(queue, following, old, view, balance):
    phase = dict(following, phase="command")
    for kind in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        fields(take(queue, kind), phase, "wrong Command start")
    gains = [take(queue, "command_points_gained") for _ in PLAYERS]
    same(take(queue, "command_step_started"), dict(phase, command_point_gains=gains), "wrong Command step")
    ledgers = view["public_command_point_ledgers"]
    require(all(opening.volley.inventory([row["player_id"] for row in rows], PLAYERS) for rows in (ledgers, gains)),
            "wrong CP players")
    previous, ids = [], []
    for ledger in ledgers:
        player, entries = ledger["player_id"], ledger["transactions"]
        same(ledger["command_points"], balance, "wrong CP balance")
        ids.extend(tx["transaction_id"] for tx in entries)
        number = following["battle_round"]
        key = f"gw-11e-core-rules:command-phase:gain-core-cp:round-{number:02}:active-{following['active_player_id']}"
        source = dict(player_id=player, battle_round=number, source_kind="command_phase_start", source_id=key)
        tx = entries[-1]
        same(tx, dict(source, amount=1, transaction_id=tx["transaction_id"], cap_exempt=True), "wrong CP transaction")
        gain, = (g for g in gains if g["player_id"] == player)
        same(gain, dict(source, requested_amount=1, applied_amount=1, status="applied",
             transaction=tx, capped_reason=None), "wrong CP gain")
        previous.append(dict(ledger, transactions=entries[:-1], command_points=balance - 1))
    require(len(ids) == len(set(ids)) == 2 * balance and all(k.strip() for k in ids)
            and digest(previous) == old["cp"], "changed CP history")
    same(take(queue, "command_phase_scoring_hooks_resolved"),
         dict(phase, timing="command_step_after_cp_before_battle_shock"), "wrong scoring timing")
    shock = take(queue, "battle_shock_step_snapshot_created")
    fields(shock, dict(phase, battle_shock_phase_start_unit_ids=[]), "wrong Battle-shock step")
    candidates = shock["battle_shock_candidate_inventory"]
    require(opening.volley.inventory([u["unit_instance_id"] for u in candidates], UNITS[following["active_player_id"]]),
            "wrong Battle-shock units")
    same(take(queue, "battle_shock_step_completed"), dict(phase, battle_shock_test_count=0, battle_shock_results=[],
         completed_battle_shock_test_request_ids=[]), "unexpected Battle-shock test")


def public_events(events, viewer, current, following):
    controls, seen, queue = {}, set(), deque()
    for event in events:
        kind, row = event["event_type"], event["payload"]
        if kind == "end_boundary_objective_control_determined":
            key, = row["record_ids"]
            require(key.strip() and key not in controls, "repeated control record")
            controls[key] = row["phase"]
        if kind in ("primary_scoring_commit_checkpoint_recorded", "primary_mission_boundary_checkpoint_recorded"):
            checkpoint = row
            if kind == "primary_scoring_commit_checkpoint_recorded":
                checkpoint = row["checkpoint"]
                require(row["scoring_player_id"] == viewer and controls[row["objective_control_record_id"]] == checkpoint["phase"],
                        "wrong private scoring checkpoint")
            phase = checkpoint["phase"]
            require(phase in ("shooting", "charge", "fight", "command") and digest(row) not in seen,
                    "unexpected mission checkpoint")
            seen.add(digest(row))
            fields(checkpoint, dict(following if phase == "command" else current, player_id=viewer),
                   "wrong checkpoint owner or turn")
        else:
            queue.append(event)
    return queue


def history(events, old, view, units, stage, result):
    game = view["game_id"]
    current = turn(game, MODES[MODES.index(stage) - 1])
    following = turn(game, stage) if result is None else dict(current, active_player_id=None)
    queue = public_events(events, old["viewer"], current, following)
    require(queue[0]["event_type"] == "decision_recorded"
            and digest(queue[0]["payload"]["request"]) == old["decision"], "wrong first answer")
    seen = set()

    def control(scope, phase):
        fields(take(queue, "end_boundary_objective_control_determined"), dict(game_id=game, phase=phase,
               battle_round=scope["battle_round"], source_rule_id=opening.volley.CONTROL_SOURCE), "wrong control boundary")

    def transition(phase, after, body=None):
        source = following if phase == "command" else current
        target = following if phase in ("fight", "command") else current
        control(source, phase)
        opening.window(queue, source, "end_phase", phase, seen, body)
        if phase == "fight":
            control(current, phase)
            opening.window(queue, current, "end_turn", None, seen)
            if current["active_player_id"] == B:
                opening.window(queue, dict(current, active_player_id=A), "end_battle_round", None, seen)
            if after:
                fields(take(queue, "primary_turn_start_evidence_recorded"), following, "wrong next turn")
        status = "move_units_complete" if phase == "movement" else phase + "_phase_complete"
        same(take(queue, "battle_phase_completed"), dict(target, completed_phase=phase, next_phase=after,
             phase_body_status=status), "wrong phase transition")
        if after == "command":
            if current["active_player_id"] == B:
                opening.window(queue, following, "start_battle_round", None, seen)
            opening.window(queue, following, "start_turn", None, seen)
        if after:
            opening.window(queue, target, "start_phase", after, seen)

    def fight(kind, step):
        row = take(queue, kind)
        done = kind == "fight_phase_completed"
        fields(row, dict(current, phase="fight", phase_body_status="fight_phase_complete" if done else kind),
               "wrong Fight phase")
        state = row["fight_phase_state"]
        fields(state, dict(active_player_id=current["active_player_id"], battle_round=current["battle_round"],
               current_step=step, phase_complete=done, active_activation=None, attack_sequence=None), "wrong Fight step")
        fields(state["fight_order_state"], dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[],
               selected_to_fight_unit_ids=[]), "unexpected Fight activation")
        for key in ("pile_in_state", "consolidate_state"):
            fields(state[key], dict(completed_unit_ids=[]), "unexpected Fight movement")

    if result is None:
        movement(queue, current, units, view)
        transition("movement", "shooting", lambda: decline(queue, current))
        request = take(queue, "decision_requested")
    else:
        request = queue[0]["payload"]["request"]
    done, choice = shooting(request, current)
    if stage == "shoot":
        same(request, fresh.decision(view["pending_decision"]), "wrong outstanding final skip")
        require(not queue, "expected unanswered final skip")
        return done["skipped_unit_ids"]
    opening.answer(queue, request, current["active_player_id"], ow.shoot.UNIT, opening.COMPLETE, choice)
    same(take(queue, "shooting_phase_completion_declared"), done, "wrong declared skip")
    same(take(queue, "shooting_phase_completed"), dict(done, phase_body_status="complete"), "wrong skipped units")
    transition("shooting", "charge")
    same(take(queue, "charge_phase_completed"), dict(current, phase="charge", phase_body_status="charge_phase_complete",
         skipped_unit_ids=[]), "unexpected Charge")
    transition("charge", "fight")
    for kind, step in (("fight_phase_started", "pile_in"), ("pile_in_step_completed", "fight"),
                       ("fight_step_completed", "consolidate"), ("consolidate_step_completed", "end")):
        fight(kind, step)
    transition("fight", None if result else "command", lambda: fight("fight_phase_completed", "end"))
    if result:
        same(take(queue, "game_completed"), result, "completion history differs from terminal metadata")
    else:
        balance = 2 * following["battle_round"] - int(following["active_player_id"] == A)
        command(queue, following, old, view, balance)
        opening.window(queue, following, "during_phase", "command", seen)
        transition("command", "movement")
        move = dict(following, phase="movement")
        same(take(queue, "movement_phase_entered"), move, "wrong Movement entry")
        same(take(queue, "decision_requested"), fresh.decision(view["pending_decision"]), "wrong pending request")
        movement_offer(view["pending_decision"], move, UNITS[following["active_player_id"]], units)
    require(not queue, "extra events after turn")
    return done["skipped_unit_ids"]


def observe(session, previous, stage):
    before = MODES[MODES.index(stage) - 1]
    delta = COUNTS[stage] - COUNTS[before]
    pages, facts, skipped = {}, {}, {}
    for viewer in PLAYERS:
        old = previous["pages"][viewer]
        row, view, events, result = snapshot(session, viewer, old, stage)
        require(sum(e["event_type"] == "decision_recorded" for e in events) == delta, "wrong decision count")
        units = board(view, old, stage)
        if stage == "a2":
            # The round verifier doesn't return its cursors. Bind the continuing
            # receipt to these exact views by checking the B1 interval again.
            opening.history(events, view, old)
            movement_offer(view["pending_decision"], dict(turn(view["game_id"], stage), phase="movement"), UNITS[A], units)
        else:
            if stage in ("shoot", "verify"):
                require(row["cp"] == old["cp"], "changed final CP ledger")
            skipped[viewer] = history(events, old, view, units, stage, result)
        pages[viewer] = row
        # Compare public physical identities and positions, never aliases, cursors or revisions.
        models = view["battlefield_view"]["authoritative"]["models_by_id"]
        facts[viewer] = {key: (item["unit_instance_id"], item["owner_player_id"], item["state"], item["pose"])
                         for key, item in models.items()}
    if skipped:
        same(skipped[A], skipped[B], "players disagree on skipped shooters")
    same(facts[A], facts[B], "players disagree on public model positions")
    return dict(stage=stage, previous=digest(previous), pages=pages)


def validate(saved, previous, checkpoint, stage):
    require(set(checkpoint) == {"stage", "previous", "pages"} and checkpoint["stage"] == stage
            and checkpoint["previous"] == digest(previous) and set(checkpoint["pages"]) == set(PLAYERS),
            "wrong checkpoint chain")
    for viewer, row in checkpoint["pages"].items():
        start, old = saved["baseline"][viewer], previous["pages"][viewer]
        # Three hidden A records for B, one hidden B record for A.
        visible = COUNTS[stage] - (1 if viewer == A else 3)
        hashes = ("decision", "projection", "roster", "vp", "cp", "board")
        used = row["used"]
        require(set(row) == {"viewer", "cursor", "revision", "used", *hashes} and row["viewer"] == viewer
                and type(row["revision"]) is int and 0 < row["revision"] - old["revision"] <= 500
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["cursor"] != old["cursor"]
                and row["roster"] == start["roster"] and row["vp"] == start["vp"]
                and all(re.fullmatch(fresh.SHA, row[key]) for key in hashes)
                and isinstance(used, list) and len(used) == len(set(used)) == row["revision"] - start["revision"] + 3 * visible
                and used[:len(old["used"])] == old["used"] and all(re.fullmatch(fresh.SHA, key) for key in used),
                "invalid viewer checkpoint")


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for stage in MODES:
        modes.add_argument("--" + stage, type=Path)
    stage, path = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    files = {"prepare": path, "checkpoint": path.with_suffix(".moved.json")}
    files.update({s: path.with_suffix(f".{s}.json") for s in COUNTS if s != "verify"})
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve()
            and re.fullmatch(r"p4match494-[0-9a-f]{32}\.json", path.name)
            and all(p.resolve() == p and not p.is_symlink() for p in files.values()), "invalid private receipt path")
    tokens = [os.environ.get(TOKENS[p], "") for p in PLAYERS]
    require(len(set(tokens)) == 2 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    require(not any(files[s].exists() for s in MODES[MODES.index(stage):-1]), "checkpoint already exists")
    if stage == "prepare":
        opening.save(path, first.prepare())
        print("Recorded both opening views before missions.")
        return
    saved = opening.read(path, 8192)
    session, _ = first.baseline_for(saved)
    if stage == "checkpoint":
        opening.save(files[stage], first.checkpoint(saved))
        print("Recorded both histories after A's Normal Move.")
        return
    moved = opening.read(files["checkpoint"], 20 * 1024 * 1024)
    if stage == "turn":
        opening.save(files[stage], opening.turn_checkpoint(saved, moved))
    else:
        previous = opening.read(files["turn"], 256 * 1024)
        if stage == "a2":
            opening.verify(saved, moved, previous)
        else:
            require(previous["baseline"] == moved["baseline"] == digest(saved) and previous["movement"] == digest(moved)
                    and set(previous["pages"]) == set(PLAYERS), "wrong opening receipts")
            for name in MODES[3:MODES.index(stage)]:
                checkpoint = opening.read(files[name], 512 * 1024)
                validate(saved, previous, checkpoint, name)
                previous = checkpoint
        current = observe(session, previous, stage)
        if stage == "verify":
            print("PASS - 75 decisions, both arrivals, 14 undamaged models, no attacks, 10 CP each and a 0-0 draw.")
            return
        validate(saved, previous, current, stage)
        opening.save(files[stage], current)
    print(f"Both histories confirm {COUNTS[stage]} decisions.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P4 match failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
