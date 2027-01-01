"""Synthetic 49.5.0 player histories through B's explicit empty Scout declaration."""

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

declared = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("return_fire495_fixtures.py"))))
prior, end, first, probe = declared.prior, declared.end, declared.first, declared.probe
A, B, SHOOTER = declared.A, declared.B, declared.SHOOTER
SCOUT_FIRST = "--verify-pair-return-hold-scout-first"
DEEP_FIRST = "--verify-pair-return-hold-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))


def pages(viewer, deep, specs, eligible):
    # Keep the two different inventories and viewer aliases. Replace B's
    # attacks with an explicit empty declaration and empty participation.
    *history, firing = declared.pages(viewer, deep, specs, eligible, alternatives=deep)
    events = firing[2]["events"][:4]
    events[0]["payload"]["result"]["payload"]["declarations"] = []
    events[1]["payload"].update(attack_pools=[], weapons_without_attacks=[], ranged_attack_history_record=None)
    sequence = dict(sequence_id="attack-sequence:unreal-shoot-return-hold-result", attacking_unit_instance_id=SHOOTER)
    events[2].update(event_type="attack_sequence_models_attacked",
                     payload=dict(prior.PHASE, **sequence, attack_phase="shooting", model_instance_ids=[]))
    events[3].update(event_type="attack_sequence_completed", payload=dict(sequence, attacker_player_id=B))
    # Keep the round boundary without either of B's explicit skip events.
    meta, data, delta = deepcopy(prior.prior.pages(viewer, deep, specs)[-1])
    delta["events"][2]["payload"] = dict(prior.PHASE, phase_body_status="shooting_phase_complete",
                                          skipped_unit_ids=[])
    previous = history[-1][2]
    delta.update(from_revision=previous["to_revision"], supplied_cursor=previous["next_cursor"],
                 events=events + delta["events"][2:])
    return [*history, end.finish(meta, data, delta)]


