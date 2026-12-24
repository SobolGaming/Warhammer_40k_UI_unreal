"""Synthetic 49.5.0 player GETs through all allocations for one Scout rifle."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

prior = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_allocate495.py"))))
first, probe, A, B, MODELS = prior.first, prior.probe, prior.A, prior.B, prior.MODELS
MISS, FAIL, WOUND, CRITICAL = prior.MISS, prior.FAIL, prior.WOUND, prior.CRITICAL
SCOUT_FIRST = "--verify-pair-scout-second-scout-first"
DEEP_FIRST = "--verify-pair-scout-second-deep-first"


def second_page(viewer, deep, prefix, middle, passed, choice):
    # B's second offer has new extremes. A sees the same members in a
    # different order. Neither previous offer gives the current position.
    meta, data, delta = middle
    view = data["projection"]
    pending = view["pending_decision"]
    if viewer == B:
        pending["options"] = [pending["options"][i] for i in (1, 0, 4, 3, 2)]
        ids = [o["option_id"] for o in pending["options"]]
        pending["interaction"]["constraints"]["candidate_option_ids"] = ids
        view["battlefield_view"]["interaction"]["legal_candidate_refs"] = [
            dict(reference_kind="decision_option", reference_id=m) for m in ids]
        delta["events"][-1]["payload"] = deepcopy(probe.fresh.decision(pending))
    if choice is None:
        choice = 3 if deep else 0

    # Feed the existing one-die fixture only the original wound and armour
    # window that belong to this outstanding attack. Its GET starts at the
    # second request and contains no repeated rolls or opportunities.
    index = pending["payload"]["attack_context"]["attack_index"]
    face = pending["payload"]["save_die"]["value"]
    history = prefix[2]["events"]
    windows = [e for e in history if e["event_type"] == "decision_requested"
               and e["payload"]["decision_type"] == "use_stratagem" and e["payload"]["actor_id"] == B]
    wounds = [e for e in history if e["event_type"] == prior.STEP and e["payload"]["step"] == "wound"]
    source = meta, data, dict(delta, events=[windows[index], wounds[index], delta["events"][-1]])
    with patch.dict(first.BASE, {viewer: first.BASE[viewer] + 2000}):
        attacks = (MISS, WOUND) if index else (WOUND, MISS)
        return prior.tail(viewer, source, deep, attacks, (face,), (passed,), choice)


class PairSecondAllocate495(unittest.TestCase):
    setUp = prior.PairAllocate495.setUp

    def stage(self, deep=False, attacks=(CRITICAL, CRITICAL), faces=(6, 5), passed=(True, True), choice=None):
        self.prefix = {p: prior.prefix(p, deep, attacks, faces) for p in (A, B)}
        self.middle = {p: prior.tail(p, self.prefix[p], deep, attacks, faces, passed, None) for p in (A, B)} if faces else {}
        self.final = {}
        if len(faces) == 2 and passed[0]:
            self.final = {p: second_page(p, deep, self.prefix[p], self.middle[p], passed[1], choice) for p in (A, B)}
        self.responses = self.prefix

    def get(self, viewer, path):
        if path.startswith(f"/sessions/{first.SESSION}/events?"):
            self.calls.append(viewer)
            if self.responses is self.prefix:
                cursor = self.saved["baseline"][viewer]["cursor"]
            else:
                previous = self.prefix if self.responses is self.middle else self.middle
                cursor = previous[viewer][0]["event_cursor"]
            self.assertEqual(path, f"/sessions/{first.SESSION}/events?cursor={cursor}&limit=500")
            return self.responses[viewer][2]
        return prior.saves.PairSaves495.get(self, viewer, path)

    def advance(self):
        if self.responses is self.prefix:
            self.assertTrue(self.middle)
            self.responses = self.middle
        else:
            self.assertIs(self.responses, self.middle)
            self.assertTrue(self.final)
            self.responses = self.final
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.responses = self.prefix
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance) as entered, redirect_stdout(io.StringIO()):
            shot = probe.verify_pair_second_allocate(self.saved, mode)
        self.assertEqual(entered.call_count, int(bool(self.middle)) + int(bool(self.final)))
        self.assertEqual(self.calls, [A, A, A, B, B, B] * (1 + entered.call_count))
        return shot

    def test_both_orders_with_no_choice_one_choice_or_two_and_no_extra_submission(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for attacks, faces, passed, order, left in (
                ((MISS, MISS), (), (), [], None), ((MISS, FAIL), (), (), [], None),
                ((WOUND, MISS), (1,), (False,), [1], 1), ((FAIL, WOUND), (5,), (True,), [2], 2),
                ((WOUND, WOUND), (6, 2), (False, True), [2, 1], 1),
                ((WOUND, WOUND), (1, 2), (False, False), [1, 2], 0),
                ((CRITICAL, CRITICAL), (6, 5), (True, True), [2, 1], 2),
                ((CRITICAL, CRITICAL), (5, 5), (True, True), [1, 2], 2),
            ):
                with self.subTest(deep=deep, faces=faces, attacks=attacks):
                    self.stage(deep, attacks, faces, passed)
                    before = deepcopy((self.saved, self.prefix, self.middle, self.final))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.prefix, self.middle, self.final))
                    self.assertEqual([r[0] for r in shot["resolved"]], order)
                    self.assertEqual([r[1] for r in shot["resolved"]], list(passed))
                    self.assertEqual((shot["remaining"], shot["pending_attack"]), (left, None))
                    self.assertEqual(shot["model"], MODELS[2 if deep else 1] if faces else None)
                    self.assertEqual(shot.get("second_model"), MODELS[3 if deep else 0] if self.final else None)
                    for viewer in (A, B):
                        events = self.responses[viewer][2]["events"]
                        self.assertEqual(events[-1]["payload"]["decision_type"], probe.GROUP)
                        self.assertEqual(len(events[-1]["payload"]["options"]), 4)
                        if self.final:
                            self.assertEqual(len(self.middle[viewer][2]["events"]), 4)
                            self.assertEqual(len(events), 5)
                            self.assertEqual(shot["second_remaining"], 2)

    def test_only_the_second_mode_continues_from_the_original_range_receipt(self):
        with patch("builtins.input", side_effect=self.advance) as entered, redirect_stdout(io.StringIO()):
            shot = probe.verify_pair_allocate(self.saved, prior.SCOUT_FIRST)
        self.assertEqual(shot["pending_attack"], 1)
        self.assertEqual(entered.call_count, 1)
        with self.assertRaisesRegex(SystemExit, "allocation mode"):
            self.verify(prior.SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch("builtins.input", side_effect=lambda: self.advance() if self.responses is self.prefix else "skip"), \
                redirect_stdout(io.StringIO()), \
                self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_second_allocate(self.saved, SCOUT_FIRST)

    def test_only_current_b_order_controls_the_second_selection(self):
        for deep, mode in ((False, SCOUT_FIRST), (True, DEEP_FIRST)):
            for wrong in (1, 2, 0 if deep else 3):
                self.stage(deep, choice=wrong)
                with self.subTest(deep=deep, wrong=wrong), self.assertRaisesRegex(SystemExit, "finite answer"):
                    self.verify(mode)
            self.stage(deep)
            self.final[A] = second_page(A, deep, self.prefix[A], self.middle[A], True, 4)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)

    def test_tied_faces_with_different_cover_charge_only_the_second_defender(self):
        # Synthetic public outcomes, without judging cover from geometry.
        self.stage(faces=(3, 3), passed=(True, False))
        for viewer in (A, B):
            events = self.middle[viewer][2]["events"]
            save = events[1]["payload"]["payload"]
            save["option"].update(cover_applied=True, target_number=3)
            save.update(final_roll=3, save_options=[deepcopy(save["option"])])
            events[2]["payload"]["payload"]["saving_throw"].update(final_roll=3, option=deepcopy(save["option"]))
        shot = self.verify()
        self.assertEqual((shot["model"], shot["remaining"]), (MODELS[1], 2))
        self.assertEqual((shot["second_model"], shot["second_remaining"]), (MODELS[0], 1))
        for viewer in (A, B):
            _, data, delta = self.final[viewer]
            cards = data["projection"]["model_display_by_id"]
            loss = delta["events"][2]["payload"]["payload"]["damage_application"]
            with patch.dict(loss, model_instance_id=MODELS[1]), self.assertRaisesRegex(SystemExit, "unmatched Scout damage"):
                self.verify()
            with patch.dict(cards[MODELS[0]], wounds_remaining=2), patch.dict(cards[MODELS[1]], wounds_remaining=1), \
                    self.assertRaisesRegex(SystemExit, "Scout wounds disagree"):
                self.verify()

    def test_alias_cursor_offer_die_and_board_are_bound_across_both_choices(self):
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.final[viewer]
            view, events = data["projection"], delta["events"]
            record, save, damage, completed, pending = [e["payload"] for e in events]
            answer = record["result"]
            last = self.middle[viewer][2]["events"]
            old = last[0]["payload"]
            cards = view["model_display_by_id"]
            for row, change in (
                (meta["visibility"], dict(player_id=other)), (view, dict(viewer_player_id=other)),
                (delta, dict(supplied_cursor=self.middle[other][0]["event_cursor"])),
                (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                (events[1], dict(event_id=self.prefix[viewer][2]["events"][0]["event_id"])),
                (events[2], dict(event_id=last[2]["event_id"])), (record, dict(record_id=old["record_id"])),
                (answer, dict(result_id=old["result"]["result_id"])), (answer, dict(request_id=old["request"]["request_id"])),
                (record, dict(request=self.middle[other][2]["events"][-1]["payload"])),
                (answer, dict(actor_id=A)), (answer["payload"], dict(selected_model_id=MODELS[1])),
                (save, dict(attack_context_id=last[1]["payload"]["attack_context_id"])),
                (save["payload"], dict(roll_state=last[1]["payload"]["payload"]["roll_state"])),
                (save["payload"], dict(allocated_model_id=MODELS[1])), (damage, dict(attack_index=1)),
                (damage["payload"], dict(damage_application={})), (cards[MODELS[0]], dict(wounds_remaining=1)),
                (cards[MODELS[1]], dict(wounds_remaining=1)), (cards[MODELS[4]], dict(visible_status="hidden")),
                (view["public_command_point_ledgers"][1], dict(command_points=0)),
                (completed, dict(model_instance_ids=[])), (pending, dict(options=[])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
            for field in ("event_cursor", "projection_state_hash"):
                previous = self.prefix[viewer][0][field]
                with patch.dict(meta, {field: previous}), patch.dict(data, {field: previous}), \
                        patch.dict(view, {field: previous}), self.assertRaisesRegex(SystemExit, "repeated or changed"):
                    self.verify()

    def test_no_skipped_checkpoint_extra_answer_or_third_allocation(self):
        for viewer in (A, B):
            with patch.dict(self.middle, {viewer: self.final[viewer]}), self.assertRaises(SystemExit):
                self.verify()
            with patch.dict(self.final, {viewer: self.middle[viewer]}), self.assertRaises(SystemExit):
                self.verify()
            for kind in ("decision_requested", "decision_recorded", "dice_rolled"):
                reply = deepcopy(self.final[viewer])
                reply[2]["events"].append(dict(event_type=kind, event_id="view-event-" + "b" * 64, payload={}))
                prior.prior.pair.skip.finish(*reply)
                with patch.dict(self.final, {viewer: reply}), self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_prompts_and_results_are_public_and_receipt_is_read_only(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        entered = self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode, attacks, faces, passed in (
            (False, SCOUT_FIRST, (FAIL, MISS), (), ()), (True, DEEP_FIRST, (WOUND, WOUND), (1, 2), (False, False)),
            (False, SCOUT_FIRST, (WOUND, WOUND), (6, 5), (True, True)),
            (True, DEEP_FIRST, (WOUND, WOUND), (5, 5), (True, True)),
        ):
            self.stage(deep, attacks, faces, passed)
            probe.run([mode, str(receipt)])
        self.assertEqual(entered.call_count, 5)
        self.stage()
        del self.final[B][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 4)
        passed = [line for line in report.splitlines() if line.startswith("PASS - ")]
        self.assertTrue(all(line.endswith("A's four remaining groups unanswered.") for line in passed))
        for text in ("No armour dice rolled", "Core destroyed that Scout", "1 CP and 0 VP each",
                     "then chose the last displayed Scout for attack 1", "then chose the first displayed Scout for attack 2"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", first.SESSION, prior.TARGET, prior.UNIT, str(root)):
            self.assertNotIn(private, report + str(error.exception))
