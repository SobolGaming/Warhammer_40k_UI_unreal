"""B's single Unbridled Bloodlust on a fresh disposable Core 49.4.0 game.

--prepare selects A's issued No Blessing once, leaving B's offer for Unreal.
--verify only reads the two player views through A's first Movement choice.
Use a new game after any failed preparation. Never retry a command.
"""

import hashlib
import http.client
import importlib.util
import json
import os
import re
from copy import copy
from pathlib import Path

spec = importlib.util.spec_from_file_location("blessings494", Path(__file__).with_name("prepare_p5_blessings494.py"))
prior = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prior)
pair, co, ow, fight, digest = prior.pair, prior.co, prior.ow, prior.fight, prior.digest
A, B = PLAYERS = prior.PLAYERS
PREFIX = "p5blessingchoice494-"
ENV = "WH_P5BLESSINGCHOICE494_DISPOSABLE_SESSION"
BLESSING = "unbridled_bloodlust"
LABEL = "Unbridled Bloodlust"
OPTION = "world_eaters:blessings:unbridled_bloodlust"
MOVEMENT = "select_movement_unit"
CONTROL = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Blessing choice 49.4 failed - {reason}")


def same(actual, expected, reason):
    require(digest(actual) == digest(expected), reason)


def canonical_hash(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()).hexdigest()


def check_receipt(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "summary", *prior.SHARED)
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid player receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "public offers disagree")


def choose_none(session, before):
    # Only the current A projection authorizes this finite submission.
    frame = pair.capture_board(co.pending(co.read(session, A)))
    prior.check_frame(frame, A)
    issued, data = frame.issued, frame.issued["payload"]
    prior.check_options(issued, A, frame.view["game_id"])
    summary = digest([dict(data, roll_state=None), issued["options"]])
    same(dict(frame.row, summary=summary), before, "stale No Blessing request")
    option = co.rect.flow.choose(frame.request, (prior.NONE,))
    submission = dict(submission_kind="finite_option", option_id=option["option_id"])
    ow.command(session, A, frame.revision, submission, frame.request["request_id"], prefix=PREFIX)


def single_blessing(issued, game):
    """Bind the issued single option and its exact pair. Never enumerate legal allocations."""
    prior.check_options(issued, B, game)
    data = issued["payload"]
    die = data["roll_state"]["original_result"]
    faces = data["dice_values"]
    spec = dict(actor_id=B, roll_type=fight.consolidate.BLESSINGS, reason="Blessings of Khorne roll",
                expression=dict(quantity=9, sides=6, modifier=0), reroll_forbidden_rule_ids=[])
    require(die["roll_id"].strip() and all(type(v) is int and 1 <= v <= 6 for v in faces), "wrong B dice")
    same(die, dict(roll_id=die["roll_id"], source="rng", spec=spec, values=faces, total=sum(faces)),
         "wrong original B roll")
    same(data["roll_state"], fight.roll_state(dict(payload=die)), "wrong B roll state")
    option = next((item for item in issued["options"] if item["option_id"] == OPTION), None)
    require(option is not None, "missing single Unbridled Bloodlust option")
    payload = option["payload"]
    require(option["label"] == LABEL and payload["selected_blessing_ids"] == [BLESSING]
            and payload["selected_blessing_labels"] == [LABEL], "expected only Unbridled Bloodlust")
    indices = payload["consumed_dice_by_blessing_id"][BLESSING]
    require(len(indices) == 2 and faces[indices[0]] == faces[indices[1]], "wrong issued die pair")
    return payload


def prepare():
    saved = prior.prepare()
    check_receipt(saved)
    session, opening = saved["session_id"], saved["baseline"]
    choose_none(session, opening[A])
    baseline = {}
    for viewer in PLAYERS:
        before = opening[viewer]
        frame = pair.capture_board(co.pending(co.read(session, viewer)))
        prior.check_frame(frame, B)
        require(frame.revision > before["revision"] and all(frame.row[k] == before[k] for k in prior.SHARED),
                "stale offer or changed board, wounds, CP or VP")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        summary = prior.history(events, before, frame)
        single_blessing(frame.issued, frame.view["game_id"])
        baseline[viewer] = dict(frame.row, summary=summary)
    receipt = dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)
    check_receipt(receipt)
    return receipt


