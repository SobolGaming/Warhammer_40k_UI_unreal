"""Synthetic player GET histories through B's first Movement after A skips Deep Strike."""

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

bravery = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_scout_bravery495.py"))))
hold = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_pair_b_hold495.py"))))
first, probe, A, B, end = bravery.first, bravery.probe, bravery.A, bravery.B, bravery.end
TARGET, MODELS = bravery.TARGET, bravery.MODELS
ORDERS = ((False, "--verify-pair-scout-recovery-scout-first"), (True, "--verify-pair-scout-recovery-deep-first"))


def movement_pages(viewer, history):
    # Feed the hold fixture this game's issued Movement request, survivor
    # list and displayed cards. Cleanup can give the request a fresh alias.
    with patch.object(hold.deep, "pages", return_value=history):
        result = hold.pages.__wrapped__(viewer, False, ())
    if len(result) != len(history):
        record, selected, _ = (e["payload"] for e in result[-2][2]["events"])
        key = history[-1][2]["events"][-1]["payload"]["request_id"]
        record["result"]["request_id"] = selected["request_id"] = key
    return result


class PairScoutRecovery495(unittest.TestCase):
    get = bravery.PairScoutBravery495.get
    setUp = bravery.PairScoutBravery495.setUp
    advance = bravery.PairScoutBravery495.advance
    reject = bravery.PairScoutBravery495.reject

    def stage(self, deep=False, specs=bravery.prior.WOUNDED, removals=(0, 1, 3), faces=(1, 4)):
        bravery.PairScoutBravery495.stage(self, deep, specs, removals, faces)
        self.pages = {v: movement_pages(v, history) for v, history in self.pages.items()}

    def verify(self, mode=ORDERS[0][1]):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_recovery(self.saved, mode)
        self.assertEqual(len(shots), 5)
        self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, bravery.prior.READS * len(self.pages[A])))
        return stop

    def test_both_orders_continue_only_from_the_issued_b_movement_choice(self):
        for deep, mode in ORDERS:
            for specs, removed, survivors, faces in (
                (end.volley(0), (), 5, None),
                (end.volley(1), (), 4, None),
                (bravery.prior.WOUNDED, (0,), 3, None),
                (end.volley(3), (), 2, (3, 3)),
                (end.volley(3), (3,), 1, (2, 2)),
                (bravery.prior.WOUNDED, (0, 1, 3), 1, (1, 4)),
            ):
                with self.subTest(deep=deep, removed=removed, survivors=survivors):
                    self.stage(deep, specs, removed, faces)
                    before = end.loop.clone_history((self.saved, self.pages))
                    shock = None if faces is None else dict(dice=list(faces), total=sum(faces), passed=sum(faces) >= 6)
                    expected = dict(owner=B, actor=A, kind=hold.OVERWATCH, phase="movement", battle_round=1,
                                    cp=2, survivors=survivors, coherency_answers=len(removed), shock=shock)
                    self.assertEqual(self.verify(mode), expected)
                    self.assertEqual(self.index, 8 + len(removed) + int(bool(faces)))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        self.assertEqual([len(page[2]["events"]) for page in history[-2:]], [3, 7])
                        self.assertEqual(history[-1][2]["events"][-1]["event_type"], "decision_requested")

    def test_unavailable_or_wrong_route_never_prompts_for_a_hold(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong Scout recovery mode"):
            self.verify(bravery.ORDERS[0][1])
        with patch.dict(self.saved, profile=probe.PAIR_RANGE), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(ORDERS[1][1])
        for deep, mode in ORDERS:
            self.stage(deep, end.volley(5), (), None)
            with self.assertRaisesRegex(SystemExit, "P4-SCOUT-RECOVERY495 incomplete.*round-two Movement"):
                self.verify(mode)
            self.assertEqual((self.index, self.calls), (6, bravery.prior.READS * 7))
        self.stage()
        for index in (len(self.pages[A]) - 3, len(self.pages[A]) - 2):
            self.index = 0
            self.calls.clear()
            with patch("builtins.input", side_effect=lambda: self.advance() if self.index < index else "skip"), \
                    redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
                probe.verify_pair_scout_recovery(self.saved, ORDERS[0][1])
            self.assertEqual((self.index, self.calls), (index, bravery.prior.READS * (index + 1)))

    def test_both_histories_must_agree_before_selection_and_keep_the_result_during_movement(self):
        self.stage()
        history = self.pages[B]
        different = bravery.decline_page(B, False, history[-4], (2, 3))
        with patch.dict(self.pages, {B: [*history[:-3], different, *history[-2:]]}), \
                self.assertRaisesRegex(SystemExit, "players disagree after declining Insane Bravery"):
            self.verify()
        self.assertEqual(self.index, len(history) - 3)
        for faces, other in (((1, 4), (3, 3)), ((3, 3), (1, 4))):
            self.stage(faces=faces)
            for viewer, history in self.pages.items():
                # Change every OC and modifier consistently, including the dead
                # models. Either display is valid only for the original roll.
                _, alternate, _ = bravery.decline_page(viewer, False, history[-4], other)
                cards = alternate["projection"]["model_display_by_id"]
                for index in (-2, -1):
                    view = history[index][1]["projection"]
                    with self.subTest(viewer=viewer, index=index, faces=faces), \
                            patch.dict(view, model_display_by_id=cards), \
                            self.assertRaisesRegex(SystemExit, "changed Scout Battle-shock"):
                        self.verify()
                    self.assertEqual(self.index, len(history) + index)

    def test_direct_movement_without_a_test_cannot_show_battle_shocked_scouts(self):
        self.stage()
        failed = self.pages[A][-1][1]["projection"]["model_display_by_id"]
        self.stage(specs=end.volley(0), removals=(), faces=None)
        for history in self.pages.values():
            for _, data, _ in history[-2:]:
                for model in MODELS:
                    card = data["projection"]["model_display_by_id"][model]
                    for field in ("current_characteristics", "visible_modifiers"):
                        card[field] = deepcopy(failed[model][field])
        with self.assertRaisesRegex(SystemExit, "changed Scout Battle-shock"):
            self.verify()
        self.assertEqual(self.index, 7)

    def test_both_new_requests_preserve_each_players_wounds_positions_cards_and_ledgers(self):
        self.stage(specs=(end.last.LOSS,) * 4 + (end.last.INJURY,), removals=())
        self.assertEqual(self.verify()["survivors"], 1)
        for viewer, history in self.pages.items():
            for index in (-2, -1):
                _, data, delta = history[index]
                view = data["projection"]
                cards = view["model_display_by_id"]
                pieces = view["battlefield_view"]["authoritative"]["models_by_id"]
                wounded, = [m for m in MODELS if cards[m]["wounds_remaining"] == 1]
                reserve, = [m for m in pieces if pieces[m]["state"] == "reserves"]
                self.reject([(delta, dict(supplied_cursor=history[index - 2][2]["next_cursor"])),
                             (view, dict(active_player_id=A)),
                             (view["public_command_point_ledgers"][0], dict(command_points=1)),
                             (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                             (view["public_secondary_mission_card_states"][0], dict(status="inactive")),
                             (view["unit_display_by_id"][TARGET], dict(keywords=[])),
                             (cards[wounded], dict(wounds_remaining=2)),
                             (cards[MODELS[0]], dict(wounds_remaining=1)),
                             (pieces[wounded]["pose"]["position"], dict(y_inches=0)),
                             (pieces[reserve], dict(state="placed"))])
                self.assertEqual(self.index, len(history) + index)

    def test_movement_records_effects_and_overwatch_belong_to_each_viewer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            *_, movement, select, held = self.pages[viewer]
            record, selected, action = [e["payload"] for e in select[2]["events"]]
            answer, done, phase, _, _, reaction, asked = [e["payload"] for e in held[2]["events"]]
            self.assertEqual(record["request"], movement[2]["events"][-1]["payload"])
            self.assertEqual(answer["request"], action)
            foreign = self.pages[other][-2][2]["events"][0]["payload"]
            self.reject([(record, dict(request=foreign["request"])),
                         (record["result"]["payload"], dict(model_instance_ids=MODELS)),
                         (selected, dict(unit_instance_id=first.SCOUT)),
                         (action, dict(actor_id=A))])
            self.assertEqual(self.index, len(self.pages[viewer]) - 2)
            advance = dict(selected_option_id="advance", payload=action["options"][0]["payload"])
            self.reject([(answer["result"], advance),
                         (done, dict(movement_inches=1)), (done, dict(model_movements=[{}])),
                         (phase, dict(active_player_id=A)), (reaction, dict(parent_phase="command")),
                         (asked, dict(actor_id=B)), (held[1]["projection"], dict(pending_proposal=None))])
            self.assertEqual(self.index, len(self.pages[viewer]) - 1)

    def test_reused_aliases_and_answers_past_the_stop_fail(self):
        self.stage()
        for viewer, history in self.pages.items():
            test = history[-3][2]["events"][3]["payload"]["battle_shock_test_request"]
            for index in (-3, -2):
                meta, data, delta = history[index]
                view = data["projection"]
                key = test["request_id"]
                with patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                        patch.dict(view["pending_decision"], request_id=key), \
                        patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                        patch.dict(delta["events"][-1]["payload"], request_id=key), \
                        self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                    self.verify()
                self.assertEqual(self.index, len(history) + index)
            for index in (-2, -1):
                altered = deepcopy(history[index])
                events = altered[2]["events"]
                events.append(dict(event_type="decision_recorded", event_id="view-event-" + "c" * 64, payload={}))
                with patch.dict(self.pages, {viewer: [*history[:index], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_cli_reports_only_observed_choices_and_keeps_receipt_private_and_unchanged(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        path = root / ("p4rd495-" + "e" * 32 + ".json")
        original = json.dumps(self.saved).encode()
        path.write_bytes(original)
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep, mode in ORDERS:
            for specs, removed, faces, expected in (
                (bravery.prior.WOUNDED, (0, 1, 3), (2, 3), "failed on 5"),
                (end.volley(3), (), (3, 3), "passed on 6"),
                (end.volley(0), (), None, "Core issued no Insane Bravery offer. Decline untested."),
            ):
                self.stage(deep, specs, removed, faces)
                with redirect_stdout(io.StringIO()) as output:
                    probe.run([mode, str(path)])
                report = output.getvalue()
                for phrase in ("PASS - both histories", "skipping only Deep Strike", "As B select the surviving Scouts",
                               "As B choose Remain Stationary", "and chose Remain Stationary.",
                               "A's Fire Overwatch unanswered.", "Four Fixed cards, 2 CP and 0 VP each.", expected):
                    self.assertEqual(report.count(phrase), 1)
                self.assertEqual(report.count("As B choose one issued coherency casualty"), len(removed))
                self.assertEqual(report.count("As B decline Insane Bravery for free"), int(bool(faces)))
                self.assertEqual(report.count("B declined Insane Bravery once for free"), int(bool(faces)))
                self.assertEqual(path.read_bytes(), original)
                for absent in ("view-", first.SESSION, TARGET, str(root), "As A decline", "No units skipped."):
                    self.assertNotIn(absent, report)
