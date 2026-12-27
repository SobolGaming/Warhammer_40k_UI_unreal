"""Synthetic 49.5.0 histories for one of A's five eligible Scout rifles."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

resolve = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_resolve495.py"))))
subset, probe, A, B = resolve.subset, resolve.probe, resolve.A, resolve.B
SCOUT_FIRST = "--verify-pair-scout-one-scout-first"
DEEP_FIRST = "--verify-pair-scout-one-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))


@cache
def pages(viewer, deep, spec, chosen=None, wrong_choice=None):
    # Reuse the partial volley's automatic final group. Here it follows the
    # declaration immediately. A's first or last copy is always pool zero.
    if chosen is None:
        chosen = 4 if deep else 0
    prefix = subset.replies(viewer, deep, order=(chosen,))
    with patch.object(subset, "replies", return_value=prefix):
        # Bypass the original cache, whose key does not include the bearer.
        return resolve.pages.__wrapped__(viewer, deep, (spec,), (0,), wrong_choice)


class PairScoutOne495(unittest.TestCase):
    get = resolve.PairScoutResolve495.get
    setUp = resolve.PairScoutResolve495.setUp
    advance = resolve.PairScoutResolve495.advance

    def stage(self, deep=False, spec=resolve.LOSS, **kwargs):
        self.pages = {p: deepcopy(pages(p, deep, spec, **kwargs)) for p in (A, B)}
        self.index = 0
        self.calls.clear()

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots = probe.verify_pair_scout_one(self.saved, mode)
        self.assertEqual((self.index, self.calls), (1, resolve.READS * 2))
        shot, = shots
        return shot

    def reject_edits(self, viewer, page, edits):
        for row, change in edits:
            with self.subTest(viewer=viewer, page=page, field=list(change)), patch.dict(row, change), \
                    self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, page)

    def test_both_orders_stop_on_first_hit_then_only_deep_strike_or_end(self):
        for deep, mode in ORDERS:
            for spec, choices in ((resolve.EMPTY, []), (resolve.INJURY, [True]), (resolve.PASS, [True, True]),
                                  (resolve.LOSS, [True, False])):
                with self.subTest(deep=deep, spec=spec):
                    self.stage(deep, spec)
                    before = deepcopy((self.saved, self.pages))
                    shot = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.pages))
                    self.assertEqual((shot["pool"], len(shot["faces"]), len(shot["effects"])), (0, 2, 2))
                    self.assertEqual([a["chosen"] for a in shot["allocations"]], choices)
                    for opening, final in self.pages.values():
                        events = opening[2]["events"]
                        self.assertEqual([e["event_type"] for e in events[-9:]],
                                         ["decision_requested", "decision_recorded",
                                          "attack_sequence_auto_selection_recorded"] * 2 +
                                         ["dice_rolled", "dice_rolled", "decision_requested"])
                        pool, = events[-10]["payload"]["attack_pools"]
                        self.assertEqual(pool["attacker_model_instance_id"], shot["bearer"])
                        self.assertEqual(shot["faces"], [e["payload"]["total"] for e in events[-3:-1]])
                        for page, kind in ((opening, probe.HIT_OFFER), (final, probe.SHOOTING)):
                            request = page[1]["projection"]["pending_decision"]
                            self.assertEqual((request["decision_type"], request["actor_id"]), (kind, A))
                            self.assertLessEqual(len(page[2]["events"]), 128)
                    if spec == resolve.LOSS:
                        chosen, forced = shot["allocations"]
                        self.assertEqual(chosen["model"], forced["model"])
                        self.assertEqual((chosen["remaining"], forced["remaining"]), (1, 0))

    def test_receipt_order_and_other_modes_remain_distinct(self):
        self.stage()
        for mode in (resolve.SCOUT_FIRST, subset.DEEP_FIRST, "--verify-pair-return-one-scout-first"):
            with self.assertRaisesRegex(SystemExit, "wrong single Scout rifle mode"):
                self.verify(mode)
        for profile in (probe.PAIR, probe.PAIR_COHERENCY):
            with patch.dict(self.saved, profile=profile), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch("builtins.input", side_effect=AssertionError):
            with self.assertRaises(SystemExit):
                probe.verify_pair_scout_resolve(self.saved, resolve.SCOUT_FIRST)
            with self.assertRaisesRegex(SystemExit, "expected all five rifles"):
                probe.verify_pair_group(self.saved, "--verify-pair-group-scout-first")
            self.pages[A][0] = subset.replies(A)
            with self.assertRaisesRegex(SystemExit, "wrong finite Scout decision"):
                self.verify()
        self.assertEqual(self.index, 0)

    def test_issued_bearer_omissions_and_compact_pool(self):
        for deep, mode in ORDERS:
            self.stage(deep, chosen=2)
            with self.assertRaisesRegex(SystemExit, "wrong Scout subset"):
                self.verify(mode)
            self.assertEqual(self.index, 0)
            self.stage(deep)
            self.pages[B] = pages(B, deep, resolve.LOSS, chosen=2)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(mode)
            self.assertEqual(self.index, 0)
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][0][2]["events"]
            proposal = events[-13]["payload"]["payload"]["proposal_request"]
            body = events[-11]["payload"]["result"]["payload"]
            shot, = body["declarations"]
            accepted = events[-10]["payload"]
            pool, = accepted["attack_pools"]
            group = events[-6]["payload"]["options"][0]["payload"]["gathered_group"]
            foreign = self.pages[other][0][2]["events"][-10]["payload"]["attack_pools"][0]["weapon_instance_id"]
            self.reject_edits(viewer, 0, (
                (proposal, dict(available_weapons=proposal["available_weapons"][:-1])),
                (body, dict(declarations=[])), (body, dict(declarations=[shot, shot])),
                (shot, dict(weapon_instance_id=foreign)), (shot, dict(target_unit_instance_id=probe.DEEP)),
                (accepted, dict(attack_pools=[pool, pool])), (pool, dict(weapon_instance_id=foreign)),
                (group, dict(pool_indices=[4])), (group["contributions"][0], dict(pool_index=4)),
                (group["contributions"][0], dict(weapon_instance_id=foreign)),
            ))

    def test_both_automatic_receipts_and_both_hit_dice_before_enter(self):
        self.stage()
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][0]
            events = delta["events"]
            target, group, answer, auto, one, two, offer = [e["payload"] for e in events[-7:]]
            window = offer["payload"]["opportunity_window"]
            self.reject_edits(viewer, 0, (
                (delta, dict(command_id="unexpected")), (target, dict(selected_option_id="other")),
                (group, dict(actor_id=B)), (group, dict(request_id=target["request_id"])),
                (answer["result"], dict(actor_id=B)), (auto, dict(result_id=target["result_id"])),
                (one["spec"], dict(actor_id=B)), (two["spec"], dict(reason=one["spec"]["reason"])),
                (two, dict(roll_id=one["roll_id"])), (offer, dict(actor_id=B)),
                (window, dict(anchor_event_ids=[events[-2]["event_id"]])),
                (window, dict(sequence_number=events[-3]["sequence_number"])),
            ))
            with patch.dict(two, dict(total=1, values=[1])), self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
            self.assertEqual(self.index, 0)
            for missing in (-7, -4):
                changed = events[:missing] + events[missing + 1:]
                page = resolve.last.auto.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                with patch.dict(self.pages, {viewer: [page, self.pages[viewer][1]]}), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 0)

    def test_omitted_rifle_target_evidence_must_still_agree(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][0][2]["events"]
            request, _, record = [e["payload"] for e in events[-13:-10]]
            offer = request["payload"]["proposal_request"]
            shot, = record["result"]["payload"]["declarations"]
            omitted = next(c for c in offer["target_candidates"]
                           if c["weapon_instance_id"] != shot["weapon_instance_id"])
            rules = [] if omitted["targeting_rule_ids"] else ["core-rules:benefit-of-cover"]
            with patch.dict(record, request=request), patch.dict(omitted, targeting_rule_ids=rules), \
                    self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
            self.assertEqual(self.index, 0)

    def test_resume_keeps_viewer_catalog_aliases_rolls_health_and_shooting_stop(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            opening, final = self.pages[viewer]
            before, events = opening[2]["events"], final[2]["events"]
            view = final[1]["projection"]
            answers = [e["payload"]["result"] for e in events if e["event_type"] == "decision_recorded"
                       and e["payload"]["result"]["decision_type"] == probe.HIT_OFFER]
            self.assertEqual([r["actor_id"] for r in answers], [A, A, A, A, B, B])
            second = next(e["payload"] for e in events if e["event_type"] == "decision_requested")
            use, = [o for o in second["options"] if o["option_id"] != probe.DECLINE]
            with patch.dict(use["payload"]["catalog_record"], record_id="view-record-" + "d" * 64), \
                    self.assertRaisesRegex(SystemExit, "changed Scout Command Re-roll catalog"):
                self.verify()
            self.assertEqual(self.index, 1)
            loss, = [e["payload"] for e in events if e["event_type"] == "model_destroyed"]
            end = view["pending_decision"]["options"][-1]["payload"]
            self.reject_edits(viewer, 1, (
                (final[2], dict(command_id="unexpected")),
                (final[2], dict(supplied_cursor=self.pages[other][0][0]["event_cursor"])),
                (answers[0], dict(selected_option_id="use")), (answers[1], dict(request_id=answers[0]["request_id"])),
                (answers[4], dict(actor_id=A)), (events[0], dict(event_id=before[-1]["event_id"])),
                (loss, dict(source_model_instance_id="other")),
                (view["model_display_by_id"][loss["model_instance_id"]], dict(wounds_remaining=1)),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (events[-3]["payload"], dict(model_instance_ids=[])),
                (events[-2]["payload"], dict(attacker_player_id=B)), (events[-1]["payload"], dict(actor_id=B)),
                (end, dict(skipped_unit_ids=[probe.SCOUT[A], probe.DEEP])),
            ))

    def test_only_b_can_choose_each_defender_in_issued_order(self):
        for deep, mode in ORDERS:
            for choice in (0, 1):
                self.stage(deep, resolve.PASS, wrong_choice=(1, choice))
                with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                    self.verify(mode)
                self.assertEqual(self.index, 1)

    def test_no_extra_group_manual_choice_roll_or_followup(self):
        self.stage()
        for viewer, history in self.pages.items():
            for index, kind in ((0, "decision_recorded"), (0, "dice_rolled"), (1, "decision_requested"),
                                (1, "decision_recorded"), (1, "shooting_phase_completed")):
                changed = deepcopy(history[index])
                changed[2]["events"].append(dict(event_type=kind, event_id="view-event-" + "c" * 64, payload={}))
                resolve.last.auto.finish(*changed)
                altered = history.copy()
                altered[index] = changed
                with patch.dict(self.pages, {viewer: altered}), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, index)

    def test_cli_one_prompt_no_private_aliases_or_manual_group(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        for deep, mode in ORDERS:
            self.stage(deep)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([mode, str(receipt)])
            prompt, summary = output.getvalue().splitlines()
            side, opposite = ("last", "first") if deep else ("first", "last")
            self.assertEqual(self.index, 1)
            self.assertIn("As A keep both hit dice and every wound die. As B keep every armour die.", prompt)
            self.assertIn(f"B chooses the {side} displayed Scout, then the {opposite}", prompt)
            self.assertIn("Press Enter with A's Deep Strike or End Shooting choice unanswered.", prompt)
            for text in ("PASS - both histories", "A resolved 1 of 5", f"A declared the {side} rifle.",
                         "Core selected the sole target and group automatically. A made no group choice.",
                         "2 hit dice and 2 wound rolls", "2 armour rolls", "6 Command Re-rolls for free",
                         "B lost 2 wounds and 1 Scout.", "A's Deep Strike or End Shooting choice unanswered."):
                self.assertIn(text, summary)
            self.assertEqual(receipt.read_bytes(), original)
            for private in ("As A choose", "A chose", "view-", resolve.first.SESSION, probe.SCOUT[A], probe.SCOUT[B],
                            "weapon-instance:", "los:", str(root)):
                self.assertNotIn(private, output.getvalue())


if __name__ == "__main__":
    unittest.main()
