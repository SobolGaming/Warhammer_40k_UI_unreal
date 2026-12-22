"""Read B's round-two Normal rifle shot after A holds fire on Core 49.4.0.

Use the original .local/p4match494-<32 lowercase hex>.json private receipt.
After prepare_p4_match494.py through --a2 and prepare_p5_latehold494.py
through --declaration, run --hold at decision 37, --reply at 43 and --verify
before A's first round-three Movement selection. Only GET both players'
own endpoints at 127.0.0.1:19159. Never submit or retry a command.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
late = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_latehold494.py")))
reply = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_bshoot494.py")))
match, opening, fresh, ow = late.match, late.opening, late.fresh, late.ow
digest, same, fields, take = late.digest, late.same, late.fields, late.take
volley, snap = opening.volley, late.squad.snap
LOCAL, A, B = late.LOCAL, late.A, late.B
PLAYERS = (A, B)
UNIT, TARGET = match.SCOUT[B], match.SCOUT[A]
SKIPPED = [match.DEEP, match.VEHICLE]
STAGES = ("hold", "reply", "verify")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Normal matrix failed - {reason}")


def snapshot(session, viewer, old, kind):
    meta = fresh.get(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
         may_submit_decision=True, may_mutate_lifecycle=False), "wrong player permissions")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view, status = data["projection"], meta["lifecycle_status"]
    revision, cursor = meta["session_revision"], meta["event_cursor"]
    require(0 < revision - old["revision"] <= 500 and cursor.strip() and cursor != old["cursor"] and len(cursor) <= 2048
            and data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision
            and data["event_cursor"] == cursor and view["projection_state_hash"] != old["projection"]
            and view["projection_state_hash"] == data["projection_state_hash"] == meta["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer and view["player_ids"] == list(PLAYERS),
            "wrong player, session, cursor or projection")
    movement = kind == match.first.UNIT
    turn = match.turn(view["game_id"], "a3" if movement else "b2")
    phase = "movement" if movement else "shooting"
    fields(view, dict(turn, stage="battle", current_battle_phase=phase, current_setup_step=None,
           nested_interaction_requests=[], public_stratagem_use_records=[]), "wrong battle state")
    request = view["pending_decision"]
    require(meta["terminal_reason"] is None and status["status_kind"] == "waiting_for_decision"
            and status["stage"] == "battle" and status["actor_id"] == request["actor_id"] == turn["active_player_id"]
            and status["decision_type"] == request["decision_type"] == kind
            and status["pending_request_id"] == request["request_id"] and request["request_id"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["is_parameterized"] is (kind == late.DECLARE)
            and (view["pending_proposal"] is None) is (kind != late.DECLARE),
            "wrong pending choice")
    require(digest(view["public_victory_point_ledgers"]) == old["vp"], "changed victory points")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=view["projection_state_hash"],
               decision=digest(fresh.decision(request)), board=opening.board(view), roster=old["roster"],
               display=digest(view["model_display_by_id"]), cp=digest(view["public_command_point_ledgers"]), vp=old["vp"])
    events = late.event_page(session, viewer, old, row, view["game_id"])
    row["used"] = old["used"] + opening.identities(events)
    require(digest(request["request_id"]) not in row["used"] and len(set(row["used"])) == len(row["used"])
            and events[0]["event_type"] == "decision_recorded"
            and digest(events[0]["payload"]["request"]) == old["decision"], "replayed or unlinked events")
    return row, view, events


def change_turn(queue, current, following, old, view, units):
    # Retain the interrupted timing windows and command-point grants in their own viewer's order.
    seen = set()

    def boundary(turn, phase):
        fields(take(queue, "end_boundary_objective_control_determined"), dict(game_id=turn["game_id"], phase=phase,
               battle_round=turn["battle_round"], source_rule_id=volley.CONTROL_SOURCE), "wrong objective boundary")

    def fight(kind, step):
        row = take(queue, kind)
        done = kind == "fight_phase_completed"
        fields(row, dict(current, phase="fight", phase_body_status="fight_phase_complete" if done else kind),
               "wrong Fight phase")
        state = row["fight_phase_state"]
        fields(state, dict(active_player_id=current["active_player_id"], battle_round=2, current_step=step,
               phase_complete=done, active_activation=None, attack_sequence=None), "wrong Fight step")
        fields(state["fight_order_state"], dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[],
               selected_to_fight_unit_ids=[]), "unexpected Fight activation")
        for key in ("pile_in_state", "consolidate_state"):
            fields(state[key], dict(completed_unit_ids=[]), "unexpected Fight movement")

    for phase, after in (("shooting", "charge"), ("charge", "fight"), ("fight", "command"), ("command", "movement")):
        turn = following if phase == "command" else current
        target = following if phase in ("fight", "command") else current
        boundary(turn, phase)
        body = (lambda: fight("fight_phase_completed", "end")) if phase == "fight" else None
        opening.window(queue, turn, "end_phase", phase, seen, body)
        if phase == "fight":
            boundary(current, phase)
            opening.window(queue, current, "end_turn", None, seen)
            if current["active_player_id"] == B:
                opening.window(queue, dict(current, active_player_id=A), "end_battle_round", None, seen)
            fields(take(queue, "primary_turn_start_evidence_recorded"), following, "wrong following turn")
        same(take(queue, "battle_phase_completed"), dict(target, completed_phase=phase, next_phase=after,
             phase_body_status=phase + "_phase_complete"), "wrong phase transition")
        if after == "command":
            if current["active_player_id"] == B:
                opening.window(queue, following, "start_battle_round", None, seen)
            opening.window(queue, following, "start_turn", None, seen)
        opening.window(queue, target, "start_phase", after, seen)
        if after == "charge":
            same(take(queue, "charge_phase_completed"), dict(current, phase="charge",
                 phase_body_status="charge_phase_complete", skipped_unit_ids=[]), "unexpected Charge")
        if after == "fight":
            for kind, step in (("fight_phase_started", "pile_in"), ("pile_in_step_completed", "fight"),
                               ("fight_step_completed", "consolidate"), ("consolidate_step_completed", "end")):
                fight(kind, step)
        if after == "command":
            match.command(queue, following, old, view, 4 if following["active_player_id"] == B else 5)
            opening.window(queue, following, "during_phase", "command", seen)
    move = dict(following, phase="movement")
    same(take(queue, "movement_phase_entered"), move, "wrong Movement entry")
    request = take(queue, "decision_requested")
    match.movement_offer(request, move, match.UNITS[following["active_player_id"]], units)
    return request


def rifles(proposal, models, units, target_counts):
    weapons = {w["weapon_instance_id"]: w for w in proposal["available_weapons"]}
    candidates = proposal["target_candidates"]
    pairs = {(c["weapon_instance_id"], c["target_unit_instance_id"]) for c in candidates}
    require(len(weapons) == len(proposal["available_weapons"]) == 5
            and {w["model_instance_id"] for w in weapons.values()} == set(units[UNIT])
            and len(candidates) == 15 and pairs == {(key, unit) for key in weapons for unit in match.UNITS[A]},
            "expected all fifteen distinct rifle-target pairs")
    facts = {target: {} for target in target_counts}
    for candidate in candidates:
        key, target = candidate["weapon_instance_id"], candidate["target_unit_instance_id"]
        w = weapons[key]
        model, profile = w["model_instance_id"], w["weapon_profile"]
        require(key.strip() and w["wargear_id"] == "core-bolt-rifle"
                and w["weapon_profile_id"] == profile["profile_id"] == snap.RIFLE
                and w.get("firing_deck_source_model_instance_id") is w.get("firing_deck_source_unit_instance_id") is None,
                "wrong physical rifle")
        fields(profile, dict(attack_profile=dict(fixed_attacks=2, dice_expression=None),
               range_profile=dict(kind="distance", distance_inches=24)), "wrong rifle profile")
        context = candidate["weapon_ability_selection_context"]
        profiles = context["target_profiles"]
        same(context, dict(source_request_id=proposal["request_id"], weapon_instance_id=key, target_profiles=profiles),
             "wrong profile source")
        require(volley.inventory([r["target_unit_instance_id"] for r in profiles], match.UNITS[A])
                and all(digest(r) == digest(dict(target_unit_instance_id=r["target_unit_instance_id"],
                        weapon_profile=profile)) for r in profiles), "wrong per-target profiles")
        fields(candidate, dict(attacker_unit_instance_id=UNIT, weapon_profile_id=snap.RIFLE, hit_roll_modifier=0,
               required_weapon_ability_selections=[], visibility_cache_key=proposal["visibility_cache_key"]),
               "wrong weapon or visibility")
        point = models[model]["pose"]["position"]
        counts = target_counts[target][(point["x_inches"], point["y_inches"])] if target in target_counts else None
        if counts is None:
            fields(candidate, dict(is_legal=False, violation_code="out_of_range", observer_model_id=None,
                   shooting_types=[], targeting_rule_ids=[], line_of_sight_witness=None, target_visible_model_ids=[],
                   target_in_range_model_ids=[]), "expected a Core out-of-range exclusion")
        elif not counts[0]:
            late.blocked(proposal, model, candidate, units[target], counts)
        else:
            fields(candidate, dict(is_legal=True, violation_code=None, observer_model_id=model, shooting_types=["normal"]),
                   "wrong Normal rifle availability")
            require(candidate["targeting_rule_ids"] in ([], ["core-rules:benefit-of-cover"]), "wrong targeting rules")
            snap.sight(proposal, model, candidate, units[target], counts)
            facts[target][model] = [profile, sorted(candidate["target_visible_model_ids"]),
                                    sorted(candidate["target_in_range_model_ids"]), candidate["targeting_rule_ids"]]
    for target, rows in target_counts.items():
        expected = sum(bool(row and row[0]) for row in rows.values())
        require(len(facts[target]) == expected, "wrong number of eligible rifles for target")
    return facts


def declaration(queue, turn, view, units, target_counts):
    phase = dict(turn, phase="shooting")
    issued = take(queue, "decision_requested")
    match.shooting(issued, turn)
    choice = opening.answer(queue, issued, B, late.UNIT, UNIT, dict(unit_instance_id=UNIT))["result"]
    unit = dict(phase, unit_instance_id=UNIT)
    same(take(queue, "shooting_unit_selected"), dict(unit, request_id=choice["request_id"],
         result_id=choice["result_id"], phase_body_status="unit_selected"), "wrong B shooter")
    source = dict(unit, source_decision_request_id=choice["request_id"], source_decision_result_id=choice["result_id"])
    types = take(queue, "decision_requested")
    context = dict(source, legal_shooting_types=["normal"])
    same(types["payload"], context, "wrong Normal context")
    require([o["option_id"] for o in types["options"]] == ["normal"], "wrong Shooting types")
    same(take(queue, "shooting_type_selection_requested"), dict(context, request_id=types["request_id"]),
         "wrong Shooting type request")
    result = opening.answer(queue, types, B, late.TYPE, "normal", dict(source, shooting_type="normal",
                            submission_kind=late.TYPE))["result"]
    same(take(queue, "shooting_type_selected"), dict(unit, shooting_type="normal", request_id=types["request_id"],
         result_id=result["result_id"], phase_body_status="shooting_type_selected"), "wrong B Normal selection")
    request, proposal = view["pending_decision"], view["pending_proposal"]
    same(take(queue, "decision_requested"), fresh.decision(request), "wrong pending declaration")
    same(request["payload"], dict(proposal_request=proposal, request_context=None, nested_interaction_requests=[]),
         "wrong pending proposal")
    offer = dict(source, request_id=request["request_id"], selected_shooting_type="normal")
    fields(proposal, dict(offer, actor_id=B, decision_type=late.DECLARE, proposal_kind="shooting_declaration",
           firing_deck_value=None, shooting_weapon_selection_limits=[]), "wrong declaration source")
    option, = request["options"]
    require(option["option_id"] == ow.SUBMIT and option["payload"] == dict(submission_kind="parameterized")
            and proposal["visibility_cache_key"].strip() and proposal["ruleset_descriptor_hash"].strip()
            and proposal.get("targetless_weapon_candidates", []) == [], "wrong declaration option")
    reply.matrix(request, UNIT, [ow.SUBMIT], finite=False)
    same(take(queue, "shooting_declaration_requested"), dict(offer, available_weapon_count=5,
         target_candidate_count=15, visibility_cache_key=proposal["visibility_cache_key"]), "wrong declaration notice")
    return rifles(proposal, view["battlefield_view"]["authoritative"]["models_by_id"], units, target_counts)


def end_and_reply(queue, old, view, units, current, following, target_counts):
    request = queue[0]["payload"]["request"]
    phase = dict(current, phase="shooting")
    done = dict(phase, skipped_unit_ids=SKIPPED, phase_body_status="shooting_phase_complete")
    opening.answer(queue, request, A, late.UNIT, opening.COMPLETE, dict(done, submission_kind=opening.COMPLETE))
    same(take(queue, "shooting_phase_completion_declared"), done, "wrong A skip")
    same(take(queue, "shooting_phase_completed"), dict(done, phase_body_status="complete"), "wrong skipped units")
    move = change_turn(queue, current, following, old, view, units)
    same(queue[0]["payload"]["request"], move, "wrong B Movement request")
    match.movement(queue, following, units, view)
    fields(take(queue, "end_boundary_objective_control_determined"), dict(game_id=view["game_id"], phase="movement",
           battle_round=2, source_rule_id=volley.CONTROL_SOURCE), "wrong Movement boundary")
    seen = set()
    opening.window(queue, following, "end_phase", "movement", seen, lambda: match.decline(queue, following))
    same(take(queue, "battle_phase_completed"), dict(following, completed_phase="movement", next_phase="shooting",
         phase_body_status="move_units_complete"), "wrong Movement transition")
    opening.window(queue, following, "start_phase", "shooting", seen)
    return declaration(queue, following, view, units, target_counts)


def declaration_body(request, choices):
    proposal = request["payload"]["proposal_request"]
    # The opening event digest binds this proposal to the validated 15-pair offer.
    shots, pools = [], []
    for key, target in choices:
        weapon, = (w for w in proposal["available_weapons"] if w["weapon_instance_id"] == key)
        candidate, = (c for c in proposal["target_candidates"]
                      if c["weapon_instance_id"] == key and c["target_unit_instance_id"] == target)
        require(candidate["is_legal"] is True and candidate["shooting_types"] == ["normal"], "ineligible rifle")
        shot = dict(attacker_model_instance_id=weapon["model_instance_id"], weapon_instance_id=key,
                    weapon_profile_id=snap.RIFLE, wargear_id=weapon["wargear_id"], target_unit_instance_id=target,
                    shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
        keys = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier", "targeting_rule_ids")
        shots.append(shot)
        pools.append(dict(shot, **{k: candidate[k] for k in keys}, weapon_profile=weapon["weapon_profile"], attacks=2,
                          weapon_selection_context=candidate["weapon_ability_selection_context"]))
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    body = dict({k: proposal[k] for k in keys}, proposal_request_id=request["request_id"], player_id=B,
                firing_deck_selection=None, declarations=shots)
    return body, pools


def accepted_pools(queue, phase, recorded, choices):
    request, result = recorded["request"], recorded["result"]
    body, pools = declaration_body(request, choices)
    ids = dict(request_id=request["request_id"], result_id=result["result_id"])
    same(result, dict(ids, actor_id=B, decision_type=late.DECLARE, selected_option_id=ow.SUBMIT, payload=body),
         "wrong rifle, bearer or target in declaration")
    history = dict(ids, player_id=B, active_player_id=B, phase="shooting", battle_round=2, unit_instance_id=UNIT)
    same(take(queue, "shooting_declaration_accepted"), dict(phase, **ids, unit_instance_id=UNIT,
         proposal_request_id=request["request_id"], visibility_cache_key=body["visibility_cache_key"],
         phase_body_status="declaration_accepted", attack_pools=pools, ranged_attack_history_record=history,
         one_shot_weapon_use_records=[], ineligible_unit_instance_ids=[]), "wrong accepted attack pool")
    return pools


def accept(queue, phase):
    recorded = take(queue, "decision_recorded")
    shot, = recorded["result"]["payload"]["declarations"]
    pool, = accepted_pools(queue, phase, recorded, [(shot["weapon_instance_id"], TARGET)])
    sequence = queue[0]["payload"]["payload"]["sequence_id"]
    require(sequence.strip(), "missing attack sequence")
    for kind in (snap.RESOLVE, snap.GROUP):
        triple = [volley.take(queue, k) for k in ("decision_requested", "decision_recorded",
                                                  "attack_sequence_auto_selection_recorded")]
        auto = snap.automatic_record(triple, kind)
        context = dict(game_id=phase["game_id"], battle_round=2, phase="shooting", sequence_id=sequence,
                       attacker_player_id=B, attacking_unit_instance_id=UNIT, submission_kind=kind)
        selected = dict(sequence_id=sequence, submission_kind=kind, target_unit_instance_id=TARGET)
        if kind == snap.RESOLVE:
            context.update(target_unit_instance_ids=[TARGET])
        else:
            group = auto["result"]["selected_option_id"]
            context.update(group_ids=[group], target_unit_instance_id=TARGET)
            selected.update(gathered_group=dict(group_id=group, target_unit_instance_id=TARGET, pool_indices=[0],
                            target_has_character=False, contributions=[snap.contribution(shot, 0)], total_attacks=2,
                            signature=late.squad.signature(pool)))
        same(auto["request"]["payload"], context, "wrong automatic offer")
        same(auto["result"]["payload"], selected, "wrong automatic target or rifle group")
    return sequence, shot


def keep(queue, event, phase, attack, kind, models, defender=TARGET):
    die = event["payload"]
    face, spec = die["total"], die["spec"]
    actor = A if kind == "save.armour" else B
    roll_type = "attack_sequence." + kind
    context_id = attack["attack_context_id"]
    reasons = ({f"armour save for {m} from {context_id}" for m in models} if actor == A
               else {f"{kind.title()} roll for {snap.RIFLE} attack {context_id}"})
    require(type(face) is int and 1 <= face <= 6 and spec["reason"] in reasons, "wrong die or attack")
    same(spec, dict(actor_id=actor, roll_type=roll_type, expression=dict(quantity=1, sides=6, modifier=0),
         reason=spec["reason"], reroll_forbidden_rule_ids=[]), "wrong roll specification")
    same(die, dict(spec=spec, roll_id=die["roll_id"], source="rng", values=[face], total=face), "wrong die")
    asked = volley.take(queue, "decision_requested")
    request = asked["payload"]
    result = volley.selection(queue, request, actor, "use_stratagem", [volley.DECLINE])
    payload = request["payload"]
    window, key = payload["opportunity_window"], payload["opportunity_window_id"]
    state = dict(original_result=die, current_values=die["values"], current_total=face, rerolls=[], result_override=None)
    affected = defender if actor == A else UNIT
    target = dict(roll_type=roll_type, roll_id=die["roll_id"], affected_unit_instance_id=affected)
    scope = dict(phase, player_id=actor, timing_window_id=key, trigger_kind="after_dice_roll")
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    same(payload["stratagem_context"], dict(scope, trigger_payload=trigger), "wrong roll or player")
    timing = window["timing_window"]
    descriptor = dict(descriptor_id=timing["descriptor"]["descriptor_id"], trigger_kind="after_dice_roll",
                      source_rule_id="core:command-reroll", phase="shooting", source_step=roll_type, metadata=target)
    same(timing, dict(phase, window_id=key, trigger_event_id=event["event_id"], descriptor=descriptor),
         "wrong roll anchor")
    fields(window, dict(window_id=key, acting_player_id=B, default_action_id=volley.DECLINE,
           anchor_event_ids=[event["event_id"]], eligible_player_ids=[actor], priority_order=[actor],
           sequence_number=asked["sequence_number"] - 1, revision=1,
           metadata=dict(phase="shooting", roll_type=roll_type, roll_id=die["roll_id"])), "wrong Command Re-roll window")
    actions = {a["action_id"]: a for a in window["legal_actions"]}
    require(len(actions) == len(window["legal_actions"]) == len(request["options"]) == 2
            and actions.keys() == {o["option_id"] for o in request["options"]}
            and re.fullmatch(fresh.SHA, window["state_hash"]) and re.fullmatch(fresh.SHA, payload["legal_action_fingerprint"]),
            "wrong issued actions")
    same(actions[volley.DECLINE], dict(action_id=volley.DECLINE, label="Decline Command Re-roll", controller_id=None,
         action_kind="pass", source_id="core:pass", batching_mode="none", target_ids=[], target_spec=None,
         cost=[], payload={"pass": True}), "wrong free decline")
    authority = {k: window[k] for k in ("window_id", "sequence_number", "revision", "state_hash")}
    for option in request["options"]:
        identity = option["option_id"]
        submission = dict(authority, submission_kind="opportunity_action", action=actions[identity],
                          legal_action_fingerprint=payload["legal_action_fingerprint"])
        if identity == volley.DECLINE:
            same(result["payload"], dict(submission_kind=identity, opportunity_submission=submission), "not kept")
        else:
            fields(actions[identity], dict(controller_id=actor, action_kind="reroll", source_id="core:command-reroll",
                   target_spec=target, target_ids=[affected], cost=[dict(resource="cp", amount=1)],
                   payload=dict(stratagem_id="command-reroll", option_id=identity, roll_state=state)),
                   "wrong alternative roll")
            fields(option["payload"], dict(submission_kind="use_stratagem", opportunity_submission=submission,
                   context=payload["stratagem_context"], target_binding=dict(target_kind="friendly_unit",
                   target_player_id=actor, target_unit_instance_id=affected)), "wrong alternative option")
    ids = {k: result[k] for k in ("request_id", "result_id", "decision_type")}
    same(take(queue, "stratagem_window_declined"), dict(scope, **ids), "missing free decline")
    return state


def rolls(queue, phase, attacks, kind, facts):
    dice = [volley.take(queue, "dice_rolled") for _ in attacks]
    successful = []
    for attack, event in zip(attacks, dice, strict=True):
        state = keep(queue, event, phase, attack, kind, ())
        step = volley.attack_step(queue, attack, kind)
        row = volley.body(step)
        fields(row, dict(weapon_profile_id=snap.RIFLE, skipped=False, is_psychic_attack=False,
               selected_weapon_ability_ids=[], unmodified_roll=state["current_total"], roll_state=state),
               "changed hit or wound die")
        require(type(row["successful"]) is type(row["critical"]) is bool, "missing hit or wound result")
        if kind == "hit":
            same(row["generated_hits"], 1, "unexpected generated hits")
        if row["critical"]:
            require(row["successful"], "critical failure")
            same(take(queue, volley.STEP), dict(step["payload"], step="critical_" + kind), "wrong critical")
        if row["successful"]:
            successful.append(attack)
        facts.append((kind, attack["attack_index"], state["current_total"], row["successful"], row["critical"]))
    return successful


def allocation(queue, attack, shot, group, state, wounds, *, first_only=False):
    damaged = [m for m, n in wounds.items() if n == 1]
    if damaged:
        model, = damaged
        return model, False
    request = take(queue, "decision_requested")
    payload = request["payload"]
    context = payload["attack_context"]
    fields(context, dict(attack, source_phase="shooting", attacker_player_id=B, defender_player_id=A,
           attacking_unit_instance_id=UNIT, target_unit_instance_id=shot["target_unit_instance_id"],
           weapon_profile_id=snap.RIFLE, attacker_model_instance_id=shot["attacker_model_instance_id"],
           weapon_instance_id=shot["weapon_instance_id"]), "wrong allocation attack")
    fields(payload, dict(selection_kind="damage_allocation_model", allocation_group=group,
           save_die=dict(attack_context=context, roll_state=state, value=state["current_total"])), "wrong save die")
    eligible = [m for m, n in wounds.items() if n]
    check_targets(payload["allocation_context"], eligible, shot["target_unit_instance_id"])
    require(volley.inventory(payload["legal_model_ids"], eligible)
            and volley.inventory([o["option_id"] for o in request["options"]], eligible), "wrong allocation options")
    for option in request["options"]:
        same(option["payload"], dict(submission_kind=volley.ALLOCATE, selected_model_id=option["option_id"]),
             "wrong model option")
    choices = [request["options"][0]["option_id"]] if first_only else eligible
    result = volley.selection(queue, request, A, volley.ALLOCATE, choices)
    return result["selected_option_id"], True


def check_targets(context, targets, defender=TARGET):
    require(context["target_unit_instance_id"] == defender and volley.inventory(context["alive_model_ids"], targets)
            and context["wounded_model_ids"] == [], "wrong allocation context")


def save(queue, phase, attack, shot, group, state, model, wounds, removed):
    defender = shot["target_unit_instance_id"]
    detail = volley.body(volley.attack_step(queue, attack, "save"))
    passed, option = detail["successful"], detail["option"]
    fields(detail, dict(allocated_model_id=model, allocation_group_id=group["group_id"], weapon_profile_id=snap.RIFLE,
           save_kind="armour", roll_state=state, unmodified_roll=state["current_total"], save_options=[option],
           target_number=option["characteristic_target_number"]), "wrong save, model or die")
    require(option["save_kind"] == "armour" and type(passed) is bool
            and type(detail["target_number"]) is type(detail["final_roll"]) is int
            and detail["resolution_rule"] in (("armour_save",) if passed else ("failed", "unmodified_1")),
            "wrong save outcome")
    throw = {k: detail[k] for k in ("save_kind", "target_number", "roll_state", "unmodified_roll",
                                     "final_roll", "successful", "resolution_rule", "option")}
    damage = volley.attack_step(queue, attack, "damage")
    application = mitigation = None
    if not passed:
        before = wounds[model]
        application = dict(target_unit_instance_id=defender, model_instance_id=model, damage_kind="normal",
                           requested_damage=1, wounds_lost=1, excess_damage_lost=0, starting_wounds_remaining=before,
                           final_wounds_remaining=before - 1, destroyed=before == 1)
        mitigation = dict(requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[], source=None)
    same(volley.body(damage), dict(weapon_profile_id=snap.RIFLE, saving_throw=throw, damage_application=application,
         feel_no_pain=mitigation), "wrong damage application")
    if application:
        wounds[model] = application["final_wounds_remaining"]
        if not wounds[model]:
            row = take(queue, "model_destroyed")
            fields(row, dict(phase, sequence_id=attack["sequence_id"], attack_context_id=attack["attack_context_id"],
                   target_unit_instance_id=defender, model_instance_id=model, damage_event_id=damage["event_id"],
                   destroying_player_id=B, attacking_unit_instance_id=UNIT, damage_kind="normal",
                   attacking_model_instance_id=shot["attacker_model_instance_id"]), "wrong casualty")
            removal = row["removal_record"]
            fields(removal, dict(source_step="damage", source_phase="shooting", source_event_id=damage["event_id"],
                   model_instance_id=model, removal_kind="destroyed"), "wrong removal")
            same(row["transition_batch"]["removals"], [removal], "wrong removal batch")
            placement = row["destroyed_model_placement"]
            fields(placement, dict(player_id=A, unit_instance_id=defender, model_instance_id=model), "wrong last position")
            removed[model] = placement["pose"]
    return passed, detail["target_number"], detail["final_roll"], detail["resolution_rule"]


def saves(queue, phase, attacks, shot, batch, wounds, removed, facts, *, first_only=False):
    defender = shot["target_unit_instance_id"]
    grouped = dict(attacks[0], attack_index=0, attack_context_id=batch + ":grouped")
    row = volley.body(volley.attack_step(queue, grouped, "allocate"))
    group = row["allocation_group"]
    check_targets(row["allocation_context"], wounds, defender)
    require(group["group_id"].strip() and group["target_unit_instance_id"] == defender
            and volley.inventory(group["model_ids"], wounds) and group["wounded_model_ids"] == [],
            "wrong save group")
    fields(row, dict(forced=True, grouped_save_before_allocation=True, allocation_groups=[group],
           allocation_order_group_ids=[group["group_id"]], attack_context_ids=[a["attack_context_id"] for a in attacks]),
           "wrong attack group")
    dice = [volley.take(queue, "dice_rolled") for _ in attacks]
    pending = [(attack, keep(queue, event, phase, attack, "save.armour", wounds, defender))
               for attack, event in zip(attacks, dice, strict=True)]
    # The batch is rolled before allocation. The roll's representative need not be chosen.
    for attack, state in sorted(pending, key=lambda item: item[1]["current_total"]):
        model, chosen = allocation(queue, attack, shot, group, state, wounds, first_only=first_only)
        outcome = save(queue, phase, attack, shot, group, state, model, wounds, removed)
        facts.append(("save", attack["attack_index"], state["current_total"], model, chosen, outcome))


def board(view, old, wounds, removed, *, defenders=(TARGET,)):
    # Restore a casualty's last public pose only for the pre-shot board digest.
    models = view["battlefield_view"]["authoritative"]["models_by_id"].copy()
    display = view["model_display_by_id"]
    require(set(models) == set(display) and len(models) == 14, "wrong model list")
    units = {unit: [] for unit in (*match.UNITS[A], UNIT)}
    for model, row in models.items():
        unit = row["unit_instance_id"]
        start = 12 if unit == match.VEHICLE else 2
        fields(display[model], dict(visible_status="visible", model_instance_id=model, unit_instance_id=unit,
               starting_wounds=start, wounds_remaining=wounds.get(model, start)), "wrong projected wounds")
        if model in removed:
            require(unit in defenders and row["state"] == "destroyed" and row["pose"] is None, "unexplained casualty")
            pose = removed[model]
            point = {k + "_inches": pose["position"][k] for k in "xyz"}
            models[model] = dict(row, state="placed", pose=dict(position=point, facing_degrees=pose["facing"]["degrees"]))
        else:
            require(row["state"] == "placed" and row["pose"] is not None, "missing placed model")
            units[unit].append(model)
    require(digest(models) == old["board"], "changed poses or unexplained removal")
    return {unit: sorted(ids) for unit, ids in units.items()}


def finish(queue, old, view, current, following):
    phase = dict(current, phase="shooting")
    sequence, shot = accept(queue, phase)
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    wounds = {key: 2 for key, row in models.items() if row["unit_instance_id"] == TARGET}
    require(len(wounds) == 5, "wrong target squad")
    removed, facts = {}, []
    batch = sequence + ":pool-001"
    attacks = [dict(sequence_id=sequence, pool_index=0, attack_index=i,
                    attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in (0, 1)]
    hits = rolls(queue, phase, attacks, "hit", facts)
    successful = rolls(queue, phase, hits, "wound", facts)
    if successful:
        saves(queue, phase, successful, shot, batch, wounds, removed, facts)
    bearer = shot["attacker_model_instance_id"]
    attack = dict(sequence_id=sequence, attacking_unit_instance_id=UNIT)
    same(take(queue, "attack_sequence_models_attacked"), dict(phase, **attack, attack_phase="shooting",
         model_instance_ids=[bearer]), "wrong shooting model")
    same(take(queue, "attack_sequence_completed"), dict(attack, attacker_player_id=B), "wrong attack sequence")
    same(take(queue, "shooting_phase_completed"), dict(phase, phase_body_status="shooting_phase_complete",
         skipped_unit_ids=[]), "unfinished B Shooting")
    units = board(view, old, wounds, removed)
    issued = change_turn(queue, current, following, old, view, units)
    same(issued, fresh.decision(view["pending_decision"]), "wrong A Movement choice")
    # The verified pre-shot board digest also covers each casualty's last public position.
    defenders = []
    for roll in facts:
        if roll[0] == "save" and roll[4]:
            model = roll[3]
            if model in removed:
                point = removed[model]["position"]
                defenders.append((point["x"], point["y"]))
            else:
                point = models[model]["pose"]["position"]
                defenders.append((point["x_inches"], point["y_inches"]))
    return dict(bearer=bearer, dice=facts, rolls=len(facts), defenders=defenders, allocations=sum(f[4] for f in facts if f[0] == "save"),
                wounds=wounds, lost=sum(2 - n for n in wounds.values()))


def reply_receipt(previous, current, stage="reply"):
    require(set(current) == {"stage", "previous", "pages"} and current["stage"] == stage
            and current["previous"] == digest(previous) and set(current["pages"]) == set(PLAYERS), "wrong reply chain")
    for viewer, row in current["pages"].items():
        old = previous["pages"][viewer]
        hashes = ("decision", "projection", "roster", "board", "display", "cp", "vp")
        require(set(row) == {"viewer", "cursor", "revision", "used", *hashes} and row["viewer"] == viewer
                and type(row["revision"]) is int and 0 < row["revision"] - old["revision"] <= 500
                and row["cursor"].strip() and row["cursor"] != old["cursor"] and len(row["cursor"]) <= 2048
                and all(re.fullmatch(fresh.SHA, row[key]) for key in hashes)
                and all(row[k] != old[k] for k in ("projection", "decision", "cp"))
                and all(row[k] == old[k] for k in ("roster", "board", "display", "vp")), "wrong reply checkpoint")
        expected = len(old["used"]) + row["revision"] - old["revision"] + 3 * 6
        used = row["used"]
        require(isinstance(used, list) and len(used) == len(set(used)) == expected
                and used[:len(old["used"])] == old["used"] and all(re.fullmatch(fresh.SHA, key) for key in used),
                "wrong reply count or repeated identity")


def observe(session, previous, final, *, target_counts=None, stage="reply"):
    pages, facts = {}, {}
    for viewer in PLAYERS:
        old = previous["pages"][viewer]
        row, view, events = snapshot(session, viewer, old, match.first.UNIT if final else late.DECLARE)
        game = view["game_id"]
        current = match.turn(game, "b2" if final else "a2")
        following = match.turn(game, "a3" if final else "b2")
        queue = match.public_events(events, viewer, current, following)
        if final:
            volley.second.identities(events)
            facts[viewer] = finish(queue, old, view, current, following)
        else:
            units = match.board(view, old, "reply")
            facts[viewer] = end_and_reply(queue, old, view, units, current, following,
                                          target_counts if target_counts is not None else {TARGET: reply.COUNTS})
        require(not queue, "extra events after the pending choice")
        pages[viewer] = row
    same(facts[A], facts[B], "players disagree on rifles, rolls, allocations or damage")
    if final:
        return facts[A]
    checkpoint = dict(previous=digest(previous), stage=stage, pages=pages)
    reply_receipt(previous, checkpoint, stage)
    return checkpoint


def receipts(path, stage):
    files = {s: path.with_suffix(f".{s}.json") for s in ("moved", "turn", "a2")}
    files.update({s: path.with_suffix(f".late-{s}.json") for s in ("shoot", "declaration")})
    files.update({s: path.with_suffix(f".matrix-{s}.json") for s in ("hold", "reply")})
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve()
            and re.fullmatch(r"p4match494-[0-9a-f]{32}\.json", path.name)
            and all(p.resolve() == p and not p.is_symlink() for p in (path, *files.values())),
            "invalid private receipt path")
    tokens = [os.environ.get(match.TOKENS[p], "") for p in PLAYERS]
    require(len(set(tokens)) == 2 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    if stage == "hold":
        require(not files["hold"].exists() and not files["reply"].exists(), "checkpoint already exists")
    saved = opening.read(path, 8192)
    session, _ = match.first.baseline_for(saved)
    moved = opening.read(files["moved"], 20 * 1024 * 1024)
    turn = opening.read(files["turn"], 256 * 1024)
    require(turn["baseline"] == moved["baseline"] == digest(saved) and turn["movement"] == digest(moved)
            and set(turn["pages"]) == set(moved["pages"]) == set(PLAYERS), "wrong opening receipts")
    previous = opening.read(files["a2"], 512 * 1024)
    match.validate(saved, turn, previous, "a2")
    for name in ("shoot", "declaration"):
        checkpoint = opening.read(files[name], 512 * 1024)
        late.validate(previous, checkpoint, name)
        previous = checkpoint
    if stage != "hold":
        hold = opening.read(files["hold"], 512 * 1024)
        late.validate(previous, hold, "verify")
        previous = hold
    return session, previous, files


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in STAGES:
        modes.add_argument("--" + name, type=Path)
    stage, path = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    session, previous, files = receipts(path, stage)
    if stage == "hold":
        opening.save(files[stage], late.observe(session, previous, "verify"))
        print("Both histories confirm 37 decisions. A held fire and two units can still shoot.")
        return
    if stage == "reply":
        current = observe(session, previous, False)
        if files[stage].exists():
            same(current, opening.read(files[stage], 512 * 1024), "B's declaration changed during review")
        else:
            opening.save(files[stage], current)
        print("Both histories confirm 43 decisions. B has 15 pairs and four legal rifles against A's Scouts.")
        return
    checkpoint = opening.read(files["reply"], 512 * 1024)
    reply_receipt(previous, checkpoint)
    facts = observe(session, checkpoint, True)
    allocations = "choice" if facts["allocations"] == 1 else "choices"
    # Both histories already agree. Do not print attack IDs, models or private handles.
    # Damage resolution consumes saves lowest first. The reroll offers for each
    # step appear in the original attack order, including successful saves.
    ordered = sorted(facts["dice"], key=lambda row: (("hit", "wound", "save").index(row[0]), row[1]))
    dice = ", ".join(f"{kind} {face}" for kind, _, face, *_ in ordered)
    wounds = "wound" if facts["lost"] == 1 else "wounds"
    positions = ", ".join(f"({x:.2f}, {y:.2f})" for x, y in facts["defenders"]) or "none"
    print(f"PASS - both histories confirm one Normal rifle, {facts['rolls']} kept dice, "
          f"{facts['allocations']} allocation {allocations}, {facts['lost']} {wounds} lost, 5 CP and 0 VP each. "
          f"A's round-three Movement choice is unanswered. Verified rolls in order: {dice}. Defenders chosen: {positions}.")


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 Normal matrix failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
