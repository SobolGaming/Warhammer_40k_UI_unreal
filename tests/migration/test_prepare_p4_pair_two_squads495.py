"""Synthetic two-player Core 49.5.0 histories after reciprocal Scout volleys."""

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

here = Path(__file__).resolve().parent
fire = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_return_volley495.py")))
finish = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_finish495.py")))
end, first, probe, A, B = fire.end, fire.first, fire.probe, fire.A, fire.B
component, payloads = finish.turn.component, finish.game.payloads
SCOUT_FIRST = "--verify-pair-two-squads-scout-first"
DEEP_FIRST = "--verify-pair-two-squads-deep-first"
SHORT = "--verify-pair-two-squads-turn-scout-first"
SNAPSHOT = "--verify-pair-two-squads-terminal-snapshot"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
ALPHA, BETA = fire.SCOUTS, fire.SHOOTER
RETURN = fire.LOSS, fire.EMPTY, fire.INJURY


def alpha_keywords(view):
    # The older synthetic roster supplied keywords only for B's Scouts.
    cards = [view["unit_display_by_id"][ALPHA], *(view["model_display_by_id"][m] for m in fire.MEMBERS)]
    for card in cards:
        card["keywords"], card["faction_keywords"] = deepcopy(probe.SCOUT_KEYWORDS)


def alpha_selection(request, alive, result=None):
    if request["decision_type"] == end.UNIT and request["actor_id"] == A:
        for option in request["options"]:
            if option["option_id"] == ALPHA:
                option["payload"]["model_instance_ids"] = alive.copy()
        if result and result["selected_option_id"] == ALPHA:
            result["payload"]["model_instance_ids"] = alive.copy()


@cache
def pages(viewer, deep, opening, returning):
    # Keep the original rifle pages and continue from A's actual Movement
    # offer. Adapt the stationary finish to the second squad's losses.
    history = deepcopy(fire.pages(viewer, deep, returning, opening))
    start = history[-1][1]["projection"]
    alpha_keywords(start)
    squad = component(start["primary_rules_unit_turn_start_snapshots"][2], ALPHA)
    alive = squad["evaluated_model_instance_ids"]
    for meta, data, delta in deepcopy(finish.pages(viewer, deep, opening)[12:]):
        view = data["projection"]
        for model in fire.MEMBERS:
            view["model_display_by_id"][model] = deepcopy(start["model_display_by_id"][model])
            board = view["battlefield_view"]["authoritative"]["models_by_id"]
            board[model] = deepcopy(start["battlefield_view"]["authoritative"]["models_by_id"][model])
        alpha_keywords(view)
        if view["stage"] == "complete":
            for unit in (ALPHA, BETA):
                card = view["unit_display_by_id"][unit]
                card.update(datasheet_id="core-intercessor-like-infantry", redaction=dict(hidden=False, reason=None))
                for member in card["model_instance_ids"]:
                    view["model_display_by_id"][member].update(
                        datasheet_id="core-intercessor-like-infantry", model_profile_id="core-intercessor-like",
                        redaction=dict(hidden=False, reason=None))
        events = delta["events"]
        for snapshot in view["primary_rules_unit_turn_start_snapshots"][2:]:
            component(snapshot, ALPHA).update(deepcopy(squad))
        for record in payloads(events, end.EVIDENCE):
            component(record["primary_rules_unit_turn_start_snapshot"], ALPHA).update(deepcopy(squad))
        for shock in payloads(events, "battle_shock_step_snapshot_created"):
            for unit in shock["battle_shock_candidate_inventory"]:
                if unit["unit_instance_id"] == ALPHA:
                    unit["below_half_strength_context"].update(current_model_count=len(alive),
                                                              is_below_starting_strength=len(alive) < 5)
        for request in payloads(events, "decision_requested"):
            alpha_selection(request, alive)
        for record in payloads(events, "decision_recorded"):
            alpha_selection(record["request"], alive, record["result"])
        previous = history[-1][0]
        delta.update(from_revision=previous["session_revision"], supplied_cursor=previous["event_cursor"])
        history.append(end.finish(meta, data, delta))
    return history


