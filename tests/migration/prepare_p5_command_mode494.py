"""B's Fulgrim during A's Command phase on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare pledges 1 and chooses B's Fulgrim for Punishment. Only Unreal
chooses Daemonic Speed. --verify reads both public player histories through
A's unanswered Unshakeable Opponents offer. Keep the receipt private.
Never resume setup or retry a command.
"""

import http.client
import importlib.util
import os
import re
from pathlib import Path

PREFIX = "p5commandmode494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5COMMANDMODE494_DISPOSABLE_SESSION"

# Reuse the two-Warlord setup in an isolated module so each CLI retains its own session guard.
spec = importlib.util.spec_from_file_location("punishment494", Path(__file__).with_name("prepare_p5_punishment494.py"))
punishment = importlib.util.module_from_spec(spec)
spec.loader.exec_module(punishment)
pledge = punishment.pledge
punishment.PREFIX = pledge.PREFIX = PREFIX
punishment.SESSION, punishment.ENV = SESSION, ENV
co, ow, digest = punishment.co, punishment.ow, punishment.digest
A, B = PLAYERS = punishment.PLAYERS
CHOICE, HOOK = punishment.NEXT, punishment.HOOK
SPEED = "Daemonic Speed"
SPEED_RULE = punishment.SOURCE + "8"
SPEED_CLAUSE = "phase17k:emperors-children:fulgrim:datasheet:000004077:8:clause:001"
NEXT, DECLINE = "use_stratagem", "decline_stratagem_window"
STRATAGEM = "000010015003"
NAME = "UNSHAKEABLE OPPONENTS"
PROFILE = "phase17s:stratagem:emperors-children:coterie-of-the-conceited:" + STRATAGEM
EVENTS = ["decision_recorded", "catalog_command_phase_ability_mode_selected",
          "command_phase_start_finite_provider_result_applied", "timing_window_resolved",
          "command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
          "command_phase_start_boundary_completed", "command_points_gained", "command_points_gained",
          "command_step_started", "command_phase_scoring_hooks_resolved", "decision_requested",
          "command_phase_stratagem_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Command mode 49.4 failed - {reason}")


def stable(view):
    # Preserve each viewer's original CP transactions and Punishment references.
    ledgers = co.roll.ledger_map(view)
    return digest([[ledgers[v]["transactions"][0] for v in PLAYERS], view["mission_setup"],
                   view["primary_mission_progress_state"], view["primary_rules_unit_turn_start_snapshots"],
                   view["unit_display_by_id"], view["public_secondary_mission_card_states"]])


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "board", "stable", "window", "notice")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "option", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and row["option"].strip() and row["option"] != ow.SUBMIT
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid viewer receipt")


def speed(issued):
    matches = [o for o in issued["options"] if o["payload"]["selected_mode_source_rule_id"] == SPEED_RULE]
    require(len(matches) == 1 and matches[0]["label"] == matches[0]["payload"]["selected_mode_name"] == SPEED
            and matches[0]["payload"]["selected_mode_semantic"] == "fights_first", "missing Daemonic Speed")
    return matches[0]


def prepare():
    saved = punishment.prepare()
    punishment.check_receipt(saved)
    session, baseline = saved["session_id"], saved["baseline"]
    current = baseline[A]
    ow.command(session, A, current["revision"], dict(submission_kind="finite_option", option_id=current["option"]),
               current["request"], prefix=PREFIX)
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = punishment.snapshot(session, viewer, CHOICE)
        game = frame.view["game_id"]
        require(frame.row["stable"] == before["stable"], "changed points or mission during Punishment")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        require([e["event_type"] for e in events] == punishment.EVENTS, "wrong Punishment history")
        co.fight.history(events, before, frame.row)
        record, _, closed, opened, asked, notice = [e["payload"] for e in events]
        punishment.check_result(frame, before, record, events[1])
        require(before["board"] == frame.row["board"] and digest(closed) == before["window"]
                and punishment.check_window(closed, game, None) != punishment.check_window(opened, game, "command"),
                "changed Warlords or wrong Command boundary")
        punishment.check_next(frame, asked, notice)
        baseline[viewer] = dict(frame.row, stable=stable(frame.view), window=digest(opened), notice=digest(notice),
                                option=speed(asked)["option_id"])
    check_receipt(saved)
    return saved


