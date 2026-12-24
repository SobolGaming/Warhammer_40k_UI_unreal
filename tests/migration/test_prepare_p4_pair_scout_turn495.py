"""Synthetic Core 49.5.0 player histories through B's second turn after the five rifles."""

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
arrival = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_arrival495.py")))
game = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_end495.py")))
end, first, probe, A, B = arrival.end, arrival.first, arrival.probe, arrival.A, arrival.B
SCOUT_FIRST = "--verify-pair-scout-turn-scout-first"
DEEP_FIRST = "--verify-pair-scout-turn-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
SHOOTERS = [first.DEEP, first.SCOUT, first.VEHICLE]
READS = [A, A, A, B, B, B]


def component(snapshot, unit):
    member, = [r for r in snapshot["rules_unit_memberships"] if r["rules_unit_instance_id"] == unit]
    return member["component_memberships"][0]


@cache
def pages(viewer, deep_first, specs, broken=False):
    history = arrival.pages(viewer, deep_first, specs, broken)
    if len(history) != 14:
        return history
    # The all-stationary game and the rifle game share the same issued
    # round-two Fire Overwatch. Keep only the decline and the handoff.
    events = game.Game(viewer, deep_first).pages[3][2]["events"]
    shooting, movement = [i + 1 for i, event in enumerate(events) if event["event_type"] == "decision_requested"][:2]
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    template = history[5][1]["projection"]["pending_decision"]
    view.update(current_battle_phase="shooting", pending_decision=deepcopy(template), pending_proposal=None)
    meta["lifecycle_status"].update(actor_id=A)
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events[:shooting])
    choice = end.loop.declare.prior.project((meta, data, delta), events[shooting - 1]["payload"])

    meta, data, delta = deepcopy(choice)
    view = data["projection"]
    tail = events[shooting:movement]
    # Preserve this viewer's membership after the rifle casualties. The
    # arriving vehicle is the only change between round-two turn starts.
    snapshots = view["primary_rules_unit_turn_start_snapshots"]
    evidence, = game.payloads(tail, end.EVIDENCE)
    fourth = evidence["primary_rules_unit_turn_start_snapshot"]
    fourth["rules_unit_memberships"] = deepcopy(snapshots[-1]["rules_unit_memberships"])
    component(fourth, first.VEHICLE).update(evaluated_model_instance_ids=[arrival.MODEL])
    snapshots.append(deepcopy(fourth))
    survivors = component(fourth, end.TARGET)["evaluated_model_instance_ids"]
    shock, = game.payloads(tail, "battle_shock_step_snapshot_created")
    candidate, = shock["battle_shock_candidate_inventory"]
    candidate["below_half_strength_context"].update(current_model_count=len(survivors),
                                                    is_below_starting_strength=len(survivors) < 5)
    for ledger, gain in zip(view["public_command_point_ledgers"], game.payloads(tail, "command_points_gained"),
                            strict=True):
        ledger["command_points"] += 1
        ledger["transactions"].append(deepcopy(gain["transaction"]))
    pending = deepcopy(history[7][1]["projection"]["pending_decision"])
    tail[-1]["payload"]["options"][0]["payload"]["model_instance_ids"] = deepcopy(survivors)
    pending.update(deepcopy(tail[-1]["payload"]))
    view.update(active_player_id=B, current_battle_phase="movement", pending_decision=pending)
    key = pending["request_id"]
    view["battlefield_view"]["interaction"] = dict(history[7][1]["projection"]["battlefield_view"]["interaction"],
                                                   request_id=key)
    meta["lifecycle_status"].update(actor_id=B, decision_type=end.UNIT, pending_request_id=key)
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=tail)
    return [*history, choice, end.finish(meta, data, delta)]


