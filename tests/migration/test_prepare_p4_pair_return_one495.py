"""Synthetic 49.5.0 player histories for B declaring exactly one eligible Scout rifle."""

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

subset = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_return_subset495.py"))))
volley, declared, probe, A, B = subset.volley, subset.declared, subset.probe, subset.A, subset.B
SCOUT_FIRST = "--verify-pair-return-one-scout-first"
DEEP_FIRST = "--verify-pair-return-one-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))


class PairReturnOne495(unittest.TestCase):
    setUp = volley.PairReturnVolley495.setUp
    get = volley.PairReturnVolley495.get
    advance = volley.PairReturnVolley495.advance

    def stage(self, deep=False, eligible=(0, 2, 3), spec=volley.LOSS, *, chosen=None, losses=0, **kwargs):
        # Compact the selected rifle to pool zero. B's first and last eligible
        # copies differ from A's, and ineligible rows may be interleaved.
        if chosen is None:
            chosen = 0 if deep else 2
        order = (4, 2, 3, 0, 1) if len(eligible) <= 3 else (2, 4, 1, 3, 0)
        self.pages = {}
        for viewer in (A, B):
            history = deepcopy(volley.pages(viewer, deep, (spec,), volley.end.volley(losses), eligible=eligible,
                                           selected=(chosen,), **kwargs))
            indices = order if viewer == B else (4, 3, 2, 1, 0)
            subset.bind_offer(history, [i for i in indices if i < 5 - losses])
            self.pages[viewer] = history
        self.calls.clear()
        self.index = 0

    def verify(self, mode=SCOUT_FIRST, verifier=probe.verify_pair_return_one):
        return subset.PairReturnSubset495.verify(self, mode, verifier)

    def test_both_orders_one_automatic_group_then_hit_and_round_two_movement(self):
        for deep, mode in ORDERS:
            for eligible, spec, choices in (
                ((0, 2), volley.EMPTY, []), ((0, 2, 3), volley.INJURY, [True]),
                ((0, 2, 3, 4), volley.PASS, [True, True]), (tuple(range(5)), volley.LOSS, [True, False]),
            ):
                with self.subTest(deep=deep, eligible=eligible):
                    losses = max(0, 4 - len(eligible))
                    self.stage(deep, eligible, spec, losses=losses)
                    before = deepcopy((self.saved, self.pages))
                    stop = self.verify(mode)
                    self.assertEqual((self.saved, self.pages), before)
                    self.assertEqual(self.index, 14)
                    self.assertEqual((stop["kind"], stop["actor"], stop["owner"], stop["phase"],
                                      stop["battle_round"], stop["cp"]), (probe.UNIT, A, A, "movement", 2, 3))
                    self.assertEqual((stop["scout_assignments"], stop["declared_rifles"]), (len(eligible), 1))
                    self.assertEqual((stop["survivors"], stop["a_survivors"]),
                                     (5 - losses, 4 if spec == volley.LOSS else 5))
                    shot, = stop["volley"]
                    self.assertEqual((shot["pool"], len(shot["faces"])), (0, 2))
                    self.assertEqual([item["chosen"] for item in shot["allocations"]], choices)
                    for viewer in (A, B):
                        offer = self.pages[viewer][12][1]["projection"]["pending_proposal"]
                        models = sorted(w["model_instance_id"] for w in offer["available_weapons"])
                        self.assertEqual(shot["bearer"], models[0 if deep else 2])
                        self.assertEqual(len(self.pages[viewer][13][2]["events"]), 11)

    def test_no_single_declaration_prompt_without_two_eligible_scout_shots(self):
        for eligible in ((), (0,)):
            self.pages = {v: declared.pages(v, True, volley.end.last.DEFAULT, eligible) for v in (A, B)}
            with self.assertRaisesRegex(SystemExit, "P5-RETURN-ONE495 incomplete"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 12)
        self.pages = {v: declared.prior.pages(v, False, volley.end.last.DEFAULT, empty=True) for v in (A, B)}
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-ONE495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 12)

    def test_single_and_multiple_modes_reject_each_others_checkpoints(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong single return rifle mode"):
            self.verify(volley.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for mode, verifier in (
            (volley.SCOUT_FIRST, probe.verify_pair_return_volley),
            (subset.SCOUT_FIRST, probe.verify_pair_return_subset),
            (volley.prior.SCOUT_FIRST, probe.verify_pair_return_rifle),
            ("--verify-pair-two-squads-scout-first", probe.verify_pair_two_squads),
        ):
            with self.assertRaises(SystemExit):
                self.verify(mode, verifier)
            self.assertEqual(self.index, 13)
        for case in (volley.PairReturnVolley495, subset.PairReturnSubset495):
            case.stage(self)
            with self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 13)

    def test_other_legal_copy_and_altered_omitted_evidence_fail(self):
        for deep, mode in ORDERS:
            # Both histories agree on the declaration, automatic selections
            # and resolution, but it is not the required end of B's offer.
            self.stage(deep, chosen=3)
            with self.assertRaisesRegex(SystemExit, "wrong B declaration"):
                self.verify(mode)
            self.assertEqual(self.index, 13)
        for viewer in (A, B):
            self.stage()
            page = self.pages[viewer][12]
            offer = page[2]["events"][2]["payload"]["payload"]["proposal_request"]
            omitted = sorted(offer["available_weapons"], key=lambda w: w["model_instance_id"])[3]
            candidate, = [r for r in offer["target_candidates"] if r["target_unit_instance_id"] == volley.SCOUTS
                          and r["weapon_instance_id"] == omitted["weapon_instance_id"]]
            candidate["targeting_rule_ids"] = ["core-rules:benefit-of-cover"]
            declared.update_offer(page)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
            self.assertEqual(self.index, 12)

    def reject_edits(self, viewer, page, edits):
        for row, change in edits:
            with self.subTest(viewer=viewer, page=page, field=list(change)), patch.dict(row, change), \
                    self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, page)

    def test_one_exact_copy_in_the_declaration_pool_group_and_automatic_result(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            offer = self.pages[viewer][12][1]["projection"]["pending_proposal"]
            omitted = sorted(offer["available_weapons"], key=lambda w: w["model_instance_id"])[3]
            key = omitted["weapon_instance_id"]
            events = self.pages[viewer][13][2]["events"]
            body = events[0]["payload"]["result"]["payload"]
            shot, = body["declarations"]
            accepted = events[1]["payload"]
            pool, = accepted["attack_pools"]
            group = events[5]["payload"]["options"][0]["payload"]["gathered_group"]
            selected = events[6]["payload"]["result"]["payload"]["gathered_group"]
            foreign = self.pages[other][13][2]["events"][0]["payload"]["result"]["payload"]
            self.reject_edits(viewer, 13, (
                (body, dict(declarations=[])), (body, dict(declarations=foreign["declarations"])),
                (body, dict(declarations=[shot, dict(shot, weapon_instance_id=key)])),
                (shot, dict(target_unit_instance_id=declared.DEEP)), (shot, dict(weapon_instance_id=key)),
                (accepted, dict(attack_pools=[pool, dict(pool, weapon_instance_id=key)])),
                (pool, dict(weapon_instance_id=key)), (pool["weapon_selection_context"], dict(weapon_instance_id=key)),
                (group, dict(pool_indices=[2])), (group["contributions"][0], dict(weapon_instance_id=key)),
                (selected["contributions"][0], dict(attacker_model_instance_id=omitted["model_instance_id"])),
            ))

    def test_two_distinct_automatic_receipts_and_first_hit_anchor_are_required(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][13][2]["events"]
            target, group, answer, auto = [e["payload"] for e in events[4:8]]
            window = events[10]["payload"]["payload"]["opportunity_window"]
            self.reject_edits(viewer, 13, (
                (target, dict(selected_option_id="other")), (auto, dict(selected_option_id=target["selected_option_id"])),
                (auto, dict(result_id=target["result_id"])), (events[7], dict(event_type="decision_recorded")),
                (group, dict(actor_id=A)), (group, dict(decision_type=declared.RESOLVE)),
                (group, dict(request_id=target["request_id"])), (answer["result"], dict(actor_id=A)),
                (events[8]["payload"]["spec"], dict(actor_id=A)),
                (events[9]["payload"]["spec"], dict(reason=events[8]["payload"]["spec"]["reason"])),
                (window, dict(anchor_event_ids=[events[9]["event_id"]])),
                (window, dict(sequence_number=events[8]["sequence_number"])),
            ))
            # Both players see a valid second die locally, but not the same face.
            with patch.dict(events[9]["payload"], dict(total=1, values=[1])), \
                    self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify()
            self.assertEqual(self.index, 13)

    def test_no_manual_group_or_surplus_answers_at_any_boundary(self):
        self.stage()
        for viewer in (A, B):
            for page in (13, 14):
                meta, data, delta = self.pages[viewer][page]
                events = delta["events"]
                extra = dict(event_id="view-event-" + "c" * 64, event_type="decision_recorded", payload={})
                changes = [[*events, extra]]
                if page == 13:
                    # Remove one or both automatic receipts, or insert a
                    # second group answer between the result and the dice.
                    changes.extend((events[:4] + events[5:], events[:7] + events[8:],
                                    events[:4] + events[5:7] + events[8:], events[:8] + [extra] + events[8:]))
                for changed in changes:
                    altered = volley.end.finish(*deepcopy((meta, data, dict(delta, events=changed))))
                    with patch.dict(self.pages, {viewer: [*self.pages[viewer][:page], altered]}), \
                            self.assertRaises(SystemExit):
                        self.verify()
                    self.assertEqual(self.index, page)

    def test_keep_the_issued_dice_allocate_as_a_and_require_movement(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][14][2]["events"]
            answers = [e["payload"]["result"] for e in events if e["event_type"] == "decision_recorded"
                       and e["payload"]["result"]["decision_type"] == probe.HIT_OFFER]
            self.assertEqual([r["actor_id"] for r in answers], [B, B, B, B, A, A])
            done, = [e["payload"] for e in events if e["event_type"] == "shooting_phase_completed"]
            self.reject_edits(viewer, 14, (
                (answers[0], dict(selected_option_id="use")), (answers[1], dict(request_id=answers[0]["request_id"])),
                (answers[2], dict(actor_id=A)), (answers[4], dict(actor_id=B)),
                (done, dict(skipped_unit_ids=[volley.SHOOTER])),
            ))
        for deep, mode in ORDERS:
            self.stage(deep, spec=volley.PASS, wrong_choice=(1, 1))
            with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                self.verify(mode)
            self.assertEqual(self.index, 14)
        self.stage(broken=True)
        with self.assertRaisesRegex(SystemExit, "P5-RETURN-ONE495 incomplete"):
            self.verify()
        self.assertEqual(self.index, 14)

    def test_cli_never_prompts_b_for_a_group_or_exposes_private_aliases(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([mode, str(receipt)])
            report = output.getvalue()
            side = "last" if deep else "first"
            self.assertEqual(self.index, 14)
            self.assertEqual(report.count("PASS - both histories"), 1)
            self.assertIn(f"As B select only the {side} of 3 eligible rifles against A's Scouts", report)
            self.assertIn("Press Enter with B's first hit Command Re-roll unanswered.", report)
            self.assertIn("B declared 1 of 3 eligible rifles", report)
            self.assertIn("Core selected the only group automatically. B made no group choice.", report)
            self.assertIn("B resolved 1 of 1 rifle, keeping 2 hit dice and 2 wound rolls.", report)
            self.assertIn("A's round-two Movement choice unanswered.", report)
            self.assertEqual(receipt.read_bytes(), original)
            for forbidden in ("B chose the", "B choose the", "B's weapon group choice", "view-", volley.first.SESSION,
                              volley.SCOUTS, volley.SHOOTER, str(root), "weapon-instance:", "los:"):
                self.assertNotIn(forbidden, report)
