"""Offline controls for the Fight start ability and both viewer histories."""

import runpy
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_fight_start.py"))))


class FightHistoryTests(unittest.TestCase):
    def test_isolated_viewer_revisions_and_reciprocal_actor(self):
        session = "session-p3rect-" + "a" * 32
        players = (check.A, check.B)
        saved = {who: dict(cursor=who, request=who, revision=i, rows=who, ledgers=who)
                 for i, who in enumerate(players, 10)}
        snapshots = [(dict(saved[w], revision=saved[w]["revision"] + 9), {"game_id": "game"}, w) for w in players]
        def resolved(events, game, row, request):
            self.assertEqual(events, row["cursor"])
            return dict(roll_state=dict(current_values=[4, 3]), modified_roll=dict(modifiers=[dict(operand=-1)]),
                        total=6, leadership_target=6, passed=True)

        with (patch.object(check.impact, "snapshot", side_effect=snapshots) as load,
              patch.object(check.multi, "viewer_events", side_effect=players) as events,
              patch.dict(check.verify.__globals__, {"check_events": resolved})):
            self.assertEqual(check.verify(dict(session_id=session, baseline=saved)),
                             dict(unit=check.units[check.A], dice=[4, 3], modifier=-1, total=6, leadership=6, passed=True))
        self.assertEqual(load.call_args_list, [call(session, w, "fight", actor=check.A) for w in players])
        self.assertEqual(events.call_args_list, [call(session, w, saved[w], row, view)
                                                 for w, (row, view, _) in zip(players, snapshots)])

    def test_extra_missing_or_reordered_events(self):
        events = [dict(event_type=name, event_id=str(i), sequence_number=i)
                  for i, name in enumerate(check.KINDS, 1)]
        for changed in (events + [events[0]], events[1:], events[::-1], [events[0], dict(events[1], event_id="1"), *events[2:]],
                        [dict(events[0], sequence_number=True), *events[1:]]):
            with self.assertRaisesRegex(SystemExit, "unexpected ability history"):
                check.check_events(changed, "game", {"revision": 0}, {})


def shock_fixture(passed=True, first_die=1):
    """Synthetic Fight history on either side of Leadership 6 after the -1 modifier."""
    import json

    a, b = check.A, check.B
    source, target = check.units[b], check.units[a]
    effect = dict(target_unit_instance_ids=[target], effect=dict(parameters=[dict(key="roll_modifier", value=-1)]))
    record = dict(effect_clause_id="force", immediate_effect_kind="force_battle_shock_test", effect_payload=effect,
                  selected_target_unit_instance_id=target, target_unit_instance_ids=[target])
    choice = dict(use_ability=True, generic_rule_effect_records=[record],
                  selected_catalog_target_effect=dict(option_id="use", target_unit_instance_id=target))
    ctx = dict(hook_id="hook", catalog_record_id="catalog", source_rule_id="terror", source_unit_instance_id=source,
               selection_clause_id="select", effect_clause_ids=["force"])
    request = dict(actor_id=b, request_id="offer", decision_type="select_faction_rule_fight_phase_start_option",
                   payload=ctx, options=[dict(option_id="use", payload=choice)])
    selected = dict(player_id=b, request_id="offer", result_id="choice", selected_option_id="use", use_ability=True,
                    source_unit_instance_id=source, target_unit_instance_id=target)
    decision = dict(actor_id=b, request_id="offer", result_id="choice", decision_type=request["decision_type"],
                    selected_option_id="use", payload=choice)
    base = dict(game_id="game", battle_round=1, active_player_id=b, phase="fight",
                source_kind="catalog_selected_target_effect", hook_id="hook", catalog_record_id="catalog",
                source_rule_id="terror", source_unit_instance_id=source, selection_clause_id="select",
                effect_clause_id="force", effect_index=0, effect_payload=effect, target_player_id=a,
                selected_target_unit_instance_id=target, target_unit_instance_id=target,
                target_identity_resolution="unchanged", selected_target_decision_request=request,
                selected_target_decision_result=decision, selected_target_payload=choice,
                selected_target_final_event_type="catalog_selected_target_effect_selected",
                selected_target_recorded_effects_before_battle_shock=[],
                selected_target_remaining_effect_records_after_battle_shock=[],
                selected_target_remaining_effect_start_index=1)
    strength = dict(player_id=a, unit_instance_id=target, starting_model_count=1, current_model_count=1,
                    single_model_starting_wounds=24, single_model_wounds_remaining=24, is_below_starting_strength=False,
                    is_at_half_strength=False, is_below_half_strength=False)
    spec = dict(actor_id=target, roll_type="battle_shock_roll", reason="Battle-shock test for " + target,
                expression=dict(quantity=2, sides=6, modifier=0), reroll_forbidden_rule_ids=[])
    test = dict(request_id="test", game_id="game", battle_round=1, player_id=a, unit_instance_id=target,
                reason="forced_by_army_rule", leadership_target=6, below_half_strength_context=strength, spec=spec)
    asked = dict(base, battle_shock_test_request=test)
    faces, raw_total, total = ([first_die, 6], 7, 6) if passed else ([first_die, 5], 6, 5)
    dice = dict(roll_id="roll", spec=spec, values=faces, total=raw_total, source="rng")
    modifier = dict(modifier_id="penalty", source_id="terror", operation="add", operand=-1, priority=0)
    application = dict(hook_id="catalog-ir:selected-target-battle-shock-roll", source_id="terror", modifiers=[modifier])
    applied = dict(asked, phase_start_battle_shocked_unit_ids=[], battle_shock_modifier_applications=[application])
    state = dict(original_result=dice, current_values=faces, current_total=raw_total, rerolls=[], result_override=None)
    raw = dict(roll_id="roll", roll_type="battle_shock_roll", value=raw_total, component_values=faces,
               result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[modifier], applied_modifier_ids=["penalty"],
                    unbounded_value=total, modified_value=total, final_value=total)
    result = dict(result_id="outcome", request=test, roll_state=state, modified_roll=modified, total=total,
                  leadership_target=6, passed=passed)
    resolved = dict(base, battle_shock_result=result, auto_passed=False, cleared_battle_shocked_unit_ids=[],
                    state_update="not_required" if passed else "recorded_battle_shocked")
    selected["persisting_effects"] = [resolved]
    # Round-trip so a mutation to one event cannot silently change any repeated copy.
    return json.loads(json.dumps([[asked, dice, applied, resolved, resolved], "game", request, selected]))


