"""Synthetic checks for the two-viewer Frenzied Resilience workflow. No host."""

import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
check = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_resilience.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_engaged_sweep.py")))
A, B, GAME, SESSION = prior.A, prior.B, prior.GAME, prior.SESSION
UNIT = check.units[A]
SOURCE = "40k.app:world-eaters:berzerker-warband:frenzied-resilience"


def fixture():
    saved, frames, histories = prior.scenario()
    for _, view, _ in frames[2:6]:
        view["public_victory_point_ledgers"] = [dict(player_id=p, victory_points=0, transactions=[]) for p in (B, A)]
    params = dict(attack_role="target", characteristic="damage", delta=-1, apply_on_attack_allocation=True)
    modifier = dict(kind="modify_characteristic", parameters=[dict(key=k, value=v) for k, v in params.items()])
    duration = dict(kind="until_timing_endpoint", parameters=[dict(key="endpoint", value="phase"),
                                                             dict(key="boundary", value="end")])
    clause = dict(clause_id="incoming-attack-damage", effects=[modifier], target=dict(kind="this_unit"),
                  duration=duration, source_span=dict(text="synthetic"))
    rule = dict(rule_id=SOURCE + ":rule", source_id=SOURCE, ir_hash="c" * 64, clauses=[clause])
    for i in (0, 1):
        row, _, offer = frames[i + 2]
        definition = offer["options"][1]["payload"]["catalog_record"]["definition"]
        definition.update(handler_id="generic:rule-ir", source_id=SOURCE, effect_payload=dict(rule_ir=deepcopy(rule)))
        row["decision"] = check.digest(prior.fields(offer))
        histories[i][2]["payload"] = deepcopy(prior.fields(offer))
        history = histories[i + 2]
        history[0]["payload"]["request"] = deepcopy(prior.fields(offer))
        history[0]["payload"]["result"]["payload"] = deepcopy(offer["options"][1]["payload"])
        history[2]["payload"].update(phase="fight", battle_round=1, active_player_id=B, source_id=SOURCE,
                                     handler_id="generic:rule-ir", timing_window_id="react", command_point_modifier_ids=[],
                                     targeted_unit_instance_ids=[UNIT], affected_unit_instance_ids=[UNIT],
                                     command_point_modifier_source_ids=[], unresolved_reason=None,
                                     effect_selection=None, effect_payload=dict(rule_ir=deepcopy(rule)))
        ctx = offer["payload"]["stratagem_context"]
        trigger = dict(ctx["trigger_payload"], stratagem_context=deepcopy(ctx), stratagem_id="000008431004",
                       stratagem_use_id="protect", effect_selection=None)
        scope = dict(game_id=GAME, player_id=A, active_player_id=B, battle_round=1, phase="fight", target_player_id=A,
                     source_unit_instance_id=UNIT, source_model_instance_id=None, source_keywords=[],
                     timing_window_id="react", target_unit_instance_ids=[UNIT], trigger_payload=trigger,
                     record_persisting_effects=True)
        effect = dict(effect_kind="generic_rule_execution", rule_id=rule["rule_id"], source_id=SOURCE,
                      rule_ir_hash=rule["ir_hash"], clause_id=clause["clause_id"], effect_index=0,
                      source_span=clause["source_span"], target=clause["target"], target_unit_instance_ids=[UNIT],
                      duration=duration, effect=modifier, context=scope)
        history.insert(3, dict(event_type="rule_execution_effect_applied", event_id="effect", payload=deepcopy(effect)))
        for j, event in enumerate(history, row["revision"] + 1):
            event["sequence_number"] = j
        frames[4 + i][0]["revision"] += 1
    return saved, frames, histories


