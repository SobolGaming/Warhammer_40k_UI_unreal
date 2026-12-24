"""Synthetic 49.5.0 histories through A's free decline after B holds the surviving Scouts."""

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

hold = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_b_hold495.py"))))
end, first, probe, A, B = hold.end, hold.first, hold.probe, hold.A, hold.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-a-overwatch-scout-first", "--verify-pair-a-overwatch-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
TARGET, MODELS = hold.TARGET, hold.MODELS
SHOOTING, COMPLETE = "select_shooting_unit", "complete_shooting_phase"
EVENTS = ["decision_recorded", "stratagem_window_declined", "reaction_window_resolved",
          "reaction_parent_resumed", "timing_window_resolved", "battle_phase_completed",
          "timing_window_opened", "timing_window_resolved", "decision_requested"]


@cache
def pages(viewer, deep_first, specs, broken=False):
    history = hold.pages(viewer, deep_first, specs, broken)
    if len(history) != 10:
        return history
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    # Continue the same turn fixture as the hold. Its repeated decision
    # records must carry this viewer's unchanged Fire Overwatch catalog.
    template = history[5][1]["projection"]["pending_decision"]
    events, _ = end.suffix(viewer, template)
    start = next(i for i, e in enumerate(events) if e["event_type"] == "reaction_window_opened") + 2
    tail = events[start:start + 9]
    record = tail[0]["payload"]
    record["request"] = deepcopy(probe.fresh.decision(view["pending_decision"]))
    for event in tail[2:4]:
        event["payload"]["decision_record"] = deepcopy(record)

    meta["lifecycle_status"].update(actor_id=B)
    view.update(current_battle_phase="shooting", pending_decision=deepcopy(template), pending_proposal=None)
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=tail)
    final = end.loop.declare.prior.project((meta, data, delta), tail[-1]["payload"])
    return [*history, final]


