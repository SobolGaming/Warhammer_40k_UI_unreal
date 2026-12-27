"""Synthetic two-view histories for B selecting a proper subset of Scout rifles on 49.5.0."""

import io
import json
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

volley = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return_volley495.py"))))
declared, probe, A, B = volley.declared, volley.probe, volley.A, volley.B
EMPTY, LOSS, INJURY = volley.EMPTY, volley.LOSS, volley.INJURY
SCOUT_FIRST = "--verify-pair-return-subset-scout-first"
DEEP_FIRST = "--verify-pair-return-subset-deep-first"
# The previous fixture already resolves copies 0, 1 and optionally 2. Add
# eligible copies between them and interleave exclusions in B's offer.
# A sees the original reversed list, with separate copy and request aliases.
ISSUED = {
    (False, 3): (4, 0, 2, 1, 3),
    (False, 4): (0, 3, 4, 2, 1),
    (False, 5): (0, 4, 3, 2, 1),
    (True, 3): (3, 0, 2, 4, 1),
    (True, 4): (0, 3, 4, 1, 2),
    (True, 5): (0, 4, 1, 3, 2),
}


def bind_offer(history, order):
    request = history[12][2]["events"][2]["payload"]
    weapons = request["payload"]["proposal_request"]["available_weapons"]
    weapons[:] = [weapons[i] for i in order]
    declared.update_offer(history[12])
    history[13][2]["events"][0]["payload"]["request"] = deepcopy(request)


