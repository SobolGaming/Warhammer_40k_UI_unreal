"""Exercise the two-vehicle Fight start ability using each viewer’s own Core 49.3.0 history."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

impact = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_crushing_impact.py"))))
A, B, units, core = impact.A, impact.B, impact.units, impact.core
roll, digest, multi = impact.roll, impact.digest, impact.movement.multi
RULE = "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:rampaging-terrors"
KINDS = ["decision_recorded", "battle_shock_test_requested", "dice_rolled", "battle_shock_modifier_applications_recorded",
         "battle_shock_test_resolved", "catalog_selected_target_battle_shock_resolved",
         "catalog_selected_target_effect_selected", "decision_requested", "fight_phase_start_faction_rule_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fight start failed — {reason}")


def ability(issued, game, actor):
    context = issued["payload"]
    enemy = A if actor == B else B
    impact.check_phase(context, game, "fight")
    require(issued["actor_id"] == context["player_id"] == actor and issued["decision_type"] == impact.FIGHT
            and issued["request_id"].strip() and context["ability_name"] == "Terror of Khorne"
            and context["source_unit_instance_id"] == units[actor] and context["source_model_instance_id"] is None
            and context["optional"] is True and context["hook_id"] == "catalog-ir:selected-target-effect"
            and context["submission_kind"] == "catalog_selected_target_fight_start_effect"
            and context["source_rule_id"] == RULE and context["catalog_record_id"] == RULE + ":rule"
            and context["ability_id"] == RULE + ":terror-of-khorne" and re.fullmatch("[a-f0-9]{64}", context["rule_ir_hash"])
            and context["selection_clause_id"] == "terror-01-target" and context["effect_clause_ids"] == ["terror-02-battle-shock"]
            and context["available_target_unit_instance_ids"] == [units[enemy]], "wrong Fight start ability")
    options = issued["options"]
    require(len(options) == 2 and all(o["option_id"].strip() for o in options)
            and options[0]["option_id"] != options[1]["option_id"], "wrong ability choices")
    target, = (o for o in options if o["payload"]["use_ability"] is True)
    decline, = (o for o in options if o["payload"]["use_ability"] is False)
    common = {k: v for k, v in context.items() if k not in ("available_target_unit_instance_ids",
                                                           "available_catalog_selected_target_options")}
    mapping = dict(option_id=target["option_id"], target_unit_instance_id=units[enemy])
    require(context["available_catalog_selected_target_options"] == [mapping]
            and target["label"] == "Select " + units[enemy] and decline["label"] == "Do not use this ability"
            and digest(decline["payload"]) == digest(dict(common, use_ability=False, selected_catalog_target_effect=None,
                                                          generic_rule_effect_records=[])), "incorrect ability binding or decline")
    value = target["payload"]
    record, = value["generic_rule_effect_records"]
    detail = record["effect_payload"]
    effect = detail["effect"]
    require(digest(value) == digest(dict(common, use_ability=True, selected_catalog_target_effect=mapping,
                                         generic_rule_effect_records=[record]))
            and record["owner_player_id"] == actor and record["selected_target_unit_instance_id"] == units[enemy]
            and record["source_unit_instance_id"] == units[actor] and record["source_model_instance_id"] is None
            and record["immediate_effect_kind"] == "force_battle_shock_test" and "immediate_effect_condition" not in record
            and detail["conditions"] == [] and detail["duration"] is None and detail["rule_ir_hash"] == context["rule_ir_hash"]
            and detail["catalog_selected_target"]["hook_id"] == context["hook_id"]
            and detail["catalog_selected_target"]["attack_sequence_id"] is None
            and "attack_sequence_completed_event_id" not in detail["catalog_selected_target"]
            and re.fullmatch(r"view-window-[0-9a-f]{64}", detail["context"]["timing_window_id"])
            and effect["kind"] == "set_contextual_status", "wrong selected effect")
    params = {p["key"]: p["value"] for p in effect["parameters"]}
    expected = dict(reason="forced_by_ability", required=True, roll_modifier=-1, rules_context="battle_shock",
                    selected_target_unit_instance_id=units[enemy], status="force_battle_shock_test", target_scope="selected_unit")
    require(len(effect["parameters"]) == len(expected) and digest(params) == digest(expected), "wrong Battle-shock effect")
    return target


def prepare():
    saved = impact.prepare()
    session, original = saved["session_id"], saved["baseline"][B]
    row, view, request = impact.snapshot(session, B, "charge")
    require(all(row[k] == original[k] for k in row), "stale Crushing Impact offer")
    impact.check_offer(request, view["game_id"])
    core.command(session, B, original["revision"], dict(submission_kind="finite_option", option_id=impact.DECLINE),
                 original["request"])
    baseline = {}
    for viewer in (A, B):
        previous = saved["baseline"][viewer]
        row, view, request = impact.snapshot(session, viewer, "fight")
        require(row["rows"] == previous["rows"] and row["ledgers"] == previous["ledgers"], "unexpected Charge result")
        events = multi.viewer_events(session, viewer, previous, row, view)
        impact.check_events(events, view["game_id"], previous, request)
        row["option"] = ability(request, view["game_id"], B)["option_id"]
        row["summary"] = previous["summary"]
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_shock(payloads, game, request, selected):
    asked, dice, applied, resolved, catalog = payloads
    ctx = request["payload"]
    option_id = selected["selected_option_id"]
    choice, = (o["payload"] for o in request["options"] if o["option_id"] == option_id)
    record, = choice["generic_rule_effect_records"]
    effect = record["effect_payload"]
    deltas = [p["value"] for p in effect["effect"]["parameters"] if p["key"] == "roll_modifier"]
    require(request["actor_id"] == selected["player_id"] == B and request["request_id"] == selected["request_id"]
            and selected["use_ability"] is choice["use_ability"] is True
            and selected["source_unit_instance_id"] == ctx["source_unit_instance_id"] == units[B]
            and selected["target_unit_instance_id"] == record["selected_target_unit_instance_id"] == units[A]
            and choice["selected_catalog_target_effect"] == dict(option_id=option_id, target_unit_instance_id=units[A])
            and record["immediate_effect_kind"] == "force_battle_shock_test"
            and record["target_unit_instance_ids"] == effect["target_unit_instance_ids"] == [units[A]]
            and ctx["effect_clause_ids"] == [record["effect_clause_id"]] and digest(deltas) == digest([-1]),
            "wrong Battle-shock selection or modifier")
    decision = dict(request_id=request["request_id"], result_id=selected["result_id"], actor_id=B,
                    decision_type=request["decision_type"], selected_option_id=option_id, payload=choice)
    base = dict(game_id=game, battle_round=1, active_player_id=B, phase="fight",
                source_kind="catalog_selected_target_effect", hook_id=ctx["hook_id"],
                catalog_record_id=ctx["catalog_record_id"], source_rule_id=ctx["source_rule_id"],
                source_unit_instance_id=units[B], selection_clause_id=ctx["selection_clause_id"],
                effect_clause_id=record["effect_clause_id"], effect_index=0, effect_payload=effect,
                selected_target_unit_instance_id=units[A], target_unit_instance_id=units[A],
                target_identity_resolution="unchanged", target_player_id=A,
                selected_target_decision_request=request, selected_target_decision_result=decision,
                selected_target_payload=choice, selected_target_final_event_type="catalog_selected_target_effect_selected",
                selected_target_recorded_effects_before_battle_shock=[],
                selected_target_remaining_effect_records_after_battle_shock=[], selected_target_remaining_effect_start_index=1)

    # This fixture has one undamaged Lord of Skulls per side, with Leadership 6 and 24 wounds.
    strength = dict(player_id=A, unit_instance_id=units[A], starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=24, single_model_wounds_remaining=24, is_below_starting_strength=False,
                    is_at_half_strength=False, is_below_half_strength=False)
    spec = dict(actor_id=units[A], roll_type="battle_shock_roll", reason="Battle-shock test for " + units[A],
                expression=dict(quantity=2, sides=6, modifier=0), reroll_forbidden_rule_ids=[])
    test_id = asked["battle_shock_test_request"]["request_id"]
    test = dict(request_id=test_id, game_id=game, battle_round=1, player_id=A, unit_instance_id=units[A],
                reason="forced_by_army_rule", leadership_target=6, below_half_strength_context=strength, spec=spec)
    require(test_id.strip() and test_id != request["request_id"]
            and digest(asked) == digest(dict(base, battle_shock_test_request=test)), "wrong Battle-shock request")
    faces = dice["values"]
    require(dice["roll_id"].strip() and type(faces) is list and len(faces) == 2
            and all(type(v) is int and 1 <= v <= 6 for v in faces)
            and digest(dice) == digest(dict(roll_id=dice["roll_id"], spec=spec, values=faces, total=sum(faces), source="rng")),
            "wrong Battle-shock dice")

    # Keep each viewer's issued IDs intact throughout the test and both resolution events.
    modifier_id = applied["battle_shock_modifier_applications"][0]["modifiers"][0]["modifier_id"]
    modifier = dict(modifier_id=modifier_id, source_id=ctx["source_rule_id"], operation="add", operand=-1, priority=0)
    application = dict(hook_id="catalog-ir:selected-target-battle-shock-roll", source_id=ctx["source_rule_id"],
                       modifiers=[modifier])
    require(modifier_id.strip() and digest(applied) == digest(dict(asked, phase_start_battle_shocked_unit_ids=[],
                                                                  battle_shock_modifier_applications=[application])),
            "wrong Battle-shock modifier application")
    state = dict(original_result=dice, current_values=faces, current_total=sum(faces), rerolls=[], result_override=None)
    raw = dict(roll_id=dice["roll_id"], roll_type=spec["roll_type"], value=sum(faces), component_values=faces,
               result_override=None)
    total = sum(faces) - 1
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[modifier], applied_modifier_ids=[modifier_id],
                    unbounded_value=total, modified_value=total, final_value=total)
    result_id = resolved["battle_shock_result"]["result_id"]
    passed = total >= test["leadership_target"]
    result = dict(result_id=result_id, request=test, roll_state=state, modified_roll=modified, total=total,
                  leadership_target=test["leadership_target"], passed=passed)
    expected = dict(base, battle_shock_result=result, auto_passed=False, cleared_battle_shocked_unit_ids=[],
                    state_update="not_required" if passed else "recorded_battle_shocked")
    require(result_id.strip() and result_id != selected["result_id"] and digest(resolved) == digest(catalog) == digest(expected)
            and digest(selected["persisting_effects"]) == digest([expected]), "wrong Battle-shock result or state update")


def check_events(events, game, original, request):
    require([e["event_type"] for e in events] == KINDS and len({e["event_id"] for e in events}) == len(events)
            and all(e["event_id"].strip() and type(e["sequence_number"]) is int and e["sequence_number"] == i
                    for i, e in enumerate(events, original["revision"] + 1)), "unexpected ability history")
    record, *shock, selected, asked, opened = [e["payload"] for e in events]
    issued, result = record["request"], record["result"]
    target = ability(issued, game, B)
    require(record["record_id"].strip() and digest(issued) == original["decision"]
            and issued["request_id"] == original["request"] and result["result_id"].strip()
            and target["option_id"] == original["option"]
            and digest(result) == digest(dict(actor_id=B, decision_type=impact.FIGHT, request_id=original["request"],
                                               result_id=result["result_id"], selected_option_id=original["option"],
                                               payload=target["payload"])), "wrong recorded Fight choice")
    keys = ("active_player_id", "battle_round", "catalog_record_id", "game_id", "hook_id", "phase", "player_id",
            "selection_clause_id", "source_model_instance_id", "source_rule_id", "source_unit_instance_id")
    expected = {k: issued["payload"][k] for k in keys}
    expected.update(attack_sequence_id=None, persisting_effects=[shock[3]], request_id=original["request"],
                    result_id=result["result_id"], selected_option_id=original["option"], target_unit_instance_id=units[A],
                    use_ability=True)
    require(digest(selected) == digest(expected), "wrong Fight choice resolution")
    check_shock(shock, game, issued, selected)
    impact.check_fight(asked, opened, request, game, original["request"], actor=A)
    ability(request, game, A)
    return shock[3]["battle_shock_result"]


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    summaries = []
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip(), "invalid receipt")
        row, view, request = impact.snapshot(session, viewer, "fight", actor=A)
        require(row["rows"] == original["rows"] and row["ledgers"] == original["ledgers"],
                "unexpected model or CP ledger change")
        events = multi.viewer_events(session, viewer, original, row, view)
        result = check_events(events, view["game_id"], original, request)
        summaries.append(dict(unit=units[A], dice=result["roll_state"]["current_values"],
                              modifier=result["modified_roll"]["modifiers"][0]["operand"], total=result["total"],
                              leadership=result["leadership_target"], passed=result["passed"]))
    require(digest(summaries[0]) == digest(summaries[1]), "viewer outcomes disagree")
    return summaries[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    path = args.verify or args.prepare
    require(re.fullmatch(r"p5terror-[0-9a-f]{32}\.json", path.name) and core.LOCAL.resolve() == core.LOCAL
            and path.resolve() == core.LOCAL / path.name, "expected private Fight start receipt")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        summary = verify(json.loads(path.read_bytes()))
        print("PASS — one selection, Battle-shock, unchanged vehicles and CP ledgers, both histories and A pending", json.dumps(summary, sort_keys=True))
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Terror of Khorne")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Fight start failed — {type(error).__name__}") from None