class PairAOverwatch495(unittest.TestCase):
    get = hold.PairBHold495.get
    setUp = hold.PairBHold495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 10)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_a_overwatch(self.saved, mode)
        self.assertEqual((self.index, self.calls), (10, [A, A, A, B, B, B] * 11))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_keep_every_survivor_and_stop_before_b_shoots(self):
        for deep_first, mode in ORDERS:
            for losses, specs in ((0, end.volley(0)), (1, end.last.DEFAULT), (2, end.volley(2))):
                with self.subTest(deep_first=deep_first, losses=losses):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=B, actor=B, kind=SHOOTING, phase="shooting",
                                                            battle_round=1, cp=2, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        events = history[-1][2]["events"]
                        self.assertEqual([e["event_type"] for e in events], EVENTS)
                        self.assertEqual(events[0]["payload"]["request"], history[-2][2]["events"][-1]["payload"])
                        options = events[-1]["payload"]["options"]
                        self.assertEqual([o["option_id"] for o in options], [TARGET, COMPLETE])
                        self.assertEqual(options[-1]["payload"]["skipped_unit_ids"], [TARGET])

    def test_only_a_verified_hold_permits_the_tenth_prompt(self):
        for deep_first, mode in ORDERS:
            for losses, broken, reason in ((2, True, "coherency casualty"), (3, False, "Insane Bravery"),
                                           (4, False, "Insane Bravery"), (5, False, "round-two Movement")):
                with self.subTest(deep_first=deep_first, losses=losses):
                    self.stage(deep_first, end.volley(losses), broken)
                    with self.assertRaisesRegex(SystemExit, f"P5-A-OW495 incomplete.*{reason}.*unanswered"):
                        self.verify(mode)
                    self.assertEqual((self.index, self.calls), (7, [A, A, A, B, B, B] * 8))
        self.stage()
        with self.assertRaisesRegex(SystemExit, "A Fire Overwatch mode"):
            self.verify(hold.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "B Scout hold mode"):
            probe.verify_pair_b_hold(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 9 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_a_overwatch(self.saved, SCOUT_FIRST)
        self.assertEqual((self.index, self.calls), (9, [A, A, A, B, B, B] * 10))
        for viewer in (A, B):
            pending = self.pages[viewer][-2][1]["projection"]["pending_decision"]
            with patch.dict(pending["payload"], declinable=False), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 9)

    def test_decline_binds_the_issued_reaction_result_and_suspended_movement_window(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            foreign = self.pages[other][-1][2]["events"][0]["payload"]
            events = history[-1][2]["events"]
            record, decline, resolved, resumed, movement, phase, opened, closed, asked = [e["payload"] for e in events]
            result = record["result"]
            reaction = record["request"]["payload"]["reaction_window"]["timing_window"]
            self.assertEqual(movement, history[-2][2]["events"][4]["payload"])
            self.assertNotEqual(reaction["window_id"], movement["timing_window"]["window_id"])
            for row, change in (
                (record["request"], dict(request_id=foreign["request"]["request_id"])),
                (record["request"]["payload"], dict(declinable=False)),
                (result, dict(request_id=foreign["result"]["request_id"])), (result, dict(actor_id=B)),
                (result, dict(selected_option_id="decline_stratagem_window")),
                (result, dict(payload={"proposal": {}})), (result["payload"], dict(proposal=None)),
                (decline, dict(player_id=B)), (decline, dict(active_player_id=A)),
                (decline, dict(timing_window_id=movement["timing_window"]["window_id"])),
                (decline, dict(result_id=foreign["result"]["result_id"])),
                (resolved, dict(parent_step="move_units")), (resolved["decision_record"], dict(result={})),
                (resumed, dict(parent_phase="shooting")), (resumed, dict(reaction_window={})),
                (resumed["decision_record"], dict(request=foreign["request"])),
                (movement["timing_window"], dict(window_id=reaction["window_id"])),
                (movement, dict(resolution_order=[])), (phase, dict(completed_phase="command")),
                (phase, dict(active_player_id=A)), (phase, dict(next_phase="charge")),
                (opened["timing_window"]["descriptor"], dict(trigger_kind="end_phase")),
                (closed["timing_window"], dict(active_player_id=A)),
                (asked, dict(request_id=self.pages[other][-1][0]["lifecycle_status"]["pending_request_id"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_nine_new_events_only_and_no_reused_aliases_from_earlier_pages(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            pending = data["projection"]["pending_decision"]
            events = delta["events"]
            old = history[6][2]["events"][0]
            movement_window = events[4]["payload"]["timing_window"]["window_id"]
            for row, change in (
                (events[0], dict(event_id=old["event_id"])),
                (events[0]["payload"], dict(record_id=old["payload"]["record_id"])),
                (events[0]["payload"]["result"], dict(result_id=old["payload"]["result"]["result_id"])),
                (events[6]["payload"]["timing_window"], dict(window_id=movement_window)),
            ):
                with patch.dict(row, change), self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
            # Matching copies of the already consumed Overwatch alias still fail.
            key = history[-2][0]["lifecycle_status"]["pending_request_id"]
            with patch.dict(meta["lifecycle_status"], pending_request_id=key), patch.dict(pending, request_id=key), \
                    patch.dict(data["projection"]["battlefield_view"]["interaction"], request_id=key), \
                    patch.dict(events[-1]["payload"], request_id=key), \
                    self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()
            for i, event in enumerate(events):
                with self.subTest(viewer=viewer, index=i), patch.dict(event, event_type=EVENTS[(i + 1) % 9]), \
                        self.assertRaisesRegex(SystemExit, "unexpected public event"):
                    self.verify()
            for change in ("missing", "duplicate", "answered"):
                altered = deepcopy(history[-1])
                tail = altered[2]["events"]
                if change == "missing":
                    tail.pop(3)
                elif change == "duplicate":
                    tail.insert(2, deepcopy(tail[1]))
                else:
                    tail.append(dict(event_type="decision_recorded", event_id="view-event-" + "f" * 64, payload={}))
                with patch.dict(self.pages, {viewer: [*history[:-1], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_shooting_offers_only_b_scouts_and_completion_skipping_that_unit(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            pending = view["pending_decision"]
            interaction = view["battlefield_view"]["interaction"]
            old = self.pages[viewer][-2][0]["lifecycle_status"]["pending_request_id"]
            for row, change in (
                (meta["lifecycle_status"], dict(actor_id=A)),
                (meta["lifecycle_status"], dict(pending_request_id=old)),
                (view, dict(pending_proposal={})), (view, dict(pending_decision=None)),
                (pending, dict(actor_id=A)), (pending, dict(decision_type="select_shooting_type")),
                (pending, dict(is_parameterized=True)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[TARGET])),
                (pending["interaction"]["constraints"], dict(entity_kinds=["model"])),
                (interaction, dict(selected_or_acting_entity_ids=[TARGET])),
                (interaction, dict(legal_candidate_refs=[])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            # Invalid even if the delta and projection agree on a substitute offer.
            scout, complete = pending["options"]
            for row, change in (
                (pending["payload"], dict(active_player_id=A)), (pending, dict(options=[complete])),
                (pending, dict(options=[scout, scout, complete])), (pending, dict(options=[scout])),
                (scout, dict(option_id=first.SCOUT)), (scout["payload"], dict(unit_instance_id=first.DEEP)),
                (complete["payload"], dict(skipped_unit_ids=[])),
                (complete["payload"], dict(skipped_unit_ids=[TARGET, first.DEEP])),
                (complete["payload"], dict(skipped_unit_ids=[first.SCOUT])),
            ):
                with patch.dict(row, change), \
                        patch.dict(delta["events"][-1]["payload"], deepcopy(probe.fresh.decision(pending))), \
                        self.assertRaisesRegex(SystemExit, "wrong Shooting actor, phase or unit options"):
                    self.verify()

    def test_final_views_retain_damage_positions_missions_ledgers_and_own_cursors(self):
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
            old = history[4][0]["event_cursor"]
            with patch.dict(meta, event_cursor=old), patch.dict(data, event_cursor=old), \
                    patch.dict(delta, next_cursor=old), self.assertRaisesRegex(SystemExit, "repeated or changed"):
                self.verify()
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (data, dict(retention_limit=10)),
                (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(projection_state_hash=history[-2][0]["projection_state_hash"])),
                (delta["events"][1], dict(sequence_number=delta["events"][0]["sequence_number"])),
                (view, dict(active_player_id=A)), (view, dict(current_battle_phase="movement")),
                (view, dict(battle_round=2)), (view, dict(public_stratagem_use_records=[{}])),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][-1], dict(status="discarded")),
                (view["public_command_point_ledgers"][0], dict(command_points=1)),
                (view["public_command_point_ledgers"][1]["transactions"][-1], dict(transaction_id="stale")),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["primary_rules_unit_turn_start_snapshots"][1], dict(rules_unit_memberships=[])),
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

    def test_cli_confirms_only_full_routes_without_writing_or_revealing_private_data(self):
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
        for phrase in ("PASS - both histories", "Deep Strike completed Normal Shooting without attacks.",
                       "B selected 4 surviving Scouts and chose Remain Stationary.", "B lost 1 Scout.",
                       "A declined Fire Overwatch once for free.", "Four Fixed cards, 2 CP and 0 VP each.",
                       "B's choice between the surviving Scout unit and End Shooting unanswered."):
            self.assertEqual(report.count(phrase), 2)
        self.assertEqual(report.count("As A decline Fire Overwatch for free"), 3)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, TARGET, str(root),
                        "A's Fire Overwatch unanswered"):
            self.assertNotIn(private, report + str(interrupted.exception) + str(malformed.exception))
