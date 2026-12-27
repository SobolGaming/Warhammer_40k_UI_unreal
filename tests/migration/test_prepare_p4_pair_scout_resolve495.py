"""Synthetic 49.5.0 player histories through A's declared two or three Scout rifles."""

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

here = Path(__file__).parent
subset = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_subset495.py")))
last = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_last495.py")))
first, probe, A, B, loop = last.first, last.probe, last.A, last.B, last.loop
EMPTY, PASS, INJURY, LOSS, HANDOFF = loop.EMPTY, loop.PASS, loop.INJURY, loop.LOSS, loop.HANDOFF
SCOUT_FIRST = "--verify-pair-scout-resolve-scout-first"
DEEP_FIRST = "--verify-pair-scout-resolve-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
READS = [A, A, A, B, B, B]


def finish_volley(viewer, deep, previous, final):
    # Split the last batch at its first hit offer. The automatic selection
    # and both rolls are part of the previous page, before any decline.
    meta, data, delta = previous
    view, events = data["projection"], delta["events"]
    deferred = [events.pop()] if events[-1]["event_type"] == last.DEPARTURE else []
    tail = final[2]["events"]
    answer, one, two, offer = tail[:4]
    del tail[:4]
    result = answer["payload"]["result"]
    keys = ("request_id", "result_id", "selected_option_id", "decision_type")
    auto = dict(event_id=f"view-event-{first.BASE[viewer] + 60000:064x}",
                event_type="attack_sequence_auto_selection_recorded", payload={k: result[k] for k in keys})
    events.extend([answer, auto, one, two, *deferred, offer])
    source, template, _ = loop.prior.saves.wounds.hits.group.replies(viewer, deep)
    key = offer["payload"]["request_id"]
    meta["lifecycle_status"] = dict(source["lifecycle_status"], pending_request_id=key)
    view["pending_decision"] = dict(template["projection"]["pending_decision"], **deepcopy(offer["payload"]))
    interaction = template["projection"]["battlefield_view"]["interaction"]
    view["battlefield_view"]["interaction"] = dict(interaction, request_id=key)
    last.auto.finish(*previous)

    # The regular rifle fixture leaves a group placeholder after completion.
    # Replace it with the sequence receipt, deferred loss and remaining unit.
    deferred = [tail.pop()] if tail[-1]["event_type"] == last.DEPARTURE else []
    placeholder = tail.pop()
    completed = dict(sequence_id=tail[-1]["payload"]["sequence_id"], attacking_unit_instance_id=last.UNIT,
                     attacker_player_id=A)
    source, template, _ = loop.declare.prior.replies(viewer, deep)
    final[0]["lifecycle_status"] = source["lifecycle_status"]
    board = final[1]["projection"]
    board["pending_decision"] = template["projection"]["pending_decision"]
    board["battlefield_view"]["interaction"] = template["projection"]["battlefield_view"]["interaction"]
    tail.extend([dict(event_type="attack_sequence_completed", payload=completed,
                      event_id=f"view-event-{first.BASE[viewer] + 60001:064x}"), *deferred,
                 dict(placeholder, payload=deepcopy(probe.fresh.decision(board["pending_decision"])))])
    final[2].update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"])
    last.auto.finish(*final)


@cache
def pages(viewer, deep, specs, pools, wrong_choice):
    history = [subset.replies(viewer, deep)]
    board = history[0][1]["projection"]
    for card in [board["unit_display_by_id"][last.TARGET], *(board["model_display_by_id"][m] for m in loop.MODELS)]:
        card.update(keywords=last.KEYWORDS[:], faction_keywords=["CORE MARINES"])

    def batch(player, order, unused_pool, attacks, faces, issued, revision, number, *args):
        # Keep the original fixture's dice for the compact pool. Bind the
        # result and all later effects to this viewer's actual physical copy.
        pool = pools[number - 1]
        selected, = [o for o in issued["options"] if o["payload"]["gathered_group"]["pool_indices"] == [pool]]
        events = loop.batch(player, order, pool, attacks, faces, issued, revision + int(number == len(specs)),
                            number, *args)
        events[0]["payload"]["result"].update(selected_option_id=selected["option_id"],
                                              payload=deepcopy(selected["payload"]))
        return events

    with patch.dict(loop.rifle.__globals__, batch=batch):
        for number, spec in enumerate(specs, 1):
            allocated = any(s[1] for s in specs[:number - 1])
            history.append(loop.rifle(history[-1], viewer, deep, number, spec, allocated, None, wrong_choice))
    finish_volley(viewer, deep, history[-2], history[-1])
    return history