def check_selection(record, selected, before, game, next_request):
    issued, result = record["request"], record["result"]
    choice = single_blessing(issued, game)
    require(digest([dict(issued["payload"], roll_state=None), issued["options"]]) == before["summary"]
            and fight.distinct([before["request"], result["result_id"], next_request]), "changed offer or reused identity")
    fight.choose(record, B, OPTION, choice)
    detail = {k: v for k, v in choice.items() if k != "submission_kind"}
    detail.update(phase="command", request_id=before["request"], result_id=result["result_id"], selected_option_id=OPTION)
    expiration = dict(expiration_kind="end_battle_round", battle_round=2, phase=None, player_id=None)
    effect = dict(effect_id=f"{prior.HOOK}:{B}:round-02:active-blessings", owner_player_id=B,
                  source_rule_id=prior.RULE, target_unit_instance_ids=[pair.CHARGER], started_battle_round=2,
                  started_phase="command", expiration=expiration, effect_payload=detail)
    expected = dict(game_id=game, battle_round=2, phase="command", player_id=B, source_rule_id=prior.RULE,
                    hook_id=prior.HOOK, selected_blessing_ids=[BLESSING], bloodshed_points_spent=0,
                    persisting_effect=effect)
    same(selected, expected, "wrong Blessing effect, target, dice or duration")


def check_points(frame, before, gains, step, command):
    same(step, dict(command, command_point_gains=gains), "wrong Command step")
    ledgers = co.roll.ledger_map(frame.view)
    previous, identifiers = [], []
    for actor, gain in zip(PLAYERS, gains, strict=True):
        ledger = ledgers[actor]
        entries = ledger["transactions"]
        require(ledger["command_points"] == 3 and entries, "wrong CP balance")
        source = dict(player_id=actor, battle_round=2, source_kind="command_phase_start",
                      source_id="gw-11e-core-rules:command-phase:gain-core-cp:round-02:active-player-a")
        tx = dict(source, transaction_id=gain["transaction"]["transaction_id"], amount=1, cap_exempt=True)
        same(gain, dict(source, transaction=tx, status="applied", capped_reason=None,
                        requested_amount=1, applied_amount=1), "wrong Command credit")
        same(entries[-1], tx, "missing CP transaction")
        identifiers.extend(entry["transaction_id"] for entry in entries)
        previous.append(dict(ledger, command_points=2, transactions=entries[:-1]))
    require(fight.distinct(identifiers), "reused CP transaction")
    # Compare all original state in this viewer's namespace after removing only the new credits.
    original = copy(frame)
    original.view = dict(frame.view, public_command_point_ledgers=previous)
    pair.capture_board(original)
    original.row["board"] = digest(original.view["battlefield_view"]["authoritative"])
    require(original.points == {A: (2, 0), B: (2, 4)} and all(original.row[k] == before[k] for k in prior.SHARED),
            "changed board, wounds, previous credits or VP")


def check_command_start(queue, command):
    hooks = fight.take(queue, "command_phase_start_synchronous_hooks_completed")
    inventory = hooks["provider_binding_inventory"]
    require(type(inventory) is list, "wrong command provider inventory")
    common = dict(command, provider_registry_fingerprint=canonical_hash(inventory), provider_dispositions=[])
    completion = dict(common, provider_binding_inventory=inventory)
    same(hooks, completion, "wrong command hooks")
    same(fight.take(queue, "command_phase_start_effect_pass_completed"), dict(common, effect_pass_index=1),
         "wrong command effects")
    same(fight.take(queue, "command_phase_start_boundary_completed"), completion, "wrong command boundary")


