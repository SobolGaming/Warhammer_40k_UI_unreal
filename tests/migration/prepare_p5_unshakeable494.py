"""Spend 1 CP on A's Fulgrim on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare deploys both Warlords, pledges 1, condemns B's Fulgrim and selects
Daemonic Speed for B. Open as A. Only Unreal answers Unshakeable Opponents.
--verify reads each player's public history up to A's unanswered Movement unit.
Keep .local/p5unshake494-<32 lowercase hex>.json private. Never retry a command.
"""

import hashlib
import http.client
import importlib.util
import json
import os
import re
from pathlib import Path

PREFIX = "p5unshake494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5UNSHAKE494_DISPOSABLE_SESSION"

# Keep the earlier independent helpers and their CLIs on their own session families.
spec = importlib.util.spec_from_file_location("mode494", Path(__file__).with_name("prepare_p5_command_mode494.py"))
mode = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mode)
pledge = mode.pledge
for helper in (mode, mode.punishment, pledge):
    helper.PREFIX, helper.SESSION, helper.ENV = PREFIX, SESSION, ENV
co, ow, digest = mode.co, mode.ow, mode.digest
A, B = PLAYERS = mode.PLAYERS
UNIT = pledge.UNITS[A]
USE = "use-stratagem:" + mode.STRATAGEM + ":target:" + UNIT
SOURCE = "gw-11e-phase17e-exact-faction-subrules-2026-27:" + mode.PROFILE.removeprefix("phase17s:")
NEXT = "select_movement_unit"
MOVEMENT = "gw-11e-core-rules:movement-phase:move-units-step"
CONTROL = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"
EVENTS = ["decision_recorded", "command_points_spent", "stratagem_used", "rule_execution_target_bound",
          "rule_execution_effect_applied", "battle_shock_step_snapshot_created", "battle_shock_step_completed",
          "timing_window_opened", "timing_window_resolved", "end_boundary_objective_control_determined",
          "timing_window_opened", "timing_window_resolved", "battle_phase_completed",
          "timing_window_opened", "timing_window_resolved", "movement_phase_entered", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Unshakeable Opponents 49.4 failed - {reason}")


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("board", "decision", "stable", "ledgers")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "request", "option", "cursor", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["request"].strip() and row["cursor"].strip() and len(row["cursor"]) <= 2048
                and row["option"] == USE and all(re.fullmatch(ow.SHA, row[k]) for k in hashes),
                "invalid viewer baseline")


def snapshot(session, viewer, phase, kind):
    frame = co.pending(co.read(session, viewer))
    view, req = frame.view, frame.request
    require(frame.viewer == viewer and frame.session == session and view["game_id"] == session.removeprefix("session-")
            and view["stage"] == "battle" and view["current_setup_step"] is None and view["active_player_id"] == A
            and type(view["battle_round"]) is int and view["battle_round"] == 1 and view["current_battle_phase"] == phase
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and req["actor_id"] == A and req["decision_type"] == kind and req["is_parameterized"] is False,
            "wrong game, turn or pending decision")
    frame.row = dict(viewer=viewer, revision=frame.revision, request=req["request_id"],
                     decision=digest(frame.issued), cursor=frame.meta["event_cursor"], stable=mode.stable(view))
    return frame


