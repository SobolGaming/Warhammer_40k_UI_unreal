"""Synthetic Core 49.5.0 player histories through Ingress after the five Scout rifles."""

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
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_scout_round_two495.py")))
arrival = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p4_pair_arrival495.py")))
end, first, probe, A, B = prior.end, prior.first, prior.probe, prior.A, prior.B
SCOUT_FIRST = "--verify-pair-scout-arrival-scout-first"
DEEP_FIRST = "--verify-pair-scout-arrival-deep-first"
ORDERS = ((False, SCOUT_FIRST), (True, DEEP_FIRST))
MODEL = arrival.MODEL


@cache
def pages(viewer, deep_first, specs, broken=False):
    history = prior.pages(viewer, deep_first, specs, broken)
    if len(history) != 13:
        return history
    meta, data, delta = deepcopy(history[-1])
    view = data["projection"]
    # Only the vehicle and reaction change. Keep the rifle board, casualties,
    # wounds and turn-start evidence of this viewer's actual preceding page.
    latest, final, stream = arrival.replies(viewer, deep_first)
    projection = final["projection"]
    meta["lifecycle_status"] = latest["lifecycle_status"]
    for key in ("pending_decision", "pending_proposal"):
        view[key] = projection[key]
    board = view["battlefield_view"]
    board["interaction"] = projection["battlefield_view"]["interaction"]
    board["authoritative"]["models_by_id"][MODEL].update(
        state="placed", pose=dict(position=dict(x_inches=7, y_inches=57, z_inches=0), facing_degrees=0))
    events = stream["events"][-22 if deep_first else -11:]
    delta.update(from_revision=delta["to_revision"], supplied_cursor=delta["next_cursor"], events=events)
    return [*history, end.finish(meta, data, delta)]


