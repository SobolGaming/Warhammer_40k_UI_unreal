"""Synthetic 49.5.0 histories through B ending Shooting after A's five Scout rifles."""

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

decline = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_a_overwatch495.py"))))
end, first, probe, A, B = decline.end, decline.first, decline.probe, decline.A, decline.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-b-end-scout-first", "--verify-pair-b-end-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
TARGET, MODELS, UNIT = end.TARGET, end.MODELS, end.UNIT
CHECKPOINT = "primary_scoring_commit_checkpoint_recorded"


@cache
def pages(viewer, deep_first, specs, broken=False):
    history = decline.pages(viewer, deep_first, specs, broken)
    if len(history) != 11:
        return history
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    # Resume immediately after this viewer's Shooting request. Keep the
    # viewer-specific Fight or Command checkpoint in its original position.
    events, template = end.suffix(viewer, history[5][1]["projection"]["pending_decision"])
    at = next(i for i, e in enumerate(events) if e["event_type"] == "decision_requested"
              and e["payload"]["decision_type"] == decline.SHOOTING)
    tail = events[at + 1:]
    snapshots = view["primary_rules_unit_turn_start_snapshots"]
    evidence, = [e["payload"] for e in tail if e["event_type"] == end.EVIDENCE]
    third = evidence["primary_rules_unit_turn_start_snapshot"]
    third.update(snapshot_id=f"primary-rules-unit-turn-start:{first.GAME}:round-02:{A}",
                 source_id=f"{first.GAME}:primary-rules-unit-turn-start:round-02:{A}",
                 rules_unit_memberships=deepcopy(snapshots[1]["rules_unit_memberships"]))
    snapshots.append(deepcopy(third))
    pending = template["pending_decision"]
    pending.update(deepcopy(tail[-1]["payload"]))
    key = pending["request_id"]
    view.update(active_player_id=A, battle_round=2, current_battle_phase="movement", pending_decision=pending,
                public_command_point_ledgers=template["public_command_point_ledgers"])
    view["battlefield_view"]["interaction"] = dict(template["battlefield_view"]["interaction"], request_id=key)
    meta["lifecycle_status"].update(pending_request_id=key, decision_type=UNIT, actor_id=A)
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=tail)
    return [*history, end.finish(meta, data, delta)]


