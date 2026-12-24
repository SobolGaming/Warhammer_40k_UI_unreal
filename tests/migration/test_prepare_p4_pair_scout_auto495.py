"""Synthetic 49.5.0 player GETs through the automatic fifth Scout rifle's first hit offer."""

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

loop = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_loop495.py"))))
first, probe, A, B = loop.first, loop.probe, loop.A, loop.B
SCOUT_FIRST = "--verify-pair-scout-auto-scout-first"
DEEP_FIRST = "--verify-pair-scout-auto-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
DEFAULT = loop.EMPTY, loop.PASS, loop.INJURY, loop.HANDOFF
finish = loop.declare.pair.skip.finish


@cache
def pages(viewer, deep, specs, *, faces=(2, 6), anchor=0, boundary=0, **kwargs):
    prefix = loop.pages(viewer, deep, specs, **kwargs)
    meta, data, delta = deepcopy(prefix[-1])
    events, view = delta["events"], data["projection"]
    departure = [events.pop()] if events[-1]["event_type"] == "primary_battlefield_departure_recorded" else []
    sole = events[-1]["payload"]
    option, = sole["options"]
    pool, = option["payload"]["gathered_group"]["pool_indices"]
    # Reuse the first-hit fixture's fresh aliases and interaction. Its
    # answer now belongs to the sole group requested after rifle four.
    group = loop.prior.saves.wounds.hits.group
    other, projection, history = group.replies(viewer, deep, pool=pool, faces=faces, anchor=anchor)
    recorded, first_hit, second_hit, asked = history["events"][-4:]
    record = recorded["payload"]
    record["request"] = deepcopy(sole)
    result = record["result"]
    result["request_id"] = sole["request_id"]
    evidence = dict(request_id=sole["request_id"], result_id=result["result_id"],
                    decision_type="select_attack_weapon_group", selected_option_id=option["option_id"])
    auto = dict(event_id=f"view-event-{first.BASE[viewer] + 50000:064x}",
                event_type="attack_sequence_auto_selection_recorded", payload=evidence)
    events.extend([recorded, auto, first_hit, second_hit, *departure, asked])
    meta["lifecycle_status"] = other["lifecycle_status"]
    view["pending_decision"] = projection["projection"]["pending_decision"]
    view["battlefield_view"]["interaction"] = projection["projection"]["battlefield_view"]["interaction"]
    final = finish(meta, data, delta)
    for request in (view["pending_decision"], asked["payload"]):
        request["payload"]["opportunity_window"]["sequence_number"] = events[-2]["sequence_number"] + boundary
        for row in request["options"]:
            row["payload"]["opportunity_submission"]["sequence_number"] = events[-2]["sequence_number"] + boundary
    return [*prefix[:-1], final]