def check_speed(scope, before, record, selected):
    issued, result = record["request"], record["result"]
    option = speed(issued)
    choice = option["payload"]
    require(issued["decision_type"] == CHOICE and option["option_id"] == before["option"],
            "wrong ability or issued option")
    co.fight.choose(record, B, option["option_id"], choice)
    source = {k: choice[k] for k in ("catalog_record_id", "source_rule_id", "source_model_instance_id",
                                      "source_unit_instance_id", "source_rules_unit_instance_id")}
    mode = dict(selected_mode_name=SPEED, selected_mode_source_rule_id=SPEED_RULE)
    grant = dict(source, **mode, effect_kind="fights_first", mode_semantic="fights_first",
                 selected_mode_clause_id=SPEED_CLAUSE, source_rule_ir_hash=choice["source_rule_ir_hash"],
                 aura_range_inches=None, hit_roll_delta=None)
    # Treat the public effect ID as opaque and bind the result via the event.
    effect_id = selected["persisting_effect"]["effect_id"]
    effect = dict(effect_id=effect_id, effect_payload=grant, source_rule_id=SPEED_RULE, owner_player_id=B,
                  target_unit_instance_ids=[punishment.UNIT], started_battle_round=1, started_phase="command",
                  expiration=dict(expiration_kind="start_phase", battle_round=2, phase="command", player_id=A))
    expected = dict(scope, **source, **mode, player_id=B, hook_id=HOOK, request_id=before["request"],
                    result_id=result["result_id"], selected_option_id=option["option_id"],
                    selected_mode_semantic="fights_first", persisting_effect=effect)
    require(effect_id.strip() and digest(selected) == digest(expected), "wrong Daemonic Speed event or effect")


def check_boundary(scope, before, events):
    record, selected, applied, closed, sync, effects, completed = [e["payload"] for e in events[:7]]
    check_speed(scope, before, record, selected)
    fingerprint = applied["provider_registry_fingerprint"]
    binding = dict(provider_hook_id=HOOK, provider_source_id=HOOK)
    notice = dict(scope, **binding, request_id=before["request"], decision_type=CHOICE,
                  provider_registry_fingerprint=fingerprint, request_payload_hash=applied["request_payload_hash"])
    emitted = applied["provider_dispositions"][0]["emitted_events_hash"]
    disposition = dict(binding, state_changed=True, emitted_event_ids=[events[1]["event_id"]],
                       emitted_events_hash=emitted)
    expected = dict(notice, result_id=record["result"]["result_id"], result_payload_hash=applied["result_payload_hash"],
                    provider_dispositions=[disposition])
    require(digest(notice) == before["notice"] and digest(applied) == digest(expected)
            and re.fullmatch(ow.SHA, emitted) and re.fullmatch(ow.SHA, applied["result_payload_hash"])
            and digest(closed) == before["window"], "wrong provider, emitted event or Command window")
    common = dict(scope, provider_registry_fingerprint=fingerprint, provider_dispositions=[])
    inventory = sync["provider_binding_inventory"]
    require([r["hook_id"] for r in inventory] == [HOOK, "catalog-ir:poisoned-command-mortal-wounds"]
            and inventory[0]["source_id"] == HOOK and inventory[0]["has_result_handler"] is True
            and digest(sync) == digest(completed) == digest(dict(common, provider_binding_inventory=inventory))
            and digest(effects) == digest(dict(common, effect_pass_index=1)), "unexpected Command effects")