class PairBEnd495(unittest.TestCase):
    get = decline.PairAOverwatch495.get
    setUp = decline.PairAOverwatch495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 11)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_b_end(self.saved, mode)
        self.assertEqual((self.index, self.calls), (11, [A, A, A, B, B, B] * 12))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_skip_b_scouts_once_and_stop_before_a_selects_a_unit(self):
        for deep_first, mode in ORDERS:
            for losses, specs in ((0, end.volley(0)), (1, end.last.DEFAULT), (2, end.volley(2))):
                with self.subTest(deep_first=deep_first, losses=losses):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=A, actor=A, kind=UNIT, phase="movement",
                                                            battle_round=2, cp=3, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for viewer, history in self.pages.items():
                        events = history[-1][2]["events"]
                        self.assertEqual(len(events), 57)
                        record = events[0]["payload"]
                        self.assertEqual(record["request"], history[-2][2]["events"][-1]["payload"])
                        self.assertEqual(record["result"]["selected_option_id"], decline.COMPLETE)
                        self.assertEqual(record["result"]["payload"]["skipped_unit_ids"], [TARGET])
                        scoring, = [e["payload"]["checkpoint"] for e in events if e["event_type"] == CHECKPOINT]
                        self.assertEqual((scoring["player_id"], scoring["phase"]),
                                         (viewer, "command" if viewer == A else "fight"))
                        self.assertEqual([o["option_id"] for o in events[-1]["payload"]["options"]],
                                         [first.DEEP, first.SCOUT, probe.VEHICLE])

    def test_only_the_verified_decline_permits_the_eleventh_prompt(self):
        for losses, broken, reason in ((2, True, "coherency casualty"), (3, False, "Insane Bravery"),
                                       (4, False, "Insane Bravery"), (5, False, "round-two Movement")):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, f"P5-B-END495 incomplete.*{reason}.*unanswered"):
                self.verify()
            self.assertEqual((self.index, self.calls), (7, [A, A, A, B, B, B] * 8))
        self.stage()
        with self.assertRaisesRegex(SystemExit, "B End Shooting mode"):
            self.verify(decline.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "A Fire Overwatch mode"):
            probe.verify_pair_a_overwatch(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 10 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_b_end(self.saved, SCOUT_FIRST)
        self.assertEqual((self.index, self.calls), (10, [A, A, A, B, B, B] * 11))
        for viewer in (A, B):
            _, data, delta = self.pages[viewer][-2]
            for row, change in (
                (delta["events"][0]["payload"]["result"], dict(actor_id=B)),
                (delta["events"][1]["payload"], dict(player_id=B)),
                (data["projection"]["pending_decision"]["options"][-1]["payload"], dict(skipped_unit_ids=[])),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 10)

    def test_only_the_issued_completion_can_skip_exactly_b_scouts(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            answer, declared, done = [e["payload"] for e in events[:3]]
            request, result = answer["request"], answer["result"]
            foreign = self.pages[other][-1][2]["events"][0]["payload"]
            scout, completion = request["options"]
            for row, change in (
                (request, dict(request_id=foreign["request"]["request_id"])),
                (request, dict(actor_id=A)), (request, dict(options=[completion])),
                (completion["payload"], dict(skipped_unit_ids=[first.DEEP])),
                (result, dict(request_id=foreign["result"]["request_id"])),
                (result, dict(actor_id=A)), (result, dict(decision_type="select_shooting_type")),
                (result, dict(selected_option_id=TARGET, payload=scout["payload"])),
                (result["payload"], dict(skipped_unit_ids=[])), (result["payload"], dict(battle_round=2)),
                (result["payload"], dict(submission_kind="select_shooting_unit")),
                (declared, dict(skipped_unit_ids=[TARGET, first.DEEP])), (declared, dict(active_player_id=A)),
                (done, dict(skipped_unit_ids=[first.SCOUT])), (done, dict(phase_body_status="shooting_phase_complete")),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_both_boundaries_require_exactly_the_viewer_scoped_scoring_event(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            scoring, = [e["payload"] for e in events if e["event_type"] == CHECKPOINT]
            other_scoring, = [e["payload"] for e in self.pages[other][-1][2]["events"] if e["event_type"] == CHECKPOINT]
            control = events[3]["payload"]["record_ids"][0]
            for row, change in (
                (scoring, other_scoring), (scoring, dict(scoring_player_id=other)),
                (scoring, dict(objective_control_record_id=control)),
                (scoring["checkpoint"], dict(active_secondary_mission_card_jsons=[])),
                (scoring["checkpoint"], dict(active_secondary_mission_ids=[])),
                (scoring["checkpoint"], dict(player_id=other)),
            ):
                with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "scoring checkpoint"):
                    self.verify()
            for event in events:
                if event["event_type"] == "timing_window_opened":
                    window = event["payload"]["timing_window"]
                    if window["descriptor"]["trigger_kind"] in ("end_battle_round", "start_battle_round"):
                        with patch.dict(window, active_player_id=B), \
                                self.assertRaisesRegex(SystemExit, "boundary timing"):
                            self.verify()
            for kind, change in (
                ("charge_phase_completed", dict(skipped_unit_ids=[TARGET])),
                ("fight_phase_completed", dict(active_player_id=A)),
                ("command_points_gained", dict(applied_amount=2)),
                ("battle_shock_step_completed", dict(battle_shock_test_count=1)),
                ("movement_phase_entered", dict(battle_round=1)),
            ):
                row = next(e["payload"] for e in events if e["event_type"] == kind)
                with self.subTest(viewer=viewer, kind=kind), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_final_delta_rejects_missing_events_reused_aliases_and_later_answers(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            view, events = data["projection"], delta["events"]
            prior = history[-2][2]["events"]
            old = prior[0]
            window = prior[6]["payload"]["timing_window"]["window_id"]
            for row, change in (
                (events[0], dict(event_id=old["event_id"])),
                (events[0]["payload"], dict(record_id=old["payload"]["record_id"])),
                (events[0]["payload"]["result"], dict(result_id=old["payload"]["result"]["result_id"])),
                (events[4]["payload"]["timing_window"], dict(window_id=window)),
            ):
                with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
            key = history[-2][0]["lifecycle_status"]["pending_request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                    patch.dict(view["pending_decision"], request_id=key), \
                    patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(events[-1]["payload"], request_id=key), self.assertRaisesRegex(SystemExit, "repeated"):
                self.verify()
            for change in ("missing", "duplicate", "answered"):
                altered = deepcopy(history[-1])
                tail = altered[2]["events"]
                if change == "missing":
                    tail.pop(next(i for i, e in enumerate(tail) if e["event_type"] == CHECKPOINT))
                elif change == "duplicate":
                    tail.insert(2, deepcopy(tail[1]))
                else:
                    tail.append(dict(event_type="decision_recorded", event_id="view-event-" + "f" * 64, payload={}))
                with patch.dict(self.pages, {viewer: [*history[:-1], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_round_two_retains_wounds_placements_missions_points_and_each_viewers_cursor(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            view = data["projection"]
            cards = view["model_display_by_id"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            wounded, = [m for m in MODELS if cards[m]["wounds_remaining"] == 1]
            dead, = [m for m in MODELS if cards[m]["wounds_remaining"] == 0]
            reserve, = [m for m, row in models.items() if row["state"] == "reserves"]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (data, dict(retention_limit=10)),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(from_revision=delta["from_revision"] + 1)), (delta, dict(has_more=True)),
                (delta, dict(resync_required=True)),
                (delta, dict(projection_state_hash=history[-2][0]["projection_state_hash"])),
                (delta["events"][-1], dict(sequence_number=delta["events"][0]["sequence_number"])),
                (view, dict(active_player_id=B)), (view, dict(battle_round=1)),
                (view, dict(current_battle_phase="command")),
                (view, dict(public_stratagem_use_records=[{}])),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][-1], dict(status="discarded")),
                (view["public_command_point_ledgers"][0], dict(command_points=2)),
                (view["public_command_point_ledgers"][1]["transactions"][-1], dict(amount=2)),
                (view["public_command_point_ledgers"][0]["transactions"][0], dict(cap_exempt=False)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["unit_display_by_id"][TARGET], dict(keywords=[])),
                (cards[dead], dict(faction_keywords=[])), (cards[wounded], dict(wounds_remaining=2)),
                (cards[dead], dict(wounds_remaining=1)), (cards[reserve], dict(wounds_remaining=11)),
                (models[wounded]["pose"]["position"], dict(x_inches=99)),
                (models[dead], dict(state="placed", pose=models[wounded]["pose"])),
                (models[reserve], dict(state="placed", pose=models[wounded]["pose"])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            for field, name in (("event_cursor", "next_cursor"), ("projection_state_hash", "projection_state_hash")):
                retired = history[4][0][field]
                with patch.dict(meta, {field: retired}), patch.dict(data, {field: retired}), \
                        patch.dict(delta, {name: retired}), \
                        patch.dict(view, projection_state_hash=meta["projection_state_hash"]), \
                        self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()

    def test_third_snapshot_uses_the_surviving_members_and_a_has_all_three_movement_options(self):
        self.stage(specs=end.volley(2))
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view, events = data["projection"], delta["events"]
            snapshots = view["primary_rules_unit_turn_start_snapshots"]
            evidence, = [e["payload"]["primary_rules_unit_turn_start_snapshot"]
                         for e in events if e["event_type"] == end.EVIDENCE]
            self.assertEqual(snapshots[2]["rules_unit_memberships"], snapshots[1]["rules_unit_memberships"])
            member, = [m for m in evidence["rules_unit_memberships"] if m["rules_unit_instance_id"] == TARGET]
            component, = member["component_memberships"]
            self.assertEqual(len(component["evaluated_model_instance_ids"]), 3)
            with patch.dict(component, evaluated_model_instance_ids=MODELS), patch.dict(snapshots[2], evidence), \
                    self.assertRaisesRegex(SystemExit, "changed turn-start units"):
                self.verify()
            pending = view["pending_decision"]
            deep, scouts, reserve = pending["options"]
            for row, change in (
                (snapshots[1], dict(rules_unit_memberships=[])),
                (snapshots[2], dict(snapshot_id=snapshots[1]["snapshot_id"])),
                (view, dict(primary_rules_unit_turn_start_snapshots=snapshots[:2])),
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(pending_decision=None)),
                (view, dict(pending_proposal={})), (pending, dict(actor_id=B)),
                (pending, dict(decision_type="select_movement_action")), (pending, dict(is_parameterized=True)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[first.SCOUT])),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[])),
                (events[-1]["payload"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            for row, change in (
                (pending, dict(options=[deep, scouts])), (pending, dict(options=[deep, deep, reserve])),
                (pending["payload"], dict(battle_round=1)), (scouts["payload"], dict(model_instance_ids=MODELS)),
                (reserve["payload"], dict(unit_location="battlefield")),
            ):
                with patch.dict(row, change), \
                        patch.dict(events[-1]["payload"], deepcopy(probe.fresh.decision(pending))), \
                        self.assertRaisesRegex(SystemExit, "Movement offer"):
                    self.verify()

    def test_cli_reports_only_the_verified_stop_without_identifiers_or_receipt_changes(self):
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
        self.stage(specs=end.volley(3))
        with self.assertRaisesRegex(SystemExit, "incomplete.*Insane Bravery") as interrupted:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.stage()
        del self.pages[B][-1][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as malformed:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        passed = "\n".join(line for line in report.splitlines() if line.startswith("PASS - "))
        for phrase in ("PASS - both histories", "Deep Strike completed Normal Shooting without attacks.",
                       "B selected 4 surviving Scouts and chose Remain Stationary.", "B lost 1 Scout.",
                       "A declined Fire Overwatch once for free.", "Four Fixed cards, 3 CP and 0 VP each.",
                       "B ended Shooting once, skipping only B's Scouts.",
                       "A's first round-two Movement choice unanswered."):
            self.assertEqual(passed.count(phrase), 2)
        self.assertEqual(report.count("As B choose End Shooting, skipping only B's Scouts."), 3)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, TARGET, str(root)):
            self.assertNotIn(private, report + str(interrupted.exception) + str(malformed.exception))
