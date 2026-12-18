"""Offline checks for resolving the Skullhurler group up to its pending re-roll."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

here = Path(__file__).parent
group = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_group.py")))
multi = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_multi.py")))
decl = multi.prior
A, B, GAME, UNITS = multi.A, multi.B, multi.GAME, multi.UNITS


def history(viewer, reverse=False):
    previous, _, pending = multi.history(viewer)
    issued = multi.decision(pending)
    skull, ichor = issued["options"]
    if reverse:
        issued["options"] = [ichor, skull]
        issued["payload"]["group_ids"].reverse()
    original = {"revision": previous[-1]["sequence_number"], "request": issued["request_id"],
                "decision": group.digest(issued)}
    result = {"request_id": issued["request_id"], "actor_id": A, "decision_type": multi.GROUP,
              "result_id": "selected-" + viewer, "selected_option_id": skull["option_id"],
              "payload": deepcopy(skull["payload"])}
    events = [{"event_type": "decision_recorded", "payload": {"request": issued, "result": result}},
              *decl.events()["events"][-3:]]
    dice, count, offered = (event["payload"] for event in events[1:])
    scope = "ranged-gather:attack-sequence:pool-002:long"
    dice.update(roll_id="roll-" + viewer, values=[3, 6], total=9)
    dice["spec"].update(expression={"quantity": 2, "sides": 6, "modifier": 0}, reroll_forbidden_rule_ids=[],
                        reason=f"Gather random Attacks for {decl.SKULL} ({scope})")
    count.update(value=9, scope_id=scope)
    count["roll_state"].update(original_result=deepcopy(dice), current_values=[3, 6], current_total=9)
    offered["request_id"] = "after-" + viewer
    trigger = offered["payload"]["stratagem_context"]["trigger_payload"]
    trigger.update(roll_id=dice["roll_id"], source_phase="shooting", ranged_attack_count_scope_id=scope,
                   dice_roll_state=deepcopy(count["roll_state"]))
    request = decl.window(viewer, True)["pending_decision"]
    request.update(deepcopy(offered))
    for index, event in enumerate(events, 1):
        event.update(event_id=f"selection-{viewer}-{index}", sequence_number=original["revision"] + index)
    return events, original, request


class WeaponGroupChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history(A)
        self.record, self.dice, self.count, self.offered = (e["payload"] for e in self.events)
        self.result = self.record["result"]
        self.roll = self.count["roll_state"]
        self.context = self.offered["payload"]["stratagem_context"]
        self.trigger = self.context["trigger_payload"]

    def check(self):
        group.check_events(self.events, GAME, self.original, self.request)

    def reject(self, changes, *, sync_request=False):
        for item, key, value in changes:
            with self.subTest(key=key, value=value), patch.dict(item, {key: value}):
                request = {**self.request, **deepcopy(self.offered)} if sync_request else self.request
                with self.assertRaises(SystemExit):
                    group.check_events(self.events, GAME, self.original, request)

    def test_skullhurler_in_either_position_and_each_viewers_own_history(self):
        for viewer in (A, B):
            for reverse in (False, True):
                events, original, request = history(viewer, reverse)
                with self.subTest(viewer=viewer, reverse=reverse):
                    group.check_events(events, GAME, original, request)
        with self.assertRaises(SystemExit):
            group.check_events(events, GAME, self.original, request)

    def test_recorded_request_and_result_must_belong_to_the_prepared_view(self):
        self.reject(((self.original, "decision", "other"), (self.original, "request", "old"),
                     (self.record["request"]["payload"], "sequence_id", "other"),
                     (self.result, "request_id", "old"), (self.result, "actor_id", B),
                     (self.result, "decision_type", "select_resolve_target_unit"), (self.result, "result_id", "")))

    def test_ichor_is_the_wrong_choice_even_with_its_matching_payload(self):
        other = self.record["request"]["options"][1]
        self.reject(((self.result, "selected_option_id", other["option_id"]), (self.result, "payload", other["payload"])))
        with patch.dict(self.result, selected_option_id=other["option_id"], payload=deepcopy(other["payload"])):
            with self.assertRaises(SystemExit):
                self.check()

    def test_exact_issued_group_and_contribution_are_required(self):
        selection = self.result["payload"]
        gathered = selection["gathered_group"]
        contribution, = gathered["contributions"]
        self.reject(((selection, "sequence_id", "stale"), (selection, "target_unit_instance_id", UNITS[A]),
                     (gathered, "group_id", "other"), (gathered, "pool_indices", [0]),
                     (contribution, "weapon_instance_id", "first"), (contribution, "weapon_profile_id", multi.ICHOR),
                     (contribution, "pool_index", 0), (contribution, "attacks", 1)))

    def test_no_extra_command_automatic_choice_spend_or_early_attack(self):
        for kind in ("decision_recorded", "attack_sequence_auto_selection_recorded", "command_points_spent",
                     "stratagem_used", "dice_rolled", "ranged_attack_counts_gathered", "attack_sequence_step"):
            extra = {"event_id": "extra", "event_type": kind, "payload": {},
                     "sequence_number": self.events[-1]["sequence_number"] + 1}
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                group.check_events(self.events + [extra], GAME, self.original, self.request)

    def test_contiguous_unique_events_in_the_expected_order(self):
        self.reject(((self.events[1], "event_id", self.events[0]["event_id"]), (self.events[2], "event_id", ""),
                     (self.events[3], "sequence_number", self.events[2]["sequence_number"]),
                     (self.original, "revision", self.original["revision"] + 1)))
        for events in (self.events[1:], self.events[:-1], [self.events[i] for i in (0, 2, 1, 3)]):
            with self.subTest(count=len(events)), self.assertRaises(SystemExit):
                group.check_events(events, GAME, self.original, self.request)

    def test_roll_and_derived_count_must_match_the_original_evidence(self):
        self.reject(((self.dice, "roll_id", "wrong"), (self.dice, "values", [4, 5]),
                     (self.count, "timing", "other"), (self.count, "characteristic", "damage"),
                     (self.count, "scope_id", "other"), (self.count, "value", 12),
                     (self.roll["original_result"], "roll_id", "old"), (self.roll, "current_total", 10),
                     (self.roll, "current_values", [6, 3]), (self.roll, "rerolls", [{}])))

    def test_malformed_dice_fail_even_when_all_copies_agree(self):
        for values in ([9], [2, 3, 4], [0, 9], [True, 6], [3.0, 6]):
            with self.subTest(values=values):
                events, original, request = history(A)
                dice, count, offered = (e["payload"] for e in events[1:])
                dice.update(values=values, total=sum(values))
                count["value"] = sum(values)
                count["roll_state"].update(original_result=deepcopy(dice), current_values=values, current_total=sum(values))
                offered["payload"]["stratagem_context"]["trigger_payload"]["dice_roll_state"] = deepcopy(count["roll_state"])
                request.update(deepcopy(offered))
                with self.assertRaises(SystemExit):
                    group.check_events(events, GAME, original, request)

    def test_projection_and_requested_window_must_agree(self):
        self.reject(((self.request, "request_id", "old"), (self.request, "options", self.request["options"][::-1]),
                     (self.offered, "request_id", "unrelated"), (self.offered, "options", [])))

    def test_next_opportunity_must_bind_the_same_shooter_and_count_roll(self):
        self.reject(((self.offered, "actor_id", B), (self.offered, "decision_type", multi.GROUP),
                     (self.context, "player_id", B), (self.context, "trigger_kind", "other"),
                     (self.context, "phase", "fight"), (self.trigger, "affected_unit_instance_id", UNITS[B]),
                     (self.trigger, "roll_id", "other"), (self.trigger, "roll_type", "hit_roll"),
                     (self.trigger, "ranged_attack_count_scope_id", "other"),
                     (self.trigger["dice_roll_state"], "current_values", [6, 3])), sync_request=True)


if __name__ == "__main__":
    unittest.main()