def check_shock(queue, command):
    candidates = []
    for unit in pair.PAIR:
        wounds = 5 if unit == pair.HERO else 24
        strength = dict(player_id=A, unit_instance_id=unit, starting_model_count=1, current_model_count=1,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=False, is_at_half_strength=False, is_below_half_strength=False)
        candidates.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                               eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    same(fight.take(queue, "battle_shock_step_snapshot_created"), dict(command, battle_shock_phase_start_unit_ids=[],
         battle_shock_candidate_inventory=candidates), "wrong Battle-shock inventory")
    same(fight.take(queue, "battle_shock_step_completed"), dict(command, battle_shock_test_count=0,
         battle_shock_results=[], completed_battle_shock_test_request_ids=[]), "unexpected Battle-shock test")


def check_scoring(commit, control, command):
    checkpoint = commit["checkpoint"]
    same(commit, dict(scoring_player_id=A, scoring_boundary_kind="ordinary", objective_control_record_id=control,
                      checkpoint=checkpoint), "wrong Command scoring owner or control")
    expected = dict(command, player_id=A, boundary_kind="primary_scoring_commit",
                    schema_version="primary-mission-boundary-checkpoint-v1", battle_shocked_unit_instance_ids=[],
                    active_primary_marker_jsons=[])
    same({k: checkpoint.get(k) for k in expected}, expected, "wrong scoring checkpoint")
    content = {k: v for k, v in checkpoint.items() if k not in ("checkpoint_id", "checkpoint_hash")}
    key = canonical_hash(content)
    require(checkpoint["checkpoint_hash"] == key and checkpoint["checkpoint_id"] == "primary-mission-boundary:" + key,
            "invalid public scoring checkpoint")
    models = checkpoint["model_states"]
    require(sorted(row["model_instance_id"] for row in models) == sorted(pair.MODELS.values()), "wrong scoring models")
    for row in models:
        unit = row["rules_unit_instance_id"]
        actor = B if unit == pair.CHARGER else A
        require(unit in pair.MODELS and row["component_unit_instance_id"] == unit
                and row["model_instance_id"] == pair.MODELS[unit] and row["presence"] == "battlefield"
                and row["alive"] is True and row["owner_player_id"] == actor
                and type(row["wounds_remaining"]) is int and row["wounds_remaining"] == (5 if unit == pair.HERO else 24),
                "wrong scoring model state")
        placement = dict(army_id=co.rect.ARMIES[actor], player_id=actor, unit_instance_id=unit,
                         model_instance_id=pair.MODELS[unit], pose=pair.pose(pair.END[unit]))
        require(co.pile.impact.movement.matches_path(json.loads(row["model_placement_json"]), placement),
                "changed model placement at Command scoring")