class PairScoutArrival495(unittest.TestCase):
    get = prior.PairScoutRoundTwo495.get
    setUp = prior.PairScoutRoundTwo495.setUp

    def stage(self, deep_first=False, specs=end.last.DEFAULT, broken=False):
        self.pages = {v: deepcopy(pages(v, deep_first, specs, broken)) for v in (A, B)}
        self.index = 0
        self.calls.clear()

    def advance(self):
        self.index += 1
        self.assertLessEqual(self.index, 13)
        self.assertEqual(self.calls, [A, A, A, B, B, B] * self.index)
        return ""

    def verify(self, mode=SCOUT_FIRST):
        self.index = 0
        self.calls.clear()
        with patch("builtins.input", side_effect=self.advance), redirect_stdout(io.StringIO()):
            shots, stop = probe.verify_pair_scout_arrival(self.saved, mode)
        self.assertEqual((self.index, self.calls), (13, [A, A, A, B, B, B] * 14))
        self.assertEqual(len(shots), 5)
        return stop

    def test_both_orders_preserve_intact_wounded_and_depleted_squads_until_b_overwatch(self):
        for deep_first, mode in ORDERS:
            for losses, specs in ((0, end.volley(0)), (0, prior.WOUNDED), (1, end.last.DEFAULT), (2, end.volley(2))):
                with self.subTest(deep_first=deep_first, specs=specs):
                    self.stage(deep_first, specs)
                    before = deepcopy((self.saved, self.pages))
                    self.assertEqual(self.verify(mode), dict(owner=A, actor=B, kind=probe.REACTION, phase="movement",
                                                            battle_round=2, cp=3, survivors=5 - losses))
                    self.assertEqual((self.saved, self.pages), before)
                    for history in self.pages.values():
                        _, data, delta = history[-1]
                        view, events = data["projection"], delta["events"]
                        self.assertEqual(len(events), 22 if deep_first else 11)
                        self.assertEqual(events[0]["payload"]["request"], history[-2][2]["events"][-1]["payload"])
                        self.assertEqual(len(arrival.payloads(events, "movement_setup_failed")), int(deep_first))
                        self.assertEqual(events[-5]["payload"]["unarrived_reserve_count"], 0)
                        self.assertEqual(events[-1]["payload"]["actor_id"], B)
                        models = view["battlefield_view"]["authoritative"]["models_by_id"]
                        self.assertEqual(sum(m["state"] == "placed" for m in models.values()), 14 - losses)
                        self.assertFalse(any(m["state"] == "reserves" for m in models.values()))

    def test_only_the_verified_vehicle_action_can_open_the_thirteenth_prompt(self):
        self.stage()
        for mode in (arrival.SCOUT_FIRST, prior.SCOUT_FIRST):
            with self.assertRaisesRegex(SystemExit, "Scout arrival mode"):
                self.verify(mode)
        with self.assertRaisesRegex(SystemExit, "Scout round-two mode"):
            probe.verify_pair_scout_round_two(self.saved, SCOUT_FIRST)
        with patch.dict(self.saved, profile=probe.PAIR), self.assertRaisesRegex(SystemExit, "invalid receipt"):
            self.verify()
        self.assertFalse(self.calls)
        with self.assertRaisesRegex(SystemExit, "Movement order"):
            self.verify(DEEP_FIRST)
        for viewer in (A, B):
            action = self.pages[viewer][-2][1]["projection"]["pending_decision"]
            with patch.dict(action, options=action["options"][1:]), self.assertRaises(SystemExit):
                self.verify()
            self.assertEqual(self.index, 12)
        self.stage()
        with patch("builtins.input", side_effect=lambda: self.advance() if self.index < 12 else "skip"), \
                redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "empty line"):
            probe.verify_pair_scout_arrival(self.saved, SCOUT_FIRST)
        self.assertEqual((self.index, self.calls), (12, [A, A, A, B, B, B] * 13))
        for losses, broken, reason in ((2, True, "coherency casualty"), (3, False, "Insane Bravery"),
                                       (5, False, "round-two Movement")):
            self.stage(specs=end.volley(losses), broken=broken)
            with self.assertRaisesRegex(SystemExit, f"P4-SCOUT-ARRIVAL495 incomplete.*{reason}.*unanswered"):
                self.verify()
            self.assertEqual(self.index, 7)

    def test_both_ingress_records_must_bind_the_issued_action_and_exact_vehicle(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            events = history[-1][2]["events"]
            foreign = self.pages[other][-2][0]["lifecycle_status"]["pending_request_id"]
            action, selected, issued, notice, placement, effect = [e["payload"] for e in events[:6]]
            source = issued["payload"]["proposal_request"]
            attempt = placement["result"]["payload"]["attempted_placement"]["model_placements"][0]
            transition = effect["transition_batch"]["placements"][0]
            for row, change in (
                (action["request"], dict(request_id=foreign)), (action["result"], dict(request_id=foreign)),
                (action["result"], dict(selected_option_id="remain_stationary")),
                (selected, dict(result_id=placement["result"]["result_id"])),
                (source, dict(source_decision_request_id=foreign)),
                (source["context"], dict(model_instance_ids=[first.DEEP])),
                (notice, dict(spatial_context_hash="b" * 64)),
                (placement["result"]["payload"], dict(proposal_request_id=foreign)),
                (attempt["pose"]["position"], dict(y=55)), (attempt, dict(model_instance_id=first.SCOUT)),
                (transition["pose"]["facing"], dict(degrees=90)), (transition, dict(source_step="other")),
                (effect, dict(large_model_exception_used=True)),
                (events[-5]["payload"], dict(unarrived_reserve_count=1)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()

    def test_correction_requires_the_prior_selection_then_fresh_vehicle_and_ingress(self):
        self.stage(True)
        for viewer, other in ((A, B), (B, A)):
            events = self.pages[viewer][-1][2]["events"]
            wrong = self.pages[other][-2][2]["events"][-3]["payload"]["result"]
            invalid, failed = events[5]["payload"], events[6]["payload"]
            attempt = events[4]["payload"]["result"]["payload"]["attempted_placement"]
            for row, change in (
                (attempt["model_placements"][0]["pose"]["position"], dict(y=57)),
                (invalid["violations"][0], dict(violation_code="other")),
                (failed, dict(invalid_event_id=events[4]["event_id"])),
                (failed, dict(selection_request_id=wrong["request_id"])),
                (failed, dict(selection_result_id=wrong["result_id"])),
                (events[8]["payload"]["result"], dict(selected_option_id=first.DEEP)),
                (events[11]["payload"]["result"], dict(selected_option_id="remain_stationary")),
                (events[15]["payload"]["result"], dict(request_id=events[2]["payload"]["request_id"])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify(DEEP_FIRST)
            # Even consistent echoes may not reuse the pre-rejection vehicle request.
            key = failed["selection_request_id"]
            for row in (events[7]["payload"], events[8]["payload"]["request"], events[8]["payload"]["result"],
                        events[9]["payload"]):
                row["request_id"] = key
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify(DEEP_FIRST)
            self.stage(True)

    def test_only_the_vehicle_changes_after_the_rifles_even_with_wounds_but_no_losses(self):
        self.stage()
        for viewer in (A, B):
            view = self.pages[viewer][-1][1]["projection"]
            cards, models = view["model_display_by_id"], view["battlefield_view"]["authoritative"]["models_by_id"]
            dead, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 0]
            wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            vehicle = models[MODEL]
            for row, change in (
                (vehicle, dict(state="reserves", pose=None)), (vehicle["state_context"], dict(reserve_kind=None)),
                (vehicle["pose"]["position"], dict(y_inches=55)), (vehicle["pose"], dict(facing_degrees=90)),
                (cards[MODEL], dict(wounds_remaining=11)), (cards[wounded], dict(wounds_remaining=2)),
                (cards[dead], dict(keywords=[])), (models[dead], dict(pose=models[wounded]["pose"])),
                (models[wounded]["pose"]["position"], dict(x_inches=9)),
                (models[first.prior.UNITS[first.SCOUT][0]]["pose"]["position"], dict(y_inches=43)),
                (models[first.prior.UNITS[first.DEEP][0]]["pose"], dict(facing_degrees=90)),
                (view["public_command_point_ledgers"][1], dict(command_points=2)),
                (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                (view["public_secondary_mission_choices"][0], dict(mode="tactical")),
                (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                (view["primary_rules_unit_turn_start_snapshots"][-1], dict(rules_unit_memberships=[])),
                (view, dict(public_stratagem_use_records=[{}])),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
        self.stage(specs=prior.WOUNDED)
        for viewer in (A, B):
            cards = self.pages[viewer][-1][1]["projection"]["model_display_by_id"]
            wounded, = [m for m in end.MODELS if cards[m]["wounds_remaining"] == 1]
            other = next(m for m in end.MODELS if m != wounded)
            with patch.dict(cards[wounded], wounds_remaining=2), patch.dict(cards[other], wounds_remaining=1), \
                    self.assertRaisesRegex(SystemExit, "changed Scout wounds"):
                self.verify()

    def test_replayed_stale_or_answered_fire_overwatch_cannot_finish(self):
        self.stage()
        for viewer, other in ((A, B), (B, A)):
            history = self.pages[viewer]
            meta, data, delta = history[-1]
            view, events = data["projection"], delta["events"]
            previous = history[-2][2]["events"][-3]
            for row, change in (
                (events[1], dict(event_id=previous["event_id"])),
                (events[0]["payload"], dict(record_id=previous["payload"]["record_id"])),
                (events[4]["payload"]["result"], dict(result_id=previous["payload"]["result"]["result_id"])),
                (delta, dict(supplied_cursor=self.pages[other][-2][0]["event_cursor"])),
                (delta, dict(resync_required=True)), (meta["visibility"], dict(player_id=other)),
                (meta["lifecycle_status"], dict(actor_id=A)), (view["pending_decision"], dict(actor_id=A)),
                (view["pending_proposal"]["context"], dict(battle_round=1)),
                (view["battlefield_view"]["interaction"], dict(selected_or_acting_entity_ids=[first.VEHICLE])),
                (events[-2]["payload"], dict(request_id=events[2]["payload"]["request_id"])),
                (events[-1]["payload"], dict(actor_id=A)),
            ):
                with self.subTest(viewer=viewer, field=next(iter(change))), patch.dict(row, change), \
                        self.assertRaises(SystemExit):
                    self.verify()
            for change in ("missing", "answered"):
                altered = deepcopy(history[-1])
                tail = altered[2]["events"]
                if change == "missing":
                    tail.pop(5)
                else:
                    result = dict(selected_option_id="decline")
                    tail.append(dict(event_id="view-event-" + "e" * 64, event_type="decision_recorded",
                                     payload=dict(request=tail[-1]["payload"], result=result)))
                with patch.dict(self.pages, {viewer: [*history[:-1], end.finish(*altered)]}), \
                        self.assertRaisesRegex(SystemExit, "incomplete or stale history"):
                    self.verify()

    def test_cli_checks_both_routes_without_disclosing_identifiers_or_writing_the_receipt(self):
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
        self.stage()
        del self.pages[B][-1][2]["events"][0]["payload"]["result"]["result_id"]
        with self.assertRaises(SystemExit) as malformed:
            probe.run([SCOUT_FIRST, str(receipt)])
        self.assertEqual(receipt.read_bytes(), before)
        report = output.getvalue()
        passed = "\n".join(line for line in report.splitlines() if line.startswith("PASS - "))
        for phrase in ("PASS - both histories", "B lost 1 Scout.", "Four Fixed cards, 3 CP and 0 VP each.",
                       "The vehicle arrived at (7, 57, 0). No reserves remain.",
                       "B's round-two Fire Overwatch unanswered."):
            self.assertEqual(passed.count(phrase), 2)
        self.assertEqual(report.count("Press Enter with Ingress unanswered."), 3)
        self.assertEqual(report.count("Submit (7, 55, 0) once."), 1)
        self.assertEqual(report.count("Submit (7, 57, 0)."), 3)
        for phrase in ("direct placement", "reselection after a recorded rejection"):
            self.assertEqual(passed.count(phrase), 1)
        for private in ("synthetic", "view-", first.SESSION, first.SCOUT, first.VEHICLE, end.TARGET, str(root)):
            self.assertNotIn(private, report + str(malformed.exception))


if __name__ == "__main__":
    unittest.main()