def rule_hash(rule):
    # Core RuleIR._payload_without_hash includes the empty field in the canonical bytes.
    raw = json.dumps(dict(rule, ir_hash=""), sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(raw.encode()).hexdigest()


def check_rule(definition):
    payload = definition["effect_payload"]
    rule = payload["rule_ir"]
    spec = definition["target_spec"]
    require(definition["source_id"] == rule["source_id"] == SOURCE and rule["rule_id"] == mode.PROFILE
            and payload["activation_template_id"] == "phase17s:stratagem-activation-target-binding"
            and spec["target_policy_id"] == "friendly_unit" and spec["required_faction_keywords"] == ["EMPEROR'S CHILDREN"]
            and rule["ir_hash"] == rule_hash(rule) and rule["diagnostics"] == [] and len(rule["clauses"]) == 2,
            "wrong detachment source, target policy or rule")
    binding, clause = rule["clauses"]
    require(binding["clause_id"] == mode.PROFILE + ":target-binding" and binding["effects"] == []
            and binding["duration"] is None and clause["clause_id"] == mode.PROFILE + ":modifier-ignore"
            and all(c["target"]["kind"] == "friendly_unit" and c["target"]["parameters"] == []
                    and c["conditions"] == c["diagnostics"] == [] and c["unsupported_reason"] is None
                    and c["trigger"] is None for c in (binding, clause)), "wrong binding or attack permission")
    params = [dict(key="ability", value="modifier_ignore_permission"), dict(key="attack_role", value="attacker"),
              dict(key="modifier_kinds", value=["ballistic_skill_characteristic", "weapon_skill_characteristic",
                                                "hit_roll", "wound_roll"]), dict(key="selection", value="any_or_all")]
    span = clause["source_span"]
    effect = dict(kind="grant_ability", source_span=span, parameters=params)
    duration = dict(kind="until_timing_endpoint", source_span=span, parameters=[dict(key="endpoint", value="turn")])
    require(span["text"].strip() and span["text"] == definition["effect_descriptor"]
            and digest(clause["effects"]) == digest([effect]) and digest(clause["duration"]) == digest(duration),
            "wrong modifier kinds, role, selection or expiration")
    return rule


def prepare():
    saved = mode.prepare()
    mode.check_receipt(saved)
    session, baseline = saved["session_id"], saved["baseline"]
    # Use B's exact issued option and B's current revision. Never answer A's offer here.
    before = baseline[B]
    current = mode.punishment.snapshot(session, B, mode.CHOICE)
    speed = mode.speed(current.issued)
    require(all(current.row[key] == before[key] for key in ("viewer", "revision", "decision", "request", "board"))
            and before["option"] == speed["option_id"] and before["stable"] == mode.stable(current.view),
            "stale or mismatched Daemonic Speed choice")
    answer = dict(submission_kind="finite_option", option_id=speed["option_id"])
    ow.command(session, B, current.revision, answer, current.request["request_id"], prefix=PREFIX)
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = snapshot(session, viewer, "command", mode.NEXT)
        scope = dict(game_id=frame.view["game_id"], active_player_id=A, phase="command", battle_round=1)
        frame.row["board"] = pledge.check_board(frame.view)
        require(frame.row["stable"] == before["stable"], "changed mission or earlier transactions")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        require([e["event_type"] for e in events] == mode.EVENTS and frame.row["board"] == before["board"],
                "unexpected Command history or changed Warlords")
        co.fight.history(events, before, frame.row)
        mode.check_boundary(scope, before, events)
        mode.check_points(scope, frame.view, *(e["payload"] for e in events[7:11]))
        mode.check_next(scope, frame, events[11]["payload"], events[12]["payload"])
        paid = frame.issued["options"][1]
        check_rule(paid["payload"]["catalog_record"]["definition"])
        baseline[viewer] = dict(frame.row, option=paid["option_id"], ledgers=digest(co.roll.ledger_map(frame.view)))
    check_receipt(saved)
    return saved


def check_use(before, record, use, bound, applied):
    issued, result = record["request"], record["result"]
    paid = issued["options"][1]
    choice = paid["payload"]
    target = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=UNIT)
    require(issued["decision_type"] == mode.NEXT and paid["option_id"] == before["option"]
            and choice["target_binding"] == target and choice["effect_selection"] is None
            and co.fight.distinct([use["use_id"], use["command_point_transaction_id"]]), "wrong use or transaction ID")
    co.fight.choose(record, A, paid["option_id"], choice)
    definition, context = choice["catalog_record"]["definition"], choice["context"]
    ir = check_rule(definition)
    binding, clause = ir["clauses"]
    expected = dict(player_id=A, active_player_id=A, battle_round=1, phase="command", use_id=use["use_id"],
                    request_id=before["request"], result_id=result["result_id"], selected_option_id=paid["option_id"],
                    timing_window_id=context["timing_window_id"], stratagem_id=mode.STRATAGEM, source_id=SOURCE,
                    handler_id="generic:rule-ir", target_binding=target,
                    targeted_unit_instance_ids=[UNIT], affected_unit_instance_ids=[UNIT],
                    command_point_transaction_id=use["command_point_transaction_id"], command_point_cost=1,
                    command_point_modifier_ids=[], command_point_modifier_source_ids=[], effects_resolved=True,
                    unresolved_reason=None, effect_selection=None, effect_payload=definition["effect_payload"])
    require(digest(use) == digest(expected), "wrong stratagem cost, resolution or target")
    recipient = dict(rule_id=mode.PROFILE, source_id=SOURCE, clause_id=binding["clause_id"],
                     target_kind="friendly_unit", target_unit_instance_ids=[UNIT], target_player_id=A)
    trigger = dict(stratagem_id=mode.STRATAGEM, stratagem_use_id=use["use_id"], effect_selection=None,
                   stratagem_context=context)
    scope = dict(game_id=context["game_id"], player_id=A, active_player_id=A, battle_round=1, phase="command",
                 source_unit_instance_id=UNIT, source_model_instance_id=None, source_keywords=[],
                 target_unit_instance_ids=[UNIT], target_player_id=A, timing_window_id=context["timing_window_id"],
                 trigger_payload=trigger, record_persisting_effects=True)
    effect = dict(rule_id=mode.PROFILE, source_id=SOURCE, rule_ir_hash=ir["ir_hash"], clause_id=clause["clause_id"],
                  effect_kind="generic_rule_execution", effect_index=0, source_span=clause["source_span"],
                  target=clause["target"], target_unit_instance_ids=[UNIT], duration=clause["duration"],
                  effect=clause["effects"][0], context=scope)
    require(digest(bound) == digest(recipient) and digest(applied) == digest(effect), "wrong effect or recipient")


