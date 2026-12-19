"""Prepare A's Remaining Combats offer. Verify A's Strike and two reviewed Stays into round two."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

consolidate = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fight_consolidate.py"))))
damage, pile, core, roll = consolidate.damage, consolidate.pile, consolidate.core, consolidate.roll
melee, reroll, hit = damage.melee, damage.reroll, damage.reroll.wound.hit
A, B, models, units, digest = damage.A, damage.B, damage.models, damage.units, damage.digest
ACTIVATE, MELEE, MOVE = "select_fight_activation", melee.MELEE, pile.MOVE
STEP, SAVE, WOUND, HIT = damage.STEP, damage.SAVE, reroll.WOUND, melee.HIT
OTHER = {A: B, B: A}
BAND = {A: "remaining_combats", B: "fights_first"}
REASONS = {A: ["engaged_at_fight_step_start", "currently_engaged"]}
REASONS[B] = ["charged_this_turn", *REASONS[A]]
POSES = {A: pile.impact.target.A_END, B: pile.END}


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 return Fight failed — {reason}")


def same(actual, expected, reason):
    require(digest(actual) == digest(expected), reason)


def take(events, kind):
    require(events and events[0]["event_type"] == kind, f"expected {kind}")
    return events.pop(0)["payload"]


def distinct(values):
    return len(values) == len(set(values)) and all(isinstance(v, str) and v.strip() for v in values)


def history(events, before, after):
    # Every record is consumed in order below, including Core's two automatic decisions.
    require(events and len(events) == after["revision"] - before["revision"], "incomplete viewer history")
    pile.history(events, before, [e["event_type"] for e in events])
    records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
    requests = [before["request"], *(e["payload"]["request_id"] for e in events if e["event_type"] == "decision_requested")]
    require(distinct(requests) and requests[-1] == after["request"]
            and distinct([r["result"]["result_id"] for r in records]) and distinct([r["record_id"] for r in records]),
            "stale decision or record")
    return events.copy()


def snapshot(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    core.check_metadata(meta, session, viewer)
    req = view["pending_decision"]
    require(type(revision) is int and revision >= 0 and type(meta["session_revision"]) is int
            and meta["session_revision"] == revision and meta["session_state"] == "active"
            and meta["event_cursor"].strip() and meta["game_id"] == view["game_id"] == session.removeprefix("session-")
            and view["viewer_player_id"] == viewer and meta["projection_state_hash"] == view["projection_state_hash"]
            and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and req["schema_version"] == "decision-request-view-v6-viewer-identities" and req["request_id"].strip()
            and req["actor_id"] in OTHER and req["is_parameterized"] is (view["pending_proposal"] is not None)
            and digest(view["pending_proposal"]) == digest(req["payload"].get("proposal_request")), "wrong projection")
    require(type(view["battle_round"]) is int and (
        (view["battle_round"], view["active_player_id"], view["current_battle_phase"]) in
        ((1, B, "fight"), (2, A, "command"))), "wrong round, active player or phase")
    board = view["battlefield_view"]["authoritative"]
    rows = board["models_by_id"]
    health = damage.display(view)
    require(set(rows) == set(models.values()) and len(board["objectives_by_id"]) == 5, "wrong board")
    for p, (x, y, facing) in POSES.items():
        model = rows[models[p]]
        placed = health[p][1] > 0
        pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=facing) if placed else None
        require(model["model_instance_id"] == models[p] and model["owner_player_id"] == p
                and model["unit_instance_id"] == model["rules_unit_instance_id"] == units[p]
                and model["state"] == ("placed" if placed else "destroyed") and pile.matches_path(model["pose"], pose),
                "wrong pose, identity or casualty")
    if all(health[p][1] for p in OTHER):
        pile.rect.POSES.update(POSES)
        pile.rect.check_models(view)
    row = dict(revision=revision, cursor=meta["event_cursor"], request=req["request_id"],
               decision=digest(roll.decision_fields(req)), health=health, ledgers=digest(roll.ledger_map(view)),
               rows=digest(rows), objectives=digest(board["objectives_by_id"]))
    return row, view, req


def compare_views(baseline, evidence):
    same(evidence[A], evidence[B], "viewer histories disagree")
    for field in ("health", "rows", "objectives", "ledgers"):
        same(baseline[A][field], baseline[B][field], "viewer boards, wounds or CP disagree")


def choose(record, actor, option, expected):
    request, result = record["request"], record["result"]
    require(request["actor_id"] == actor and request["request_id"].strip() and record["record_id"].strip()
            and result["result_id"].strip(), "wrong decision owner")
    same(result, dict(request_id=request["request_id"], result_id=result["result_id"], actor_id=actor,
                      decision_type=request["decision_type"], selected_option_id=option, payload=expected),
         "wrong decision result")


def paid(tail, game, before, ledgers, actor, kind, original):
    record, spend, use, replacement, state, resolved = [take(tail, k) for k in reroll.PREFIX]
    request = record["request"]
    ctx = request["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    old = trigger["dice_roll_state"]
    die = original["payload"]
    option, = (o for o in request["options"] if o["payload"]["submission_kind"] == melee.USE)
    choose(record, actor, option["option_id"], option["payload"])
    require(request["decision_type"] == melee.USE and ctx["game_id"] == game and ctx["player_id"] == actor
            and trigger["roll_type"] == kind and trigger["roll_id"] == die["roll_id"]
            and trigger["affected_unit_instance_id"] == units[actor] and old["rerolls"] == []
            and digest(old["original_result"]) == digest(die), "wrong initial re-roll opportunity")
    tx = dict(transaction_id=use["command_point_transaction_id"], player_id=actor, amount=-1, battle_round=1,
              cap_exempt=False, source_id=use["use_id"], source_kind="stratagem_spend")
    same(spend, dict(player_id=actor, battle_round=1, applied_amount=1, requested_amount=1, status="applied",
                     transaction=tx, insufficient_reason=None, source_kind=tx["source_kind"], source_id=tx["source_id"]),
         "wrong CP debit")
    definition = option["payload"]["catalog_record"]["definition"]
    same(use, dict(active_player_id=B, player_id=actor, battle_round=1, phase="fight", use_id=use["use_id"],
                   request_id=before["request"], result_id=record["result"]["result_id"],
                   timing_window_id=ctx["timing_window_id"], selected_option_id=option["option_id"],
                   stratagem_id="command-reroll", source_id=definition["source_id"], handler_id=definition["handler_id"],
                   target_binding=option["payload"]["target_binding"], targeted_unit_instance_ids=[units[actor]],
                   affected_unit_instance_ids=[units[actor]], command_point_transaction_id=tx["transaction_id"],
                   command_point_cost=1, command_point_modifier_ids=[], command_point_modifier_source_ids=[],
                   effects_resolved=True, effect_selection=None, effect_payload=None, unresolved_reason=None),
         "wrong use or target")
    ledger = ledgers[actor]
    earlier = dict(ledger, command_points=ledger["command_points"] + 1, transactions=ledger["transactions"][:-1])
    require(type(ledger["command_points"]) is int and ledger["command_points"] >= 0 and use["use_id"].strip()
            and tx["transaction_id"].strip() and ledger["transactions"] and digest(ledger["transactions"][-1]) == digest(tx)
            and all(t["transaction_id"] != tx["transaction_id"] for t in earlier["transactions"])
            and digest({actor: earlier, OTHER[actor]: ledgers[OTHER[actor]]}) == before["ledgers"],
            "expected exactly one CP debit")
    spec = dict(die["spec"], roll_type=kind + ".reroll", reason="Reroll selected dice for " + die["spec"]["reason"])
    check_die(replacement, spec, {die["roll_id"]})
    nested, result = resolved["reroll_request"], resolved["reroll_result"]
    details = nested["payload"]
    picked, = (o for o in nested["options"] if o["option_id"] == result["selected_option_id"])
    permission = dict(owning_player_id=actor, eligible_roll_type=kind, source_id=use["source_id"],
                      timing_window=ctx["timing_window_id"], component_selection_policy="whole_roll",
                      allowed_component_selections=None)
    require(resolved["game_id"] == game and resolved["phase"] == "fight" and resolved["player_id"] == actor
            and type(resolved["battle_round"]) is int and resolved["battle_round"] == 1
            and digest(resolved["stratagem_use"]) == digest(use) and digest(resolved["updated_roll_state"]) == digest(state)
            and nested["actor_id"] == result["actor_id"] == actor and result["decision_type"] == nested["decision_type"] == roll.PICK
            and nested["request_id"] == result["request_id"] and distinct([result["request_id"], before["request"]])
            and distinct([result["result_id"], use["result_id"]]) and digest(details["permission"]) == digest(permission)
            and details["roll_type"] == kind and details["roll_id"] == die["roll_id"]
            and digest(details["command_reroll_context"]) == digest(dict(stratagem_context=ctx, stratagem_use=use, roll_state=old))
            and digest(details["current_values"]) == digest([die["total"]]) and digest(details["allowed_selections"]) == digest([[0]])
            and digest(result["payload"]) == digest(picked["payload"]) == digest(dict(selected_indices=[0])),
            "wrong nested re-roll")
    entry = dict(request_id=nested["request_id"], decision_id=result["result_id"],
                 selected_indices=[0], replacement_result=replacement)
    same(state, dict(old, current_total=replacement["total"], current_values=replacement["values"], rerolls=[entry]),
         "wrong replacement die")
    return state


def check_die(die, spec, seen):
    require(die["source"] == "rng" and die["roll_id"].strip() and die["roll_id"] not in seen
            and type(die["total"]) is int and 1 <= die["total"] <= 6
            and digest(die["values"]) == digest([die["total"]]) and digest(die["spec"]) == digest(spec),
            "wrong die, source or roll binding")
    seen.add(die["roll_id"])


def context(sequence, index):
    return f"{sequence}:pool-001:attack-{index + 1:03d}"


def batch(tail, kind, actor, sequence, profile, indices, seen):
    result = []
    for index in indices:
        require(tail and tail[0]["event_type"] == "dice_rolled", "missing attack die")
        event = tail.pop(0)
        ref = context(sequence, index)
        reason = (f"invulnerable save for {models[actor]} from {ref}" if kind == SAVE else
                  f"{'Hit' if kind == HIT else 'Wound'} roll for {profile} attack {ref}")
        check_die(event["payload"], dict(actor_id=actor, roll_type=kind, reason=reason, reroll_forbidden_rule_ids=[],
                                        expression=dict(quantity=1, sides=6, modifier=0)), seen)
        result.append((index, event))
    return result


def roll_state(event, replacement=None):
    die = event["payload"]
    if replacement is not None:
        same(replacement["original_result"], die, "wrong replaced die")
        return replacement
    return dict(original_result=die, current_values=die["values"], current_total=die["total"], rerolls=[], result_override=None)



def steps(tail, step, sequence, profile, dice, evidence, replacement=None):
    successful = []
    for i, (index, event) in enumerate(dice):
        state = roll_state(event, replacement if not i else None)
        row = take(tail, STEP)
        detail = row["payload"]
        same(row, dict(sequence_id=sequence, pool_index=0, attack_index=index, step=step,
                       attack_context_id=context(sequence, index), payload=detail), "wrong attack step")
        require(detail["weapon_profile_id"] == profile and digest(detail["roll_state"]) == digest(state)
                and detail["skipped"] is False and detail["selected_weapon_ability_ids"] == []
                and detail["is_psychic_attack"] is False and type(detail["successful"]) is bool
                and type(detail["critical"]) is bool and type(detail["unmodified_roll"]) is int
                and detail["unmodified_roll"] == state["current_total"] and type(detail["final_roll"]) is int
                and (step != "hit" or (type(detail["generated_hits"]) is int and detail["generated_hits"] == 1)),
                "unexpected attack result")
        if detail["critical"]:
            require(detail["successful"], "invalid critical")
            same(take(tail, STEP), dict(row, step="critical_" + step), "wrong critical event")
        if detail["successful"]:
            successful.append(index)
        evidence.append((step, index, state["original_result"]["total"], detail["unmodified_roll"],
                         detail["final_roll"], detail["successful"], detail["critical"]))
    return successful


def attacks(tail, actor, sequence, profile, hits, seen, evidence, replacement=None):
    indices = steps(tail, "hit", sequence, profile, hits, evidence, replacement)
    wounds = batch(tail, WOUND, actor, sequence, profile, indices, seen)
    allocated = steps(tail, "wound", sequence, profile, wounds, evidence)
    if not allocated:
        return [], None
    defender = OTHER[actor]
    event = take(tail, STEP)
    detail = event["payload"]
    same(event, dict(step="allocate", sequence_id=sequence, pool_index=0, attack_index=0,
                     attack_context_id=sequence + ":pool-001:grouped", payload=detail), "wrong allocation step")
    group, scope = detail["allocation_group"], detail["allocation_context"]
    require(detail["forced"] is True and detail["grouped_save_before_allocation"] is True
            and detail["attack_context_ids"] == [context(sequence, n) for n in allocated]
            and digest(detail["allocation_groups"]) == digest([group]) and group["group_id"].strip()
            and detail["allocation_order_group_ids"] == [group["group_id"]]
            and group["target_unit_instance_id"] == scope["target_unit_instance_id"] == units[defender]
            and scope["alive_model_ids"] == group["model_ids"] == [models[defender]], "wrong save allocation")
    return batch(tail, SAVE, defender, sequence, profile, allocated, seen), group["group_id"]


def saves(tail, defender, sequence, profile, dice, group, remaining, evidence, replacement=None):
    # The re-roll is offered in attack order. Resolution uses the updated die and attack index for ties.
    order = [(index, roll_state(event, replacement if not i else None)) for i, (index, event) in enumerate(dice)]
    for index, state in sorted(order, key=lambda item: (item[1]["current_total"], item[0])):
        row = take(tail, STEP)
        detail = row["payload"]
        same(row, dict(sequence_id=sequence, pool_index=0, attack_index=index, step="save",
                       attack_context_id=context(sequence, index), payload=detail), "wrong saving throw step")
        require(detail["weapon_profile_id"] == profile and detail["allocation_group_id"] == group
                and detail["allocated_model_id"] == models[defender] and digest(detail["roll_state"]) == digest(state)
                and type(detail["unmodified_roll"]) is int and detail["unmodified_roll"] == state["current_total"]
                and type(detail["successful"]) is bool and type(detail["final_roll"]) is int
                and type(detail["target_number"]) is int and detail["target_number"] > 0
                and digest(detail["target_number"]) == digest(detail["option"]["characteristic_target_number"])
                and detail["save_kind"] == detail["option"]["save_kind"] in ("armour", "invulnerable")
                and sum(digest(o) == digest(detail["option"]) for o in detail["save_options"]) == 1, "wrong saving throw")
        one = detail["unmodified_roll"] == 1
        rule = detail["save_kind"] + "_save" if detail["successful"] else ("unmodified_1" if one else "failed")
        require(detail["resolution_rule"] == rule and not (one and detail["successful"]), "save rule contradicts Core outcome")
        damage_event = tail[0]
        applied = take(tail, STEP)
        outcome = applied["payload"]
        same(applied, dict(row, step="damage", payload=outcome), "damage on the wrong attack")
        throw = {k: detail[k] for k in ("final_roll", "option", "resolution_rule", "roll_state", "save_kind",
                                        "successful", "target_number", "unmodified_roll")}
        require(outcome["weapon_profile_id"] == profile, "wrong damage profile")
        same(outcome["saving_throw"], throw, "damage on the wrong save")
        application = outcome["damage_application"]
        if detail["successful"]:
            require(application is None and outcome["feel_no_pain"] is None, "damage on a successful save")
        else:
            remaining = damage.check_damage(application, defender, remaining, "normal")
            amount = application["requested_damage"]
            same(outcome["feel_no_pain"], dict(ignored_wounds=0, requested_wounds=amount, remaining_wounds=amount,
                                                rolls=[], source=None), "unexpected mitigation")
        evidence.append((index, state["original_result"]["total"], dict(throw, roll_state=None), application))
        if not remaining:
            return remaining, damage_event
    return remaining, None


def activation(actor, request, result):
    return dict(request_id=request, result_id=result, battle_round=1, player_id=actor,
                unit_instance_id=units[actor], ordering_band=BAND[actor], eligibility_reasons=REASONS[actor],
                fight_type="normal", interrupt_id=None)


def attacked(tail, game, actor, sequence):
    phase = dict(game_id=game, battle_round=1, phase="fight")
    same(take(tail, "attack_sequence_models_attacked"),
         dict(phase, active_player_id=B, attack_phase="fight", attacking_unit_instance_id=units[actor],
              model_instance_ids=[models[actor]], sequence_id=sequence), "wrong attacking model")


def completed(tail, actor, sequence):
    same(take(tail, "attack_sequence_completed"),
         dict(sequence_id=sequence, attacker_player_id=actor, attacking_unit_instance_id=units[actor]), "wrong attacker")


def finish_activation(tail, game, actor, sequence, selection=None):
    phase = dict(game_id=game, battle_round=1, phase="fight")
    done = take(tail, "melee_attack_sequence_completed")
    if selection is None:
        selected = done["activation_selection"]
        require(selected["request_id"].strip() and selected["result_id"].strip(), "missing B activation")
        selection = activation(actor, selected["request_id"], selected["result_id"])
    end = dict(phase, activation_selection=selection)
    same(done, dict(end, phase_body_status="melee_attack_sequence_completed"), "wrong completed melee selection")
    same(take(tail, "fight_selection_completed"),
         dict(end, phase_body_status="fight_selection_completed", has_fought=True, attack_sequence_id=sequence),
         "wrong selection completion")
    same(take(tail, "unit_has_fought"), dict(end, phase_body_status="unit_fought", attack_sequence_id=sequence),
         "wrong fought unit")
    same(take(tail, "fight_activation_completed"), selection, "wrong activation completion")


def finished(tail, game, actor, sequence, selection=None):
    attacked(tail, game, actor, sequence)
    completed(tail, actor, sequence)
    finish_activation(tail, game, actor, sequence, selection)


def check_casualty(tail, game, defender, lethal, view, req):
    # A real casualty precludes this proof. Require matching terminal damage, removal and next request.
    step = lethal["payload"]
    deferred = take(tail, "attack_model_destruction_deferred")
    removal, = (e["payload"] for e in tail if e["event_type"] == "model_destroyed")
    pile.impact.check_phase(removal, game, "fight")
    notice, = (e["payload"] for e in tail if e["event_type"] == "decision_requested")
    same(notice, roll.decision_fields(req), "wrong next action after destruction")
    require(not any(e["event_type"] in ("decision_recorded", "command_points_spent", "stratagem_used") for e in tail)
            and all(p["sequence_id"] == step["sequence_id"] and p["attack_context_id"] == step["attack_context_id"]
                    and p["model_instance_id"] == models[defender] and p["target_unit_instance_id"] == units[defender]
                    and p["damage_event_id"] == lethal["event_id"] for p in (deferred, removal))
            and removal["destroying_player_id"] == OTHER[defender]
            and removal["removal_record"]["source_event_id"] == lethal["event_id"]
            and damage.display(view)[defender][1] == 0, "unconfirmed casualty")


def fighter(issued, game):
    turn = dict(game_id=game, battle_round=1, phase="fight", active_player_id=B, player_id=A, ordering_band=BAND[A])
    eligibility = dict(player_id=A, unit_instance_id=units[A], battle_round=1, ordering_band=BAND[A],
                       closest_enemy_distance_inches=0.25, eligibility_reasons=REASONS[A],
                       more_than_pass_distance_from_all_enemies=False)
    steps = [dict(step=name, status=status) for name, status in zip(
        ("start", "pile_in", "fight", "consolidate", "end"), ("complete", "complete", "active", "pending", "pending"))]
    option, = issued["options"]
    require(option["option_id"].strip() and issued["request_id"].strip(), "missing activation IDs")
    value = dict(turn, submission_kind=ACTIVATE, fight_type="normal", unit_instance_id=units[A],
                 eligibility_context=eligibility)
    expected = dict(actor_id=A, request_id=issued["request_id"], decision_type=ACTIVATE,
                    options=[dict(label=units[A] + " normal", option_id=option["option_id"], payload=value)],
                    payload=dict(turn, eligible_contexts=[eligibility], eligible_pass_available=False, step_states=steps))
    same(issued, expected, "wrong Remaining Combats activation")
    return option, dict(turn, request_id=issued["request_id"], phase_body_status="fight_activation_required",
                        eligible_unit_ids=[units[A]], eligible_pass_available=False)


def opening(tail, view, request):
    asked = take(tail, "decision_requested")
    option, expected = fighter(asked, view["game_id"])
    same(asked, roll.decision_fields(request), "activation differs from projection")
    same(take(tail, "fight_activation_selection_requested"), expected, "wrong activation opening")
    ui = request["interaction"]
    limits = ui["constraints"]
    require(not tail and request["is_parameterized"] is False and ui["interaction_kind"] == "entity_selection"
            and ui["submission_kind"] == "finite" and ui["required_inputs"] == ["selected_entities"]
            and ui["selected_entity_ids"] == [] and limits["candidate_option_ids"] == [option["option_id"]]
            and limits["entity_kinds"] == ["unit"] and type(limits["minimum_selections"]) is int
            and type(limits["maximum_selections"]) is int and limits["minimum_selections"] == limits["maximum_selections"] == 1,
            "wrong fighter interaction or extra events")


def first_hit(session, baseline, capture):
    for viewer in OTHER:
        before = baseline[viewer]
        row, view, request = snapshot(session, viewer)
        require(view["battle_round"] == 1 and before["cost"] == 1 and all(row[k] == before[k]
                for k in ("revision", "request", "decision", "rows", "ledgers")), "stale first hit")
        prepared, dice = capture[viewer]
        same(prepared, request, "changed first hit window")
        require(len(dice) == 7 and all(row["health"][p][1] > 0 for p in OTHER), "wrong starting vehicles or dice")
        melee.check_offer(roll.decision_fields(request), view["game_id"], request, dice[0])
        baseline[viewer] = dict(row, summary=before["summary"], strike=before["strike"])
    compare_views(baseline, {p: [e["payload"]["total"] for e in capture[p][1]] for p in OTHER})


def after_hit(events, before, row, view, req, dice):
    game = view["game_id"]
    tail = history(events, before, row)
    state = paid(tail, game, before, roll.ledger_map(view), B, HIT, dice[0])
    require(row["health"] == before["health"] and row["rows"] == before["rows"], "damage before saving throws")
    first = tail[0]["payload"]
    sequence, profile = first["sequence_id"], first["payload"]["weapon_profile_id"]
    require(sequence.strip() and profile.endswith(":strike") and digest([sequence, profile]) == before["strike"],
            "wrong original Strike")
    seen = {state["rerolls"][0]["replacement_result"]["roll_id"]}
    batch_copy = dice.copy()
    hits = batch(batch_copy, HIT, B, sequence, profile, range(7), seen)
    require(not batch_copy, "extra hit die")
    evidence = []
    dice, group = attacks(tail, B, sequence, profile, hits, seen, evidence, state)
    if not dice:
        finished(tail, game, B, sequence)
        opening(tail, view, req)
        return None, evidence
    asked = take(tail, "decision_requested")
    require(not tail, "unexpected action before the first save")
    melee.check_offer(asked, game, req, dice[0][1], actor=A, roll_type=SAVE)
    evidence.append([e["payload"]["total"] for _, e in dice])
    return (sequence, profile, dice, group, seen), evidence


def after_save(events, before, row, view, req, batch_info):
    sequence, profile, dice, group, seen = batch_info
    game = view["game_id"]
    tail = history(events, before, row)
    state = paid(tail, game, before, roll.ledger_map(view), A, SAVE, dice[0][1])
    require(state["rerolls"][0]["replacement_result"]["roll_id"] not in seen, "reused save replacement")
    evidence = []
    remaining, lethal = saves(tail, A, sequence, profile, dice, group, before["health"][A][1], evidence, state)
    if lethal:
        check_casualty(tail, game, A, lethal, view, req)
        return None, evidence
    require(row["rows"] == before["rows"] and row["health"] == {**before["health"], A: [before["health"][A][0], remaining]},
            "A's surviving model or wounds disagree with the paid save")
    finished(tail, game, B, sequence)
    opening(tail, view, req)
    return True, evidence


def pay(saved, actor, pending, inputs, check, unavailable):
    session, baseline = saved["session_id"], saved["baseline"]
    damage.submit(session, actor, baseline[actor], pending[actor], melee.USE)
    evidence, views = {}, {}
    for p in OTHER:
        before = baseline[p]
        row, view, req = snapshot(session, p)
        require(view["battle_round"] == 1 and row["objectives"] == before["objectives"], "unexpected phase or objectives")
        events = pile.multi.viewer_events(session, p, before, row, view)
        inputs[p], evidence[p] = check(events, before, row, view, req, inputs[p])
        baseline[p] = dict(row, summary=before["summary"])
        pending[p], views[p] = req, view
    compare_views(baseline, evidence)
    require((inputs[A] is None) == (inputs[B] is None), "inconsistent opportunity")
    if inputs[A] is None:
        raise SystemExit("UNTESTED — " + unavailable)
    return views


def prepare_first_save():
    capture = {}
    saved = hit.prepare(capture=capture, decline_terror=True)
    session, baseline = saved["session_id"], saved["baseline"]
    first_hit(session, baseline, capture)
    pending = {p: capture[p][0] for p in OTHER}
    inputs = {p: capture[p][1] for p in OTHER}
    views = pay(saved, B, pending, inputs, after_hit, "no save opportunity")
    return saved, pending, inputs, views


def prepare():
    saved, pending, inputs, _ = prepare_first_save()
    pay(saved, A, pending, inputs, after_save, "A did not survive")
    return saved


def declaration(issued, game, selection):
    proposal = issued["payload"]["proposal_request"]
    weapons = proposal["available_weapons"]
    key = issued["request_id"]
    expected = dict(request_id=key, game_id=game, phase="fight", battle_round=1, actor_id=A, active_player_id=B,
                    decision_type=MELEE, proposal_kind="melee_declaration", unit_instance_id=units[A],
                    source_decision_request_id=selection["request_id"], source_decision_result_id=selection["result_id"],
                    target_unit_instance_ids=[units[B]], available_weapons=weapons,
                    ruleset_descriptor_hash=proposal["ruleset_descriptor_hash"])
    option = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(issued, dict(actor_id=A, decision_type=MELEE, request_id=key, options=[option],
                      payload=dict(proposal_request=expected, nested_interaction_requests=[])), "wrong declaration source")
    require(re.fullmatch(r"[0-9a-f]{64}", proposal["ruleset_descriptor_hash"]) and len(weapons) == 2
            and len({(w["wargear_id"], w["weapon_instance_id"]) for w in weapons}) == 1, "wrong ruleset or weapon")
    profiles = {w["weapon_profile_id"].rpartition(":")[-1]: w for w in weapons}
    require(set(profiles) == {"strike", "sweep"}, "missing Strike or Sweep")
    source = weapons[0]["weapon_ability_selection_context"]["source_request_id"]
    require(distinct([key, source, selection["request_id"], selection["result_id"]]), "ambiguous activation source")
    for name, base, effective in (("strike", 6, 7), ("sweep", 18, 19)):
        weapon = profiles[name]
        scope = weapon["weapon_ability_selection_context"]
        target, = scope["target_profiles"]
        raw, applied = weapon["weapon_profile"], target["weapon_profile"]
        require(len(weapon) == 11 and len(scope) == 3 and len(target) == 2
                and weapon["model_instance_id"] == models[A] and weapon["wargear_id"].strip()
                and scope["weapon_instance_id"] == weapon["weapon_instance_id"] and weapon["weapon_instance_id"].strip()
                and scope["source_request_id"] == source and weapon["is_extra_attacks"] is False
                and weapon["required_weapon_ability_selections"] == [] and target["target_unit_instance_id"] == units[B]
                and weapon["engaged_target_unit_instance_ids"] == [units[B]]
                and weapon["weapon_profile_id"].endswith(":" + name), "wrong melee binding")
        for detail in (raw, applied):
            require(detail["profile_id"] == weapon["weapon_profile_id"] and detail["name"] == "Great cleaver of Khorne - " + name
                    and detail["range_profile"]["kind"] == "melee" and detail["range_profile"]["distance_inches"] is None
                    and detail["abilities"] == detail["keywords"] == [] and detail["attack_profile"]["dice_expression"] is None,
                    "wrong melee profile")
        same([raw["attack_profile"]["fixed_attacks"], applied["attack_profile"]["source_fixed_value"],
              applied["attack_profile"]["fixed_attacks"], weapon["fixed_attacks"], weapon["maximum_declared_targets"]],
             [base, base, effective, effective, effective], "wrong attack limits")
    strike = profiles["strike"]
    row = {k: strike[k] for k in ("weapon_instance_id", "weapon_profile_id", "wargear_id")}
    row.update(attacker_model_instance_id=models[A], selected_weapon_ability_ids=[],
               target_allocations=[dict(target_unit_instance_id=units[B], attacks=strike["fixed_attacks"])])
    return dict(player_id=A, proposal_request_id=key, unit_instance_id=units[A], proposal_kind="melee_declaration",
                battle_round=1, source_decision_request_id=selection["request_id"],
                source_decision_result_id=selection["result_id"], declarations=[row])


def automatic(tail, kind, game, sequence, strike):
    issued = take(tail, "decision_requested")
    record = take(tail, "decision_recorded")
    checked = take(tail, "attack_sequence_auto_selection_recorded")
    same(issued, record["request"], "wrong automatic decision")
    option, = issued["options"]
    key = option["option_id"]
    require(key.strip() and issued["decision_type"] == kind, "unexpected automatic choice")
    scope = dict(game_id=game, phase="fight", battle_round=1, sequence_id=sequence, submission_kind=kind,
                 attacker_player_id=A, attacking_unit_instance_id=units[A])
    payload = dict(submission_kind=kind, sequence_id=sequence, target_unit_instance_id=units[B])
    if kind == melee.TARGET:
        scope.update(target_unit_instance_ids=[units[B]])
    else:
        scope.update(group_ids=[key], target_unit_instance_id=units[B])
        group = option["payload"]["gathered_group"]
        signature = group["signature"]
        payload.update(gathered_group=group)
        contribution = {k: strike[k] for k in ("attacker_model_instance_id", "weapon_instance_id", "weapon_profile_id", "wargear_id")}
        count = strike["target_allocations"][0]["attacks"]
        contribution.update(pool_index=0, attacks=count, target_unit_instance_id=units[B],
                            firing_deck_source_model_instance_id=None, firing_deck_source_unit_instance_id=None)
        require(group["group_id"] == key and group["target_unit_instance_id"] == units[B]
                and signature["attacker_model_instance_id"] == models[A] and signature["targeting_rule_ids"] == ["fight_phase_melee"]
                and signature["target_in_range_model_ids"] == signature["target_visible_model_ids"] == [models[B]],
                "wrong automatic group")
        same([group["total_attacks"], group["contributions"], group["pool_indices"]], [count, [contribution], [0]],
             "wrong group weapon or count")
    same(issued["payload"], scope, "wrong automatic target")
    same(option["payload"], payload, "wrong automatic selection")
    choose(record, A, key, payload)
    same(checked, dict(request_id=issued["request_id"], decision_type=kind, selected_option_id=key,
                       result_id=record["result"]["result_id"]), "missing automatic decision confirmation")


def strike_selection(tail, game):
    record = take(tail, "decision_recorded")
    option, _ = fighter(record["request"], game)
    choose(record, A, option["option_id"], option["payload"])
    selection = activation(A, record["request"]["request_id"], record["result"]["result_id"])
    scope = dict(game_id=game, battle_round=1, phase="fight")
    same(take(tail, "fight_activation_selected"),
         dict(scope, phase_body_status="fight_activation_recorded", activation_selection=selection), "wrong selection")
    issued = take(tail, "decision_requested")
    answer = declaration(issued, game, selection)
    same(take(tail, "melee_declaration_requested"),
         dict(scope, activation_selection=selection, available_weapon_count=2, target_unit_instance_ids=[units[B]],
              request_id=issued["request_id"], phase_body_status="melee_declaration_required"), "wrong melee opening")
    record = take(tail, "decision_recorded")
    same(record["request"], issued, "wrong recorded melee request")
    choose(record, A, pile.SUBMIT, answer)
    accepted = take(tail, "melee_declaration_accepted")
    sequence = accepted["attack_sequence_id"]
    require(sequence.strip(), "missing attack sequence")
    same(accepted, dict(scope, proposal_request=issued["payload"]["proposal_request"], proposal=answer,
                        result_id=record["result"]["result_id"], request_id=issued["request_id"],
                        attack_sequence_id=sequence, one_shot_weapon_use_records=[], phase_body_status="melee_declaration_accepted"),
         "wrong accepted declaration")
    strike, = answer["declarations"]
    for kind in (melee.TARGET, melee.GROUP):
        automatic(tail, kind, game, sequence, strike)
    return selection, sequence, strike


def stay(tail, game, actor, objectives):
    asked = take(tail, "decision_requested")
    opened = take(tail, "fight_movement_requested")
    record = take(tail, "decision_recorded")
    completed = take(tail, "fight_movement_completed")
    same(record["request"], asked, "different recorded movement")
    proposal = asked["payload"]["proposal_request"]
    key = asked["request_id"]
    markers = proposal["context"]["objective_markers"]
    consolidate.check_markers(markers, objectives)
    context = dict(eligible_unit_ids=[units[actor]], fight_movement_step="consolidate",
                   legal_consolidation_modes=["ongoing"], maximum_distance_inches=3.0,
                   movement_mode="consolidate", objective_markers=markers)
    source = proposal["source_decision_request_id"], proposal["source_decision_result_id"]
    common = dict(game_id=game, battle_round=1, phase="fight", request_id=key,
                  proposal_kind="consolidate", unit_instance_id=units[actor])
    require(distinct([key, *source]) and re.fullmatch(r"[a-f0-9]{64}", proposal["spatial_context_hash"]),
            "wrong movement source")
    expected = dict(common, actor_id=actor, decision_type=MOVE, placement_kinds=[], movement_phase_action="consolidate",
                    spatial_context_hash=proposal["spatial_context_hash"], context=dict(context, active_player_id=B),
                    source_decision_request_id=source[0], source_decision_result_id=source[1])
    option = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    same(asked, dict(actor_id=actor, request_id=key, decision_type=MOVE, options=[option],
                     payload=dict(proposal_request=expected)), "wrong Ongoing Consolidation request")
    same(opened, dict(common, player_id=actor, phase_body_status="fight_consolidate_required", context=context),
         "wrong Consolidate opening")
    choose(record, actor, pile.SUBMIT, dict(proposal_request_id=key, proposal_kind="consolidate",
                                          movement_phase_action="consolidate", movement_mode="consolidate",
                                          unit_instance_id=units[actor]))
    unit = dict(army_id=pile.rect.ARMIES[actor], player_id=actor, unit_instance_id=units[actor])
    model = dict(unit, model_instance_id=models[actor], pose=pile.pose(POSES[actor]))
    enemy = [units[OTHER[actor]]]
    endpoint = dict(target_unit_instance_ids=[], objective_id=None, moved_model_instance_ids=[],
                    engaged_before_unit_ids=enemy, engaged_after_unit_ids=enemy)
    resolution = dict(movement_mode="consolidate", movement_phase_action="consolidate", maximum_distance_inches=3.0,
                      endpoint_witness=endpoint, path_validation_results=[], terrain_path_legality_results=[],
                      coherency_result=None, rollback_record=None)
    exact = dict(common, active_player_id=B, phase_body_status="fight_movement_completed", proposal_request_id=key,
                 result_id=record["result"]["result_id"], target_authority_witness=[],
                 transition_batch=dict(displacements=[], placements=[], removals=[]), resolution=resolution,
                 movement_endpoint_placement=dict(unit, model_placements=[model]))
    require(type(completed["battle_round"]) is int and pile.matches_path(completed, exact),
            "wrong Stay result, targets, movement or pose")


def check_phase_step(payload, game, kind, active):
    pile.impact.check_phase(payload, game, "fight")
    state = payload["fight_phase_state"]
    names = ("start", "pile_in", "fight", "consolidate", "end")
    steps = [dict(step=name, status="complete" if i < active else "active" if i == active else "pending")
             for i, name in enumerate(names)]
    movement = dict(step="consolidate", completed_player_ids=[] if active == 3 else [A, B],
                    completed_unit_ids=[] if active == 3 else [units[A], units[B]], next_player_id=B)
    require(payload["phase_body_status"] == kind and state["current_step"] == names[min(active, 4)]
            and state["phase_complete"] is (active == 5) and state["step_states"] == steps
            and state["active_player_id"] == B and type(state["battle_round"]) is int and state["battle_round"] == 1
            and state["active_activation"] is None and state["attack_sequence"] is None
            and state["consolidate_state"] == movement, "wrong Fight step or movement state")


def next_round(tail, viewer, game, request):
    kinds = consolidate.KINDS[2:]
    if viewer == B:
        kinds.insert(7, consolidate.CHECKPOINT)
    require([e["event_type"] for e in tail] == kinds, "extra command or missing phase boundary")
    payloads = [None, None] + [e["payload"] for e in tail]
    if viewer == B:
        commit = payloads.pop(9)
        checkpoint = commit["checkpoint"]
        pile.impact.check_phase(checkpoint, game, "fight")
        require(commit["scoring_player_id"] == checkpoint["player_id"] == B
                and commit["objective_control_record_id"] in payloads[7]["record_ids"], "wrong scoring checkpoint")
    check_phase_step(payloads[2], game, "consolidate_step_completed", 4)
    check_phase_step(payloads[5], game, "fight_phase_complete", 5)
    consolidate.check_windows(payloads, game)
    for boundary in (payloads[3], payloads[7]):
        require(boundary["game_id"] == game and boundary["phase"] == "fight" and boundary["source_rule_id"].strip()
                and type(boundary["battle_round"]) is int and boundary["battle_round"] == 1
                and len(boundary["record_ids"]) == 1 and boundary["record_ids"][0].strip(), "wrong scoring boundary")
    start, completed = payloads[12:14]
    require(payloads[3]["record_ids"] != payloads[7]["record_ids"] and start["game_id"] == game
            and start["active_player_id"] == A and type(start["battle_round"]) is int and start["battle_round"] == 2,
            "wrong round start")
    same(completed, dict(game_id=game, active_player_id=A, battle_round=2, next_phase="command",
                         completed_phase="fight", phase_body_status="fight_phase_complete"), "wrong turn transition")
    die, asked, notice = payloads[-3:]
    same(asked, roll.decision_fields(request), "wrong next decision")
    same(notice, dict(request_id=asked["request_id"], actor_id=A, game_id=game,
                      battle_round=2, decision_type=consolidate.NEXT), "wrong next notice")
    payload, ui = asked["payload"], request["interaction"]
    ids = [o["option_id"] for o in asked["options"]]
    require(asked["actor_id"] == A and asked["decision_type"] == consolidate.NEXT and request["is_parameterized"] is False
            and ui["interaction_kind"] == "opportunity_window" and ui["submission_kind"] == "finite"
            and ui["constraints"]["candidate_option_ids"] == ids and distinct(ids) and pile.rect.CHOICES[consolidate.NEXT] in ids
            and payload["game_id"] == game and type(payload["battle_round"]) is int and payload["battle_round"] == 2
            and payload["phase"] == "command" and payload["effect_kind"] == consolidate.BLESSINGS
            and payload["target_unit_instance_ids"] == [units[A]] and payload["idol_source_model_ids"] == [models[A]],
            "wrong A Blessings offer")
    values = die["values"]
    spec = dict(actor_id=A, roll_type=consolidate.BLESSINGS, reason="Blessings of Khorne roll", reroll_forbidden_rule_ids=[],
                expression=dict(quantity=len(values), sides=6, modifier=0))
    require(die["roll_id"].strip() and die["source"] == "rng" and digest(die["spec"]) == digest(spec)
            and values and all(type(v) is int and 1 <= v <= 6 for v in values) and type(die["total"]) is int
            and die["total"] == sum(values) and digest(payload["roll_state"]) == digest(roll_state(dict(payload=die)))
            and digest(payload["dice_values"]) == digest(values), "wrong round two dice")
    for option in asked["options"]:
        data = option["payload"]
        require(data["player_id"] == A and all(digest(data[k]) == digest(payload[k]) for k in (
            "battle_round", "dice_values", "hook_id", "effect_kind", "faction_id", "source_rule_id",
            "bloodshed_points_spent")), "wrong Blessings choice")
    return digest([dict(payload, roll_state=None), asked["options"]])


def check_events(events, before, row, view, request, viewer):
    game = view["game_id"]
    tail = history(events, before, row)
    require(row["objectives"] == before["objectives"] and row["ledgers"] == before["ledgers"],
            "CP or objectives changed during the return activation")
    selection, sequence, strike = strike_selection(tail, game)
    profile = strike["weapon_profile_id"]
    count = strike["target_allocations"][0]["attacks"]
    seen, evidence = set(), []
    hits = batch(tail, HIT, A, sequence, profile, range(count), seen)
    dice, group = attacks(tail, A, sequence, profile, hits, seen, evidence)
    left, lethal = saves(tail, B, sequence, profile, dice, group, before["health"][B][1], evidence)
    if lethal:
        check_casualty(tail, game, B, lethal, view, request)
        return None, evidence
    require(view["battle_round"] == 2 and row["rows"] == before["rows"] and row["health"] == {
        **before["health"], B: [before["health"][B][0], left]}, "unexpected death, wound count, pose or phase")
    finished(tail, game, A, sequence, selection)
    check_phase_step(take(tail, "fight_step_completed"), game, "fight_step_completed", 3)
    for actor in (B, A):
        stay(tail, game, actor, view["battlefield_view"]["authoritative"]["objectives_by_id"])
    return next_round(tail, viewer, game, request), evidence


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[0-9a-f]{32}", session) and set(baseline) == {A, B}, "invalid session")
    rows, results = {}, {}
    for viewer in OTHER:
        before = baseline[viewer]
        require(type(before["revision"]) is int and before["revision"] >= 0 and before["request"].strip()
                and before["cursor"].strip() and all(re.fullmatch(r"[a-f0-9]{64}", before[k])
                                                    for k in ("decision", "rows", "objectives", "ledgers"))
                and set(before["health"]) == {A, B} and all(type(top) is int and type(left) is int and 0 < left <= top
                                                           for top, left in before["health"].values()), "invalid receipt")
        row, view, request = snapshot(session, viewer)
        require(row["revision"] > before["revision"], "no new public history")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        results[viewer] = check_events(events, before, row, view, request, viewer)
        rows[viewer] = row
    compare_views(baseline, results)
    compare_views(rows, results)
    if results[A][0] is None:
        raise SystemExit("UNTESTED — B did not survive the return Strike")
    return {p: rows[A]["health"][p][1] for p in OTHER}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5return-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private return Fight receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        remaining = verify(json.loads(path.read_bytes()))
        print("PASS — A was offered 7 Strike or 19 Sweep attacks and declared all 7 Strike attacks. "
              f"Both stayed. A has {remaining[A]} wounds and B has {remaining[B]}. Round 2 Command awaits A's Blessings.")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    private = json.dumps(saved)
    require(len(private.encode("utf-8")) <= 8192, "oversized receipt")
    with path.open("x", encoding="utf-8") as stream:
        stream.write(private)
    health = saved["baseline"][A]["health"]
    print(f"Prepared A's Remaining Combats activation after two Command Re-rolls. "
          f"A has {health[A][1]} wounds and B has {health[B][1]}.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 return Fight failed — {type(error).__name__}") from None