def check_points(scope, view, gain_a, gain_b, step, scoring):
    ledgers = co.roll.ledger_map(view)
    for player, gain in ((A, gain_a), (B, gain_b)):
        source = dict(player_id=player, battle_round=1, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-player-a")
        tx = dict(source, amount=1, cap_exempt=True, transaction_id=gain["transaction"]["transaction_id"])
        expected = dict(source, transaction=tx, requested_amount=1, applied_amount=1,
                        status="applied", capped_reason=None)
        ledger = ledgers[player]
        require(digest(gain) == digest(expected) and ledger["command_points"] == 2
                and digest(ledger["transactions"][1:]) == digest([tx]), "wrong Command CP gain or balance")
    require(co.fight.distinct([tx["transaction_id"] for row in ledgers.values() for tx in row["transactions"]])
            and digest(step) == digest(dict(scope, command_point_gains=[gain_a, gain_b]))
            and digest(scoring) == digest(dict(scope, timing="command_step_after_cp_before_battle_shock")),
            "wrong Command step, CP transactions or scoring")


def check_next(scope, frame, asked, notice):
    req = frame.request
    window = asked["payload"]["stratagem_context"]["timing_window_id"]
    context = dict(scope, player_id=A, trigger_kind="during_phase", timing_window_id=window)
    participant = (f"stratagem:command-stratagems:{scope['game_id']}:1:player-a:player-a:"
                   f"gw-11e-phase17s-faction-stratagem-activation-2026-27:{PROFILE}:phase:command")
    payload = dict(stratagem_context=context, timing_participant_id=participant)
    expected = dict(scope, **payload, player_id=A, request_id=req["request_id"])
    require(window.strip() and digest(frame.issued) == digest(asked) and digest(notice) == digest(expected)
            and digest(asked["payload"]) == digest(dict(payload, finite=True)), "wrong next Command request")
    use = "use-stratagem:" + STRATAGEM + ":target:" + pledge.UNITS[A]
    limits = dict(candidate_option_ids=[DECLINE, use], entity_kinds=[], exact_model_count=None, placement_kinds=[],
                  maximum_distance_in=None, minimum_enemy_distance_in=None, may_enter_engagement_range=None,
                  must_preserve_coherency=None, minimum_selections=1, maximum_selections=1,
                  proposal_schema_ref=None, submission_schema_ref="finite-submission.schema.json")
    variant = dict(variant_id="finite_option", display_label="Resolve Opportunity",
                   interaction_kind="opportunity_window", required_inputs=["selected_option"], proposal_schema_ref=None)
    ui = dict(schema_version="interaction-descriptor-v2-variants", submission_kind="finite", constraints=limits,
              interaction_kind="opportunity_window", required_inputs=["selected_option"], submission_variants=[variant],
              proposal_kind=None, selected_entity_ids=[],
              display_hints=dict(confirm_label="Resolve Opportunity", decline_label="Decline"))
    require(req["decision_type"] == NEXT and req["actor_id"] == A and req["is_parameterized"] is False
            and digest(req["interaction"]) == digest(ui) and len(asked["options"]) == 2,
            "wrong stratagem actor, interaction or options")
    decline, paid = asked["options"]
    record = paid["payload"]["catalog_record"]
    rule = record["definition"]
    binding = dict(target_kind="friendly_unit", target_player_id=A, target_unit_instance_id=pledge.UNITS[A])
    choice = dict(submission_kind=NEXT, context=context, target_binding=binding, catalog_record=record,
                  effect_selection=None)
    require(decline == dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))
            and digest(paid) == digest(dict(option_id=use, label=NAME, payload=choice))
            and record["disabled"] is False and record["availability_kind"] == "detachment"
            and record["detachment_id"] == pledge.COTERIE and record["record_id"].strip()
            and rule["name"] == NAME and rule["stratagem_id"] == STRATAGEM and rule["handler_id"] == "generic:rule-ir"
            and type(rule["command_point_cost"]) is int and rule["command_point_cost"] == 1
            and rule["effect_payload"]["activation_profile_id"] == PROFILE
            and rule["timing"] == dict(phase="command", trigger_kind="during_phase", timing_window_id=None)
            and rule["target_spec"]["target_kind"] == "friendly_unit" and rule["target_spec"]["enumerable"] is True,
            "wrong Unshakeable Opponents choice, cost or target")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = co.pending(co.read(session, viewer))
        view = frame.view
        scope = dict(game_id=session.removeprefix("session-"), active_player_id=A, phase="command", battle_round=1)
        require(view["game_id"] == scope["game_id"] and view["stage"] == "battle" and view["current_setup_step"] is None
                and view["active_player_id"] == A and view["current_battle_phase"] == "command"
                and type(view["battle_round"]) is int and view["battle_round"] == 1
                and view["nested_interaction_requests"] == [] and view["pending_proposal"] is None
                and stable(view) == before["stable"], "changed mission, ledger history or turn")
        frame.row = dict(viewer=viewer, request=frame.request["request_id"], revision=frame.revision,
                         board=pledge.check_board(view))
        require(frame.revision > before["revision"] and frame.row["board"] == before["board"],
                "stale decision or changed Warlords")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, view)
        require([e["event_type"] for e in events] == EVENTS, "unexpected Command history")
        co.fight.history(events, before, frame.row)
        check_boundary(scope, before, events)
        check_points(scope, view, *(e["payload"] for e in events[7:11]))
        check_next(scope, frame, events[11]["payload"], events[12]["payload"])


def main():
    if pledge.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As B, choose Daemonic Speed once. Leave A's Unshakeable Opponents offer unanswered.")
    else:
        print("PASS - both histories confirm B chose Daemonic Speed once, Fights First on B's Fulgrim until A's "
              "round-two Command phase, unchanged Warlords, 2 CP and 0 VP each and A's unanswered stratagem.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Command mode 49.4 failed - {type(error).__name__}") from None