class BattleShockHistoryTests(unittest.TestCase):
    def test_both_sides_of_modified_threshold(self):
        for passed in (True, False):
            with self.subTest(passed=passed):
                check.check_shock(*shock_fixture(passed))

    def test_boolean_face_even_when_all_copies_agree(self):
        with self.assertRaisesRegex(SystemExit, "wrong Battle-shock dice"):
            check.check_shock(*shock_fixture(first_die=True))

    def test_wrong_target_or_offered_penalty(self):
        for fault in ("target", "penalty"):
            args = shock_fixture()
            _, _, request, selected = args
            if fault == "target":
                selected["target_unit_instance_id"] = check.units[check.B]
            else:
                record = request["options"][0]["payload"]["generic_rule_effect_records"][0]
                record["effect_payload"]["effect"]["parameters"][0]["value"] = 0
            with self.subTest(fault=fault), self.assertRaisesRegex(SystemExit, "wrong Battle-shock selection"):
                check.check_shock(*args)

    def test_wrong_test_subject(self):
        args = shock_fixture()
        asked = args[0][0]
        asked["battle_shock_test_request"]["unit_instance_id"] = check.units[check.B]
        with self.assertRaisesRegex(SystemExit, "wrong Battle-shock request"):
            check.check_shock(*args)

    def test_wrong_applied_penalty(self):
        args = shock_fixture()
        application = args[0][2]["battle_shock_modifier_applications"][0]
        application["modifiers"][0]["operand"] = -2
        with self.assertRaisesRegex(SystemExit, "wrong Battle-shock modifier application"):
            check.check_shock(*args)

    def test_wrong_outcome_even_when_all_copies_agree(self):
        for passed in (True, False):
            for fault in ("passed", "state", "total"):
                args = shock_fixture(passed)
                payloads, _, _, selected = args
                for row in payloads[3:] + selected["persisting_effects"]:
                    if fault == "state":
                        row["state_update"] = "recorded_battle_shocked" if passed else "not_required"
                    elif fault == "passed":
                        row["battle_shock_result"]["passed"] = not passed
                    else:
                        row["battle_shock_result"]["total"] += 1
                with self.subTest(passed=passed, fault=fault):
                    with self.assertRaisesRegex(SystemExit, "wrong Battle-shock result"):
                        check.check_shock(*args)

    def test_mismatched_result_copy(self):
        for index, name in enumerate(("resolved", "catalog", "persisting")):
            args = shock_fixture()
            payloads, _, _, selected = args
            copies = payloads[3:] + selected["persisting_effects"]
            copies[index]["battle_shock_result"]["result_id"] = "different"
            with self.subTest(copy=name), self.assertRaisesRegex(SystemExit, "wrong Battle-shock result"):
                check.check_shock(*args)