def check_payment(before, view, spend, use):
    source = dict(player_id=A, battle_round=1, source_kind="stratagem_spend", source_id=use["use_id"])
    tx = dict(source, transaction_id=use["command_point_transaction_id"], amount=-1, cap_exempt=False)
    expected = dict(source, transaction=tx, applied_amount=1, requested_amount=1, status="applied", insufficient_reason=None)
    ledgers = co.roll.ledger_map(view)
    transactions = ledgers[A]["transactions"]
    require(digest(view["public_stratagem_use_records"]) == digest([use]) and digest(spend) == digest(expected)
            and ledgers[A]["command_points"] == 1 and ledgers[B]["command_points"] == 2
            and len(transactions) == 3 and digest(transactions[-1]) == digest(tx)
            and co.fight.distinct([t["transaction_id"] for row in ledgers.values() for t in row["transactions"]]),
            "expected one applied 1 CP spend by A")
    original = dict(ledgers[A], transactions=transactions[:-1], command_points=2)
    require(digest({A: original, B: ledgers[B]}) == before["ledgers"], "earlier CP transactions changed")


def check_window(opened, closed, turn, phase, trigger):
    window = opened["timing_window"]
    key, descriptor = window["window_id"], window["descriptor"]["descriptor_id"]
    abilities = trigger == "during_phase"
    details = dict(descriptor_id=descriptor, phase=phase, trigger_kind=trigger, metadata=None,
                   source_rule_id="rule:08:08.04:1" if abilities else "core-rules-lifecycle-timing",
                   source_step="command_abilities" if abilities else phase)
    timed = dict(turn, phase=phase, window_id=key, descriptor=details, trigger_event_id=None)
    order = ["non_mission_rules", "mission_rules"] if trigger == "end_phase" else []
    require(key.strip() and descriptor.strip()
            and digest(opened) == digest(closed) == digest(dict(timing_window=timed, resolution_order=order)),
            "wrong Command or Movement timing window")
    return key


