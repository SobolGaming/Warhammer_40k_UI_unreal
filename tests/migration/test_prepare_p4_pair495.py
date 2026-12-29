"""Synthetic Standard GETs for P4-PAIR495 and P4-PAIR-ORDER495 through unanswered Fire Overwatch."""

import io
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

skip = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_fixed_skip495.py"))))
holds, first, probe = skip.ow.holds, skip.first, skip.probe
A, B = first.A, first.B
SCOUT_FIRST, DEEP_FIRST = "--verify-pair-scout-first", "--verify-pair-deep-first"
ORDER_MODES = {
    "dsv": ("--verify-pair-order-dsv", True),
    "dvs": ("--verify-pair-order-dvs", True),
    "vsd": ("--verify-pair-order-vsd", False),
    "vds": ("--verify-pair-order-vds", False),
}
ALL_MODES = {**ORDER_MODES, "svd": (SCOUT_FIRST, False), "sdv": (DEEP_FIRST, True)}


def replies(viewer, *, final=False, deep_first=False, vehicle_second=True):
    if final:
        reply = holds.replies(viewer, 10, vehicle_second, deep_first)
    else:
        reply = first.replies(viewer, 0, deep_first)
    view = reply[1]["projection"]
    view["public_secondary_mission_choices"][1].update(
        mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"])
    cards = view["public_secondary_mission_card_states"]
    cards.extend(dict(cards[0], player_id=B, secondary_mission_id=mission)
                 for mission in ("assassination", "bring-it-down"))
    view["battlefield_view"]["interaction"].update(measurement_overlays=[], path_overlays=[])
    return reply


def ordered_replies(viewer, order, deep_first):
    # Keep each viewer's own aliases and timing events. Rebuild all six
    # answers, their issued offers and effects for this activation order.
    reply = replies(viewer, final=True, deep_first=deep_first)
    events = reply[2]["events"]
    starts = [i - 2 for i, event in enumerate(events) if event["event_type"] == "movement_unit_selected"]
    inventory = events[starts[0]]["payload"]["options"]
    units = {"s": first.SCOUT, "d": first.DEEP, "v": first.VEHICLE}
    for start, code in zip(starts, order, strict=True):
        unit = units[code]
        offer, selection, selected, action, hold, completed = (e["payload"] for e in events[start:start + 6])
        offer["options"] = deepcopy(inventory)
        chosen = next(o["payload"] for o in inventory if o["option_id"] == unit)
        inventory = [o for o in inventory if o["option_id"] != unit]
        selection["request"] = deepcopy(offer)
        selection["result"].update(selected_option_id=unit, payload=deepcopy(chosen))
        selected.update(unit_instance_id=unit, unit_location=chosen["unit_location"])
        action.update(holds.action_offer(action["request_id"], unit))
        stationary = next(o["payload"] for o in action["options"] if o["option_id"] == "remain_stationary")
        hold["request"] = deepcopy(action)
        hold["result"]["payload"] = deepcopy(stationary)
        completed.pop("unit_location", None)
        completed.update(deepcopy(stationary))
    return reply


class Pair495(unittest.TestCase):
    get = holds.FixedHolds495.get

    def setUp(self):
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=first.SESSION))
        self.stage()
        self.saved = probe.prepare(pair=True)

    def stage(self, **kwargs):
        self.responses = {viewer: replies(viewer, **kwargs) for viewer in (A, B)}

    def verify(self, mode=SCOUT_FIRST):
        probe.verify(self.saved, 10, pair_stop=mode)
        self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def prepare_order(self, order, deep):
        self.stage(deep_first=deep)
        self.saved = probe.prepare(pair=True)
        self.responses = {viewer: ordered_replies(viewer, order, deep) for viewer in (A, B)}

    def test_each_stop_requires_its_own_deployment_and_only_its_activation_order(self):
        for deep in (False, True):
            for order in ALL_MODES:
                self.prepare_order(order, deep)
                for expected, (mode, deployment) in ALL_MODES.items():
                    with self.subTest(deep=deep, order=order, mode=mode):
                        if deep != deployment:
                            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                                self.verify(mode)
                        elif order != expected:
                            with self.assertRaisesRegex(SystemExit, "finite answer|Movement order"):
                                self.verify(mode)
                        else:
                            self.verify(mode)

    def test_new_orders_require_two_consistent_histories_and_the_original_pair_receipt(self):
        for order, (mode, deep) in ORDER_MODES.items():
            with self.subTest(mode=mode):
                self.stage(deep_first=not deep)
                other = probe.prepare(pair=True)
                self.prepare_order(order, deep)
                with self.assertRaisesRegex(SystemExit, "altered board"):
                    probe.verify(other, 10, pair_stop=mode)
                with self.assertRaisesRegex(SystemExit, "invalid receipt"):
                    probe.verify(dict(self.saved, profile=probe.PAIR_RANGE), 10, pair_stop=mode)
                with self.assertRaisesRegex(SystemExit, "wrong Fixed pair checkpoint"):
                    probe.verify(self.saved, 16, pair_stop=mode)
                self.responses[B] = ordered_replies(B, order[0] + order[2] + order[1], deep)
                with self.assertRaisesRegex(SystemExit, "players disagree"):
                    self.verify(mode)

    def test_mixed_fixed_holds_still_require_scouts_first(self):
        for order, (_, deep) in ALL_MODES.items():
            self.responses = {viewer: first.replies(viewer, 0, deep) for viewer in (A, B)}
            saved = probe.prepare(fixed=True)
            for viewer in (A, B):
                meta, data, _ = holds.replies(viewer, 10, False, deep)
                self.responses[viewer] = meta, data, ordered_replies(viewer, order, deep)[2]
            with self.subTest(order=order):
                if order.startswith("s"):
                    probe.verify(saved, 10, fixed=True)
                else:
                    with self.assertRaisesRegex(SystemExit, "unexpected finite answer"):
                        probe.verify(saved, 10, fixed=True)

    def test_each_history_requires_only_the_remaining_units_in_issued_order(self):
        for order, (mode, deep) in ORDER_MODES.items():
            self.prepare_order(order, deep)
            for viewer in (A, B):
                events = self.responses[viewer][2]["events"]
                selections = [i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected"]
                initial = events[selections[0] - 2]["payload"]["options"]
                for i in selections:
                    issued = events[i - 2]["payload"]
                    recorded = events[i - 1]["payload"]["request"]
                    rows = issued["options"]
                    variants = [rows[:-1], rows + rows[:1], [dict(rows[0], option_id=probe.SCOUT[B]), *rows[1:]]]
                    for change in (dict(model_instance_ids=first.prior.UNITS[probe.SCOUT[B]]),
                                   dict(component_unit_instance_ids=[probe.SCOUT[B]]),
                                   dict(unit_instance_id=probe.SCOUT[B])):
                        wrong = deepcopy(rows)
                        wrong[0]["payload"].update(change)
                        variants.append(wrong)
                    if len(rows) > 1:
                        variants.append(rows[::-1])
                    if len(rows) < 3:
                        variants.append(initial)
                    for n, variant in enumerate(variants):
                        # Tamper with both copies so agreement alone cannot pass.
                        with (self.subTest(mode=mode, viewer=viewer, count=len(rows), case=n),
                              patch.dict(issued, options=variant), patch.dict(recorded, options=variant),
                              self.assertRaisesRegex(SystemExit, "wrong Movement offer")):
                            self.verify(mode)

    def test_each_order_rejects_wrong_actions_effects_aliases_placements_and_extra_answers(self):
        for order, (mode, deep) in ORDER_MODES.items():
            self.prepare_order(order, deep)
            for viewer in (A, B):
                meta, data, delta = self.responses[viewer]
                events = delta["events"]
                effects = [e["payload"] for e in events if e["event_type"] == "movement_activation_completed"]
                records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"][4:]
                reserve = records[2 * order.index("v") + 1]
                view = data["projection"]
                models = view["battlefield_view"]["authoritative"]["models_by_id"]
                for n, (row, change) in enumerate((
                    (reserve["result"], dict(selected_option_id="ingress")),
                    (records[0]["result"], dict(actor_id=B)),
                    (records[3]["result"], dict(result_id=records[1]["result"]["result_id"])),
                    (records[5]["result"]["payload"], dict(unit_instance_id=probe.SCOUT[B])),
                    (effects[0], dict(movement_inches=1)), (effects[1], dict(model_movements=[{}])),
                    (effects[2], dict(request_id=effects[0]["request_id"])),
                    (models[first.prior.UNITS[first.SCOUT][4]]["pose"], dict(facing_degrees=90)),
                    (models[first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                    (view["public_secondary_mission_card_states"][3], dict(status="discarded")),
                    (view["public_command_point_ledgers"][1], dict(command_points=0)),
                    (view["public_victory_point_ledgers"][0], dict(victory_points=1)),
                    (meta["lifecycle_status"], dict(actor_id=A)),
                    (delta, dict(supplied_cursor=self.saved["baseline"][B if viewer == A else A]["cursor"])),
                )):
                    with (self.subTest(mode=mode, viewer=viewer, case=n), patch.dict(row, change),
                          self.assertRaises(SystemExit)):
                        self.verify(mode)
                extra = deepcopy(self.responses[viewer])
                extra[2]["events"].append(deepcopy(next(e for e in events if e["event_type"] == "decision_recorded")))
                skip.finish(*extra)
                with patch.dict(self.responses, {viewer: extra}), self.assertRaisesRegex(SystemExit, "stale history"):
                    self.verify(mode)

    def test_exact_deployment_and_movement_orders(self):
        for deep, expected, other in ((False, SCOUT_FIRST, DEEP_FIRST), (True, DEEP_FIRST, SCOUT_FIRST)):
            self.stage(deep_first=deep)
            self.saved = probe.prepare(pair=True)
            self.assertEqual(self.calls[-4:], [A, A, B, B])
            self.stage(final=True, deep_first=deep, vehicle_second=not deep)
            self.assertEqual([len(reply[2]["events"]) for reply in self.responses.values()], [65, 64])
            self.verify(expected)
            with self.assertRaisesRegex(SystemExit, "deployment layout"):
                self.verify(other)
            self.stage(final=True, deep_first=deep, vehicle_second=deep)
            with self.assertRaisesRegex(SystemExit, "Movement order"):
                self.verify(expected)
            self.responses[B] = replies(B, final=True, deep_first=deep, vehicle_second=not deep)
            with self.assertRaisesRegex(SystemExit, "players disagree"):
                self.verify(expected)

    def test_dedicated_receipt_and_redeployment_only(self):
        self.assertEqual(self.saved["profile"], "P4-PAIR495")
        self.calls.clear()
        for fixed in (False, True):
            with self.assertRaises(SystemExit):
                probe.verify(self.saved, 10 if fixed else 2, fixed=fixed)
            with self.assertRaises(SystemExit):
                probe.verify_draw(self.saved, fixed=fixed)
        for change in (dict(profile="other"), dict(fixed_player=A)):
            with patch.dict(self.saved, change), self.assertRaises(SystemExit):
                self.verify()
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 11, pair_stop=SCOUT_FIRST)
        self.assertFalse(self.calls)
        self.responses = {p: first.replies(p, 0) for p in (A, B)}
        old = probe.prepare(fixed=True)
        with self.assertRaises(SystemExit):
            probe.prepare(pair=True)
        self.stage(final=True)
        with self.assertRaisesRegex(SystemExit, "invalid receipt"):
            probe.verify(old, 10, pair_stop=SCOUT_FIRST)
        with self.assertRaises(SystemExit):
            probe.prepare(pair=True)
        self.stage(final=True, deep_first=True, vehicle_second=False)
        with self.assertRaisesRegex(SystemExit, "altered board"):
            self.verify(DEEP_FIRST)

    def test_both_exact_choices_and_four_active_cards_in_each_view(self):
        for final in (False, True):
            self.stage(final=final)
            for viewer in (A, B):
                view = self.responses[viewer][1]["projection"]
                choices = view["public_secondary_mission_choices"]
                cards = view["public_secondary_mission_card_states"]
                for row, change in (
                    (choices[0], dict(fixed_mission_ids=["assassination", "cleanse"])),
                    (choices[0], dict(fixed_mission_ids=["bring_it_down", "cleanse"])),
                    (choices[1], dict(fixed_mission_ids=["bring_it_down", "cleanse"])),
                    (choices[1], dict(fixed_mission_ids=["bring_it_down", "assassination"])),
                    (choices[1], dict(mode="tactical", fixed_mission_ids=[])),
                    (choices[1], dict(fixed_mission_ids=["assassination", "bring-it-down"])),
                    (choices[1], dict(hidden=True)),
                    (cards[0], dict(secondary_mission_id="bring_it_down")),
                    (cards[0], dict(player_id=B)), (cards[1], dict(secondary_mission_id="cleanse")),
                    (view, dict(public_secondary_mission_card_states=cards[2:] + cards[:2])),
                    (view, dict(public_secondary_mission_card_states=cards[:2] + cards[2:][::-1])),
                    (cards[1], dict(status="discarded")), (cards[2], dict(mode="tactical")),
                    (cards[2], dict(secondary_mission_id="bring-it-down")), (cards[3], dict(player_id=A)),
                    (cards[3], dict(selection_payload={})), (cards[3], dict(source_result_id="other")),
                    (cards[3], dict(battle_round=True)), (view, dict(public_secondary_mission_card_states=cards[:3])),
                ):
                    with self.subTest(viewer=viewer, final=final, change=change), patch.dict(row, change):
                        with self.assertRaises(SystemExit):
                            if final:
                                self.verify()
                            else:
                                probe.prepare(pair=True)

    def test_only_a_has_a_scoring_checkpoint_for_the_same_fixed_cards(self):
        self.stage(final=True)
        a, b = (self.responses[p][2]["events"] for p in (A, B))
        kind = "primary_scoring_commit_checkpoint_recorded"
        index = next(i for i, event in enumerate(a) if event["event_type"] == kind)
        with patch.dict(b[index], event_type=kind, payload=a[index]["payload"]), self.assertRaisesRegex(
                SystemExit, "unexpected public event or sequence"):
            self.verify()
        checkpoint = a[index]["payload"]["checkpoint"]
        for ids in (["bring-it-down", "cleanse"], ["bring-it-down", "assassination"]):
            with patch.dict(checkpoint, active_secondary_mission_ids=ids), self.assertRaisesRegex(
                    SystemExit, "wrong player or private scoring checkpoint"):
                self.verify()

    def test_six_issued_answers_and_effects_must_match(self):
        self.stage(final=True)
        for viewer in (A, B):
            events = self.responses[viewer][2]["events"]
            records = [e["payload"] for e in events if e["event_type"] == "decision_recorded"]
            units, actions = records[4::2], records[5::2]
            effects = [e["payload"] for e in events if e["event_type"] == "movement_activation_completed"]
            for obj, change in (
                (records[0]["result"], dict(selected_option_id="redeploy")),
                (records[3]["result"], dict(actor_id=A)),
                (units[0]["result"], dict(selected_option_id=first.DEEP)),
                (actions[0]["result"], dict(selected_option_id="normal_move")),
                (units[1]["request"]["options"][1]["payload"], dict(unit_location="battlefield")),
                (actions[1]["result"], dict(selected_option_id="ingress")),
                (effects[1], dict(unit_location="battlefield")),
                (units[2]["request"], dict(options=units[1]["request"]["options"])),
                (units[2]["result"], dict(selected_option_id=first.VEHICLE)),
                (actions[2]["result"]["payload"], dict(unit_instance_id=first.SCOUT)),
                (effects[2], dict(result_id=effects[0]["result_id"])), (effects[2], dict(movement_inches=1)),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(obj, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_consistent_reuse_of_an_earlier_request_is_rejected(self):
        for viewer in (A, B):
            self.stage(final=True)
            events = self.responses[viewer][2]["events"]
            key = events[0]["payload"]["request"]["request_id"]
            index = max(i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected")
            record = events[index - 1]["payload"]
            for row in (events[index - 2]["payload"], record["request"], record["result"], events[index]["payload"]):
                row["request_id"] = key
            with self.assertRaisesRegex(SystemExit, "repeated viewer alias"):
                self.verify()

    def test_no_tactical_draw_skipped_last_selection_or_extra_answer(self):
        for viewer in (A, B):
            for case in ("draw", "skip", "answer"):
                self.stage(final=True)
                reply = self.responses[viewer]
                events = reply[2]["events"]
                if case == "draw":
                    event = next(e for e in events if e["event_type"] == "battle_shock_step_snapshot_created")
                    event.update(event_type="tactical_secondary_missions_drawn")
                elif case == "skip":
                    index = max(i for i, e in enumerate(events) if e["event_type"] == "movement_unit_selected")
                    del events[index - 2:index + 1]
                else:
                    events.append(dict(events[0], event_id="view-event-" + "a" * 64))
                skip.finish(*reply)
                with self.subTest(case=case, viewer=viewer), self.assertRaises(SystemExit):
                    self.verify()

    def test_unchanged_standard_board_ledgers_and_unanswered_reaction(self):
        self.stage(final=True)
        for viewer, other in ((A, B), (B, A)):
            meta, data, delta = self.responses[viewer]
            view = data["projection"]
            board = view["battlefield_view"]
            rows = board["authoritative"]["models_by_id"]
            pending = view["pending_decision"]
            for row, change in (
                (view["public_command_point_ledgers"][0], dict(command_points=0)),
                (view["public_victory_point_ledgers"][1], dict(victory_points=1)),
                (view, dict(public_stratagem_use_records=[{}])),
                (rows[first.prior.UNITS[first.DEEP][1]]["pose"], dict(facing_degrees=180)),
                (rows[first.prior.UNITS[first.VEHICLE][0]], dict(state="placed")),
                (board["interaction"], dict(path_overlays=[{}])),
                (view, dict(active_player_id=B)), (meta["lifecycle_status"], dict(actor_id=A)),
                (view["pending_proposal"], dict(target_binding={})),
                (pending["payload"]["handler_payload"], dict(declinable=False)),
                (delta["events"][-1]["payload"], dict(actor_id=A)), (delta, dict(has_more=True)),
                (delta, dict(supplied_cursor=self.saved["baseline"][other]["cursor"])),
            ):
                with self.subTest(viewer=viewer, change=change), patch.dict(row, change), self.assertRaises(SystemExit):
                    self.verify()

    def test_cli_reuses_the_private_receipt_without_printing_it(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        for n, (order, (mode, deep)) in enumerate(ALL_MODES.items()):
            path = root / f"p4rd495-{n:032x}.json"
            self.stage(deep_first=deep)
            probe.run(["--prepare-pair", str(path)])
            original = path.read_bytes()
            with self.assertRaises(SystemExit):
                probe.run(["--prepare-pair", str(path)])
            self.responses = {viewer: ordered_replies(viewer, order, deep) for viewer in (A, B)}
            probe.run([mode, str(path)])
            for other in ("--verify-fixed-holds", "--verify-tactical-holds", "--verify-fixed-ow"):
                with self.assertRaises(SystemExit):
                    probe.run([other, str(path)])
            self.assertEqual(path.read_bytes(), original)
        result = output.getvalue()
        self.assertEqual(result.count("PASS - P4-PAIR495"), 2)
        self.assertEqual(result.count("PASS - P4-PAIR-ORDER495"), 4)
        self.assertEqual(result.count("B's unanswered Fire Overwatch on A's turn"), 6)
        for private in (first.SESSION, "synthetic", "view-", first.DEEP, first.VEHICLE, str(root)):
            self.assertNotIn(private, result)


if __name__ == "__main__":
    unittest.main()
