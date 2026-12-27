"""Synthetic 49.5.0 player histories through End Shooting after one or four opening rifles."""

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

here = Path(__file__).parent
resolve = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_resolve495.py")))
end = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_end495.py")))
probe, A, B = resolve.probe, resolve.A, resolve.B
SCOUT_FIRST = "--verify-pair-scout-partial-end-scout-first"
DEEP_FIRST = "--verify-pair-scout-partial-end-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))


@cache
def pages(viewer, deep, specs, broken=False):
    # The submit payload follows issued order. A's displayed groups start
    # at pools 2, 3, 0, 1 and reverse after each choice in this fixture.
    order, pools = ((0, 1, 3, 4), (1, 2, 0, 3)) if deep else ((0,), (0,))
    prefix = resolve.subset.replies(viewer, deep, order=order)
    # Bypass the fixture caches, whose keys omit the supplied history.
    with patch.object(resolve.subset, "replies", return_value=prefix):
        rifles = resolve.pages.__wrapped__(viewer, deep, specs, pools, None)
    with patch.object(end.last, "pages", return_value=rifles):
        return end.pages.__wrapped__(viewer, deep, specs, broken)


class PairScoutPartialEnd495(unittest.TestCase):
    get = resolve.PairScoutResolve495.get
    setUp = resolve.PairScoutResolve495.setUp
    advance = resolve.PairScoutResolve495.advance

    def stage(self, deep=False, losses=0, *, broken=False):
        count = 4 if deep else 1
        specs = (resolve.LOSS,) * losses + (resolve.EMPTY,) * (count - losses)
        self.pages = {p: deepcopy(pages(p, deep, specs, broken)) for p in (A, B)}
        self.index = 0
        self.calls.clear()

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_partial_end(self.saved, mode)
        self.assertEqual((self.index, self.calls), (len(shots) + 1, resolve.READS * (len(shots) + 2)))
        return shots, stop

    def test_exact_rifles_then_only_deep_strike_skipped_at_each_stop(self):
        for deep, mode in ORDERS:
            cases = [(0, False, end.UNIT, "movement", 2), (1, False, end.UNIT, "movement", 2)]
            if deep:
                cases.extend([(2, True, end.CASUALTY, "fight", 1), (3, False, end.BRAVERY, "command", 2),
                              (4, False, end.BRAVERY, "command", 2)])
            for losses, broken, kind, phase, cp in cases:
                with self.subTest(deep=deep, losses=losses, broken=broken):
                    self.stage(deep, losses, broken=broken)
                    before = deepcopy((self.saved, self.pages))
                    shots, stop = self.verify(mode)
                    self.assertEqual((self.saved, self.pages), before)
                    self.assertEqual(stop, dict(actor=B, owner=A if broken else B, kind=kind, phase=phase,
                                                battle_round=1, cp=cp, survivors=5 - losses))
                    self.assertEqual([shot["pool"] for shot in shots], [1, 2, 0, 3] if deep else [0])
                    for history in self.pages.values():
                        self.assertEqual([page[1]["projection"]["pending_decision"]["decision_type"] for page in history],
                                         [probe.GROUP] * (3 if deep else 0) + [probe.HIT_OFFER, probe.SHOOTING, kind])
                        events = history[-1][2]["events"]
                        self.assertEqual([e["event_type"] for e in events if e["event_type"].startswith("decision_")],
                                         ["decision_recorded", "decision_requested"])
                        self.assertEqual(events[0]["payload"]["request"], history[-2][2]["events"][-1]["payload"])
                        self.assertEqual(events[0]["payload"]["result"]["selected_option_id"], "complete_shooting_phase")
                        self.assertEqual([e["payload"]["skipped_unit_ids"] for e in events[1:3]],
                                         [[probe.DEEP], [probe.DEEP]])

    def test_only_the_two_documented_routes_can_continue_after_partial_fire(self):
        self.stage()
        for mode in (end.SCOUT_FIRST, resolve.DEEP_FIRST, "--verify-pair-scout-one-scout-first"):
            with self.assertRaisesRegex(SystemExit, "wrong partial Scout End Shooting mode"):
                self.verify(mode)
        for profile in (probe.PAIR, probe.PAIR_COHERENCY):
            with patch.dict(self.saved, profile=profile), self.assertRaisesRegex(SystemExit, "invalid receipt"):
                self.verify()
        for mode, (route, position, subset) in probe.PAIR_SCOUT_PARTIAL_END_STOPS.items():
            for finish, choice in (("deep", subset), ("b_hold", subset), ("end", (4, 2, 0)), ("end", (4,))):
                with self.subTest(mode=mode, finish=finish, choice=choice), self.assertRaisesRegex(
                        SystemExit, "unexpected continuation"):
                    probe.verify_scout_rifles(self.saved, route, position, automatic=True, complete=True,
                                              opening_subset=choice, finish=finish)
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "wrong finite Scout decision"):
            self.verify(DEEP_FIRST)
        self.stage(True)
        with self.assertRaisesRegex(SystemExit, "wrong finite Scout decision"):
            self.verify(SCOUT_FIRST)
        wrong_holds = resolve.subset.replies(A, False, order=(0, 1, 3, 4))
        with patch.dict(self.pages, {A: [wrong_holds]}), self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with self.assertRaisesRegex(SystemExit, "expected all five rifles"):
            probe.verify_pair_scout_end(self.saved, end.DEEP_FIRST)
        self.assertEqual(self.index, 0)

    def test_wrong_declaration_group_or_automatic_receipt_stops_at_that_page(self):
        self.stage(True)
        for order in ((4, 3, 1, 0), (0, 1, 2, 4), (0, 2, 4), range(5)):
            prefix = resolve.subset.replies(A, True, order=order)
            with self.subTest(order=order), patch.dict(self.pages, {A: [prefix, *self.pages[A][1:]]}), \
                    self.assertRaisesRegex(SystemExit, "Scout subset"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 0)
        for index in (1, 2, 3):
            answer = self.pages[A][index][2]["events"][0]["payload"]
            wrong = answer["request"]["options"][0]
            with patch.dict(answer["result"], selected_option_id=wrong["option_id"], payload=wrong["payload"]), \
                    self.assertRaisesRegex(SystemExit, "finite answer"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, index)
        for deep, mode in ORDERS:
            self.stage(deep)
            for history in self.pages.values():
                auto = history[-3][2]["events"][-4]["payload"]
                with patch.dict(auto, selected_option_id="wrong"), self.assertRaisesRegex(SystemExit, "automatic"):
                    self.verify(mode)
                self.assertEqual(self.index, 3 if deep else 0)
                pending = history[-2][1]["projection"]["pending_decision"]
                with patch.dict(pending, decision_type="select_target_replacement"), \
                        self.assertRaisesRegex(SystemExit, "select_target_replacement.*unanswered"):
                    self.verify(mode)
                self.assertEqual(self.index, 4 if deep else 1)

    def test_rejects_replayed_answers_extra_attacks_or_any_other_skip_in_either_history(self):
        self.stage(losses=1)
        for viewer, history in self.pages.items():
            previous = history[-2][2]["events"]
            events = history[-1][2]["events"]
            answer = events[0]["payload"]["result"]
            for row, change in (
                (answer, dict(actor_id=B)), (answer, dict(selected_option_id=probe.DEEP)),
                (answer, dict(request_id=previous[0]["payload"]["request"]["request_id"])),
                (answer, dict(result_id=previous[0]["payload"]["result"]["result_id"])),
                (answer["payload"], dict(skipped_unit_ids=[])),
                (events[1]["payload"], dict(skipped_unit_ids=[probe.DEEP, probe.SCOUT[A]])),
                (events[2]["payload"], dict(skipped_unit_ids=[probe.SCOUT[A]])),
                (events[-1]["payload"], dict(actor_id=A)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 2)
            die = next(e for e in previous if e["event_type"] == "dice_rolled")
            for index, extra in ((0, die), (1, events[0]), (len(events), events[0])):
                changed = deepcopy(history[-1])
                changed[2]["events"].insert(index, dict(extra, event_id="view-event-" + "f" * 64))
                with self.subTest(viewer=viewer, index=index), \
                        patch.dict(self.pages, {viewer: [*history[:-1], end.finish(*changed)]}), \
                        self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 2)

    def test_skip_preserves_each_players_board_missions_health_points_and_decision(self):
        self.stage(losses=1)
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            vehicle, = [row for row in models.values() if row["unit_instance_id"] == probe.VEHICLE]
            dead, = [row for row in models.values() if row["state"] == "destroyed"]
            living = next(row for row in models.values() if row["unit_instance_id"] == end.TARGET and row["pose"])
            for row, change in (
                (meta["visibility"], dict(player_id=other)),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (view, dict(current_battle_phase="fight")), (view["pending_decision"], dict(actor_id=A)),
                (view["public_command_point_ledgers"][1], dict(command_points=1)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][2], dict(status="discarded")),
                (vehicle, dict(state="placed")), (dead, dict(state="placed")),
                (living["pose"]["position"], dict(x_inches=8)),
                (view["model_display_by_id"][living["model_instance_id"]], dict(wounds_remaining=1)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()
                self.assertEqual(self.index, 2)
        self.stage(True, 2)
        specs = (resolve.LOSS, resolve.LOSS, resolve.EMPTY, resolve.EMPTY)
        self.pages[B] = pages(B, True, specs, broken=True)
        with self.assertRaisesRegex(SystemExit, "players disagree after Scout End Shooting"):
            self.verify(DEEP_FIRST)

    def test_cli_waits_for_the_skip_and_reports_only_the_public_outcome(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        for deep, mode in ORDERS:
            self.stage(deep, 2 if deep else 1, broken=deep)
            with redirect_stdout(io.StringIO()) as output:
                probe.run([mode, str(receipt)])
            *prompts, summary = output.getvalue().splitlines()
            self.assertEqual(self.index, 5 if deep else 2)
            self.assertEqual(len(prompts), self.index)
            self.assertEqual(self.calls, resolve.READS * (self.index + 1))
            if deep:
                for prompt in prompts[:3]:
                    self.assertIn("As A choose the last displayed rifle", prompt)
                self.assertIn("A's first hit re-roll unanswered", prompts[2])
            self.assertIn("Press Enter before A ends Shooting", prompts[-2])
            self.assertIn("End Shooting, skipping Deep Strike alone", prompts[-1])
            self.assertIn("next decision unanswered", prompts[-1])
            for text in ("PASS - both histories", "resolved 4 of 5" if deep else "resolved 1 of 5",
                         "last displayed group three times" if deep else "A made no group choice",
                         "8 hit dice" if deep else "2 hit dice", "ended Shooting once, skipping only Deep Strike",
                         "1 CP and 0 VP each" if deep else "2 CP and 0 VP each",
                         "B's coherency casualty choice in A's Fight phase" if deep else "B's first Movement choice"):
                self.assertIn(text, summary)
            self.stage(deep)
            del self.pages[B][-1][2]["events"][-1]["payload"]["request_id"]
            with redirect_stdout(io.StringIO()) as failed, self.assertRaises(SystemExit) as error:
                probe.run([mode, str(receipt)])
            self.assertNotIn("PASS", failed.getvalue())
            self.assertEqual(before, receipt.read_bytes())
            for private in (end.first.SESSION, "view-", end.TARGET, probe.DEEP, "weapon-instance:", str(root)):
                self.assertNotIn(private, output.getvalue() + failed.getvalue() + str(error.exception))


if __name__ == "__main__":
    unittest.main()