class PairTwoSquads495(unittest.TestCase):
    setUp = fire.PairReturnVolley495.setUp
    get = fire.PairReturnVolley495.get
    advance = fire.PairReturnVolley495.advance

    def stage(self, deep=False, opening=end.last.DEFAULT, returning=RETURN):
        self.pages = {v: deepcopy(pages(v, deep, opening, returning)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_two_squads(self.saved, mode)
        expected = (18 if mode == SHORT else 27) + stop["return_rifles"]
        self.assertEqual((len(shots), self.index, self.calls), (5, expected, fire.READS * (expected + 1)))
        return stop

    def test_two_independent_survivor_lists_through_terminal_and_reopen(self):
        for deep, mode in ORDERS:
            for opening, returning, a, b in (
                (end.volley(0), (fire.EMPTY,) * 5, 5, 5),
                (end.last.DEFAULT, RETURN, 4, 4),
                (end.last.DEFAULT, fire.DEFAULT, 3, 4),
                (end.volley(2), (fire.PASS, fire.INJURY), 5, 3),
                ((fire.LOSS, fire.LOSS, fire.INJURY, fire.EMPTY, fire.EMPTY), (fire.LOSS, fire.LOSS, fire.INJURY), 3, 3),
            ):
                with self.subTest(mode=mode, a=a, b=b):
                    self.stage(deep, opening, returning)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(kind="terminal", actor=None, owner=None, phase=None,
                        battle_round=5, cp=10, survivors=b, a_survivors=a, return_rifles=len(returning)))
                    self.calls.clear()
                    self.assertEqual(probe.verify_pair_scout_terminal_snapshot(two_squads=True), (a, b))
                    self.assertEqual(self.calls, [A, A, B, B])
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        later = [event for page in history[-9:] for event in page[2]["events"]]
                        self.assertEqual(len(payloads(later, "decision_recorded")), 40)
                        self.assertEqual(len(payloads(later, "stratagem_window_declined")), 7)
                        self.assertEqual(len(payloads(later, "shooting_phase_completed")), 7)

    def test_short_check_and_original_return_mode_stop_at_distinct_unanswered_choices(self):
        self.stage()
        self.assertEqual(self.verify(SHORT), dict(kind=end.UNIT, actor=B, owner=B, phase="movement",
                         battle_round=2, cp=4, survivors=4, a_survivors=4, return_rifles=3))
        for history in self.pages.values():
            pending = history[self.index][1]["projection"]["pending_decision"]
            self.assertEqual([o["option_id"] for o in pending["options"]], [BETA])
        with self.assertRaisesRegex(SystemExit, "two-squad mode"):
            self.verify(fire.SCOUT_FIRST)
        with self.assertRaisesRegex(SystemExit, "return volley mode"):
            probe.verify_pair_return_volley(self.saved, SHORT)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            self.index = 0
            self.calls.clear()
            _, stop = probe.verify_pair_return_volley(self.saved, fire.SCOUT_FIRST)
        self.assertEqual((self.index, stop["actor"], stop["kind"]), (17, A, end.UNIT))

    def test_interruptions_and_wipeout_never_prompt_for_round_two(self):
        for specs, kwargs in (
            ((fire.INJURY, fire.INJURY, fire.EMPTY), dict(replace=(2, False))),
            ((fire.LOSS, fire.LOSS, fire.INJURY), dict(broken=True)),
            ((fire.LOSS,) * 3, {}), ((fire.LOSS,) * 5, {}),
        ):
            fire.PairReturnVolley495.stage(self, specs=specs, **kwargs)
            with self.subTest(specs=specs), self.assertRaisesRegex(SystemExit, "TWO-SQUADS495 incomplete.*unanswered"):
                self.verify()
            self.assertEqual((self.index, self.calls), (len(self.pages[A]) - 1, fire.READS * len(self.pages[A])))

    def reject(self, changes, mode=SCOUT_FIRST):
        for target, edit in changes:
            with self.subTest(fields=list(edit)), patch.dict(target, edit), self.assertRaises(SystemExit):
                self.verify(mode)

    def test_two_squads_require_exact_damage_and_original_positions_through_arrival_and_finish(self):
        self.stage()
        for viewer, squad in ((A, ALPHA), (B, BETA)):
            for index in (-14, -12, -8, -1):
                view = self.pages[viewer][index][1]["projection"]
                cards = view["model_display_by_id"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                unit = view["unit_display_by_id"][squad]
                ids = unit["model_instance_ids"]
                dead, = [m for m in ids if not cards[m]["wounds_remaining"]]
                wounded, = [m for m in ids if cards[m]["wounds_remaining"] == 1]
                self.reject(((cards[dead], dict(keywords=[])), (unit, dict(faction_keywords=[])),
                             (cards[wounded], dict(wounds_remaining=2)),
                             (models[dead], dict(pose=models[wounded]["pose"])),
                             (models[wounded]["pose"]["position"], dict(x_inches=42))))

    def test_current_survivors_required_on_both_sides_of_the_ingress_correction(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            moves, ingress, decline, handoff = (page[2]["events"] for page in history[-13:-9])
            self.assertEqual([len(p) for p in (moves, ingress, decline, handoff)], [15, 22, 9, 53])
            foreign = self.pages[other][-14][0]["lifecycle_status"]["pending_request_id"]
            invalid, failed = ingress[5]["payload"], ingress[6]["payload"]
            self.reject((
                (moves[0]["payload"]["result"], dict(request_id=foreign)),
                (moves[0]["payload"]["result"]["payload"], dict(model_instance_ids=fire.MEMBERS)),
                (invalid["violations"][0], dict(violation_code="other")),
                (failed, dict(selection_request_id=foreign)),
                (ingress[8]["payload"]["result"], dict(selected_option_id=ALPHA)),
                (ingress[15]["payload"]["result"], dict(request_id=ingress[2]["payload"]["request_id"])),
                (decline[0]["payload"]["result"], dict(actor_id=A)),
                (handoff[0]["payload"]["result"]["payload"], dict(skipped_unit_ids=[ALPHA])),
                (handoff[-1]["payload"]["options"][0]["payload"], dict(model_instance_ids=end.MODELS)),
            ), DEEP_FIRST)

    def test_late_turns_bind_the_reduced_a_squad_and_explicit_result_to_both_histories(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            events = history[-8][2]["events"]
            shock, = payloads(events, "battle_shock_step_snapshot_created")
            scout, = [u for u in shock["battle_shock_candidate_inventory"] if u["unit_instance_id"] == ALPHA]
            request = payloads(events, "decision_requested")[1]
            select, = [o for o in request["options"] if o["option_id"] == ALPHA]
            evidence, = payloads(events, end.EVIDENCE)
            snapshot = evidence["primary_rules_unit_turn_start_snapshot"]
            final, data, last = history[-1]
            self.reject((
                (scout["below_half_strength_context"], dict(current_model_count=5)),
                (select["payload"], dict(model_instance_ids=fire.MEMBERS)),
                (component(snapshot, ALPHA), dict(evaluated_model_instance_ids=fire.MEMBERS)),
                (last, dict(supplied_cursor=history[-3][0]["event_cursor"])),
                (last["events"][0]["payload"]["result"]["payload"], dict(skipped_unit_ids=[])),
                (last["events"][-1]["payload"], dict(result_id="view-result-" + "a" * 64)),
                (data["projection"]["public_command_point_ledgers"][1], dict(command_points=9)),
                (final["lifecycle_status"]["payload"], dict(is_draw=False)),
            ))

    def test_terminal_views_reject_mismatched_wounds_two_injuries_per_squad_and_false_completion(self):
        self.stage(True)
        self.index = len(self.pages[A]) - 1
        with self.assertRaises(SystemExit):
            probe.verify_pair_scout_terminal_snapshot()
        for viewer in (A, B):
            meta, data, _ = self.pages[viewer][-1]
            view = data["projection"]
            cards = view["model_display_by_id"]
            turns = view["primary_rules_unit_turn_start_snapshots"]
            wounded, = [m for m in fire.MEMBERS if cards[m]["wounds_remaining"] == 1]
            for row, changes in (
                (cards[wounded], dict(wounds_remaining=2)),
                (view, dict(pending_decision={})), (view, dict(battle_round=4)),
                (view["public_secondary_mission_card_states"][0], dict(status="discarded")),
                (component(turns[2], ALPHA), dict(evaluated_model_instance_ids=fire.MEMBERS)),
                (meta, dict(terminal_reason=None)), (meta["lifecycle_status"]["payload"], dict(is_draw=False)),
            ):
                with self.subTest(viewer=viewer, fields=list(changes)), patch.dict(row, changes), \
                        self.assertRaises(SystemExit):
                    probe.verify_pair_scout_terminal_snapshot(two_squads=True)
            for unit in (ALPHA, BETA):
                card = view["unit_display_by_id"][unit]
                dead, = [m for m in card["model_instance_ids"] if not cards[m]["wounds_remaining"]]
                live = next(m for m in card["model_instance_ids"] if cards[m]["wounds_remaining"])
                for target, changes in (
                    (card, dict(datasheet_id="core-deep-strike-unit")),
                    (card, dict(redaction=dict(hidden=True, reason=None))),
                    (cards[dead], dict(datasheet_id="core-deep-strike-unit")),
                    (cards[dead], dict(model_profile_id="core-deep-strike-model")),
                    (cards[dead], dict(redaction=dict(hidden=True, reason=None))),
                    (cards[live], dict(model_profile_id=None)),
                    (cards[live], dict(redaction=dict(hidden=False, reason="private"))),
                ):
                    with self.subTest(viewer=viewer, unit=unit, changes=changes), patch.dict(target, changes), \
                            self.assertRaisesRegex(SystemExit, "wrong terminal Scout"):
                        probe.verify_pair_scout_terminal_snapshot(two_squads=True)
        healthy = next(m for m in fire.MEMBERS if cards[m]["wounds_remaining"] == 2)
        for history in self.pages.values():
            history[-1][1]["projection"]["model_display_by_id"][healthy]["wounds_remaining"] = 1
        with self.assertRaisesRegex(SystemExit, "multiple wounded Scouts"):
            probe.verify_pair_scout_terminal_snapshot(two_squads=True)

    def test_cli_no_writes_no_private_output_and_only_four_reads_for_snapshots(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for deep, mode in (*ORDERS, (False, SHORT)):
            self.stage(deep)
            probe.run([mode, str(receipt)])
            self.assertEqual(self.index, 21 if mode == SHORT else 30)
        self.stage(True)
        self.index = len(self.pages[A]) - 1
        with patch.object(probe.getpass, "getpass", return_value=first.GAME) as request:
            probe.run([SNAPSHOT])
            request.assert_called_once_with("Completed disposable Unreal game ID (hidden) ")
        for args in ([SNAPSHOT, first.GAME], [SCOUT_FIRST], [SHORT], [SNAPSHOT, str(receipt)]):
            with self.assertRaises(SystemExit):
                probe.run(args)
        self.assertEqual(self.calls, [A, A, B, B])
        self.assertEqual(receipt.read_bytes(), before)
        self.assertEqual(list(root.iterdir()), [receipt])
        report = output.getvalue()
        self.assertEqual(report.count("Press Enter"), 81)
        self.assertEqual(report.count("PASS - both histories"), 3)
        self.assertEqual(report.count("B's round-two Movement unanswered."), 1)
        self.assertEqual(report.count("PASS - terminal snapshots only."), 1)
        self.assertEqual(report.count("0-0 draw"), 3)
        for private in ("view-", "synthetic", first.GAME, ALPHA, BETA, str(root)):
            self.assertNotIn(private, report)