class ReturnHold495(unittest.TestCase):
    setUp = prior.PairReturn495.setUp
    get = prior.PairReturn495.get

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 13)
        self.assertEqual(self.calls, declared.READS * self.index)
        return ""

    def stage(self, deep=False, specs=end.last.DEFAULT, eligible=(0, 2, 3)):
        self.pages = {v: pages(v, deep, specs, eligible) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def verify(self, mode=SCOUT_FIRST, verifier=probe.verify_pair_return_hold):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = verifier(self.saved, mode)
        self.assertEqual(len(shots), 5)
        self.assertEqual((self.index, self.calls), (13, declared.READS * 14))
        return stop

    def test_both_orders_keep_casualties_and_wounds_through_unanswered_round_two(self):
        for deep, mode in ORDERS:
            for specs, survivors, eligible in (
                (end.volley(2), 3, (0, 2)), (end.last.DEFAULT, 4, (0, 2, 3)),
                ((end.last.INJURY,) + (end.last.EMPTY,) * 4, 5, (0, 2, 3, 4)), (end.volley(0), 5, tuple(range(5))),
            ):
                with self.subTest(deep=deep, survivors=survivors, eligible=eligible):
                    self.stage(deep, specs, eligible)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=A, actor=A, kind=probe.UNIT, battle_round=2,
                        phase="movement", cp=3, survivors=survivors, scout_assignments=len(eligible),
                        deep_assignments=2 if deep else 0, declared_rifles=0))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        events = history[-1][2]["events"]
                        self.assertEqual(len(events), 59)
                        self.assertEqual([e["event_type"] for e in events[:5]],
                            ["decision_recorded", "shooting_declaration_accepted", "attack_sequence_models_attacked",
                             "attack_sequence_completed", "shooting_phase_completed"])
                        self.assertEqual(events[-1]["payload"]["decision_type"], probe.UNIT)

    def test_no_hold_prompt_after_automatic_completion_or_fewer_than_two_scout_assignments(self):
        specs = end.last.DEFAULT
        for eligible in ((), (0,), None):
            self.pages = {v: declared.pages(v, True, specs, eligible) if eligible is not None
                          else prior.pages(v, True, specs, empty=True) for v in (A, B)}
            with self.subTest(eligible=eligible), self.assertRaisesRegex(SystemExit, "P5-RETURN-HOLD495 incomplete"):
                self.verify(DEEP_FIRST)
            self.assertEqual(self.index, 12)

    def test_requires_full_opening_all_five_groups_and_deep_strike_normal_shooting(self):
        self.stage()
        with self.assertRaisesRegex(SystemExit, "wrong return Hold fire mode"):
            self.verify("--verify-pair-return-volley-scout-first")
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        for viewer in (A, B):
            opening = self.pages[viewer][0][2]["events"][-6]["payload"]["result"]["payload"]
            with patch.dict(opening, declarations=opening["declarations"][:4]), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 0)
            with patch.dict(self.pages, {viewer: end.pages(viewer, False, end.last.DEFAULT)}), \
                    self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 6)
            typed = self.pages[viewer][7][2]["events"][0]["payload"]["result"]
            with patch.dict(typed, selected_option_id="skip"), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 7)

    def test_no_firing_or_skip_route_can_replace_holding_fire(self):
        self.stage()
        with self.assertRaises(SystemExit):
            self.verify("--verify-pair-return-volley-scout-first", probe.verify_pair_return_volley)
        self.assertEqual(self.index, 13)
        self.pages = {v: declared.pages(v, False, end.last.DEFAULT, (0, 2, 3)) for v in (A, B)}
        with self.assertRaises(SystemExit):
            self.verify()
        self.assertEqual(self.index, 13)
        self.pages = {v: prior.prior.pages(v, False, end.last.DEFAULT) for v in (A, B)}
        with self.assertRaises(SystemExit):
            self.verify()
        self.assertEqual(self.index, 11)

    def reject_edits(self, viewer, edits):
        for row, change in edits:
            with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 13)

    def test_all_surviving_weapons_and_other_targets_checked_before_b_can_confirm(self):
        self.stage(deep=True)
        for viewer in (A, B):
            page = self.pages[viewer][12]
            proposal = page[2]["events"][2]["payload"]["payload"]["proposal_request"]
            weapons, rows = proposal["available_weapons"], proposal["target_candidates"]
            blocked, = [r for r in rows if r["violation_code"] == "not_visible"]
            other = next(r for r in rows if r["target_unit_instance_id"] == first.DEEP and r["is_legal"])
            for row, change in (
                (proposal, dict(available_weapons=weapons[:-1])), (proposal, dict(target_candidates=rows[:-1])),
                (weapons[1], dict(weapon_instance_id=weapons[0]["weapon_instance_id"])),
                (blocked["line_of_sight_witness"], dict(unit_visible=True)),
                (other, dict(targeting_rule_ids=["core-rules:benefit-of-cover"])),
            ):
                with self.subTest(viewer=viewer, field=list(change)), patch.dict(row, change):
                    declared.update_offer(page)
                    with self.assertRaises(SystemExit):
                        self.verify(DEEP_FIRST)
                    self.assertEqual(self.index, 12)
            declared.update_offer(page)

    def test_only_an_empty_parameterized_answer_for_this_viewers_current_b_offer(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            record = history[13][2]["events"][0]["payload"]
            foreign = self.pages[other][13][2]["events"][0]["payload"]
            prior_answer = history[12][2]["events"][0]["payload"]
            result = record["result"]
            body = result["payload"]
            fired = declared.pages(viewer, False, end.last.DEFAULT, (0, 2, 3))[-1][2]["events"]
            shot = fired[0]["payload"]["result"]["payload"]["declarations"][0]
            self.reject_edits(viewer, (
                (record, dict(request=foreign["request"])), (record, dict(record_id=prior_answer["record_id"])),
                (result, dict(actor_id=A)), (result, dict(request_id=foreign["request"]["request_id"])),
                (result, dict(result_id=prior_answer["result"]["result_id"])),
                (result, dict(selected_option_id="hold_fire")), (result, dict(decision_type=probe.SHOOTING)),
                (body, dict(unit_instance_id=first.SCOUT)), (body, dict(player_id=A)),
                (body, dict(source_decision_result_id=prior_answer["result"]["result_id"])),
                (body, dict(visibility_cache_key="stale")), (body, dict(firing_deck_selection={})),
                (body, dict(declarations=None)), (body, dict(declarations=[shot])),
                (body, dict(declarations=[dict(shot, target_unit_instance_id=None)])),
                (body, dict(hold_fire=True)), (body, dict(skipped_unit_ids=[SHOOTER])),
            ))

    def test_zero_participation_no_expenditure_and_one_matching_empty_sequence(self):
        self.stage()
        for viewer in (A, B):
            events = self.pages[viewer][13][2]["events"]
            accepted, attacked, completed, done = [event["payload"] for event in events[1:5]]
            self.reject_edits(viewer, (
                (accepted, dict(result_id="stale")), (accepted, dict(proposal_request_id="stale")),
                (accepted, dict(attack_pools=[{}])), (accepted, dict(weapons_without_attacks=[{}])),
                (accepted, dict(ranged_attack_history_record={})), (accepted, dict(one_shot_weapon_use_records=[{}])),
                (accepted, dict(ineligible_unit_instance_ids=[SHOOTER])),
                (attacked, dict(model_instance_ids=prior.MODELS[:1])), (attacked, dict(active_player_id=A)),
                (attacked, dict(attack_phase="fight")), (attacked, dict(attacking_unit_instance_id=first.SCOUT)),
                (completed, dict(attacker_player_id=A)), (completed, dict(sequence_id="attack-sequence:wrong")),
                (done, dict(skipped_unit_ids=[SHOOTER])), (done, dict(active_player_id=A)),
            ))
            with patch.dict(accepted), self.assertRaises(SystemExit):
                del accepted["weapons_without_attacks"]
                self.verify()
            for sequence in ("", "out-of-phase-attack-sequence:x",
                             self.pages[viewer][0][2]["events"][-1]["payload"]["payload"]["sequence_id"]):
                with patch.dict(attacked, sequence_id=sequence), patch.dict(completed, sequence_id=sequence), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_viewers_must_agree_on_the_public_empty_sequence(self):
        for deep, mode in ORDERS:
            self.stage(deep)
            for viewer in (A, B):
                events = self.pages[viewer][-1][2]["events"]
                other = "attack-sequence:unreal-shoot-different-result"
                # Each stream is internally consistent. Only the two-view check can reject the pair.
                with self.subTest(deep=deep, viewer=viewer), patch.dict(events[2]["payload"], sequence_id=other), \
                        patch.dict(events[3]["payload"], sequence_id=other), \
                        self.assertRaisesRegex(SystemExit, "players disagree after B held fire"):
                    self.verify(mode)

    def test_exact_event_order_no_dice_extra_commands_or_answer_to_movement(self):
        self.stage()
        for viewer in (A, B):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            events = delta["events"]
            for i, kind in ((0, "shooting_phase_completion_declared"), (1, "shooting_without_attacks_completed"),
                            (2, "dice_rolled"), (3, "decision_requested"), (4, "attack_sequence_auto_selection_recorded"),
                            (-1, "decision_recorded")):
                with patch.dict(events[i], event_type=kind), self.assertRaises(SystemExit):
                    self.verify()
            extra = dict(event_id="view-event-" + "e" * 64, event_type="decision_recorded", payload={})
            for edited in (events[1:], events[:2] + events[3:], events[:4] + [extra] + events[4:], [*events, extra]):
                altered = end.finish(*deepcopy((meta, data, dict(delta, events=edited))))
                with patch.dict(self.pages, {viewer: [*history[:-1], altered]}), self.assertRaisesRegex(
                        SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_both_views_keep_damage_positions_reserve_cards_points_and_session(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            view = data["projection"]
            cards = view["model_display_by_id"]
            models = view["battlefield_view"]["authoritative"]["models_by_id"]
            dead, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 0]
            wounded, = [m for m in prior.MODELS if cards[m]["wounds_remaining"] == 1]
            reserve, = [m for m, row in models.items() if row["state"] == "reserves"]
            scout = next(m for m, row in models.items() if row["unit_instance_id"] == first.SCOUT)
            gain = next(e["payload"] for e in delta["events"] if e["event_type"] == "command_points_gained")
            self.reject_edits(viewer, (
                (meta, dict(session_id="another")), (meta["visibility"], dict(player_id=other)),
                (data, dict(game_id="different")), (delta, dict(resync_required=True)),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta["events"][0], dict(event_id=history[-2][2]["events"][0]["event_id"])),
                (cards[dead], dict(wounds_remaining=1)), (cards[wounded], dict(wounds_remaining=2)),
                (cards[scout], dict(wounds_remaining=1)), (models[wounded]["pose"]["position"], dict(x_inches=50)),
                (models[dead], dict(state="placed", pose=models[scout]["pose"])),
                (models[reserve], dict(state="placed", pose=models[wounded]["pose"])),
                (view["public_secondary_mission_card_states"][-1], dict(status="discarded")),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_command_point_ledgers"][1], dict(command_points=2)), (gain, dict(applied_amount=2)),
                (view, dict(public_stratagem_use_records=[{}])), (view, dict(battle_round=1)),
                (view, dict(current_battle_phase="command")), (view["pending_decision"], dict(actor_id=B)),
                (view["pending_decision"], dict(options=view["pending_decision"]["options"][:2])),
                (delta["events"][-1]["payload"], dict(request_id=history[-2][0]["lifecycle_status"]["pending_request_id"])),
            ))

    def test_cli_waits_at_the_declaration_and_reports_only_public_outcomes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root, player_credentials=lambda: None))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        original = receipt.read_bytes()
        for deep, mode in ORDERS:
            self.stage(deep)
            with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()) as output:
                probe.run([mode, str(receipt)])
            report = output.getvalue()
            self.assertEqual((self.index, self.calls), (13, declared.READS * 14))
            self.assertEqual(report.count("PASS - both histories"), 1)
            self.assertIn("Hand off to A, check privacy and return to B" if deep else "Cancel, refresh B", report)
            self.assertIn("Press Enter with A's round-two Movement choice unanswered.", report)
            self.assertIn("B held fire with 3 eligible rifles", report)
            self.assertIn("one empty declaration", report)
            self.assertIn("Four Fixed cards, 3 CP and 0 VP each", report)
            self.assertEqual(receipt.read_bytes(), original)
            for forbidden in ("B's weapon group", "B declared", "B completed Shooting without attacks",
                              "view-", first.SESSION, first.SCOUT, SHOOTER, str(root), "weapon-instance:", "los:"):
                self.assertNotIn(forbidden, report)