def check_movement(frame, asked, turn):
    labels = {pair.HERO: "Khârn The Betrayer", pair.LORD: "Khorne Lord of Skulls"}
    options = []
    for unit in pair.PAIR:
        payload = dict(unit_instance_id=unit, component_unit_instance_ids=[unit],
                       model_instance_ids=[pair.MODELS[unit]], unit_location="battlefield")
        options.append(dict(option_id=unit, label=labels[unit], payload=payload))
    context = dict(turn, phase="movement", source_rule_id="gw-11e-core-rules:movement-phase:move-units-step")
    expected = dict(request_id=frame.request["request_id"], actor_id=A, decision_type=MOVEMENT, payload=context,
                    options=options)
    same(asked, expected, "wrong first Movement choices")
    same(frame.issued, expected, "wrong pending Movement request")
    ui = frame.request["interaction"]
    variants, limits = ui["submission_variants"], ui["constraints"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == "entity_selection"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["selected_entities"]
            and variants[0]["proposal_schema_ref"] is limits["proposal_schema_ref"] is None
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and limits["candidate_option_ids"] == pair.PAIR and limits["entity_kinds"] == ["unit"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong Movement descriptor")


def history(events, before, frame):
    kinds = [e["event_type"] for e in events]
    require(kinds[:2] == ["decision_recorded", "world_eaters_blessings_of_khorne_selected"]
            and kinds[-2:] == ["movement_phase_entered", "decision_requested"]
            and kinds.count("decision_recorded") == kinds.count("decision_requested") == 1,
            "expected one Blessing and one unanswered Movement choice")
    queue = fight.history(events, before, dict(revision=frame.revision, request=frame.request["request_id"]))
    turn = dict(game_id=frame.view["game_id"], active_player_id=A, battle_round=2)
    command = dict(turn, phase="command")
    record = fight.take(queue, "decision_recorded")
    selected = fight.take(queue, "world_eaters_blessings_of_khorne_selected")
    check_selection(record, selected, before, turn["game_id"], frame.request["request_id"])

    windows, descriptors = [], []

    def window(trigger, phase, step, *, already_open=False):
        # Round start opened before A's decision. Other windows both open and close in this interval.
        event = "timing_window_resolved" if already_open else "timing_window_opened"
        row = fight.take(queue, event)
        timing = row["timing_window"]
        windows.append(timing["window_id"])
        descriptors.append(timing["descriptor"]["descriptor_id"])
        require(fight.distinct(windows) and fight.distinct(descriptors), "reused timing identity")
        source = "rule:08:08.04:1" if trigger == "during_phase" else "core-rules-lifecycle-timing"
        descriptor = dict(descriptor_id=descriptors[-1], phase=phase, source_step=step, source_rule_id=source,
                          trigger_kind=trigger, metadata=None)
        expected = dict(turn, phase=phase, window_id=windows[-1], descriptor=descriptor, trigger_event_id=None)
        order = ["non_mission_rules", "mission_rules"] if trigger == "end_phase" else []
        same(row, dict(timing_window=expected, resolution_order=order), "wrong automatic timing")
        if not already_open:
            same(fight.take(queue, "timing_window_resolved"), row, "mismatched timing close")

    window("start_battle_round", None, "battle_round", already_open=True)
    window("start_turn", None, "player_turn")
    window("start_phase", "command", "command")
    check_command_start(queue, command)
    gains = [fight.take(queue, "command_points_gained") for _ in PLAYERS]
    check_points(frame, before, gains, fight.take(queue, "command_step_started"), command)
    same(fight.take(queue, "command_phase_scoring_hooks_resolved"),
         dict(command, timing="command_step_after_cp_before_battle_shock"), "wrong scoring timing")
    check_shock(queue, command)
    window("during_phase", "command", "command_abilities")
    control = fight.take(queue, "end_boundary_objective_control_determined")
    ids = control["record_ids"]
    require(type(ids) is list and len(ids) == 1 and ids[0].strip(), "wrong control count")
    same(control, dict(game_id=turn["game_id"], phase="command", battle_round=2, source_rule_id=CONTROL,
                       record_ids=ids), "wrong Command control")
    window("end_phase", "command", "command")
    if frame.viewer == A:
        check_scoring(fight.take(queue, fight.consolidate.CHECKPOINT), ids[0], command)
    same(fight.take(queue, "battle_phase_completed"), dict(turn, completed_phase="command", next_phase="movement",
         phase_body_status="command_phase_complete"), "wrong Movement transition")
    window("start_phase", "movement", "movement")
    same(fight.take(queue, "movement_phase_entered"), dict(turn, phase="movement"), "wrong Movement entry")
    check_movement(frame, fight.take(queue, "decision_requested"), turn)
    require(not queue, "unexpected further action")


def verify(saved):
    check_receipt(saved)
    session = saved["session_id"]
    for viewer in PLAYERS:
        before = saved["baseline"][viewer]
        frame = co.pending(co.read(session, viewer))
        view = frame.view
        require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
                and type(view["battle_round"]) is int and view["battle_round"] == 2
                and view["active_player_id"] == A and view["current_battle_phase"] == "movement"
                and frame.request["is_parameterized"] is False and view["pending_proposal"] is None
                and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
                "wrong round, phase, spend or next choice")
        events = ow.multi.viewer_events(session, viewer, before, dict(revision=frame.revision), view)
        history(events, before, frame)


def main():
    if prior.hi.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("As B, choose Unbridled Bloodlust alone once. Leave A's Movement choice unanswered.")
    else:
        print("PASS - both histories confirm B's issued die pair and round-two Unbridled Bloodlust on B's Lord, "
              "unchanged models and wounds, 3 CP each, A 0 VP and B 4 VP, and A's unanswered Movement choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Blessing choice 49.4 failed - {type(error).__name__}") from None