class PairScoutAuto495(unittest.TestCase):
    get = loop.PairScoutLoop495.get
    setUp = loop.PairScoutLoop495.setUp

    def stage(self, deep=False, specs=DEFAULT, **kwargs):
        self.pages = {p: deepcopy(pages(p, deep, specs, **kwargs)) for p in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 4)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots = probe.verify_pair_scout_auto(self.saved, mode)
        self.assertEqual((self.index, self.calls), (4, [A, A, A, B, B, B] * 5))
        return shots

    def test_both_orders_confirm_four_rifles_then_two_new_rolls_and_no_answer(self):
        for deep, mode in ORDERS:
            for specs in (DEFAULT, (loop.EMPTY,) * 4, (loop.PASS,) * 4, (loop.LOSS,) * 4):
                with self.subTest(deep=deep, specs=specs):
                    self.stage(deep, specs)
                    before = deepcopy((self.saved, self.pages))
                    shots = self.verify(mode)
                    self.assertEqual(before, (self.saved, self.pages))
                    self.assertEqual([s["pool"] for s in shots], [1, 3, 0, 4] if deep else [3, 1, 4, 0])
                    last = shots[-1]["automatic"]
                    self.assertEqual((last["pool"], last["faces"]), (2, [2, 6]))
                    self.assertEqual(len({s["bearer"] for s in [*shots, last]}), 5)
                    for viewer in (A, B):
                        self.assertEqual([len(page[2]["events"][-1]["payload"]["options"])
                                          for page in self.pages[viewer][:-1]], [5, 4, 3, 2])
                        self.assertLessEqual(len(self.pages[viewer][-1][2]["events"]), 128)
                    if specs == DEFAULT:
                        injured, = shots[2]["allocations"]
                        forced, chosen = shots[3]["allocations"]
                        self.assertEqual((forced["model"], forced["chosen"], forced["remaining"]),
                                         (injured["model"], False, 0))
                        self.assertTrue(chosen["chosen"])

    def test_fourth_group_and_each_explicit_allocation_follow_the_acting_players_display(self):
        for deep, mode in ORDERS:
            specs = (loop.EMPTY,) * 3 + (loop.PASS,)
            for kwargs in (dict(wrong_group=4), dict(wrong_choice=(4, 0)), dict(wrong_choice=(4, 1))):
                with self.subTest(mode=mode, kwargs=kwargs), self.assertRaisesRegex(SystemExit, "finite answer"):
                    self.stage(deep, specs, **kwargs)
                    self.verify(mode)
            self.stage(deep, specs)
            for viewer, kwargs in ((B, dict(wrong_group=4)), (A, dict(wrong_choice=(4, 0))),
                                   (B, dict(faces=(2, 5))), (A, dict(faces=(1, 6)))):
                other = pages(viewer, deep, specs, **kwargs)
                with patch.dict(self.pages, {viewer: other}), self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify(mode)

    def test_reordering_the_last_pair_changes_which_group_core_selects(self):
        # Reverse only A's displayed rows and the matching copies in A's
        # history. B's order and both independent group_ids lists are stable.
        for deep, mode in ORDERS:
            self.stage(deep, wrong_group=4)
            previous, last = self.pages[A][-2:]
            pending = previous[1]["projection"]["pending_decision"]
            pending["options"].reverse()
            pending["interaction"]["constraints"]["candidate_option_ids"].reverse()
            previous[2]["events"][-1]["payload"]["options"].reverse()
            last[2]["events"][0]["payload"]["request"]["options"].reverse()
            fourth = self.verify(mode)[-1]
            self.assertEqual((fourth["pool"], fourth["automatic"]["pool"]), (2, 4 if deep else 0))

    def test_only_the_original_unselected_row_can_be_recorded_automatically(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][-1][2]["events"]
            completed, choice, answer, auto = [e["payload"] for e in events[-7:-3]]
            fourth = events[0]["payload"]
            used = fourth["result"]["selected_option_id"]
            original, = [o for o in fourth["request"]["options"] if o["option_id"] == used]
            chosen, = choice["options"]
            shot, = chosen["payload"]["gathered_group"]["contributions"]
            result = answer["result"]
            for row, change in (
                (completed, dict(model_instance_ids=[shot["attacker_model_instance_id"]])),
                (choice, dict(actor_id=B)), (choice, dict(options=[original])),
                (choice, dict(options=choice["options"] * 2)), (choice["payload"], dict(group_ids=[used])),
                (choice["payload"], dict(target_unit_instance_id=loop.declare.SCOUT)),
                (chosen["payload"]["gathered_group"], dict(pool_indices=[0])),
                (choice, dict(request_id=fourth["request"]["request_id"])),
                (answer, dict(record_id=fourth["record_id"])), (answer, dict(request=fourth["request"])),
                (result, dict(actor_id=B)), (result, dict(selected_option_id=used)),
                (result, dict(result_id=fourth["result"]["result_id"])),
                (result, dict(payload=fourth["result"]["payload"])),
                (auto, dict(request_id=fourth["request"]["request_id"])),
                (auto, dict(result_id=fourth["result"]["result_id"])), (auto, dict(selected_option_id=used)),
                (auto, dict(decision_type=probe.HIT_OFFER)), (auto, dict(extra=True)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_automatic_fourth_casualty_is_recorded_before_the_fifth_hit_offer(self):
        specs = loop.EMPTY, loop.EMPTY, loop.INJURY, loop.INJURY
        for deep, mode in ORDERS:
            self.stage(deep, specs)
            self.verify(mode)
            for viewer in (A, B):
                first_die, second_die, edge, offer = self.pages[viewer][-1][2]["events"][-4:]
                self.assertEqual(second_die["event_type"], "dice_rolled")
                self.assertEqual(edge["event_type"], "primary_battlefield_departure_recorded")
                window = offer["payload"]["payload"]["opportunity_window"]
                self.assertEqual(window["anchor_event_ids"], [first_die["event_id"]])
                self.assertEqual(window["sequence_number"], edge["sequence_number"])
                with patch.dict(window, sequence_number=second_die["sequence_number"]), \
                        self.assertRaisesRegex(SystemExit, "wrong Scout die"):
                    self.verify(mode)

    def test_fifth_hit_requires_both_rolls_and_fresh_per_viewer_authority(self):
        for kwargs in (dict(anchor=1), dict(boundary=-1), dict(boundary=1)):
            self.stage(**kwargs)
            with self.assertRaisesRegex(SystemExit, "wrong Scout die"):
                self.verify()
        self.stage()
        for viewer in (A, B):
            earlier = self.pages[viewer][1][2]["events"]
            events = self.pages[viewer][-1][2]["events"]
            first_hit, second_hit, asked = events[-3:]
            request = asked["payload"]
            body = request["payload"]
            old = earlier[3]["payload"]["payload"]
            window = body["opportunity_window"]
            use, = [o["payload"] for o in request["options"] if o["option_id"] != probe.DECLINE]
            for row, change, error in (
                (first_hit, dict(event_id=earlier[1]["event_id"]), "repeated viewer alias"),
                (first_hit["payload"], dict(roll_id=events[1]["payload"]["roll_id"]), "repeated viewer alias"),
                (second_hit["payload"], dict(roll_id=first_hit["payload"]["roll_id"]), "repeated viewer alias"),
                (second_hit["payload"], dict(total=True, values=[True]), "hit die"),
                (second_hit["payload"]["spec"], dict(reason=first_hit["payload"]["spec"]["reason"]), "hit die"),
                (first_hit["payload"]["spec"], dict(reason=events[1]["payload"]["spec"]["reason"]), "hit die"),
                (request, dict(request_id=events[-6]["payload"]["request_id"]), "repeated viewer alias"),
                (request, dict(actor_id=B), "wrong Scout die"),
                (window, dict(window_id=old["opportunity_window"]["window_id"]), "repeated viewer alias"),
                (window, dict(state_hash=old["opportunity_window"]["state_hash"]), "stale Scout window"),
                (body, dict(legal_action_fingerprint=old["legal_action_fingerprint"]), "stale Scout window"),
                (use["catalog_record"], dict(record_id="view-record-" + "d" * 64), "changed Scout"),
                (use["target_binding"], dict(target_player_id=B), "Command Re-roll"),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaisesRegex(SystemExit, error):
                    self.verify()

    def test_fifth_hit_projection_damage_and_public_inventory_still_match_each_viewer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            pending = view["pending_decision"]
            board = view["battlefield_view"]
            pieces = board["authoritative"]["models_by_id"]
            removal, = [e["payload"] for e in delta["events"] if e["event_type"] == "model_destroyed"]
            lost = removal["model_instance_id"]
            held, = [m for m, piece in pieces.items() if piece["state"] == "reserves"]
            for row, change in (
                (delta, dict(supplied_cursor=self.pages[other][3][0]["event_cursor"])),
                (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                (meta["visibility"], dict(role="administrator")), (view, dict(viewer_player_id=other)),
                (meta["lifecycle_status"], dict(actor_id=B)), (view, dict(pending_proposal={})),
                (view, dict(public_stratagem_use_records=[{}])),
                (pending, dict(options=list(reversed(pending["options"])))),
                (pending["payload"], dict(legal_action_fingerprint="a" * 64)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=[])),
                (board["interaction"], dict(selected_or_acting_entity_ids=[loop.declare.TARGET])),
                (pieces[held], dict(state="placed")), (pieces[lost], dict(state="placed")),
                (pieces[lost], dict(pose=removal["destroyed_model_placement"]["pose"])),
                (view["model_display_by_id"][lost], dict(wounds_remaining=1)),
                (view["public_army_rosters"][0], dict(unit_selections=[])),
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_no_missing_or_reordered_events_or_answer_to_the_fifth_group_hit(self):
        self.stage()
        for viewer in (A, B):
            *prior, final = self.pages[viewer]
            for index in range(-7, 0):
                meta, data, delta = deepcopy(final)
                delta["events"].pop(index)
                with patch.dict(self.pages, {viewer: [*prior, finish(meta, data, delta)]}), self.assertRaises(SystemExit):
                    self.verify()
            meta, data, delta = deepcopy(final)
            events = delta["events"]
            events[-5], events[-4] = events[-4], events[-5]
            with patch.dict(self.pages, {viewer: [*prior, finish(meta, data, delta)]}), self.assertRaises(SystemExit):
                self.verify()
            meta, data, delta = deepcopy(final)
            delta["events"].append(dict(event_id="view-event-" + "d" * 64, event_type="decision_recorded", payload={}))
            with patch.dict(self.pages, {viewer: [*prior, finish(meta, data, delta)]}), \
                    self.assertRaisesRegex(SystemExit, "answered fifth rifle"):
                self.verify()

    def test_distinct_stops_and_a_fourth_empty_line_are_required(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "automatic selection mode"):
            self.verify(loop.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "loop mode"):
            probe.verify_pair_scout_loop(self.saved, SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 3 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_auto(self.saved, SCOUT_FIRST)
        self.assertEqual(self.index, 3)

    def test_cli_reports_only_verified_public_totals_after_four_prompts(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            self.stage(deep)
            probe.run([mode, str(receipt)])
        self.stage()
        del self.pages[B][-1][2]["events"][-5]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as error:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        self.assertEqual(report.count("PASS - both histories"), 2)
        for n in (4, 3, 2):
            self.assertEqual(report.count(f"Press Enter with A's {n} remaining groups unanswered."), 3)
        self.assertEqual(report.count("Press Enter with A's first hit re-roll unanswered."), 3)
        for text in ("first displayed group four times", "last displayed group four times",
                     "declined 19 Command Re-rolls for free", "B made 4 allocation choices", "B lost 1 Scout.",
                     "Core handled 1 automatically", "1 CP and 0 VP each", "Core selected the fifth rifle automatically"):
            self.assertIn(text, report)
        for private in ("synthetic", "view-", first.SESSION, loop.declare.TARGET, loop.declare.SCOUT, str(root)):
            self.assertNotIn(private, report + str(error.exception))

        # Interrupt the sole group request before Core can pick the fifth rifle.
        for deep, mode in ORDERS:
            loop.check_target_interruption(self, receipt, mode, deep=deep, after=4)