class PairScoutTurn495(unittest.TestCase):
    get = arrival.PairScoutArrival495.get
    setUp = arrival.PairScoutArrival495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 15)
        self.assertEqual(self.calls, READS * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_turn(self.saved, mode)
        self.assertEqual((len(shots), self.index, self.calls), (5, 15, READS * 16))
        return stop

    def test_both_orders_stop_at_b_movement_with_exact_survivors_after_all_three_skips(self):
        squads = ((0, end.volley(0)), (0, arrival.prior.WOUNDED), (1, end.last.DEFAULT), (2, end.volley(2)))
        for deep_first, mode in ORDERS:
            for losses, specs in squads:
                with self.subTest(deep_first=deep_first, specs=specs):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=B, actor=B, kind=end.UNIT, phase="movement",
                                                            battle_round=2, cp=4, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for viewer, history in self.pages.items():
                        decline, handoff = (page[2]["events"] for page in history[-2:])
                        self.assertEqual((len(decline), len(handoff)), (9, 53))
                        self.assertEqual(decline[0]["payload"]["request"], history[-3][2]["events"][-1]["payload"])
                        self.assertEqual(handoff[0]["payload"]["request"], decline[-1]["payload"])
                        self.assertEqual(handoff[0]["payload"]["result"]["payload"]["skipped_unit_ids"], SHOOTERS)
                        scoring, = game.payloads(handoff, game.CHECKPOINT)
                        self.assertEqual(scoring["checkpoint"]["phase"], "fight" if viewer == A else "command")
                        for cp, page in enumerate(history[-2:], 3):
                            view = page[1]["projection"]
                            models = view["battlefield_view"]["authoritative"]["models_by_id"]
                            self.assertEqual(sum(m["state"] == "placed" for m in models.values()), 14 - losses)
                            command = view["public_command_point_ledgers"]
                            victory = view["public_victory_point_ledgers"]
                            self.assertEqual([r["command_points"] for r in command], [cp, cp])
                            self.assertEqual([r["victory_points"] for r in victory], [0, 0])
                        first_move = history[7][2]["events"][-1]["payload"]
                        self.assertEqual(handoff[-1]["payload"]["options"], first_move["options"])

    def test_mode_is_distinct_and_never_advances_without_both_arrival_pages(self):
        for deep_first, mode in ORDERS:
            self.stage(deep_first)
            prior = arrival.DEEP_FIRST if deep_first else arrival.SCOUT_FIRST
            with self.assertRaisesRegex(SystemExit, "Scout turn mode"):
                self.verify(prior)
            with self.assertRaisesRegex(SystemExit, "Scout arrival mode"):
                probe.verify_pair_scout_arrival(self.saved, mode)
            self.assertFalse(self.calls)
            with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
                _, stop = probe.verify_pair_scout_arrival(self.saved, prior)
            self.assertEqual((self.index, self.calls, stop["kind"], stop["actor"]), (13, READS * 14, probe.REACTION, B))
            for viewer in (A, B):
                pending = self.pages[viewer][-3][1]["projection"]["pending_decision"]
                with patch.dict(pending, actor_id=A), self.assertRaisesRegex(SystemExit, "ARRIVAL495 incomplete"):
                    self.verify(mode)
                self.assertEqual(self.index, 13)
        for losses, broken, reason in ((2, True, "coherency"), (3, False, "Insane Bravery"),
                                       (5, False, "round-two Movement")):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, f"P5-SCOUT-TURN495 incomplete.*{reason}.*unanswered"):
                self.verify()
            self.assertEqual(self.index, 7)

    def test_free_decline_binds_the_current_b_reaction_and_resumes_the_arrival_window(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            meta, data, delta = history[-2]
            events = delta["events"]
            record, declined, resolved, resumed, window = [e["payload"] for e in events[:5]]
            foreign = self.pages[other][-3][2]["events"]
            pending = data["projection"]["pending_decision"]
            for row, change in (
                (record, dict(request=foreign[-1]["payload"])), (record["result"], dict(actor_id=A)),
                (record["result"], dict(payload=dict(submission_kind="submit_stratagem_target_proposal"))),
                (declined, dict(player_id=A)), (declined, dict(battle_round=1)),
                (resolved, dict(parent_phase="shooting")),
                (resumed, dict(decision_record=history[10][2]["events"][0]["payload"])),
                (window, foreign[-3]["payload"]), (events[5]["payload"], dict(next_phase="charge")),
                (pending, dict(actor_id=B)), (meta["lifecycle_status"], dict(actor_id=B)),
                (pending["interaction"]["constraints"], dict(candidate_option_ids=SHOOTERS)),
                (pending["options"][-1]["payload"], dict(skipped_unit_ids=SHOOTERS[:-1])),
                (events[-1]["payload"], dict(options=history[5][2]["events"][-1]["payload"]["options"])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)
                self.assertEqual(self.index, 14)

    def test_exact_shooting_answer_both_boundaries_and_viewer_specific_scoring(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            record, declared, done = [event["payload"] for event in events[:3]]
            result = record["result"]
            scoring, = game.payloads(events, game.CHECKPOINT)
            foreign, = game.payloads(self.pages[other][-1][2]["events"], game.CHECKPOINT)
            shock, = game.payloads(events, "battle_shock_step_snapshot_created")
            inventory, = shock["battle_shock_candidate_inventory"]
            gain = game.payloads(events, "command_points_gained")[0]
            for row, change in (
                (record["request"], dict(actor_id=B)), (result, dict(actor_id=B)),
                (result, dict(selected_option_id=first.DEEP, payload=dict(unit_instance_id=first.DEEP))),
                (result["payload"], dict(skipped_unit_ids=SHOOTERS[1:])),
                (declared, dict(skipped_unit_ids=SHOOTERS[::-1])), (done, dict(skipped_unit_ids=[first.DEEP])),
                (scoring, foreign), (scoring["checkpoint"], dict(active_secondary_mission_card_jsons=[])),
                (game.payloads(events, "charge_phase_completed")[0], dict(skipped_unit_ids=[first.SCOUT])),
                (game.payloads(events, "fight_phase_completed")[0], dict(active_player_id=B)),
                (gain, dict(applied_amount=2)), (inventory["below_half_strength_context"], dict(current_model_count=5)),
                (game.payloads(events, "movement_phase_entered")[0], dict(battle_round=1)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_only_the_vehicle_can_change_turn_start_membership_after_losses(self):
        self.stage(specs=end.volley(2))
        for viewer in (A, B):
            meta, data, delta = self.pages[viewer][-1]
            view = data["projection"]
            evidence, = game.payloads(delta["events"], end.EVIDENCE)
            fourth = evidence["primary_rules_unit_turn_start_snapshot"]
            snapshots = view["primary_rules_unit_turn_start_snapshots"]
            defenders = component(fourth, end.TARGET)
            self.assertEqual(len(defenders["evaluated_model_instance_ids"]), 3)
            for row, change in (
                (defenders, dict(evaluated_model_instance_ids=end.MODELS)),
                (defenders, dict(logical_terrain_area_ids=[probe.LAYOUT + "-terrain-area-01"])),
                (component(fourth, first.VEHICLE), dict(evaluated_model_instance_ids=[])),
                (component(fourth, first.DEEP), dict(logical_terrain_area_ids=[probe.LAYOUT + "-terrain-area-02"])),
            ):
                with patch.dict(row, change), patch.dict(snapshots[3], deepcopy(fourth)), self.assertRaises(SystemExit):
                    self.verify()
            pending = view["pending_decision"]
            with patch.dict(pending["options"][0]["payload"], model_instance_ids=end.MODELS), \
                    patch.dict(delta["events"][-1]["payload"], deepcopy(probe.fresh.decision(pending))), \
                    self.assertRaisesRegex(SystemExit, "Movement offer"):
                self.verify()
            for row, change in (
                (view, dict(pending_decision=None)), (view, dict(pending_proposal={})), (pending, dict(actor_id=A)),
                (pending, dict(decision_type="select_movement_action")), (meta["lifecycle_status"], dict(actor_id=A)),
                (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[])),
                (delta["events"][-1]["payload"], dict(actor_id=A)),
            ):
                with patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_both_new_pages_preserve_all_positions_casualties_missions_and_ledgers(self):
        self.stage()
        for viewer in (A, B):
            for _, data, _ in self.pages[viewer][-2:]:
                view = data["projection"]
                models, cards = view["battlefield_view"]["authoritative"]["models_by_id"], view["model_display_by_id"]
                wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
                dead, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
                vehicle = models[arrival.MODEL]
                for row, change in (
                    (vehicle, dict(state="reserves", pose=None)), (vehicle["pose"]["position"], dict(y_inches=55)),
                    (models[wounded]["pose"]["position"], dict(x_inches=42)),
                    (cards[wounded], dict(wounds_remaining=2)),
                    (models[dead], dict(pose=models[wounded]["pose"])), (cards[dead], dict(keywords=[])),
                    (view["public_command_point_ledgers"][0], dict(command_points=2)),
                    (view["public_command_point_ledgers"][1]["transactions"][0], dict(amount=2)),
                    (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                    (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                    (view["public_secondary_mission_choices"][1], dict(mode="tactical")),
                    (view, dict(public_stratagem_use_records=[{}])),
                ):
                    with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                            self.assertRaises(SystemExit):
                        self.verify()

    def test_replayed_aliases_stale_history_and_later_answers_cannot_finish(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            for index in (14, 15):
                meta, data, delta = history[index]
                view, events = data["projection"], delta["events"]
                previous = history[index - 1][2]["events"][0]
                for row, change in (
                    (events[0], dict(event_id=previous["event_id"])),
                    (events[0]["payload"]["result"], dict(result_id=previous["payload"]["result"]["result_id"])),
                    (delta, dict(supplied_cursor=self.pages[other][index - 1][0]["event_cursor"])),
                    (delta, dict(has_more=True)), (delta, dict(resync_required=True)),
                    (delta, dict(from_revision=delta["from_revision"] + 1)),
                    (meta["visibility"], dict(player_id=other)), (data, dict(retention_limit=5)),
                ):
                    with patch.dict(row, change), self.assertRaises(SystemExit):
                        self.verify()
                key = history[7][0]["lifecycle_status"]["pending_request_id"]
                with patch.dict(meta["lifecycle_status"], pending_request_id=key), \
                        patch.dict(view["pending_decision"], request_id=key), \
                        patch.dict(view["battlefield_view"]["interaction"], request_id=key), \
                        patch.dict(events[-1]["payload"], request_id=key), \
                        self.assertRaisesRegex(SystemExit, "repeated"):
                    self.verify()
                for answered in (True, False):
                    altered = deepcopy(history[index])
                    tail = altered[2]["events"]
                    if answered:
                        tail.append(dict(event_type="decision_recorded", event_id="view-event-" + "f" * 64, payload={}))
                    else:
                        tail.pop(1)
                    changed = history.copy()
                    changed[index] = end.finish(*altered)
                    with patch.dict(self.pages, {viewer: changed}), self.assertRaisesRegex(SystemExit, "stale history"):
                        self.verify()

    def test_cli_requires_fifteen_prompts_and_prints_only_public_outcomes(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        receipt = root / ("p4rd495-" + "a" * 32 + ".json")
        receipt.write_text(json.dumps(self.saved), encoding="utf-8")
        before = receipt.read_bytes()
        output = self.enterContext(redirect_stdout(io.StringIO()))
        self.enterContext(patch("builtins.input", side_effect=self.advance))
        for deep_first, mode in ORDERS:
            self.stage(deep_first)
            probe.run([mode, str(receipt)])
            self.assertEqual((self.index, self.calls), (15, READS * 16))
        self.stage()
        del self.pages[B][-1][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as malformed:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        passed = "\n".join(line for line in report.splitlines() if line.startswith("PASS - "))
        for phrase in ("PASS - both histories", "Four Fixed cards, 4 CP and 0 VP each.",
                       "B declined Fire Overwatch for free.", "13 models remain placed.",
                       "A ended Shooting, skipping Deep Strike, the Scouts and the vehicle.",
                       "Each player kept 3 CP through Shooting and gained 1 CP in B's Command phase.",
                       "B's round-two Movement choice unanswered."):
            self.assertEqual(passed.count(phrase), 2)
        self.assertEqual(report.count("Press Enter with A's round-two Shooting choice unanswered."), 3)
        self.assertEqual(report.count("Press Enter with B's round-two Movement choice unanswered."), 3)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, first.VEHICLE, end.TARGET, str(root)):
            self.assertNotIn(private, report + str(malformed.exception))