class ResilienceTests(unittest.TestCase):
    def setUp(self):
        self.saved, self.frames, self.events = fixture()
        patcher = patch.object(check.core, "command")
        self.sent = patcher.start()
        self.addCleanup(patcher.stop)

    def prepare(self):
        with patch.object(check.melee, "prepare", return_value=self.saved) as start, \
                patch.object(check.fight, "snapshot", side_effect=self.frames[:4]), \
                patch.object(check.sweep.pile.multi, "viewer_events", side_effect=self.events[:2]):
            saved = check.prepare()
            start.assert_called_once_with(decline_terror=True)
            self.assertLessEqual(len(json.dumps(saved).encode("utf-8")), 8192)
            return json.loads(json.dumps(saved))

    def verify(self, saved):
        self.sent.reset_mock()
        with patch.object(check.fight, "snapshot", side_effect=self.frames[4:6]), \
                patch.object(check.sweep.pile.multi, "viewer_events", side_effect=self.events[2:4]):
            try:
                return check.verify(saved)
            finally:
                self.sent.assert_not_called()

    def test_stop_before_payment_and_verify_both_views(self):
        saved = self.prepare()
        row = self.frames[1][0]
        answer = self.events[1][0]["payload"]["result"]["payload"]
        self.sent.assert_called_once_with(SESSION, B, row["revision"],
                                          dict(submission_kind="parameterized_payload", payload=answer), row["request"])
        self.assertEqual(check.scores.public_points(saved), "A 2 CP 0 VP, B 2 CP 0 VP")
        final, first = self.verify(saved)
        self.assertEqual(first, 1)
        self.assertEqual(check.scores.public_points(final), "A 0 CP 0 VP, B 2 CP 0 VP")

    def test_stale_melee_sends_nothing(self):
        self.saved["baseline"][B] = dict(self.saved["baseline"][B], revision=0)
        with self.assertRaises(SystemExit):
            self.prepare()
        self.sent.assert_not_called()

    def test_reject_bad_defender_offers(self):
        for i in (0, 1):
            _, view, offer = self.frames[i + 2]
            choice = offer["options"][1]["payload"]
            for item, change in ((view["public_command_point_ledgers"][0], dict(command_points=1)),
                                 (choice["catalog_record"], dict(disabled=True)),
                                 (choice["target_binding"], dict(target_player_id=B)),
                                 (choice["catalog_record"]["definition"], dict(command_point_cost=1)),
                                 (self.events[i][3]["payload"], dict(attack_sequence_id="stale"))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    self.prepare()

    def test_wrong_defensive_effect(self):
        rule = self.frames[2][2]["options"][1]["payload"]["catalog_record"]["definition"]["effect_payload"]["rule_ir"]
        clause = rule["clauses"][0]
        for item, change in ((clause["effects"][0]["parameters"][2], dict(value=1)),
                             (clause["duration"]["parameters"][0], dict(value="turn"))):
            with patch.dict(item, change), self.assertRaises(SystemExit):
                check.check_rule(self.frames[2][2]["options"][1])

    def test_wrong_debit_or_target_from_either_view(self):
        saved = self.prepare()
        for i in (0, 1):
            events = self.events[2 + i]
            record, spend, use, effect = [e["payload"] for e in events[:4]]
            for item, change in ((record["result"], dict(selected_option_id=check.melee.DECLINE)),
                                 (record["request"], dict(request_id="old")),
                                 (spend, dict(applied_amount=1)), (use, dict(command_point_transaction_id="old")),
                                 (use, dict(affected_unit_instance_ids=[check.units[B]])), (use, dict(effects_resolved=False)),
                                 (effect, dict(rule_ir_hash="f" * 64)), (effect["context"], dict(target_player_id=B)),
                                 (events[3], dict(event_type="command_points_spent"))):
                with patch.dict(item, change), self.assertRaises(SystemExit):
                    self.verify(saved)

    def test_unexpected_board_or_score_changes(self):
        saved = self.prepare()
        row, view, _ = self.frames[5]
        for item, change in ((row, dict(rows="0" * 64)), (row, dict(objectives="c" * 64)),
                             (row["health"], {A: [24, 23]}), (view["public_command_point_ledgers"][0], dict(command_points=1)),
                             (view["public_command_point_ledgers"][1], dict(command_points=0)),
                             (view["public_victory_point_ledgers"][0], dict(victory_points=1, transactions=[
                                 dict(transaction_id="extra", amount=1, player_id=B)]))):
            with patch.dict(item, change), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_stale_decision_or_changed_followup(self):
        saved = self.prepare()
        row, _, hit = self.frames[4]
        events = self.events[2]
        for item, change in ((row, dict(request="defend")), (hit, dict(actor_id=A)), (hit, dict(is_parameterized=True)),
                             (events[7]["payload"]["payload"], dict(group_ids=["other"])),
                             (events[9]["payload"], dict(selected_option_id="wrong")),
                             (events[10], dict(event_id="another-roll")), (events[-1]["payload"], dict(request_id="old")),
                             (events[-2], dict(event_type="decision_recorded"))):
            with patch.dict(item, change), self.assertRaises(SystemExit):
                self.verify(saved)

    def test_different_valid_hit_dice(self):
        saved = self.prepare()
        with patch.dict(self.events[3][11]["payload"], dict(total=6, values=[6])), self.assertRaises(SystemExit):
            self.verify(saved)

    def test_invalid_receipt(self):
        saved = self.prepare()
        for item, change in ((saved, dict(session_id="other")), (saved["baseline"][A], dict(revision=True)),
                             (saved["baseline"][B]["command"], {A: 1}), (saved["baseline"][B], dict(vp="c" * 64))):
            with patch.dict(item, change), self.assertRaises(SystemExit):
                self.verify(saved)


if __name__ == "__main__":
    unittest.main()
