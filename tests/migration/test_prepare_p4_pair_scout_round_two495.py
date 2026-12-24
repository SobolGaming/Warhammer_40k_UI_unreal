"""Synthetic Core 49.5.0 player histories through round two after A's five Scout rifles."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).resolve().parent
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_b_end495.py")))
second = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_second495.py")))
end, first, probe, A, B = prior.end, prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST = "--verify-pair-scout-round-two-scout-first"
DEEP_FIRST = "--verify-pair-scout-round-two-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
WOUNDED = (end.last.EMPTY,) * 4 + (end.last.INJURY,)
ACTION = "select_movement_action"


@cache
def pages(viewer, deep_first, specs, broken=False, vehicle_second=False):
    history = prior.pages(viewer, deep_first, specs, broken)
    if len(history) != 12:
        return history
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    # Reuse only the five round-two answers. The first record belongs to
    # this viewer's unanswered Movement request immediately after B's turn.
    latest, final, stream = second.replies(viewer, deep_first, vehicle_second=vehicle_second)
    events = stream["events"][-15:]
    issued = probe.fresh.decision(view["pending_decision"])
    events[0]["payload"]["request"] = deepcopy(issued)
    events[0]["payload"]["result"]["request_id"] = issued["request_id"]
    events[1]["payload"]["request_id"] = issued["request_id"]
    meta["lifecycle_status"] = latest["lifecycle_status"]
    view["pending_decision"] = final["projection"]["pending_decision"]
    view["battlefield_view"]["interaction"] = final["projection"]["battlefield_view"]["interaction"]
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return [*history, end.finish(meta, data, delta)]


class PairScoutRoundTwo495(unittest.TestCase):
    get = prior.PairBEnd495.get
    setUp = prior.PairBEnd495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 12)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_round_two(self.saved, mode)
        self.assertEqual((self.index, self.calls), (12, [A, A, A, B, B, B] * 13))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_intact_wounded_and_depleted_stop_before_ingress(self):
        for deep_first, mode in ORDERS:
            for losses, specs in ((0, end.volley(0)), (0, WOUNDED), (1, end.last.DEFAULT), (2, end.volley(2))):
                with self.subTest(deep_first=deep_first, specs=specs):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=A, actor=A, kind=ACTION, phase="movement",
                                                            battle_round=2, cp=3, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        _, data, delta = history[-1]
                        view, events = data["projection"], delta["events"]
                        self.assertEqual(len(events), 15)
                        self.assertEqual([e["payload"]["result"]["selected_option_id"] for e in events[::3]],
                                         [first.SCOUT, "remain_stationary", first.DEEP, "remain_stationary",
                                          first.VEHICLE])
                        self.assertEqual([o["option_id"] for o in view["pending_decision"]["options"]],
                                         ["ingress", "remain_stationary"])
                        cards = view["model_display_by_id"]
                        self.assertEqual(sum(cards[m]["wounds_remaining"] == 1 for m in prior.MODELS),
                                         int(specs in (WOUNDED, end.last.DEFAULT)))

    def test_prior_closure_and_correct_receipt_required_before_the_twelfth_prompt(self):
        self.stage()
        for wrong in (prior.SCOUT_FIRST, second.SCOUT_FIRST, "--verify-pair-scout-second-scout-first"):
            with self.assertRaisesRegex(SystemExit, "Scout round-two mode"):
                self.verify(wrong)
        with self.assertRaisesRegex(SystemExit, "B End Shooting mode"):
            probe.verify_pair_b_end(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for losses, broken, reason in ((2, True, "coherency casualty"), (3, False, "Insane Bravery"),
                                       (5, False, "round-two Movement")):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, f"P4-SCOUT-ROUND-TWO495 incomplete.*{reason}.*unanswered"):
                self.verify()
            self.assertEqual(self.index, 7)
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 11 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_round_two(self.saved, SCOUT_FIRST)
        self.assertEqual((self.index, self.calls), (11, [A, A, A, B, B, B] * 12))
        for viewer in (A, B):
            events = self.pages[viewer][-2][2]["events"]
            with patch.dict(events[0]["payload"]["result"]["payload"], skipped_unit_ids=[]), \
                    self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 11)

    def test_exact_five_answers_and_effects_bind_each_players_issued_choices(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            foreign = self.pages[other][-1][2]["events"]
            for i in range(0, 15, 3):
                record, effect, following = [e["payload"] for e in events[i:i + 3]]
                foreign_key = foreign[i]["payload"]["request"]["request_id"]
                for row, change in (
                    (record["request"], dict(request_id=foreign_key)),
                    (record["result"], dict(actor_id=B)),
                    (record["result"], dict(selected_option_id="advance" if i in (3, 9) else prior.TARGET)),
                    (record["result"]["payload"], dict(unit_instance_id=prior.TARGET)),
                    (effect, dict(battle_round=1)), (effect, dict(request_id=foreign_key)),
                    (effect, dict(unit_instance_id=prior.TARGET)), (following, dict(actor_id=B)),
                ):
                    with self.subTest(viewer=viewer, answer=i // 3, field=next(iter(change))), \
                            patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()
            for i in (2, 5, 8, 11):
                issued, echoed = events[i]["payload"], events[i + 1]["payload"]["request"]
                for change in (dict(options=issued["options"][1:]),
                               dict(payload=dict(issued["payload"], source_rule_id="other"))):
                    with patch.dict(issued, change), patch.dict(echoed, change), \
                            self.assertRaisesRegex(SystemExit, "Movement offer"):
                        self.verify()
            # Valid alternate unit choices still fail the required order.
            alternate = pages(viewer, False, end.last.DEFAULT, vehicle_second=True)[-1][2]["events"]
            events[:-1] = deepcopy(alternate[:-1])
            with self.assertRaisesRegex(SystemExit, "wrong round-two Movement order"):
                self.verify()
            self.stage()

    def test_aliases_checkpoints_and_event_count_cannot_be_replayed(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            view, events = data["projection"], delta["events"]
            old = history[-2][2]["events"][0]
            for row, change in (
                (events[2], dict(event_id=old["event_id"])),
                (events[6]["payload"], dict(record_id=old["payload"]["record_id"])),
                (events[9]["payload"]["result"], dict(result_id=old["payload"]["result"]["result_id"])),
                (events[12]["payload"], dict(record_id=events[0]["payload"]["record_id"])),
            ):
                with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
            for key in (history[-2][0]["lifecycle_status"]["pending_request_id"],
                        history[5][0]["lifecycle_status"]["pending_request_id"], events[2]["payload"]["request_id"]):
                with patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                        patch.dict(view["pending_decision"], request_id=key), \
                        patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                        patch.dict(events[-1]["payload"], request_id=key), self.assertRaisesRegex(SystemExit, "repeated"):
                    self.verify()
            for row, change in (
                (meta["visibility"], dict(player_id=other)),
                (events[5], dict(sequence_number=events[2]["sequence_number"])),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for change in ("missing", "duplicate", "answered"):
                altered = deepcopy(history[-1])
                tail = altered[2]["events"]
                if change == "missing":
                    tail.pop(4)
                elif change == "duplicate":
                    tail.insert(7, deepcopy(tail[6]))
                else:
                    tail.append(dict(event_type="decision_recorded", event_id="view-event-" + "e" * 64,
                                     payload=dict(request=tail[-1]["payload"], result=dict(selected_option_id="ingress"))))
                with patch.dict(self.pages, {viewer: [*history[:-1], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_pending_vehicle_action_requires_both_options_and_matching_interactions(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            pending = view["pending_decision"]
            ingress, hold = pending["options"]
            for row, change in (
                (meta["lifecycle_status"], dict(actor_id=B)),
                (view, dict(pending_decision=None)), (view, dict(pending_proposal={})),
                (pending, dict(actor_id=B)), (pending, dict(is_parameterized=True)),
                (pending, dict(decision_type=prior.UNIT)),
                (pending["interaction"], dict(selected_entity_ids=[first.DEEP])),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=["ingress"])),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[])),
                (delta["events"][-1]["payload"], dict(request_id="view-request-" + "d" * 64)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            for row, change in (
                (pending, dict(options=[ingress])), (pending, dict(options=[hold, hold])),
                (pending["payload"], dict(unit_instance_id=first.DEEP)), (pending["payload"], dict(battle_round=1)),
                (ingress["payload"], dict(reserve_origin="other")), (hold["payload"], dict(unit_location="battlefield")),
            ):
                with patch.dict(row, change), \
                        patch.dict(delta["events"][-1]["payload"], deepcopy(probe.fresh.decision(pending))), \
                        self.assertRaisesRegex(SystemExit, "Movement offer"):
                    self.verify()

    def test_preserve_damage_and_turn_start_positions_missions_reserve_and_points(self):
        self.stage()
        for viewer in (A, B):
            _, data, _ = self.pages[viewer][-1]
            view = data["projection"]
            cards, models = view["model_display_by_id"], view["battlefield_view"]["authoritative"]["models_by_id"]
            dead, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 0]
            wounded, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 1]
            reserve, = first.prior.UNITS[first.VEHICLE]
            turns = view["primary_rules_unit_turn_start_snapshots"]
            for row, change in (
                (view, dict(active_player_id=B)), (view, dict(battle_round=1)),
                (view, dict(current_battle_phase="shooting")), (view, dict(public_stratagem_use_records=[{}])),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][3], dict(battle_round=2)),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_command_point_ledgers"][0]["transactions"][-1], dict(amount=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (turns[2], dict(rules_unit_memberships=turns[0]["rules_unit_memberships"])),
                (view["unit_display_by_id"][prior.TARGET], dict(keywords=[])),
                (cards[dead], dict(faction_keywords=[])), (cards[wounded], dict(wounds_remaining=2)),
                (cards[reserve], dict(wounds_remaining=11)), (models[dead], dict(pose=models[wounded]["pose"])),
                (models[reserve], dict(state="placed", pose=models[wounded]["pose"])),
                (models[wounded]["pose"]["position"], dict(x_inches=99)),
                (models[first.prior.UNITS[first.SCOUT][0]]["pose"]["position"], dict(y_inches=43)),
                (models[first.prior.UNITS[first.DEEP][0]]["pose"], dict(facing_degrees=90)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
        self.stage(specs=WOUNDED)
        for viewer in (A, B):
            cards = self.pages[viewer][-1][1]["projection"]["model_display_by_id"]
            wounded, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 1]
            other = next(m for m in prior.MODELS if m != wounded)
            with patch.dict(cards[wounded], wounds_remaining=2), patch.dict(cards[other], wounds_remaining=1), \
                    self.assertRaisesRegex(SystemExit, "changed Scout wounds"):
                self.verify()

    def test_cli_checks_both_histories_and_leaves_the_receipt_and_identifiers_private(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep_first, mode in ORDERS:
            self.stage(deep_first)
            probe.run([mode, str(receipt)])
        self.stage()
        del self.pages[B][-1][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as malformed:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        passed = "\n".join(line for line in report.splitlines() if line.startswith("PASS - "))
        for phrase in ("PASS - both histories", "B lost 1 Scout.", "Four Fixed cards, 3 CP and 0 VP each.",
                       "B ended Shooting once, skipping only B's Scouts.",
                       "In round two A held the Scouts and Deep Strike and selected the reserve vehicle.",
                       "A's choice between Ingress and Remain Stationary unanswered."):
            self.assertEqual(passed.count(phrase), 2)
        self.assertEqual(report.count("Press Enter with Ingress unanswered."), 3)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, first.VEHICLE, prior.TARGET, str(root)):
            self.assertNotIn(private, report + str(malformed.exception))


if __name__ == "__main__":
    unittest.main()
