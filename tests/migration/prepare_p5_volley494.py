"""Normal Scout volley on dedicated Core 49.4.0 at 127.0.0.1:19159.

--prepare stops at A's two issued rifle groups. In Unreal select (1, 39),
keep all dice and answer only issued Scout allocations for B. Prefer
(1, 13.4), then (2.8, 15.2). Leave B's Movement selection unanswered.
--verify only reads both player histories. Keep the absolute private
.local/p5normalvolley494-<32 lowercase hex>.json receipt. Never retry.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import deque
from pathlib import Path
from types import SimpleNamespace

second = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_second_hit494.py"))))
order, squad, core, ow, digest = second.order, second.squad, second.core, second.ow, second.digest
take, DECLINE, SAVE = second.take, second.armour.DECLINE, second.armour.ROLL
A, B = PLAYERS = order.PLAYERS
UNIT, TARGET = squad.UNIT, squad.TARGET
ALLOCATE = "select_damage_allocation_model"
PREFIX = "p5normalvolley494-"
VARIABLE = "WH_P5NORMALVOLLEY494_DISPOSABLE_SESSION"
STEP = "attack_sequence_step"
CONTROL_SOURCE = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Normal volley failed - {reason}")


def same(actual, expected, reason):
    require(digest(actual) == digest(expected), reason)


def inventory(ids, expected):
    return isinstance(ids, list) and len(ids) == len(set(ids)) and set(ids) == set(expected)


def health(view, positions, wounds):
    for player, unit in ((A, UNIT), (B, TARGET)):
        for model in positions[player]:
            item = view["model_display_by_id"][model]
            require(item["visible_status"] == "visible" and item["model_instance_id"] == model
                    and item["unit_instance_id"] == unit, "wrong Scout display")
            same([item["starting_wounds"], item["wounds_remaining"]], [2, wounds[model] if player == B else 2],
                 "wrong visible Scout wounds")


def prepare():
    # Reuse the checked Normal declaration and its pre-declaration cursor.
    # No group, die or model choice is submitted here.
    saved = order.prepare()
    session = saved["session_id"]
    for viewer in PLAYERS:
        old = saved["baseline"][viewer]
        row, view = squad.snapshot(session, viewer, old)
        events = ow.multi.viewer_events(session, viewer, old, row, view)
        require(digest(events) == old["declaration"], "changed group choice")
        positions = order.use.board(view, moved=True)
        health(view, positions, dict.fromkeys(positions[B], 2))
    return saved


def opening_board(view, events, old):
    # Compare with the same viewer's opening digest. The removal event
    # retains the last placement of a casualty whose current pose is null.
    rows = view["battlefield_view"]["authoritative"]["models_by_id"].copy()
    for event in events:
        if event["event_type"] != "model_destroyed":
            continue
        removed = event["payload"]
        model, placed = removed["model_instance_id"], removed["destroyed_model_placement"]
        row, pose = rows[model], placed["pose"]
        require(row["state"] == "destroyed" and row["pose"] is None and row["owner_player_id"] == B
                and placed["model_instance_id"] == model and placed["player_id"] == B
                and placed["unit_instance_id"] == TARGET, "wrong or repeated casualty")
        point = {axis + "_inches": pose["position"][axis] for axis in "xyz"}
        rows[model] = dict(row, state="placed", pose=dict(position=point, facing_degrees=pose["facing"]["degrees"]))
    require(digest(rows) == old["models"], "changed board or unexplained casualty")
    return dict(battlefield_view=dict(authoritative=dict(models_by_id=rows)))


def selection(queue, issued, actor, kind, allowed):
    record = take(queue, "decision_recorded")["payload"]
    result = record["result"]
    selected = result["selected_option_id"]
    require(issued["actor_id"] == actor and issued["decision_type"] == kind and selected in allowed,
            "wrong actor or choice")
    option, = (o for o in issued["options"] if o["option_id"] == selected)
    expected = dict(actor_id=actor, decision_type=kind, request_id=issued["request_id"],
                    result_id=result["result_id"], selected_option_id=selected, payload=option["payload"])
    same(record, dict(record_id=record["record_id"], request=issued, result=expected), "unissued or changed result")
    return result


def keep(queue, event, turn, actor):
    asked = take(queue, "decision_requested")
    issued, die = asked["payload"], event["payload"]
    result = selection(queue, issued, actor, "use_stratagem", [DECLINE])
    payload = issued["payload"]
    window, key = payload["opportunity_window"], payload["opportunity_window_id"]
    roll = die["spec"]["roll_type"]
    state = dict(original_result=die, current_total=die["total"], current_values=die["values"],
                 rerolls=[], result_override=None)
    target = dict(roll_type=roll, roll_id=die["roll_id"], affected_unit_instance_id=TARGET if actor == B else UNIT)
    scope = dict(turn, player_id=actor, timing_window_id=key, trigger_kind="after_dice_roll")
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    same(payload["stratagem_context"], dict(scope, trigger_payload=trigger), "wrong player or original die")
    timing = window["timing_window"]
    descriptor = dict(descriptor_id=timing["descriptor"]["descriptor_id"], trigger_kind="after_dice_roll",
                      source_rule_id=second.armour.RULE, phase="shooting", source_step=roll, metadata=target)
    same(timing, dict(turn, window_id=key, trigger_event_id=event["event_id"], descriptor=descriptor),
         "wrong roll timing")
    options = {o["option_id"]: o["payload"] for o in issued["options"]}
    actions = {a["action_id"]: a for a in window["legal_actions"]}
    # The window retains A's turn even when the defender controls a save.
    require(payload["finite"] is True and payload["submission_family"] == "opportunity_window"
            and key == window["window_id"] and window["acting_player_id"] == turn["active_player_id"]
            and window["default_action_id"] == DECLINE and window["anchor_event_ids"] == [event["event_id"]]
            and window["eligible_player_ids"] == window["priority_order"] == [actor]
            and len(actions) == len(window["legal_actions"]) == len(issued["options"]) == 2
            and options.keys() == actions.keys(), "wrong Command Re-roll offer")
    use_id, = (key for key in options if key != DECLINE)
    skip = dict(action_id=DECLINE, label="Decline Command Re-roll", controller_id=None, action_kind="pass",
                source_id="core:pass", batching_mode="none", target_ids=[], target_spec=None, cost=[], payload={"pass": True})
    same(actions[DECLINE], skip, "unexpected pass action or price")
    use = dict(action_id=use_id, label="Command Re-roll", controller_id=actor, action_kind="reroll",
               source_id=second.armour.RULE, batching_mode="one_of", target_ids=[target["affected_unit_instance_id"]],
               target_spec=target, cost=[dict(resource="cp", amount=1)],
               payload=dict(stratagem_id="command-reroll", option_id=use_id, roll_state=state))
    same(actions[use_id], use, "unrelated re-roll action")
    same(window["metadata"], dict(phase="shooting", roll_type=roll, roll_id=die["roll_id"]), "wrong roll metadata")
    binding = dict(target_kind="friendly_unit", target_player_id=actor,
                   target_unit_instance_id=target["affected_unit_instance_id"])
    require(use_id.strip() and options[use_id]["submission_kind"] == "use_stratagem"
            and digest(options[use_id]["target_binding"]) == digest(binding)
            and digest(options[use_id]["context"]) == digest(payload["stratagem_context"]), "wrong re-roll binding")
    require(re.fullmatch(ow.SHA, window["state_hash"]) and re.fullmatch(ow.SHA, payload["legal_action_fingerprint"])
            and type(window["sequence_number"]) is int and window["sequence_number"] == asked["sequence_number"] - 1
            and type(window["revision"]) is int and window["revision"] == 1, "stale window")
    for key, option in options.items():
        expected = dict(submission_kind="opportunity_action", action=actions[key], window_id=window["window_id"],
                        sequence_number=window["sequence_number"], revision=1, state_hash=window["state_hash"],
                        legal_action_fingerprint=payload["legal_action_fingerprint"])
        same(option["opportunity_submission"], expected, "wrong issued action")
    same(result["payload"], dict(submission_kind=DECLINE,
                                 opportunity_submission=options[DECLINE]["opportunity_submission"]), "expected free decline")
    ids = {k: result[k] for k in ("request_id", "result_id", "decision_type")}
    same(take(queue, "stratagem_window_declined")["payload"], dict(scope, **ids), "unmatched decline")
    return state


def attack_step(queue, attack, kind):
    event = take(queue, STEP)
    row = event["payload"]
    same(row, dict(attack, step=kind, payload=row["payload"]), "wrong attack, pool or step")
    return event


def body(row):
    return row["payload"]["payload"]


def attack_rolls(queue, turn, shot, attacks, kind, facts):
    # Core rolls a batch, then publishes each result after that die's decision.
    dice = [take(queue, "dice_rolled") for _ in attacks]
    check_die = order.hit_roll if kind == "hit" else second.wound_die
    successes = []
    for attack, event in zip(attacks, dice, strict=True):
        face = check_die(event, attack["sequence_id"], shot, attack["attack_index"] + 1)
        state = keep(queue, event, turn, A)
        step = attack_step(queue, attack, kind)
        detail = body(step)
        require(detail["weapon_profile_id"] == shot["weapon_profile_id"] and detail["skipped"] is False
                and detail["is_psychic_attack"] is False and detail["selected_weapon_ability_ids"] == []
                and type(detail["critical"]) is type(detail["successful"]) is bool
                and type(detail["unmodified_roll"]) is int and detail["unmodified_roll"] == face
                and digest(detail["roll_state"]) == digest(state), "changed hit or wound roll")
        if kind == "hit":
            same(detail["generated_hits"], 1, "unexpected generated hits")
        if detail["critical"]:
            require(detail["successful"], "critical failure")
            same(take(queue, STEP)["payload"], dict(step["payload"], step="critical_" + kind), "wrong critical step")
        facts.append((kind, attack["attack_index"], face, detail["successful"], detail["critical"]))
        if detail["successful"]:
            successes.append(attack)
    return successes


def current_targets(context, wounds):
    alive = {model for model, remaining in wounds.items() if remaining}
    injured = {model for model, remaining in wounds.items() if remaining == 1}
    require(context["target_unit_instance_id"] == TARGET and inventory(context["alive_model_ids"], alive)
            and inventory(context["wounded_model_ids"], injured), "stale allocation context")
    return alive, injured


def recipient(queue, attack, shot, group, state, wounds):
    # The group describes the batch at roll time. Only the current legal
    # inventory and the recorded option identify a chosen model.
    alive = {m for m in group["model_ids"] if wounds[m]}
    injured = {m for m in alive if wounds[m] == 1}
    if injured:
        require(len(injured) == 1, "ambiguous forced model")
        return next(iter(injured)), False
    issued = take(queue, "decision_requested")["payload"]
    payload = issued["payload"]
    context, die = payload["attack_context"], payload["save_die"]
    current_targets(payload["allocation_context"], wounds)
    require(payload["selection_kind"] == "damage_allocation_model"
            and digest(payload["allocation_group"]) == digest(group)
            and inventory(payload["legal_model_ids"], alive) and len(alive) > 1
            and inventory([o["option_id"] for o in issued["options"]], alive), "wrong legal Scout inventory")
    expected = dict(attack, source_phase="shooting", attacker_player_id=A, defender_player_id=B,
                    attacking_unit_instance_id=UNIT, target_unit_instance_id=TARGET,
                    attacker_model_instance_id=shot["attacker_model_instance_id"],
                    weapon_profile_id=shot["weapon_profile_id"], weapon_instance_id=shot["weapon_instance_id"])
    same({k: context[k] for k in expected}, expected, "wrong allocation attack")
    same(die, dict(attack_context=context, roll_state=state, value=state["current_total"]), "wrong allocation die")
    for option in issued["options"]:
        same(option["payload"], dict(submission_kind=ALLOCATE, selected_model_id=option["option_id"]),
             "wrong model option")
    result = selection(queue, issued, B, ALLOCATE, alive)
    return result["selected_option_id"], True


def removal(queue, turn, attack, shot, model, event_id):
    removed = take(queue, "model_destroyed")["payload"]
    expected = dict(turn, sequence_id=attack["sequence_id"], attack_context_id=attack["attack_context_id"],
                    target_unit_instance_id=TARGET, model_instance_id=model, damage_event_id=event_id,
                    destroying_player_id=A, attacking_unit_instance_id=UNIT, damage_kind="normal",
                    attacking_model_instance_id=shot["attacker_model_instance_id"])
    same({k: removed[k] for k in expected}, expected, "wrong lethal attack or casualty")
    record = removed["removal_record"]
    require(record["source_step"] == "damage" and record["source_phase"] == "shooting"
            and record["source_event_id"] == event_id and record["model_instance_id"] == model
            and record["removal_kind"] == "destroyed" and removed["transition_batch"]["removals"] == [record],
            "unmatched removal")


def save_result(queue, turn, attack, shot, state, group, model, wounds):
    detail = body(attack_step(queue, attack, "save"))
    passed, option = detail["successful"], detail["option"]
    require(detail["allocated_model_id"] == model and detail["allocation_group_id"] == group["group_id"]
            and detail["weapon_profile_id"] == shot["weapon_profile_id"]
            and detail["save_kind"] == option["save_kind"] == "armour" and type(passed) is bool
            and detail["resolution_rule"] in (("armour_save",) if passed else ("failed", "unmodified_1"))
            and type(detail["final_roll"]) is type(detail["target_number"]) is int
            and digest(detail["target_number"]) == digest(option["characteristic_target_number"])
            and digest(detail["save_options"]) == digest([option])
            and digest(detail["roll_state"]) == digest(state)
            and digest(detail["unmodified_roll"]) == digest(state["current_total"]), "wrong save, model or die")
    throw = {k: detail[k] for k in ("save_kind", "target_number", "roll_state", "unmodified_roll",
                                     "final_roll", "successful", "resolution_rule", "option")}
    damage = attack_step(queue, attack, "damage")
    application = mitigation = None
    if not passed:
        before = wounds[model]
        application = dict(target_unit_instance_id=TARGET, model_instance_id=model, damage_kind="normal",
                           requested_damage=1, wounds_lost=1, excess_damage_lost=0, starting_wounds_remaining=before,
                           final_wounds_remaining=before - 1, destroyed=before == 1)
        mitigation = dict(requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[], source=None)
    same(body(damage), dict(weapon_profile_id=shot["weapon_profile_id"], saving_throw=throw,
                            damage_application=application, feel_no_pain=mitigation), "unmatched damage")
    if not passed:
        wounds[model] = body(damage)["damage_application"]["final_wounds_remaining"]
        if not wounds[model]:
            removal(queue, turn, attack, shot, model, damage["event_id"])
    return passed, detail["target_number"], detail["final_roll"], detail["resolution_rule"]


def saves(queue, turn, shot, attacks, batch, positions, wounds, facts):
    attack = dict(attacks[0], attack_index=0, attack_context_id=batch + ":grouped")
    allocation = body(attack_step(queue, attack, "allocate"))
    alive, injured = current_targets(allocation["allocation_context"], wounds)
    group = allocation["allocation_group"]
    require(allocation["forced"] is allocation["grouped_save_before_allocation"] is True
            and allocation["attack_context_ids"] == [a["attack_context_id"] for a in attacks]
            and group["group_id"].strip() and group["target_unit_instance_id"] == TARGET
            and inventory(group["model_ids"], alive) and inventory(group["wounded_model_ids"], injured)
            and allocation["allocation_order_group_ids"] == [group["group_id"]]
            and digest(allocation["allocation_groups"]) == digest([group]), "wrong allocation batch")
    dice = [take(queue, "dice_rolled") for _ in attacks]
    pending = []
    for attack, event in zip(attacks, dice, strict=True):
        die = event["payload"]
        face, spec = die["total"], die["spec"]
        reasons = {f"armour save for {model} from {attack['attack_context_id']}" for model in alive}
        require(type(face) is int and 1 <= face <= 6 and digest(die["values"]) == digest([face])
                and die["source"] == "rng" and spec["reason"] in reasons, "wrong armour die or attack")
        same(spec, dict(actor_id=B, roll_type=SAVE, reason=spec["reason"], reroll_forbidden_rule_ids=[],
                        expression=dict(quantity=1, sides=6, modifier=0)), "wrong saving throw")
        pending.append((attack, keep(queue, event, turn, B)))
    # Ties stay in attack order. A representative named in the roll need
    # not be the actual recipient of this save.
    for attack, state in sorted(pending, key=lambda item: item[1]["current_total"]):
        model, chosen = recipient(queue, attack, shot, group, state, wounds)
        outcome = save_result(queue, turn, attack, shot, state, group, model, wounds)
        facts.append(("save", attack["attack_index"], state["current_total"], positions[model], chosen, outcome))


def resolve(queue, turn, sequence, shot, positions, wounds):
    pool = shot["pool_index"]
    batch = f"{sequence}:pool-{pool + 1:03d}"
    attacks = [dict(sequence_id=sequence, pool_index=pool, attack_index=i,
                    attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in (0, 1)]
    facts = []
    hits = attack_rolls(queue, turn, shot, attacks, "hit", facts)
    successful = attack_rolls(queue, turn, shot, hits, "wound", facts)
    if successful:
        saves(queue, turn, shot, successful, batch, positions, wounds, facts)
    return facts


def points(view, old, gains, step):
    game = view["game_id"]
    same(step, dict(game_id=game, battle_round=1, phase="command", active_player_id=B, command_point_gains=gains),
         "wrong Command step")
    previous, ids = [], []
    ledgers = view["public_command_point_ledgers"]
    require(view["public_stratagem_use_records"] == [] and inventory([p["player_id"] for p in ledgers], PLAYERS)
            and inventory([p["player_id"] for p in gains], PLAYERS), "unexpected CP history")
    for ledger in ledgers:
        player, entries = ledger["player_id"], ledger["transactions"]
        ids.extend(tx["transaction_id"] for tx in entries)
        tx = entries[-1]
        source = dict(player_id=player, source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-b",
                      source_kind="command_phase_start", battle_round=1)
        same(tx, dict(source, amount=1, transaction_id=tx["transaction_id"], cap_exempt=True), "wrong CP transaction")
        gain, = (g for g in gains if g["player_id"] == player)
        same(gain, dict(source, requested_amount=1, applied_amount=1, status="applied", capped_reason=None,
                        transaction=tx), "wrong CP gain")
        same(ledger["command_points"], 2, "wrong CP balance")
        previous.append(dict(ledger, transactions=entries[:-1], command_points=1))
    vp = view["public_victory_point_ledgers"]
    require(all(key.strip() for key in ids) and len(ids) == len(set(ids)) and digest(previous) == old["ledgers"]
            and inventory([row["player_id"] for row in vp], PLAYERS) and digest(vp) == old["vp"],
            "changed opening ledgers or VP")


def fields(row, expected, reason):
    require(isinstance(row, dict) and expected.keys() <= row.keys(), reason)
    same({k: row[k] for k in expected}, expected, reason)


def empty_fight(queue, game, kind, step):
    row = take(queue, kind)["payload"]
    complete = kind == "fight_phase_completed"
    fields(row, dict(game_id=game, battle_round=1, phase="fight", active_player_id=A,
                     phase_body_status="fight_phase_complete" if complete else kind), "wrong Fight step")
    state = row.get("fight_phase_state")
    fields(state, dict(active_player_id=A, battle_round=1, current_step=step, phase_complete=complete,
                       active_activation=None, attack_sequence=None), "wrong Fight state")
    fields(state.get("fight_order_state"), dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[],
           selected_to_fight_unit_ids=[]), "unexpected Fight activation")
    for key in ("pile_in_state", "consolidate_state"):
        fields(state.get(key), dict(completed_unit_ids=[]), "unexpected Fight movement")


def command_phase(queue, view, old, wounds):
    turn = dict(game_id=view["game_id"], battle_round=1, phase="command", active_player_id=B)
    for kind in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        fields(take(queue, kind)["payload"], turn, "wrong Command start")
    gains = [take(queue, "command_points_gained")["payload"] for _ in PLAYERS]
    points(view, old, gains, take(queue, "command_step_started")["payload"])
    same(take(queue, "command_phase_scoring_hooks_resolved")["payload"],
         dict(turn, timing="command_step_after_cp_before_battle_shock"), "wrong Command scoring")
    # The inventory includes every living B unit, even when no test is due.
    count = sum(n > 0 for n in wounds.values())
    strength = dict(player_id=B, unit_instance_id=TARGET, starting_model_count=5, current_model_count=count,
                    single_model_starting_wounds=None, single_model_wounds_remaining=None,
                    is_below_starting_strength=count < 5, is_at_half_strength=False, is_below_half_strength=False)
    scouts = dict(unit_instance_id=TARGET, component_unit_instance_ids=[TARGET], is_battle_shocked=False,
                  eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
    same(take(queue, "battle_shock_step_snapshot_created")["payload"],
         dict(turn, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[scouts]),
         "wrong Battle-shock inventory")
    same(take(queue, "battle_shock_step_completed")["payload"], dict(turn, battle_shock_test_count=0,
         battle_shock_results=[], completed_battle_shock_test_request_ids=[]), "unexpected Battle-shock test")


def automatic_path(queue, scope, viewer):
    kinds = [e["event_type"] for e in queue]
    require(kinds[-2:] == ["movement_phase_entered", "decision_requested"] and "command_step_started" in kinds
            and len({(e["event_type"], digest(e["payload"])) for e in queue}) == len(queue),
            "unexpected event or choice after Shooting")
    index = kinds.index("command_step_started")
    require(kinds[index - 2:index] == ["command_points_gained"] * 2, "misplaced CP gain")

    # Mission evidence can be interleaved and checkpoints are private to their owner.
    control_ids = {}
    path = deque()
    for event in queue:
        kind, row = event["event_type"], event["payload"]
        if kind == "primary_turn_start_evidence_recorded":
            fields(row, dict(scope, active_player_id=B), "wrong turn-start evidence")
        elif kind in ("primary_scoring_commit_checkpoint_recorded", "primary_mission_boundary_checkpoint_recorded"):
            checkpoint = row
            if kind == "primary_scoring_commit_checkpoint_recorded":
                checkpoint = row.get("checkpoint")
                record = row.get("objective_control_record_id")
                require(row.get("scoring_player_id") == viewer and record in control_ids, "wrong scoring checkpoint")
                fields(checkpoint, dict(phase=control_ids[record]), "wrong scoring phase")
            fields(checkpoint, dict(scope, player_id=viewer), "wrong checkpoint owner")
            phase = checkpoint.get("phase")
            require(phase in ("shooting", "charge", "fight", "command")
                    and checkpoint.get("active_player_id") == (B if phase == "command" else A), "wrong checkpoint turn")
        else:
            if kind == "end_boundary_objective_control_determined":
                ids = row.get("record_ids")
                require(isinstance(ids, list) and len(ids) == 1 and isinstance(ids[0], str)
                        and ids[0].strip() and ids[0] not in control_ids, "wrong control record")
                control_ids[ids[0]] = row.get("phase")
            path.append(event)
    return path


def movement(queue, view, old, wounds):
    game = view["game_id"]
    scope = dict(game_id=game, battle_round=1)
    queue = automatic_path(queue, scope, old["viewer"])
    windows, descriptors = set(), set()

    def window(trigger, phase, actor):
        if trigger.startswith("end_"):
            control = take(queue, "end_boundary_objective_control_determined")["payload"]
            fields(control, dict(scope, phase=phase or "fight", source_rule_id=CONTROL_SOURCE), "wrong control boundary")
        opened = take(queue, "timing_window_opened")["payload"]
        timing = opened.get("timing_window", {})
        key = timing.get("window_id")
        descriptor = timing.get("descriptor", {}).get("descriptor_id")
        for identity, used in ((key, windows), (descriptor, descriptors)):
            require(isinstance(identity, str) and identity.strip() and identity not in used, "wrong window identity")
            used.add(identity)
        abilities = trigger == "during_phase"
        details = dict(descriptor_id=descriptor, phase=phase, trigger_kind=trigger, metadata=None,
                       source_step="command_abilities" if abilities else phase or "player_turn",
                       source_rule_id="rule:08:08.04:1" if abilities else "core-rules-lifecycle-timing")
        expected = dict(scope, phase=phase, active_player_id=actor, window_id=key, descriptor=details,
                        trigger_event_id=None)
        rules = ["non_mission_rules", "mission_rules"] if trigger.startswith("end_") else []
        same(opened, dict(timing_window=expected, resolution_order=rules), "wrong timing window")
        if (trigger, phase) == ("end_phase", "fight"):
            empty_fight(queue, game, "fight_phase_completed", "end")
        same(take(queue, "timing_window_resolved")["payload"], opened, "unmatched timing window")

    def transition(phase, following, actor):
        window("end_phase", phase, A if phase == "fight" else actor)
        if phase == "fight":
            window("end_turn", None, A)
        same(take(queue, "battle_phase_completed")["payload"], dict(scope, completed_phase=phase,
             next_phase=following, active_player_id=actor, phase_body_status=phase + "_phase_complete"),
             "wrong phase or turn change")
        if following == "command":
            window("start_turn", None, B)
        window("start_phase", following, actor)

    transition("shooting", "charge", A)
    same(take(queue, "charge_phase_completed")["payload"], dict(scope, active_player_id=A, phase="charge",
         phase_body_status="charge_phase_complete", skipped_unit_ids=[]), "wrong Charge completion")
    transition("charge", "fight", A)
    empty_fight(queue, game, "fight_phase_started", "pile_in")
    empty_fight(queue, game, "pile_in_step_completed", "fight")
    empty_fight(queue, game, "fight_step_completed", "consolidate")
    empty_fight(queue, game, "consolidate_step_completed", "end")
    transition("fight", "command", B)
    command_phase(queue, view, old, wounds)
    window("during_phase", "command", B)
    transition("command", "movement", B)
    require(len(queue) == 2, "unexpected events before Movement")
    turn = dict(game_id=game, phase="movement", active_player_id=B, battle_round=1)
    same(queue[-2]["payload"], turn, "wrong Movement entry")
    request = view["pending_decision"]
    same(queue[-1]["payload"], ow.decision(request), "wrong pending request")
    same(request["payload"], dict(turn, source_rule_id="gw-11e-core-rules:movement-phase:move-units-step"),
         "wrong Movement context")
    option, = request["options"]
    unit = option["payload"]
    require(request["actor_id"] == B and request["decision_type"] == "select_movement_unit"
            and request["is_parameterized"] is False and view["pending_proposal"] is None
            and option["option_id"] == unit["unit_instance_id"] == TARGET and unit["unit_location"] == "battlefield"
            and unit["component_unit_instance_ids"] == [TARGET]
            and inventory(unit["model_instance_ids"], {m for m in wounds if wounds[m]}), "wrong surviving Scouts")


def check_history(events, old, view):
    prefix = events[:len(squad.EVENTS)]
    require([e["event_type"] for e in prefix] == squad.EVENTS and digest(prefix) == old["declaration"]
            and prefix[0]["payload"]["request"]["request_id"] == old["request"], "changed declaration")
    shots = prefix[0]["payload"]["result"]["payload"]["declarations"]
    require(len(shots) == 2 and all(s["shooting_type"] == "normal" and s["target_unit_instance_id"] == TARGET
                                    for s in shots), "wrong volley")
    opened = opening_board(view, events, old)
    positions = order.use.board(opened, moved=True)
    queue = deque(events[len(prefix):])
    group = take(queue, "decision_recorded")["payload"]
    first = order.chosen_group(prefix[-1]["payload"], group, opened)
    sequence = group["result"]["payload"]["sequence_id"]
    turn = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, phase="shooting")
    wounds = dict.fromkeys(positions[B], 2)
    one = resolve(queue, turn, sequence, first, positions[B], wounds)
    remaining = second.remaining_rifle(queue, group, first, view["game_id"])
    require(positions[A][remaining["attacker_model_instance_id"]] == (1, 40.8), "wrong automatic rifle")
    two = resolve(queue, turn, sequence, remaining, positions[B], wounds)
    attack = dict(sequence_id=sequence, attacking_unit_instance_id=UNIT)
    completed = dict(turn, **attack, attack_phase="shooting", model_instance_ids=[remaining["attacker_model_instance_id"]])
    same(take(queue, "attack_sequence_models_attacked")["payload"], completed, "wrong final rifle")
    same(take(queue, "attack_sequence_completed")["payload"], dict(attack, attacker_player_id=A), "wrong sequence")
    same(take(queue, "shooting_phase_completed")["payload"],
         dict(turn, phase_body_status="shooting_phase_complete", skipped_unit_ids=[]), "unfinished Shooting")
    movement(queue, view, old, wounds)
    second.identities(events)
    health(view, positions, wounds)
    return one, two, sorted((positions[B][m], count) for m, count in wounds.items())


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(order.use.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt, session or version")
    hashes = ("declaration", "ledgers", "models", "vp")
    for viewer, old in baseline.items():
        require(set(old) == {"viewer", "revision", "cursor", "request", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid player receipt")
    observed = {}
    for viewer, old in baseline.items():
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        ow.metadata(meta, session, viewer)
        request, status = view["pending_decision"], meta["lifecycle_status"]
        require(type(revision) is int and revision == meta["session_revision"] and 0 < revision - old["revision"] <= 500
                and view["viewer_role"] == "player" and view["viewer_player_id"] == viewer
                and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
                and meta["terminal_reason"] is None and status["stage"] == view["stage"] == "battle"
                and view["current_setup_step"] is None and view["nested_interaction_requests"] == []
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and view["active_player_id"] == B and view["current_battle_phase"] == "movement"
                and request["schema_version"] == "decision-request-view-v6-viewer-identities"
                and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"]
                and status["pending_request_id"] == request["request_id"]
                and status["decision_type"] == request["decision_type"], "wrong player checkpoint or next decision")
        events = ow.multi.viewer_events(session, viewer, old, dict(revision=revision), view)
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on dice, allocations or wounds")
    return observed[A]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Choose A's rifle at (1, 39) once. Keep every die. For B prefer (1, 13.4), then (2.8, 15.2). "
              "Leave Movement unanswered.")
    else:
        one, two, health = verify(json.loads(path.read_bytes()))
        choices = sum(row[0] == "save" and row[4] for row in one + two)
        lost = sum(2 - count for _, count in health)
        dead = sum(count == 0 for _, count in health)
        print(f"PASS - both histories confirm two rifles, four attacks, {len(one + two)} dice kept, "
              f"{choices} model choices, {lost} wounds lost and {dead} Scouts destroyed. "
              "VP unchanged, 2 CP each. B's Movement selection is unanswered.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Normal volley failed - {type(error).__name__}") from None