def check_transition(turn, events, original_window):
    snapshot, completed, opened, closed, control, end, done, change, start, ready, entered = events
    strength = dict(player_id=A, unit_instance_id=UNIT, starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=16, single_model_wounds_remaining=16,
                    is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
    unit = dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT], is_battle_shocked=False,
                eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength)
    command = dict(turn, phase="command")
    require(digest(snapshot) == digest(dict(command, battle_shock_phase_start_unit_ids=[],
                                             battle_shock_candidate_inventory=[unit]))
            and digest(completed) == digest(dict(command, battle_shock_test_count=0, battle_shock_results=[],
                                                 completed_battle_shock_test_request_ids=[])), "wrong Battle-shock step")
    keys = [original_window, check_window(opened, closed, turn, "command", "during_phase"),
            check_window(end, done, turn, "command", "end_phase"),
            check_window(start, ready, turn, "movement", "start_phase")]
    ids = control["record_ids"]
    boundary = dict(game_id=turn["game_id"], battle_round=1, phase="command", source_rule_id=CONTROL, record_ids=ids)
    transition = dict(turn, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    require(co.fight.distinct(keys) and isinstance(ids, list) and len(ids) == 1 and ids[0].strip()
            and digest(control) == digest(boundary) and digest(change) == digest(transition)
            and digest(entered) == digest(dict(turn, phase="movement")), "wrong Command completion or Movement entry")


def check_movement(turn, frame, asked):
    req = frame.request
    context = dict(turn, phase="movement", source_rule_id=MOVEMENT)
    payload = dict(unit_instance_id=UNIT, component_unit_instance_ids=[UNIT], model_instance_ids=[pledge.MODELS[A]],
                   unit_location="battlefield")
    option = dict(option_id=UNIT, label="Fulgrim", payload=payload)
    expected = dict(request_id=req["request_id"], decision_type=NEXT, actor_id=A, payload=context, options=[option])
    limits = dict(candidate_option_ids=[UNIT], entity_kinds=["unit"], exact_model_count=None, placement_kinds=[],
                  maximum_distance_in=None, minimum_enemy_distance_in=None, may_enter_engagement_range=None,
                  must_preserve_coherency=None, minimum_selections=1, maximum_selections=1,
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", display_label="Confirm Selection",
                   interaction_kind="entity_selection", required_inputs=["selected_entities"], proposal_schema_ref=None)
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", constraints=limits,
              interaction_kind="entity_selection", required_inputs=["selected_entities"], submission_variants=[variant],
              proposal_kind=None, selected_entity_ids=[],
              display_hints=dict(confirm_label="Confirm Selection", decline_label=None))
    require(digest(frame.issued) == digest(asked) == digest(expected) and digest(req["interaction"]) == digest(ui),
            "wrong unanswered Movement choice")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = snapshot(session, viewer, "movement", NEXT)
        view = frame.view
        turn = dict(game_id=view["game_id"], battle_round=1, active_player_id=A)
        board = view["battlefield_view"]["authoritative"]
        frame.row["board"] = digest([board["models_by_id"], view["model_display_by_id"], board["objectives_by_id"]])
        vp = [dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS]
        require(digest(view["public_victory_point_ledgers"]) == digest(vp) and before["stable"] == frame.row["stable"],
                "changed VP, Warlords, mission or Punishment")
        entries = pledge.delta(before, frame, EVENTS)
        record, spend, use, bound, applied = entries[:5]
        check_use(before, record, use, bound, applied)
        check_payment(before, view, spend, use)
        check_transition(turn, entries[5:-1], use["timing_window_id"])
        check_movement(turn, frame, entries[-1])


def main():
    if pledge.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("Open as A. Spend 1 CP on Unshakeable Opponents for your Fulgrim. Leave Movement unanswered.")
    else:
        print("PASS - both histories confirm one 1 CP use for A's Fulgrim, attacker modifier permission through "
              "turn end, unchanged Warlords, A 1 CP, B 2 CP, 0 VP each and A's unanswered Movement unit choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Unshakeable Opponents 49.4 failed - {type(error).__name__}") from None