class PairScoutResolve495(unittest.TestCase):
    get = loop.PairScoutLoop495.get
    setUp = loop.PairScoutLoop495.setUp

    def stage(self, deep=False, specs=None, *, pools=None, wrong_choice=None):
        if specs is None:
            specs = (INJURY, HANDOFF, PASS) if deep else (INJURY, HANDOFF)
        # The fixture reverses the remaining options after each rifle.
        if pools is None:
            pools = (0, 2, 1) if deep else (1, 0)
        self.pages = {p: deepcopy(pages(p, deep, specs, pools, wrong_choice)) for p in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLess(self.index, len(self.pages[A]))
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots = probe.verify_pair_scout_resolve(self.saved, mode)
        self.assertEqual((self.index, self.calls), (len(shots), READS * (len(shots) + 1)))
        return shots

    def test_exact_compact_pools_declared_bearers_and_automatic_last_rifle(self):
        for deep, mode in ORDERS:
            count = 3 if deep else 2
            for spec in (None, EMPTY, PASS, LOSS, INJURY):
                with self.subTest(deep=deep, spec=spec):
                    self.stage(deep, None if spec is None else (spec,) * count)
                    before = deepcopy((self.saved, self.pages))
                    shots = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.pages))
                    self.assertEqual([s["pool"] for s in shots], [0, 2, 1] if deep else [1, 0])
                    self.assertEqual(sum(len(s["effects"]) for s in shots), count * 2)
                    self.assertEqual(shots[-2]["automatic"]["faces"], shots[-1]["faces"])
                    for history in self.pages.values():
                        pools = history[0][2]["events"][-5]["payload"]["attack_pools"]
                        self.assertEqual([s["bearer"] for s in shots],
                                         [pools[s["pool"]]["attacker_model_instance_id"] for s in shots])
                        self.assertEqual(history[-2][1]["projection"]["pending_decision"]["decision_type"],
                                         probe.HIT_OFFER)
                        self.assertEqual(history[-1][1]["projection"]["pending_decision"]["decision_type"],
                                         probe.SHOOTING)
                        self.assertTrue(all(len(page[2]["events"]) <= 128 for page in history))

    def test_subset_prefix_and_full_or_return_modes_are_distinct(self):
        self.stage()
        for mode in (subset.SCOUT_FIRST, last.SCOUT_FIRST, "--verify-pair-return-subset-scout-first"):
            with self.assertRaisesRegex(SystemExit, "wrong Scout resolution mode"):
                self.verify(mode)
        for profile in (probe.PAIR, probe.PAIR_COHERENCY):
            with patch.dict(self.saved, profile=profile), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch("builtins.input", side_effect=AssertionError):
            probe.verify_pair_scout_subset(self.saved, subset.SCOUT_FIRST)
            with self.assertRaisesRegex(SystemExit, "expected all five rifles"):
                probe.verify_pair_scout_last(self.saved, last.SCOUT_FIRST)
            for order in ((4, 0), (1, 4), (0, 2, 4), range(5)):
                self.pages[A][0] = subset.replies(A, order=order)
                with self.subTest(order=order), self.assertRaisesRegex(SystemExit, "Scout subset"):
                    self.verify()
        self.stage()
        self.pages[B][0] = subset.replies(B, order=(0, 3))
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            self.verify()
        self.assertEqual(self.index, 0)

    def test_wrong_manual_group_or_defender_order_fails_at_that_rifle(self):
        for deep, mode, pools, number in ((False, SCOUT_FIRST, (0, 1), 1), (True, DEEP_FIRST, (2, 0, 1), 1),
                                          (True, DEEP_FIRST, (0, 1, 2), 2)):
            self.stage(deep, pools=pools)
            with self.assertRaisesRegex(SystemExit, "finite answer"):
                self.verify(mode)
            self.assertEqual(self.index, number)
        for deep, mode in ORDERS:
            count = 3 if deep else 2
            for chosen in (0, 1):
                self.stage(deep, (PASS,) * count, wrong_choice=(count, chosen))
                with self.assertRaisesRegex(SystemExit, "finite answer"):
                    self.verify(mode)
                self.assertEqual(self.index, count)
                self.pages[B] = pages(B, deep, (PASS,) * count, (0, 2, 1) if deep else (1, 0), None)
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify(mode)

    def test_forced_casualty_and_fresh_allocations_match_both_survivor_lists(self):
        for deep, mode in ORDERS:
            self.stage(deep)
            shots = self.verify(mode)
            first_hit, = shots[0]["allocations"]
            forced, chosen = shots[1]["allocations"]
            self.assertEqual((first_hit["remaining"], forced["remaining"], forced["chosen"]), (1, 0, False))
            self.assertEqual(first_hit["model"], forced["model"])
            self.assertTrue(chosen["chosen"])
            self.assertNotEqual(forced["model"], chosen["model"])
            for viewer in (A, B):
                history = self.pages[viewer]
                view = history[-1][1]["projection"]
                removal, = [e["payload"] for e in history[2][2]["events"] if e["event_type"] == "model_destroyed"]
                self.assertEqual(removal["model_instance_id"], forced["model"])
                dead = view["battlefield_view"]["authoritative"]["models_by_id"][forced["model"]]
                survivor = view["model_display_by_id"][chosen["model"]]
                choices = [e["payload"] for e in history[2][2]["events"] if e["event_type"] == "decision_requested"
                           and e["payload"]["decision_type"] == probe.ALLOCATE_MODEL]
                choice, = choices
                for row, change in (
                    (dead, dict(state="placed")), (survivor, dict(wounds_remaining=1)),
                    (removal, dict(source_model_instance_id=shots[0]["bearer"])),
                    (removal["removal_record"], dict(source_step="hit")),
                    (choice, dict(actor_id=A)), (choice["payload"], dict(legal_model_ids=loop.MODELS)),
                    (view["public_command_point_ledgers"][0], dict(command_points=0)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                ):
                    with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify(mode)

    def test_reject_changed_remaining_group_automatic_selection_and_repeat_rolls(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            opening, first_page, auto, final = self.pages[viewer]
            before = first_page[2]["events"]
            events = auto[2]["events"]
            done = final[2]["events"]
            index, = [i for i, e in enumerate(events) if e["event_type"] == "attack_sequence_auto_selection_recorded"]
            sole = events[index - 2]["payload"]
            record = events[index - 1]["payload"]
            evidence = events[index]["payload"]
            earlier = opening[2]["events"][-1]["payload"]
            foreign = self.pages[other][0][2]["events"][-5]["payload"]["attack_pools"][1]["weapon_instance_id"]
            contribution, = sole["options"][0]["payload"]["gathered_group"]["contributions"]
            for row, change in (
                (before[-1]["payload"]["options"][0]["payload"]["gathered_group"], dict(pool_indices=[0])),
                (auto[2], dict(supplied_cursor=self.pages[other][1][0]["event_cursor"])),
                (auto[1], dict(visibility_role="administrator")), (auto[0]["visibility"], dict(player_id=other)),
                (sole, dict(actor_id=B)), (sole, dict(options=earlier["options"])),
                (contribution, dict(pool_index=4)), (contribution, dict(weapon_instance_id=foreign)),
                (record["result"], dict(request_id=earlier["request_id"])), (evidence, dict(result_id="changed")),
                (events[index + 1]["payload"], dict(roll_id=before[1]["payload"]["roll_id"])),
                (events[index + 2]["payload"]["spec"], dict(actor_id=B)),
                (done[0]["payload"]["result"], dict(selected_option_id="reroll")),
                (done[-3]["payload"], dict(model_instance_ids=[])),
                (done[-2]["payload"], dict(attacker_player_id=B)), (done[-2]["payload"], dict(sequence_id="other")),
                (done[-1]["payload"], dict(actor_id=B)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)

    def test_no_extra_attack_or_answer_and_only_deep_strike_or_end_may_remain(self):
        self.stage()
        for viewer, history in self.pages.items():
            for page, kind in ((0, "decision_recorded"), (1, "dice_rolled"), (1, "attack_sequence_auto_selection_recorded"),
                               (2, "attack_sequence_step"), (2, "decision_recorded"), (2, "shooting_phase_completed")):
                extra = deepcopy(history[page])
                extra[2]["events"].append(dict(event_id="view-event-" + "f" * 64, event_type=kind, payload={}))
                last.auto.finish(*extra)
                changed = history.copy()
                changed[page] = extra
                with self.subTest(viewer=viewer, kind=kind), patch.dict(self.pages, {viewer: changed}), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, page)
            for index in (1, 2):
                request = history[index][1]["projection"]["pending_decision"]
                with patch.dict(request, decision_type="select_target_replacement"), \
                        self.assertRaisesRegex(SystemExit, "select_target_replacement.*unanswered"):
                    self.verify()
            finish = history[-1][1]["projection"]["pending_decision"]
            with patch.dict(finish["options"][-1]["payload"], skipped_unit_ids=[last.UNIT, first.DEEP]), \
                    self.assertRaisesRegex(SystemExit, "wrong Shooting"):
                self.verify()

    def test_cli_exact_checkpoints_counts_and_no_private_output(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        for deep, mode in ORDERS:
            self.stage(deep)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([mode, str(receipt)])
            *prompts, summary = output.getvalue().splitlines()
            self.assertEqual(len(prompts), 3 if deep else 2)
            if deep:
                self.assertIn("A's 2 remaining groups unanswered", prompts[0])
            side, opposite = ("last", "first") if deep else ("first", "last")
            for prompt in prompts[:-1]:
                self.assertIn(f"As A choose the {side} displayed rifle", prompt)
            for prompt in prompts:
                self.assertIn("As A keep both hit dice and every wound die. As B keep every armour die.", prompt)
                self.assertIn(f"B chooses the {side} displayed Scout, then the {opposite}", prompt)
            self.assertIn("A's first hit re-roll unanswered", prompts[-2])
            self.assertIn("Resolve the automatic last rifle", prompts[-1])
            self.assertIn("A's Deep Strike or End Shooting choice unanswered", prompts[-1])
            for text in ("PASS - both histories", "resolved 3 of 5" if deep else "resolved 2 of 5",
                         "last displayed group twice" if deep else "first displayed group once",
                         "6 hit dice and 6 wound rolls" if deep else "4 hit dice and 4 wound rolls",
                         "17 Command Re-rolls for free" if deep else "11 Command Re-rolls for free",
                         "5 armour rolls" if deep else "3 armour rolls", "4 allocations" if deep else "2 allocations",
                         "Core assigned 1 automatically", "B lost 2 wounds and 1 Scout.", "1 CP and 0 VP each",
                         "A's Deep Strike or End Shooting choice unanswered."):
                self.assertIn(text, summary)
            self.stage(deep)
            del self.pages[B][-1][2]["events"][-2]["payload"]["sequence_id"]
            with redirect_stdout(io.StringIO()) as failed, self.assertRaises(SystemExit) as error:
                probe.run([mode, str(receipt)])
            self.assertNotIn("PASS", failed.getvalue())
            self.assertEqual(before, receipt.read_bytes())
            for private in (first.SESSION, "synthetic", "view-", last.UNIT, last.TARGET, "weapon-instance:", str(root)):
                self.assertNotIn(private, output.getvalue() + failed.getvalue() + str(error.exception))


if __name__ == "__main__":
    unittest.main()