class PairReturnSubset495(unittest.TestCase):
    setUp = volley.PairReturnVolley495.setUp
    get = volley.PairReturnVolley495.get
    advance = volley.PairReturnVolley495.advance

    def stage(self, deep=False, eligible=4, specs=None, **kwargs):
        opening = volley.end.volley(0)
        if specs is None:
            specs = (INJURY, volley.HANDOFF, EMPTY) if deep and eligible > 3 else (INJURY, volley.HANDOFF)
        self.pages = {}
        for viewer in (A, B):
            history = deepcopy(volley.pages(viewer, deep, specs, opening, **kwargs))
            history[12] = declared.pages(viewer, deep, opening, tuple(range(eligible)), alternatives=deep)[12]
            bind_offer(history, ISSUED[deep, eligible] if viewer == B else range(5))
            self.pages[viewer] = history
        self.calls.clear()
        self.index = 0

    def verify(self, mode=SCOUT_FIRST, verifier=probe.verify_pair_return_subset):
        self.calls.clear()
        self.index = 0
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = verifier(self.saved, mode)
        self.assertEqual(len(shots), 5)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, volley.READS * len(self.pages[A])))
        return stop

    def test_both_orders_compact_only_the_selected_eligible_copies_and_auto_select_last(self):
        for deep, eligible in ISSUED:
            with self.subTest(deep=deep, eligible=eligible):
                self.stage(deep, eligible)
                before = deepcopy((self.saved, self.pages))
                stop = self.verify(DEEP_FIRST if deep else SCOUT_FIRST)
                self.assertEqual((self.saved, self.pages), before)
                order = [2, 0, 1] if deep and eligible > 3 else [1, 0] if deep else [0, 1]
                self.assertEqual((stop["scout_assignments"], stop["declared_rifles"]), (eligible, len(order)))
                self.assertEqual([shot["pool"] for shot in stop["volley"]], order)
                self.assertEqual(stop["volley"][-2]["automatic"]["faces"], stop["volley"][-1]["faces"])
                self.assertEqual((stop["kind"], stop["actor"], stop["battle_round"], stop["cp"]),
                                 (probe.UNIT, A, 2, 3))
                self.assertEqual((stop["survivors"], stop["a_survivors"]), (5, 4))
                self.assertEqual(self.index, 14 + len(order))

    def test_no_subset_prompt_without_three_eligible_rifles_or_a_declaration(self):
        for count in range(3):
            self.pages = {v: declared.pages(v, True, volley.end.last.DEFAULT, tuple(range(count))) for v in (A, B)}
            with self.assertRaisesRegex(SystemExit, "P5-RETURN-SUBSET495 incomplete"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 12)
        self.pages = {v: declared.prior.pages(v, False, volley.end.last.DEFAULT, empty=True) for v in (A, B)}
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-SUBSET495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 12)

    def test_subset_and_full_modes_reject_each_others_declarations(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong return subset mode"):
            self.verify(volley.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for mode, verifier in ((volley.SCOUT_FIRST, probe.verify_pair_return_volley),
                               ("--verify-pair-two-squads-scout-first", probe.verify_pair_two_squads)):
            with self.assertRaisesRegex(SystemExit, "wrong B declaration"):
                self.verify(mode, verifier)
            self.assertEqual(self.index, 13)
        volley.PairReturnVolley495.stage(self)
        with self.assertRaisesRegex(SystemExit, "wrong B declaration"):
            self.verify()
        self.assertEqual(self.index, 13)

    def test_issued_order_and_unselected_target_evidence_still_bind_both_histories(self):
        self.stage(True)
        # Swap two selected rifles in the issued order only. The submission
        # would now reflect sorted IDs instead of the offered order.
        bind_offer(self.pages[B], (3, 1, 2, 0, 4))
        with self.assertRaisesRegex(SystemExit, "wrong B declaration"):
            self.verify(DEEP_FIRST)
        self.assertEqual(self.index, 13)
        for viewer in (A, B):
            self.stage(True)
            page = self.pages[viewer][12]
            proposal = page[2]["events"][2]["payload"]["payload"]["proposal_request"]
            omitted = sorted(proposal["available_weapons"], key=lambda w: w["model_instance_id"])[3]
            row, = [r for r in proposal["target_candidates"] if r["target_unit_instance_id"] == volley.SCOUTS
                    and r["weapon_instance_id"] == omitted["weapon_instance_id"]]
            row["targeting_rule_ids"] = ["core-rules:benefit-of-cover"]
            declared.update_offer(page)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 12)

    def test_different_legal_subset_of_the_same_size_is_not_the_requested_selection(self):
        for deep, order in ((False, (0, 1, 2, 4, 3)), (True, (0, 3, 1, 2, 4))):
            # Keep the two histories consistent on the selected rifles,
            # their relative order and pools. In the revised B offer, an
            # omitted eligible rifle is now last (V1) or third (V2).
            self.stage(deep)
            bind_offer(self.pages[B], order)
            with self.assertRaisesRegex(SystemExit, "wrong B declaration"):
                self.verify(DEEP_FIRST if deep else SCOUT_FIRST)
            self.assertEqual(self.index, 13)

    def test_reject_reversed_extra_missing_foreign_or_retargeted_shots_and_wrong_accepted_pools(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            record, accepted = [e["payload"] for e in self.pages[viewer][13][2]["events"][:2]]
            foreign = self.pages[other][13][2]["events"][0]["payload"]["result"]["payload"]
            body = record["result"]["payload"]
            shots, pools = body["declarations"], accepted["attack_pools"]
            for row, change in (
                (body, dict(declarations=shots[::-1])), (body, dict(declarations=shots[:1])),
                (body, dict(declarations=[*shots, shots[0]])), (body, dict(declarations=foreign["declarations"])),
                (shots[0], dict(target_unit_instance_id=declared.DEEP)),
                (shots[1], dict(target_unit_instance_id=None)), (accepted, dict(attack_pools=pools[::-1])),
                (accepted, dict(attack_pools=[*pools, pools[0]])), (pools[0], dict(targeting_rule_ids=[])),
                (pools[1], dict(weapon_selection_context=pools[0]["weapon_selection_context"])),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), \
                        self.assertRaisesRegex(SystemExit, "wrong B declaration|wrong B attack history"):
                    self.verify()
                self.assertEqual(self.index, 13)

    def test_omitted_rifle_cannot_reappear_in_a_new_or_remaining_group_or_automatic_receipt(self):
        self.stage(True)
        for viewer in (A, B):
            offer = self.pages[viewer][12][1]["projection"]["pending_proposal"]
            omitted = sorted(offer["available_weapons"], key=lambda w: w["model_instance_id"])[3]
            for number in (13, 15):
                _, data, delta = self.pages[viewer][number]
                pending = data["projection"]["pending_decision"]
                group = pending["options"][0]["payload"]["gathered_group"]
                for row, change in ((group, dict(pool_indices=[3])),
                                    (group["contributions"][0], dict(weapon_instance_id=omitted["weapon_instance_id"]))):
                    with self.subTest(viewer=viewer, number=number, field=list(change)), patch.dict(row, change), \
                            patch.dict(delta["events"][-1], payload=probe.fresh.decision(pending)), \
                            self.assertRaises(SystemExit):
                        self.verify(DEEP_FIRST)
                    self.assertEqual(self.index, number)
            auto, = [e["payload"] for e in self.pages[viewer][-2][2]["events"]
                     if e["event_type"] == "attack_sequence_auto_selection_recorded"]
            with patch.dict(auto, selected_option_id="omitted"), self.assertRaises(SystemExit):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 16)

    def test_replacement_coherency_and_bravery_are_unanswered_and_later_submissions_fail(self):
        for deep, specs, options, expected, resolved in (
            (False, (LOSS, EMPTY), dict(replace=(1, False)), probe.REPLACE_TARGET, 1),
            (True, (INJURY, INJURY, EMPTY), dict(replace=(2, True)), probe.REPLACE_TARGET, 2),
            (False, (LOSS, LOSS), dict(broken=True), probe.COHERENCY, 2),
            (True, (LOSS,) * 3, {}, probe.REACTION, 3),
        ):
            self.stage(deep, specs=specs, **options)
            mode = DEEP_FIRST if deep else SCOUT_FIRST
            stop = self.verify(mode)
            self.assertEqual((stop["kind"], len(stop["volley"]), stop["declared_rifles"]),
                             (expected, resolved, len(specs)))
            self.assertEqual(self.index, 14 + resolved)
            if expected == probe.REPLACE_TARGET:
                self.assertNotIn("automatic", stop["volley"][-1])
                self.assertEqual(bool(stop["outcomes"]["replacement"]["alternative"]), deep)
            for viewer in (A, B):
                meta, data, delta = self.pages[viewer][-1]
                extra = dict(event_id="view-event-" + "c" * 64, event_type="decision_recorded", payload={})
                later = volley.end.finish(*deepcopy((meta, data, dict(delta, events=[*delta["events"], extra]))))
                with patch.dict(self.pages, {viewer: [*self.pages[viewer][:-1], later]}), self.assertRaises(SystemExit):
                    self.verify(mode)

    def test_cli_prompts_click_order_and_reports_declared_eligible_and_resolved_counts(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, eligible, clicks, selected, resolved, options in (
            (False, 5, "last then first", 2, 2, {}),
            (True, 3, "first then last", 2, 2, {}),
            (True, 4, "first, third then last", 3, 2, dict(replace=(2, True))),
        ):
            self.stage(deep, eligible, **options)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([DEEP_FIRST if deep else SCOUT_FIRST, str(receipt)])
            report = output.getvalue()
            self.assertIn(f"Select {clicks} against A's Scouts only. Leave the other rifles out.", report)
            self.assertEqual(report.count("PASS - both histories"), 1)
            self.assertIn(f"B declared {selected} of {eligible} eligible rifles", report)
            self.assertIn(f"B resolved {resolved} of {selected} rifles", report)
            if options:
                self.assertIn("B's read-only target replacement unanswered.", report)
                self.assertNotIn("completed Shooting automatically", report)
            else:
                self.assertIn("A's round-two Movement choice unanswered.", report)
            self.assertEqual(receipt.read_bytes(), original)
            for private in ("view-", volley.first.SESSION, volley.SCOUTS, volley.SHOOTER, str(root),
                            "weapon-instance:", "los:"):
                self.assertNotIn(private, report)
