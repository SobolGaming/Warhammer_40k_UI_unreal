"""Synthetic controls for a single paid Wound re-roll and A's next save. No Core service."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_melee_reroll.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_fight_wound.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
units, models = prior.prior.units, prior.prior.models
digest, fields = check.digest, check.roll.decision_fields
USE = "use_stratagem"


def save_offer(event):
    # Retain B as active player, but give A the save and both copies of the re-roll action.
    def defender(value, key=None):
        if isinstance(value, dict):
            return {k: defender(v, k) for k, v in value.items()}
        if isinstance(value, list):
            return [defender(v) for v in value]
        if value == B and key not in ("active_player_id", "acting_player_id"):
            return A
        if isinstance(value, str):
            return value.replace(units[B], units[A])
        return value

    return defender(prior.offer(event))


def prepared():
    events, before, request = prior.history("miss", (2, 4, 5))
    request["options"][0]["payload"]["catalog_record"]["definition"].update(source_id="source", handler_id="handler")
    events[-1]["payload"] = deepcopy(fields(request))
    before.update(summary={"ready": True}, defender_offered=True)
    dice = [e["payload"] for e in events if e["event_type"] == "dice_rolled"]
    issued = prior.row(request, events[-1]["sequence_number"])
    row = dict(issued, summary=before["summary"], strike=before["strike"], indices=before["successes"],
               wounds=[digest(d) for d in dice], face=dice[0]["total"], cost=1)
    return before, events, request, row, dice


def payment(request, face):
    issued = fields(request)
    ctx = issued["payload"]["stratagem_context"]
    initial = ctx["trigger_payload"]["dice_roll_state"]
    original = initial["original_result"]
    pick = issued["options"][0]
    result = dict(actor_id=B, result_id="used", request_id=issued["request_id"], decision_type=USE,
                  selected_option_id=pick["option_id"], payload=pick["payload"])
    record = dict(record_id="record", request=issued, result=result)
    tx = dict(player_id=B, amount=-1, cap_exempt=False, source_id="use", source_kind="stratagem_spend",
              transaction_id="tx", battle_round=1)
    spend = dict(player_id=B, battle_round=1, applied_amount=1, requested_amount=1, status="applied",
                 source_id="use", source_kind="stratagem_spend", insufficient_reason=None, transaction=tx)
    use = dict(active_player_id=B, player_id=B, battle_round=1, phase="fight", use_id="use",
               request_id=issued["request_id"],
               result_id="used", timing_window_id=ctx["timing_window_id"], selected_option_id=pick["option_id"],
               stratagem_id="command-reroll", source_id="source", handler_id="handler",
               target_binding=pick["payload"]["target_binding"],
               targeted_unit_instance_ids=[units[B]], affected_unit_instance_ids=[units[B]], command_point_cost=1,
               command_point_transaction_id="tx", command_point_modifier_ids=[], command_point_modifier_source_ids=[],
               effects_resolved=True, effect_selection=None, effect_payload=None, unresolved_reason=None)
    spec = dict(original["spec"], roll_type="attack_sequence.wound.reroll",
                reason="Reroll selected dice for " + original["spec"]["reason"])
    die = dict(roll_id="replacement", source="rng", spec=spec, values=[face], total=face)
    entry = dict(request_id="pick", decision_id="picked", selected_indices=[0], replacement_result=die)
    state = dict(initial, current_values=[face], current_total=face, rerolls=[entry])
    body = dict(current_values=initial["current_values"], roll_type=prior.WOUND, roll_id=original["roll_id"],
                command_reroll_context=dict(stratagem_use=use, stratagem_context=ctx, roll_state=initial),
                permission=dict(owning_player_id=B, eligible_roll_type=prior.WOUND, source_id="source",
                                timing_window=ctx["timing_window_id"], component_selection_policy="whole_roll",
                                allowed_component_selections=None), allowed_selections=[[0]])
    nested = dict(actor_id=B, request_id="pick", decision_type="select_dice_reroll")
    action = dict(option_id="one", payload=dict(selected_indices=[0]))
    command = dict(game_id=GAME, player_id=B, battle_round=1, phase="fight", stratagem_use=use,
                   updated_roll_state=state,
                   reroll_request=dict(nested, options=[action], payload=body),
                   reroll_result=dict(nested, result_id="picked", selected_option_id="one", payload=action["payload"]))
    return record, spend, use, die, state, command


def history(result="critical wound", all_failed=False):
    _, _, request, before, dice = prepared()
    face = {"critical wound": 6, "wound": 3, "failed wound": 1}[result]
    paid = payment(request, face)
    held = deepcopy(prior.LEDGERS)
    held[B].update(command_points=0, transactions=[deepcopy(paid[1]["transaction"])])
    rows = list(zip(check.PREFIX, paid, strict=True))
    contexts = []
    for i, (index, die) in enumerate(zip(before["indices"], dice, strict=True)):
        state = paid[4] if i == 0 else dict(current_total=die["total"], current_values=die["values"],
                                           original_result=die, rerolls=[], result_override=None)
        context = f"seq:pool-001:attack-{index + 1:03d}"
        success = (result != "failed wound" if i == 0 else not all_failed)
        critical = i == 0 and result == "critical wound"
        detail = dict(roll_state=state, successful=success, critical=critical, skipped=False,
                      strength=4, toughness=5, target_number=3, critical_threshold=6, critical_is_threshold=True,
                      weapon_profile_id="profile:strike",
                      is_psychic_attack=False, selected_weapon_ability_ids=[], modifier=0, capped_modifier=0,
                      unmodified_roll=state["current_total"], final_roll=state["current_total"])
        step = dict(attack_context_id=context, attack_index=index, pool_index=0, sequence_id="seq",
                    step="wound", payload=detail)
        rows.append((check.STEP, step))
        if critical:
            rows.append((check.STEP, dict(step, step="critical_wound")))
        if success:
            contexts.append(context)
    if contexts:
        group = dict(target_unit_instance_id=units[A], model_ids=[models[A]], group_id="only")
        scope = dict(target_unit_instance_id=units[A], alive_model_ids=[models[A]])
        allocation = dict(allocation_context=scope, allocation_group=group, allocation_groups=[group],
                          allocation_order_group_ids=["only"], attack_context_ids=contexts, forced=True,
                          grouped_save_before_allocation=True)
        rows.append((check.STEP, dict(attack_context_id="seq:pool-001:grouped", pool_index=0, attack_index=0,
                                      sequence_id="seq", step="allocate", payload=allocation)))
        for i, context in enumerate(contexts):
            spec = dict(actor_id=A, roll_type="attack_sequence.save.invulnerable", reroll_forbidden_rule_ids=[],
                        expression=dict(quantity=1, sides=6, modifier=0),
                        reason=f"invulnerable save for {models[A]} from {context}")
            die = dict(spec=spec, roll_id=f"save-{i}", total=4, values=[4], source="rng")
            if i == 0:
                following = save_offer(dict(event_id=f"event-{len(rows)}", payload=die))
            rows.append(("dice_rolled", die))
    else:
        rows.extend([("attack_sequence_completed", dict(sequence_id="seq")), ("melee_attack_sequence_completed", {})])
        following = dict(actor_id=B, decision_type="submit_movement_proposal", request_id="following",
                         schema_version=prior.SCHEMA, options=[], payload={})
    rows.append(("decision_requested", fields(following)))
    events = [dict(event_type=k, sequence_number=i + before["revision"] + 1, event_id=f"event-{i}", payload=deepcopy(v))
              for i, (k, v) in enumerate(rows)]
    return events, before, following, held


class MeleeRerollTests(unittest.TestCase):
    def setUp(self):
        self.events, self.before, self.request, self.ledgers = history()
        self.values = [e["payload"] for e in self.events]

    def validate(self):
        return check.check_events(self.events, GAME, self.before, self.request, self.ledgers)

    def verify(self, *, changed_board=False, other=None):
        def projection(session, viewer):
            self.assertEqual(session, SESSION)
            rows = {} if changed_board and viewer == A else models
            view = dict(game_id=GAME, viewer_player_id=viewer, active_player_id=B, current_battle_phase="fight",
                        battle_round=1, projection_state_hash="f" * 64, pending_decision=self.request, stage="battle",
                        current_setup_step=None, pending_proposal=None,
                        public_command_point_ledgers=list(self.ledgers.values()),
                        battlefield_view=dict(authoritative=dict(models_by_id=rows)))
            return self.events[-1]["sequence_number"], view

        saved = dict(session_id=SESSION, baseline={p: deepcopy(self.before) for p in (A, B)})
        with patch.object(check.core, "projection", side_effect=projection), \
                patch.object(check.pile.multi, "viewer_events", side_effect=[self.events, other or self.events]) as log:
            outcome = check.verify(saved)
            self.assertEqual([item.args[1] for item in log.call_args_list], [A, B])
            return outcome

    def test_recorded_results_with_equal_faces_and_gaps(self):
        for result, face in (("critical wound", 6), ("wound", 3), ("failed wound", 1)):
            with self.subTest(result=result):
                self.events, self.before, self.request, self.ledgers = history(result)
                outcome = self.verify()
                self.assertEqual((outcome["result"], outcome["face"], outcome["save"]), (result, face, 4))

    def test_no_defensive_offer_stops_before_any_hit_answer(self):
        saved = dict(session_id=SESSION, baseline={p: dict(defender_offered=False) for p in (A, B)})
        with patch.object(check.wound.hit, "prepare", return_value=saved), patch.object(check.core, "command") as submit:
            with self.assertRaisesRegex(SystemExit, "UNTESTED"):
                check.prepare()
            submit.assert_not_called()

    def test_prepare_submits_only_last_decline_and_retains_summaries(self):
        before, events, request, expected, _ = prepared()
        saved = dict(session_id=SESSION, baseline={p: deepcopy(before) for p in (A, B)})
        hit = prior.offer(prior.die(6, 1))
        initial = prior.row(hit, before["revision"])
        after = prior.row(request, expected["revision"])
        with patch.object(check.wound, "prepare", return_value=saved), patch.object(check.core, "command") as command, \
                patch.object(check.pile, "snapshot", side_effect=[(initial, {}, hit), (after.copy(), {}, request),
                                                                 (after.copy(), {}, request)]) as snapshots, \
                patch.object(check.pile.multi, "viewer_events", return_value=events):
            result = check.prepare()
        self.assertEqual(result["baseline"], {A: expected, B: expected})
        self.assertEqual(snapshots.call_args_list, [call(SESSION, p, True) for p in (B, A, B)])
        choice = dict(submission_kind="finite_option", option_id=prior.DECLINE)
        command.assert_called_once_with(SESSION, B, before["revision"], choice, before["request"])

    def test_stale_seventh_hit_stops_before_command(self):
        before = prepared()[0]
        saved = dict(session_id=SESSION, baseline={p: deepcopy(before) for p in (A, B)})
        stale = dict(before, revision=before["revision"] + 1)
        with patch.object(check.wound, "prepare", return_value=saved), patch.object(check.core, "command") as command, \
                patch.object(check.pile, "snapshot", return_value=(stale, {}, {})):
            with self.assertRaisesRegex(SystemExit, "stale seventh hit"):
                check.prepare()
            command.assert_not_called()

    def test_defense_unavailable_stops_without_answering(self):
        saved = dict(session_id=SESSION, baseline={p: dict(defender_offered=False) for p in (A, B)})
        with patch.object(check.wound, "prepare", return_value=saved), patch.object(check.core, "command") as command:
            with self.assertRaisesRegex(SystemExit, "^UNTESTED"):
                check.prepare()
            command.assert_not_called()

    def test_no_success_is_untested_only_after_valid_spend(self):
        self.events, self.before, self.request, self.ledgers = history("failed wound", all_failed=True)
        with self.assertRaisesRegex(SystemExit, "^UNTESTED"):
            self.verify()
        self.ledgers[B]["command_points"] = 1
        with self.assertRaisesRegex(SystemExit, "debit"):
            self.verify()

    def test_rejects_actor_choice_cost_timing_and_effect_drift(self):
        for path, key, bad in [((0, "result"), "actor_id", A), ((0, "result"), "selected_option_id", prior.DECLINE),
                               ((1,), "requested_amount", True), ((1, "transaction"), "transaction_id", "another"),
                               ((2,), "command_point_cost", True), ((2,), "timing_window_id", "wrong"),
                               ((2,), "effects_resolved", False), ((2,), "affected_unit_instance_ids", [units[A]])]:
            obj = self.values[path[0]]
            if len(path) > 1:
                obj = obj[path[1]]
            with self.subTest(field=key), patch.dict(obj, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_missing_or_extra_debits(self):
        for actor, field, value in [(B, "command_points", 1), (A, "command_points", 0), (B, "transactions", []),
                                    (B, "transactions", self.ledgers[B]["transactions"] * 2)]:
            with self.subTest(actor=actor, field=field), patch.dict(self.ledgers[actor], {field: value}), \
                    self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_changed_selection_and_unbound_replacement(self):
        nested = self.values[5]["reroll_result"]["payload"]
        permission = self.values[5]["reroll_request"]["payload"]["permission"]
        for obj, key, value in [(permission, "timing_window", "other"), (permission, "owning_player_id", A),
                                (nested, "selected_indices", [False]), (self.values[3], "total", True),
                                (self.values[3], "roll_id", "old"), (self.values[4], "rerolls", []),
                                (self.values[5]["updated_roll_state"], "current_total", 1)]:
            with self.subTest(field=key), patch.dict(obj, {key: value}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_wrong_attack_and_critical_confirmation(self):
        for value, key, bad in [(self.values[6], "attack_index", 1), (self.values[6]["payload"], "successful", 1),
                                (self.values[7], "step", "wound"), (self.values[7]["payload"], "critical", False),
                                (self.values[8]["payload"], "roll_state", self.values[9]["payload"]["roll_state"])]:
            with self.subTest(field=key), patch.dict(value, {key: bad}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_other_allocation_and_same_face_second_save(self):
        group = self.values[10]["payload"]["allocation_group"]
        with patch.dict(group, model_ids=[models[B]]), self.assertRaises(SystemExit):
            self.validate()
        self.request = save_offer(self.events[12])
        self.events[-1]["payload"] = fields(self.request)
        with self.assertRaises(SystemExit):
            self.validate()

    def test_rejects_extra_actions_duplicate_events_and_stale_request(self):
        for event, key, value in [(self.events[9], "event_type", "decision_recorded"),
                                  (self.events[2], "event_id", self.events[1]["event_id"]),
                                  (self.events[4], "sequence_number", True),
                                  (self.request, "request_id", self.before["request"])]:
            with self.subTest(field=key), patch.dict(event, {key: value}), self.assertRaises(SystemExit):
                self.validate()

    def test_rejects_model_change_or_disagreement_on_later_save(self):
        with self.assertRaisesRegex(SystemExit, "board"):
            self.verify(changed_board=True)
        other = deepcopy(self.events)
        other[12]["payload"].update(total=2, values=[2])
        with self.assertRaisesRegex(SystemExit, "disagree"):
            self.verify(other=other)


if __name__ == "__main__":
    unittest.main()
